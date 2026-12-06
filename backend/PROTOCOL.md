# RGB Pixel Panel device ↔ backend protocol `panel.v1`

Executable reference: [`protocol.ts`](protocol.ts) (frame codec and validators). The firmware side is `firmware/src/remote/codec.*` and `session.*`. If this document and the code disagree, this document wins; fix the code.

## 1. Transport

- WebSocket. The **device connects outbound** to the backend: `ws://<host>:<port>/v1/device` on a trusted LAN, or `wss://<host>/v1/device` over TLS.
- Sub-protocol: `Sec-WebSocket-Protocol: panel.v1`. The backend echoes it. No echo → the device closes and retries.
- Auth: HTTP upgrade header `Authorization: Bearer <device token>`. A bad token gets HTTP 401 and no upgrade. The token never travels in the URL or in a JSON message. (The reference server uses one shared token, default `dev-token`; a real deployment should use per-device tokens, ideally stored as hashes.)
- Control messages are **JSON text frames**, one object per frame, discriminated by `"t"`. Pixel frames are **binary frames**. An unknown `t` is ignored; the device may answer `{"t":"error","code":"unknown_type"}`. Unknown JSON fields are ignored (forward compatible within v1). A change that breaks v1 parsers bumps the version (`panel.v2`).
- One live connection per device. A second connection with a valid token replaces the first: the backend closes the old socket with code `4409`.
- Close codes: `1000` normal, `1001` server restart (reconnect with the backoff reset), `4400` bad protocol or version (wait 60 s before retrying), `4401` unauthorized (wait 60 s), `4409` replaced.
- Liveness: a WebSocket ping from the backend every 15 s (the library answers pong) **and** an application `hb` from the device every `hbSec` (default 15). No `hb` for 3 × `hbSec` → the backend closes the socket and marks the device offline. No server traffic (pings count) for 45 s → the device closes and reconnects.
- Reconnect: exponential backoff 1 s, 2 s, 4 s … capped at 60 s, ±20 % jitter, reset once a connection has stayed up 30 s. The device never blocks its render loop while connecting or reconnecting.

## 2. Session handshake

1. Device → `hello`.
2. Backend → `hello_ack` (or `error` + close `4400` if `v` is unsupported).
3. From here the backend may send commands. The device **must not** apply any command before `hello_ack`.

`seq` is a `u32` assigned by the backend, strictly increasing per connection, starting at 1 after `hello_ack`. It numbers every command (`frame`, `mode`, `blank`, `resume`, `config`). The device keeps `lastSeq` (reset to 0 on each `hello_ack`), **ignores** any command with `seq <= lastSeq` (reply `nack stale_seq` for JSON commands; drop binary frames silently and count them in `drops`), and sets `lastSeq` when it applies a command.

### `hello` (device → backend)
```json
{"t":"hello","v":1,"deviceId":"rpp-a1b2c3d4e5f6","fw":"1.3.0","grid":{"w":8,"h":8},
 "fmts":["rgb888"],"maxBrightness":80,"brightness":20,
 "modes":["solid","sparkle","rain","text","fire","rainbow","demo","off","..."],
 "limits":{"maxFrameFps":15,"maxTextLen":32},
 "boot":{"reason":"poweron","uptimeS":3},"rssi":-52}
```
`grid` is the physical logical grid; the backend rejects frames for any other size. `modes` is every mode key the firmware has. The remote allowlist is the backend's decision, but the **device also enforces its own allowlist** (§5). The default `deviceId` is `rpp-` plus the board's MAC (override with `DEVICE_ID` in `secrets.h`).

### `hello_ack` (backend → device)
```json
{"t":"hello_ack","v":1,"session":"3f1c…","serverTimeMs":1796000000000,"hbSec":15,
 "killed":false,"brightnessCap":40,"reportFps":5,"idle":{"key":"demo"}}
```
- `killed`: if true the device blanks immediately and stays blank until `resume`.
- `brightnessCap`: the device uses `min(brightnessCap, maxBrightness)`. The backend can only lower brightness, never exceed the firmware hard cap.
- `reportFps`: 0 = never send `FRAME_REPORT`; otherwise the maximum reports per second (1–10) while a device-side mode is running.
- `idle`: what to show when the device has no remote command yet, or loses the backend: a mode key plus params.
- `serverTimeMs`: lets the device set its clock when NTP is unavailable (optional).

## 3. Binary frames (`type` byte first)

12-byte header, little-endian, then pixels. Total = 12 + `w·h·3` bytes (8×8 = 204 B, 32×32 = 3 084 B).

| Offset | Size | Field | Meaning |
|---|---|---|---|
| 0 | u8 | `type` | `0x01` FRAME (backend→device), `0x02` FRAME_REPORT (device→backend) |
| 1 | u8 | `version` | `1` |
| 2 | u8 | `flags` | bit0 = LOCAL (report only: produced by a device-side mode); other bits 0 |
| 3 | u32 | `seq` | FRAME: backend command seq. FRAME_REPORT: last applied command seq |
| 7 | u8 | `w` | grid width |
| 8 | u8 | `h` | grid height |
| 9 | u8 | `fmt` | `0` = RGB888 |
| 10 | u16 | `durationMs` | FRAME: show this long, then fall back to `idle`; `0` = hold until the next command. FRAME_REPORT: 0 |
| 12 | w·h·3 | `rgb` | row-major, **(0,0) = top-left, x grows right, y grows down**, bytes R,G,B |

- Coordinates are **logical**. The panel's wiring layout (serpentine, rotate, flipX, colMajor) is the firmware's concern; the protocol never sees it.
- Colors are the *intended* color before global brightness and the current limiter. The device applies `brightness` and the limiter as it does for local modes.
- Receiver validation (device): length matches the header; `version==1`; `fmt==0`; `w,h` equal the device grid, else `nack bad_grid`; anything malformed → `nack bad_frame` (carrying the last good `seq` if the header's seq is unreadable). If several frames arrive the device applies **only the newest** (older ones are dropped and counted in `drops`).
- Backend→device frame rate cap: ≤ `limits.maxFrameFps` (15). Device→backend FRAME_REPORT ≤ `reportFps`.
- Receiving a valid FRAME switches the device into mode `remote` (stream mode: show the buffer, nothing else). A `mode`, `blank` or `resume` command leaves `remote`.

Why binary: JSON for an 8×8 RGB frame is about 1.3 kB against 204 B binary, and parsing JSON on an ESP32 allocates. Control stays JSON because it is rare, human-debuggable and cheap to parse with ArduinoJson.

## 4. JSON messages

### Backend → device
| `t` | Fields | Device behavior |
|---|---|---|
| `mode` | `seq`, `key`, `params?{text?,colors?[≤4 rrggbb],brightness?}` | Validate (§5), switch mode, apply params, `ack`. `colors` → palette, `text` → scroll text (printable ASCII ≤ `maxTextLen`), `brightness` ≤ cap. |
| `blank` | `seq`, `reason` | **Kill**: show nothing (all LEDs off), set `killed=true` (persisted to NVS), refuse `frame`/`mode` with `nack killed`. |
| `resume` | `seq` | Clear `killed` (persisted), switch to the `idle` mode, `ack`. |
| `config` | `seq`, `brightnessCap?`, `reportFps?` | Change within firmware limits, `ack`. |
| `error` | `code`, `msg?` | Log it. |

### Device → backend
| `t` | Fields | When |
|---|---|---|
| `hello` | see §2 | on every (re)connect |
| `ack` | `seq`, `drops?` | after each applied JSON command immediately; for FRAMEs, coalesced: at most one `ack` per 250 ms carrying the highest applied `seq` |
| `nack` | `seq`, `code`, `msg?` | command refused. `code` ∈ `bad_grid` `bad_frame` `bad_mode` `bad_params` `killed` `stale_seq` `bad_version` |
| `hb` | `up`(s) `rssi` `heap`(free bytes) `ma`(est. panel mA) `mode` `killed` `brightness` `seq` | every `hbSec` |
| `error` | `code`, `msg?` | unexpected device-side problem (e.g. `low_heap`) |

## 5. Allowlists and safety rules (both sides enforce)

- Remote-allowed mode keys (`REMOTE_MODES` in `firmware/src/remote/codec.cpp`, mirrored in `server.ts`) are a short list of colour, text and effect modes plus `off`, `demo` and the stream mode `remote`. Never remotely: `calibrate`, layout changes, `demo=` seconds, `time`, anything that writes the NVS layout. Games are excluded (they need input mapping).
- Text: printable ASCII only on the wire (`^[\x20-\x7e]*$`, ≤ `maxTextLen`). Content filtering is the backend's job; the device only validates the shape.
- Brightness: the device clamps to `min(maxBrightness, brightnessCap)`; the current limiter (`MAX_PANEL_MA`) stays in force for every remote frame. A frame can never bypass `showLimited()`.
- Flash safety: a backend that accepts frames from untrusted users should rate-limit them so the panel does not change more than 3 times per second between high-contrast full-panel states (WCAG 2.3.1 "three flashes" guidance). The device does not enforce this, and the reference server does not either.
- Fail-safe: if the backend is unreachable for more than 20 s the device switches to the last `idle` mode it was given (default `demo`) and keeps its local web UI and API working. If `killed` is persisted it stays blank across reboots until `resume`.

## 6. Golden vectors

`test/protocol.test.ts` and `firmware/tests/remote_tests.inc` both check the same bytes. Example: a FRAME_REPORT with flags=LOCAL, seq=0x01020304, a 2×1 grid, durationMs=0x0506 and pixels `09 08 07 06 05 04` is exactly
`02 01 01 04 03 02 01 02 01 00 06 05 09 08 07 06 05 04`.
