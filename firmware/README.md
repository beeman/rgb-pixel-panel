# rgb-pixel-panel firmware

8x8 WS2812B (NeoPixel) matrix controlled from a web page served by the ESP32-S3 itself.

## Board and libraries
- Board: ESP32-S3 N16R8 (16 MB flash, 8 MB octal PSRAM), esp32 core 4.0.0
- Libraries:
  - Adafruit NeoPixel (`arduino-cli lib install "Adafruit NeoPixel"`)
  - WebSockets by Markus Sattler 2.7.2 (`arduino-cli lib install "WebSockets@2.7.2"`): backend link client
  - ArduinoJson by Benoit Blanchon 7.4.3 (`arduino-cli lib install "ArduinoJson@7.4.3"`): backend control messages
  - Both build on esp32 core 4.0.0 (checked with the FQBN below, 0 warnings from our code).
- Built into the core (nothing to install): WiFi, WebServer, ESPmDNS, Preferences (NVS)

## Wiring
| Panel wire | ESP32-S3 pin | Notes |
|---|---|---|
| DIN (data in) | GPIO4 (`esp32-s3-n16r8`) / GPIO13 (`esp32-s3-supermini`) | 3.3 V data; if it flickers, add a 330 ohm resistor in series or a 74AHCT125 |
| 5V | 5V | needs the IN-OUT solder jumper bridged, else the 5V pin is input-only |
| 5V (testing only) | 3V3 | works at low brightness, colors a bit dim/bluish |
| GND | GND | always share ground |

Leave the middle GND/5V pair and the DOUT cable unconnected for now.
Power: the firmware limits estimated panel current to 400 mA and the web page can
never raise brightness above `MAX_BRIGHTNESS = 80` (USB / 3V3 power limit). The slider
goes to 255 but the firmware clamps it to 80; the page shows the applied value.
Default brightness is 20. Raise `MAX_BRIGHTNESS` only with an external 5 V supply.

## Wi-Fi setup
1. Edit `secrets.h` (gitignored; template in `secrets.example.h`): set `WIFI_SSID` and `WIFI_PASSWORD`. 2.4 GHz networks only.
2. Flash. The board tries to join for 15 s (non-blocking: the LEDs keep animating).
3. If the SSID is empty, or the connection fails within 15 s, it starts a hotspot instead:
   - SSID `RGB-Pixel-Panel-XXXX` (XXXX = last 4 hex digits of the board's MAC, shown on serial and in `/api/state`), password `matrix123` (WPA2; constant `AP_PASSWORD` in `src/core/config.h`, set to `""` for an open network)
   - Address `http://192.168.4.1`
4. mDNS `rgb-pixel-panel.local` runs in both modes. On a hotspot or if mDNS fails, use the IP.
5. The IP and mode are printed to Serial at boot and every 15 s.

## Open the page
`http://rgb-pixel-panel.local` or the IP from the serial monitor (phone and Mac must be on the same network, or on the hotspot).

## File layout
Arduino compiles the sketch folder plus everything under `src/` (recursively), so
the code is split by topic. `secrets.h` stays in the sketch root and only the
`.ino` includes it.

```
firmware.ino                setup()/loop() only
secrets.h                   your Wi-Fi (gitignored); template: secrets.example.h
src/core/config.h           pins, panel size, power limits, timing, NTP/TZ, demo limits
src/core/display.*          NeoPixel buffer, xy() layout mapping, current limiter, brightness
src/core/state.*            shared settings: palette, text, brightness, demoSeconds, markDirty()
src/core/settings.*         NVS load/save (debounced; suspended while a show runs)
src/core/rng.*              the one seedable RNG (glibc-identical); random() in modes routes to it
src/core/button.*           BOOT button debounce + short/long press (pure, sim-tested)
src/net/network.*           Wi-Fi station, hotspot fallback, mDNS, starts web + NTP
src/net/ntp.*               TZ (Bogota) at boot, NTP once on Wi-Fi, manual set from the page
src/web/server.*            routes: /, /api/state, /api/modes, /api/set, /api/frame
src/web/api.*               JSON state/modes, /api/set parsing
src/web/page_html.h         the page (buttons are built from /api/modes; diffuser preview is inlined)
web-preview/diffuser.js     shared canvas preview (printed diffuser); keep in sync with the backend copy
src/modes/mode.h            the Mode interface
src/modes/registry.*        MODE_LIST (one line per mode), setMode(), drawFrame()
src/modes/colors/           solid, sparkle, rainbow, text (+ text.h), off
src/modes/flags/            colombia, dutch (+ shimmer.h)
src/modes/effects/          rain, fire, solana, heart, plasma, fireworks, sand, kaleido, radar, spectrum, vortex, ecg
src/modes/sims/             langton, ripples
src/modes/games/            snake, life, pong, breakout, tetris, maze, invaders, flappy, pacman
src/modes/ambient/          clock (+ clock.h), fireflies, lava, sprites, daynight
src/modes/tools/            calibrate, remote (stream mode: newest backend frame), show (see Show mode)
src/remote/codec.*          panel.v1 frame header + param validation + allowlist + URL (pure, sim-tested)
src/remote/session.*        panel.v1 state machine: hello, seq, commands, acks, hb, reports, kill, fail-safe
src/remote/link.*           WebSocket transport (FreeRTOS task on core 0), ESP32-only
src/demo/                   demo mode
src/show/                   show mode: script.* (JSON format, parser), show.* (engine), builtin.cpp (generated), store.cpp (NVS)
tests/                      off-device sim (see Notes)
```

### Adding a mode
1. Create one file, e.g. `src/modes/effects/myeffect.cpp`:
   ```cpp
   #include "../mode.h"
   namespace myeffect {
   void reset(uint32_t now) { /* init state */ }
   void draw(uint32_t now) { /* redraw all 64 pixels, millis()-timed, no delay() */ }
   }
   extern const Mode mode_myeffect = {"myeffect", "My effect", GROUP_EFFECTS,
       /*demoEligible=*/true, myeffect::reset, myeffect::draw,
       /*isFinished=*/nullptr, /*demoReady=*/nullptr};
   ```
2. Add `X(myeffect)` to `MODE_LIST` in `src/modes/registry.h`.

The page, the API, NVS and demo mode pick it up automatically. Games can
return `true` from `isFinished()` while showing their end screen, so demo moves
on early. Keep everything inside the mode's namespace (the sim compiles all
modes as one unit).

## Modes
Grouped on the page as Colors, Flags, Effects, Simulations, Games, Ambient, Clock, Demo and Tools.

**Colors**
- **Solid color**: one color fills the panel; several selected colors show as horizontal stripes (one band per row group). No color selected = white.
- **Sparkle**: random LEDs twinkle and fade. Uses the selected colors as its palette, or random colors if none are selected.
- **Rainbow**: diagonal color wash (the default at first boot, until you pick something else).
- **Text**: scrolling 5x7 ASCII text, right to left, looping. Uses the first selected color, or white. Speed is `TEXT_SCROLL_MS` (80 ms per pixel) in `src/core/config.h`. Type up to 64 characters in the box and press Enter.
- **Off**.

**Flags**
- **Colombia**: yellow rows 0-3, blue rows 4-5, red rows 6-7 (2:1:1) with a gentle shimmer.
- **Netherlands**: red rows 0-2, white rows 3-4, blue rows 5-7 (3+2+3) with the same shimmer. An 8-row panel cannot be split into equal thirds, so the white band is one row thinner, the usual approximation on an 8x8.

**Effects**
- **Matrix rain**: green falling trails with fading tails (ignores color selection).
- **Fire**: heat-map fire rising from the bottom row. Deep red, orange and yellow only (blue is always 0), so it never washes out to white.
- **Solana**: diagonal wave purple `#9945FF` to teal `#14F195` through blue, interpolated in HSV at full saturation (no pale midtones).
- **Heart**: a beating red heart (two sizes plus a brightness pulse).
- **Plasma**: smooth sine-wave color field with a wandering center; every pixel is a fully saturated hue.
- **Fireworks**: rockets climb from the bottom and burst into 10-14 radial sparks of one hue that fall and fade. Overlaps keep the brighter spark instead of adding colors, so bursts never mix into white.
- **Kaleidoscope**: a 4x4 patch of evolving, fading colored pixels in the top-left corner, mirrored into all four quadrants; the hue drifts around the wheel.
- **Radar**: a green beam rotates around the center (3.2 s per turn) with a fading trail; five amber blips light up when swept, fade, and sometimes relocate.
- **Spectrum**: fake 8-band analyzer. Bars jump to random targets (the low bands hit harder on a ~130 bpm beat), rise fast and fall slowly, with a peak-hold pixel. Green at the bottom, then yellow, orange and red at the top.
- **Vortex**: a two-arm color spiral rotating around the center; the arms wind outward, ease to a stop, then spiral inward (12 s cycle), with a slow hue drift.
- **ECG**: a heartbeat trace (P wave, QRS spike, T wave) is drawn column by column with a fading trail. Red or green; switches every 9 s.

**Simulations**
- **Life**: Conway's Game of Life on a wrapping 8x8 grid. Cells are colored by age: newborn green, then yellow, orange, red, and magenta for long-lived cells. Reseeds when the board is empty, a still life or short cycle repeats (hash of the last 12 generations), or after 80 generations.
- **Falling sand**: colored grains (a slow rainbow) drop from a wandering spout and pile up with gravity; when the pile is full the floor opens, it drains out the bottom and starts again.
- **Langton's ant**: wrapping 8x8 torus, colored trail (yellow through green and cyan to blue as the run goes on), the ant blinks red. A new run starts after 700 steps, or as soon as the full state repeats (Brent cycle detection; a highway on a tiny torus turns into such a repeat, though in simulation the 700-step cap is what normally ends a run).
- **Water ripples**: random drops send out expanding, fading rings, cyan crests over a dim blue pool; overlapping rings keep the brighter one.

**Games** (all self-playing)
- **Snake**: shortest path to food only if, after eating, it can still reach its own tail; otherwise it follows its tail on a long path. A loop breaker (position history + 192-step hunger timer) picks a different safe move so it never sits in the same loop; if truly stuck it flashes red and restarts.
- **Pong**: cyan (left) and magenta (right) 2-pixel paddles rally an orange ball with a fading trail. The AI predicts where the ball arrives and hits it with its top or bottom pixel to change the angle; now and then it misjudges. First to 3 points; the winner's half pulses, then a new match.
- **Breakout**: three rows of colored bricks, a blue 3-pixel paddle that tracks the ball. Left/middle/right paddle pixel sends the ball left/straight/right; the AI picks the one that reaches a brick soonest. Cleared wall = rainbow flash, miss = red flash, then a new game. A game with no brick broken for ~27 s also restarts.
- **Tetris**: 8x8 board with small pieces (2-pixel domino, 3-pixel straight, 3-pixel L). The AI scores every rotation and column (lines, holes, height, bumpiness); the piece rotates and slides at the top, then drops. Full rows flash yellow and clear. When a piece can't spawn, the stack flashes red and a new game starts.
- **Maze**: a 4x4-cell maze (cells on even pixels, doors/walls between, row/column 7 is the outer wall) is carved by a randomized depth-first search (cyan head, dim blue walls), then a BFS finds the shortest path from the green start (top-left) to the red exit and a dot walks it, leaving a yellow trail. Then a new maze.
- **Invaders**: a 3x3 formation (red, orange, green rows) marches, drops a row at each edge and speeds up as it thins. The cyan ship aims at the lowest invader, fires one shot at a time and dodges bombs. 3 waves (each faster) = win (rainbow); invaders landing or a bomb hit = loss (red). A wave counter shows between waves.
- **Flappy**: a yellow dot at column 2 flaps through green pipes (2-row gaps, one pipe every 4 columns). Gravity drops it a row every other tick; the AI holds it in the next gap. After 6 pipes it sometimes aims away from the gap (1 in 5 pipes), so runs end in a crash (red flash) with a decent score.
- **Pac-Man**: a looping 8x8 maze (dim blue walls, dim amber dots). Pac-Man (yellow) BFS-routes to the nearest dot through cells not next to the ghost, and flees when boxed in (with an occasional slip); the red ghost BFS-chases 70% of the time and wanders otherwise, and moves slower. Clear every dot = rainbow, caught = red.

**Ambient**
- **Fireflies**: nine dim warm lights drift and pulse, smoothly spread over neighboring pixels.
- **Lava lamp**: four slow metaballs blend over a dim magenta wax background in red-orange and amber.
- **Sprites**: 8x8 icons with 2-4 frames, 4 s each: beating heart, ghost, bouncing mushroom, sun, cloud, rain, smiley, blinking eyes. Art is 2 bits per pixel (16 bytes per frame) in PROGMEM in `src/modes/ambient/sprites.cpp`, with the ASCII art in comments; add a sprite by adding an array and a row in `SPRITES[]`.
- **Day / night**: a sun (day) or crescent moon (night) arcs over a 2-row green horizon. Sky follows Bogota time from NTP: sunrise about 06:00 (orange), blue day, sunset about 18:00 (orange), deep blue night with twinkling stars. With no time (hotspot) it runs a 48 s demo day instead.

**Clock**
- **Binary clock**: 24 h, Bogota time (`TIME_ZONE "<-05>5"`), BCD columns, each bit two pixels tall, read from the bottom up:
  col 0-1 hours (red-orange), col 3-4 minutes (green), col 6-7 seconds (blue); columns 2 and 5 are gaps. Unset bits glow faintly.
  Time comes from NTP (`pool.ntp.org`, `time.google.com`) once on Wi-Fi. Until the time is known it shows a **no time yet** pattern: the six digit columns as dim bars with a bright dash sweeping across the middle.
  On the hotspot (no internet) the page sends your phone's time once when you open it, so the clock still works.

**Demo**
- **Demo**: cycles through every demo-eligible mode (all the effects, simulations, games and ambient modes, rainbow, sparkle), plus the clock (only once it has the time) and text (only if there is text). Never off, calibrate, solid or the flags. The order is shuffled every round and never repeats a mode back to back.
  Each mode plays `demoSeconds` (default **30 s**, 5-300 s, set in the Demo card or with `demo=N`; saved in NVS). A game that ends early moves on after a 1.5 s pause.

**Tools**
- **Calibrate**: test picture for the panel layout, see below.

Color behavior: tapping a swatch toggles it in the selection (max 8). The color picker replaces the selection with that one color. Changing colors switches to Solid, except in Sparkle or Text, which stay on that mode and just change the palette / text color.

The current mode (including `demo`), colors, brightness, scroll text, layout and demo seconds are saved in flash (Preferences / NVS) at most 2 seconds after the last change, and restored on boot.

## Show mode (recordable, repeatable)
A scripted, frame-exact timeline for screen-recording the board. Every run starts at t=0 with a 2 s dark lead-in, plays the steps, and ends on `off` (the board stays dark afterwards; no demo).

**Start / stop**
- Page: the **Show** card has *Start social*, *Start full*, *Stop* and a progress line (step label, `elapsed / total`).
- API: `/api/set?mode=show&script=social` (or `full`); `/api/set?mode=show&script=stop` stops. Starting while a show runs restarts it from t=0.
- BOOT button (GPIO0): short press starts the last-used script (or restarts it), long press (> 1 s) stops it. A press held through boot is ignored (GPIO0 is a strapping pin).
- `show` is not in the demo rotation and is never the boot mode. Starting it is allowed even when the board is *managed* (remote); the show 409s `color/colors/text/demo` while it runs.

**Built-in scripts** (measured in the sim, see `tests/sim-results.txt`)
- `social`: 59.96 s. Off 2 s, hook text "Hello friends!" (5 s, fast scroll), montage (rainbow, rain, fire, plasma), snake / breakout / tetris highlights (turbo, mid-game presets), kaleidoscope, vortex, radar, Solana, ECG, heart, fireworks, outro text, off 1.5 s.
- `full`: 181.8 s (3:01.8). Bee's long sequence with 2 s lead-in, plasma added, and a fireworks finale; breakout until cleared (40.5 s), tetris until game over (48.3 s).

**Why it is repeatable**
- Each run reseeds the RNG (`src/core/rng.*`, bit-identical to glibc `rand()`; Arduino's `random()` is the unseedable hardware RNG on ESP32) and resets all mode state at each step, with a per-step seed derived from the script seed (or the step's own `seed`).
- The show clock is frame-based (1 frame = 33 ms), not `millis()`, so loop jitter cannot change what is drawn. Games run with `turbo` as extra sub-steps per frame; `until` steps end at the game event (+ `hold`), whose time is fixed under the fixed seed. Crossfade between steps is 8 frames (264 ms); cuts into and out of `off`.
- The sim hashes every frame of two (three) runs, including runs after scrambling all mode state and with a jittery loop: identical.

**Edit scripts**
- `GET /api/show` returns `{"last","state","limits":{"maxSteps":40,"maxJson":3000},"scripts":{"social":{"custom":bool,"script":{..}},"full":{..}},"run":{"script","state","steps":[[startMs,durMs],..]}}` (`run.steps` is the real timeline of the last run).
- `POST /api/show?name=social` with the script JSON as the body validates and saves it (compact, in NVS, max 3000 bytes). `POST /api/show?name=social&reset=1` goes back to the built-in. Both return the same JSON as GET. Send the body as `text/plain` (`curl -H 'Content-Type: text/plain' --data-binary @my.json 'http://rgb-pixel-panel.local/api/show?name=social'`): form encoding would be parsed as arguments. Errors are `400 {"error":"step 3: ..."}`. Edits apply at the next start.
- The page has a *Edit script* section: textarea, *Save*, *Reset to built-in*.
- Format (all keys but `m` and `ms` optional), full reference in `src/show/script.h`:
  `{"seed":2026,"steps":[{"m":"off","ms":2000},{"m":"text","ms":5000,"text":"Hello friends!","speed":50,"colors":["00e5ff"]},{"m":"breakout","ms":9000,"until":"cleared","hold":1000,"turbo":4,"preset":8,"seed":7,"est":4521}]}`
  - `m` mode key (not demo/show/remote/calibrate/clock/daynight); `ms` length (300..65000; the cap when `until` is set); `text`, `speed` (10..500 ms/px), `colors` (up to 4 `rrggbb`) for text and palette modes; `until` `cleared|gameover|snake-dead|finished`; `hold` 0..1500 ms; `turbo` 1..8; `preset` 1..40 (snake length / breakout bricks left / tetris garbage rows); `seed`; `est` and `label` for the progress display. Max 40 steps.

**Remote while a show runs**: panel.v1 has no "busy" code, so frames are dropped (counted in `remote.drops` and `show.remoteDrops`), `mode` commands get `nack bad_mode "busy: show running"`, `config` still applies, the link stays alive and `hb.mode` is `"show"`. A backend `blank` (kill) ends the show.

**Re-tune the built-ins**: edit `tests/show_scripts/*.json`, run `python3 tests/gen_show_builtin.py` (writes `src/show/builtin.cpp`), then the sim prints the real timeline. `tests/show_tune.cpp` is a small tuner to search game seeds/presets and print timelines or frames (build line in its header).

## Remote link
The board can connect **out** to a backend over WebSocket (protocol `panel.v1`,
normative spec: [`../backend/PROTOCOL.md`](../backend/PROTOCOL.md); the board is never exposed
itself). People control the panel through the backend; the local page and
`/api/*` keep working.

**Config** (all optional, in `secrets.h`; see `secrets.example.h`):

| Macro | Default | Meaning |
|---|---|---|
| `BACKEND_URL` | `""` | `ws://<lan-ip>:8787/v1/device` (the repo's `backend/`) or `wss://your-server.example/v1/device`. Empty = link off, firmware behaves exactly as before |
| `DEVICE_TOKEN` | `"dev-token"` (or `REMOTE_TOKEN` if defined) | sent as `Authorization: Bearer <token>` on the upgrade, never in the URL or JSON. Empty = link off. Use your own token for anything beyond a trusted LAN |
| `DEVICE_ID` | `""` = `rpp-<MAC>` | `hello.deviceId` |

The URL can also be set at runtime from the page (Remote card) or with
`/api/set?remote_url=ws://192.168.1.50:8787/v1/device` (saved in NVS, overrides
`BACKEND_URL`; `remote_url=` clears the override). `remote=0|1` switches the link off/on (saved).

**What it does** (details in `../backend/PROTOCOL.md`):
- Sub-protocol `panel.v1` (closes and retries if the backend does not echo it), `hello` on every connect, nothing applied before `hello_ack`.
- Binary `FRAME`s (12-byte header + RGB, (0,0) top-left) switch to mode `remote`; they go through `setXY()`/`xy()`, brightness, the backend `brightnessCap` and the 400 mA limiter like any mode. `durationMs` > 0 falls back to the idle mode afterwards; 0 holds.
- JSON `mode` (allowlist `solid sparkle rain text fire solana rainbow plasma heart off demo remote`; text printable ASCII <= 32, <= 4 colors, brightness <= cap), `blank` (kill: dark at once, saved in NVS immediately, survives reboots), `resume`, `config` (`brightnessCap`, `reportFps`).
- `ack` right away for JSON, coalesced (<= 1 per 250 ms) for frames; `nack` codes `bad_grid bad_frame bad_mode bad_params killed stale_seq bad_version`; `seq <= lastSeq` is refused (JSON) or dropped and counted (frames).
- `hb` every `hbSec` (uptime, RSSI, free heap, estimated mA, mode, killed, brightness, seq). `FRAME_REPORT` (intended colors of the local mode) at <= `reportFps`.
- Backend gone for 20 s: idle mode from the last `hello_ack` (default `demo`). 45 s with no server traffic: reconnect. Backoff 1, 2, 4 ... 60 s +-20 %, reset after 30 s up; 60 s after an HTTP 401.
- Serial logs connect / disconnect / kill only (never per frame). No heap allocation in the frame path.
- Diagnosing a link that will not come up, without serial: `GET /api/state` -> `remote.diag` has counters (`connects`, `connectFails`, `disconnects`, `helloSent`, `helloAcks`, `nacksSent`, `jsonErrors`, `protoMismatch`, `versionRejects`, `silenceCloses`, `wsErrors`, `textRx`, `binRx`, `inDrops`, `outDrops`), `lastDisconnect` (the WebSocket library's reason, e.g. `HTTP 401`), `lastCloseCause` (why the firmware itself closed: `45 s silence`, `hello_ack unsupported version`, `no panel.v1 echo`, `wifi lost`, `reconfigure`), `serverProto`, and ages in seconds (`-1` = never). `remote.error` is the last error and is no longer cleared on reconnect (`diag.errorAgoS` says how old it is). The same line shows in the page's Remote card.
- A persisted kill only blanks the panel while the link is configured: clearing the URL (or `remote=0`) is the local way out.

**Managed policy** (`REMOTE_MANAGED_POLICY` in `src/core/config.h`, default `true`; set it to `false` to turn the policy off):
while a backend session is live, `/api/set` with `mode`, `color`, `colors`, `text` or `demo` returns
`409 {"error":"managed by remote","managed":true}`. Layout, `brightness` (still capped) and `time` keep working.
`/api/set?managed=0` (or the page's **Release local control** button) releases local control until the next reconnect or reboot; `managed=1` takes it back.

**Testing against the repo's backend** (Bun, from the repo root; its grid follows the board's `hello.grid`):
```bash
just backend                                   # page + panel.v1 gateway on :8787
just remote ws://<mac-lan-ip>:8787/v1/device   # or: curl "http://rgb-pixel-panel.local/api/set?remote_url=ws://<mac-lan-ip>:8787/v1/device&remote=1"
```
See [`../backend/README.md`](../backend/README.md). Without a board, `bun backend/tools/fake-device.ts --url ws://localhost:8787/v1/device --token dev-token` plays the device.

**Grid size** is `WIDTH`/`HEIGHT` in `src/core/config.h` only (`NUM_LEDS` follows); `hello.grid`, the codec, `/api/frame` and the page preview follow it. The built-in modes' art is drawn for 8x8.

**Power knobs per build** (`src/core/config.h`): `MAX_BRIGHTNESS` (hard cap; the backend can only lower it) and `MAX_PANEL_MA` (current limiter, estimated at 20 mA per channel at full value). Pick them for the supply:

| Supply | Panel | `MAX_PANEL_MA` | `MAX_BRIGHTNESS` |
|---|---|---|---|
| Mac USB port / 3V3 pin (testing) | 8x8 | 400 | 80 |
| 5 V 2 A adapter | 8x8 | 1500 | 160 |
| 5 V 4 A adapter | 8x8 | 3000 | 255 |
| 5 V 10 A + power injection | 16x16 | 8000 | 128 |

Keep `MAX_PANEL_MA` at or below ~75 % of what the supply and wiring can carry (worst case is 60 mA per LED at full white: 3.8 A for 8x8, 15.4 A for 16x16).

## Panel layout and Calibrate
All drawing goes through one mapping function, `xy()`. The layout is stored in NVS and editable on the page ("Panel layout") or via the API:
- `serpentine` (0/1): every other chain line runs backwards (most 8x8 panels).
- `rotate` (0/90/180/270): rotates the picture clockwise.
- `flipx` (0/1): mirrors the picture left-right (after rotating).
- `colmajor` (0/1): the chain runs down columns instead of along rows.

Use it: tap **Calibrate**. Correct = **red** pixel top-left, **green** top-right, **blue** bottom-left, and a white arrow pointing **up** near the top-left. Alternate lines reversed: toggle Serpentine. Left/right swapped: toggle Flip X. Arrow sideways or colors in the wrong corners: try Rotate and Column-major.

Defaults for your panel (from a video of it): **serpentine=1, flipx=1, rotate=0, colmajor=0**. The chain zigzags and row 0 starts at the right (cable) side. With the old fixed mapping, text, snake and Life looked broken (alternate rows mirrored, text mirrored) while flags and rainbow, which are symmetric along rows, looked fine.

## API
- `GET /api/state` returns `{"mode","modeLabel","colors":[hex..],"brightness","maxBrightness","text","serpentine","rotate","flipx","colmajor","demoSeconds","demoMode","demoLabel","timeSynced","net","ssid","ip","uptime","remote":{...}}`
  - `remote` (additive): `{"enabled","connected","managed","killed","lastSeq","drops","status","url","deviceId","policy","released","idle","error"}`. `status` is `disabled | off | ap-mode | no-wifi | connecting | handshake | live`; `connected` means the session is up (`hello_ack` received).
  - `demoMode` / `demoLabel`: the mode demo is playing right now (`""` when not in demo).
  - `timeSynced`: the clock has the time (NTP, or set by the page on the hotspot).
- `GET /api/state` also has `"show":{"state":"idle|running|done","script","last","step","steps","label","elapsedMs","totalMs","remoteDrops"}`.
- `GET /api/show`, `POST /api/show`: see Show mode.
- `GET /api/frame` returns `{"w":8,"h":8,"mode":"..","hex":"rrggbb..."}`: what the modes draw right now, logical order ((0,0) top-left, row-major), intended colors before brightness/limiter (black while killed). The page's live preview polls it ~6 times a second while visible and renders it as the printed white-PLA diffuser (square cells, thin seams, a 5 mm-scale frame, a little bloom), at the current brightness, with a simple WS2812 + 400 mA limiter approximation. A **Diffuser / Raw LEDs** toggle on the card switches to the old dot view. The renderer is `web-preview/diffuser.js`, minified into `src/web/page_html.h` (`python3 web-preview/inline-into-page.py`).
- `GET /api/modes` returns `{"groups":[{"name":"Colors","modes":[{"key":"solid","label":"Solid","demo":false},..]},..]}` (the page builds its buttons from this).
- `GET` or `POST /api/set?mode=<key>&color=rrggbb&colors=rrggbb,rrggbb&brightness=0-255&text=...&serpentine=0|1&rotate=0|90|180|270&flipx=0|1&colmajor=0|1&demo=5-300&time=<epoch>` (all params optional; `colors=none` clears the selection). Returns the new state, or `400 {"error":...}`.
  - Mode keys: `show` too (`mode=show&script=social|full|stop`, see Show mode); `solid sparkle rainbow text off flag dutch rain fire solana heart plasma fireworks kaleido radar spectrum vortex ecg life sand langton ripples snake pong breakout tetris maze invaders flappy pacman fireflies lava sprites daynight clock demo calibrate remote` (`remote` is the backend stream mode, hidden on the page).
  - `demo=N` sets seconds per demo mode (5-300, saved). It does not switch to demo by itself; send `mode=demo` for that (both in one call is fine).
  - `time=<unix seconds>` sets the clock if it has no time yet (used by the page on the hotspot).
  - `remote_url=ws://host:port/path` (or `wss://`, max 128 chars, empty = use `BACKEND_URL`), `remote=0|1`, `managed=0|1`: see Remote link above. While managed, `mode/color/colors/text/demo` return `409`.
  - `text` is URL-decoded, then limited to printable ASCII (max 64 characters). Sending `text=` with no mode switches to text mode.
  - The page HTML-escapes `text` (and other fields) when it shows them in the status card.

Examples:
```bash
curl "http://rgb-pixel-panel.local/api/set?mode=text&text=Hello%20Bee&color=14f195"
curl "http://rgb-pixel-panel.local/api/set?mode=demo&demo=45"     # demo, 45 s per mode
curl "http://rgb-pixel-panel.local/api/set?demo=120"              # just change the time per mode
curl "http://rgb-pixel-panel.local/api/state"
```

## Compile / upload / monitor (Mac)
From the repo root, `just deps`, `just secrets`, `just flash` and `just monitor` cover the usual flow (see the root README's Development section for `just compiledb`, `just fmt` and `just lint`). Manual steps, from this folder:
```bash
cd rgb-pixel-panel/firmware
FQBN="esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,CDCOnBoot=cdc,PartitionScheme=app3M_fat9M_16MB,USBMode=hwcdc"
arduino-cli compile --fqbn "$FQBN" .
arduino-cli board list                      # find the /dev/cu.usbmodem* port
arduino-cli upload -p /dev/cu.usbmodemXXXX --fqbn "$FQBN" .
arduino-cli monitor -p /dev/cu.usbmodemXXXX -c baudrate=115200
```
Use the port labeled USB (native). If the upload won't connect: hold BOOT, tap RST, release BOOT.
`USBMode=hwcdc` + `CDCOnBoot=cdc` make Serial print on that native USB port.

## Notes
- Power: every mode draws full-range colors; the global brightness (max 80) and the 400 mA limiter apply on top. Plasma, Solana, Rainbow and Fire light all 64 pixels, so at high brightness the limiter dims them a bit.
- `tests/` has an off-device test of the real sketch code. `tests/gen_parts.py` lists every `src/**/*.cpp` without ESP32-only parts (everything except `src/net`, `src/web`, `src/core/settings.cpp` and `src/remote/link.cpp`) into `tests/sim_sources.inc`, and `tests/sim.cpp` compiles them as one unit against tiny stubs in `tests/stubs/` (plus ArduinoJson from your Arduino libraries folder):
  ```bash
  python3 tests/gen_parts.py && \
  g++ -std=c++17 -O1 -fsanitize=address,undefined -Itests/stubs \
      -isystem "$(arduino-cli config get directories.user)/libraries/ArduinoJson/src" \
      -o tests/sim tests/sim.cpp && tests/sim
  ```
  panel.v1 tests (`tests/remote_tests.inc`): codec golden bytes identical to `../backend/test/protocol.test.ts`, `validateModeParams` parity, the remote mode under all 32 layout combos, every mode writes through `setXY()` (shadow buffer == LEDs), and the session driven with smoke / faults / reconnect / idle / soak sequences plus its timers (hb, ack coalescing, `durationMs`, 20 s fail-safe, 45 s silence, backoff, kill persistence, managed flag).
  Show tests (`tests/show_tests.inc`, harness `tests/show_harness.inc`, store fakes `tests/show_fakes.inc`): RNG equals glibc `rand()`, 33 invalid scripts rejected with reasons, identical per-frame hashes across takes (also after scrambling all mode state, with a jittery loop), the real timeline of both scripts (social within 60 +-0.5 s, games end on their events, `est` values match), crossfade pixel-exact and each step identical to its isolated render, settings borrowed/restored, BOOT button debounce/short/long press, and the remote path while a show runs. `tests/sim-results.txt` is the last run (ASan + UBSan).
  The sim and the board agree because game logic is integer-only and the RNG is glibc-identical, so game event times (when breakout clears, when tetris tops out) are the same on the board. Effects use `float`/`sin`, so a pixel can differ by a level on the board; harmless. WebSockets uses Arduino `random()` on its own task and is not affected by the `random()` routing.
  It checks every layout option is a permutation of the 64 LEDs, calibrate and scrolling text on a model of your panel, snake (connected body, 10k-game AI stats), Life (wrap-around, glider, age colors), every mode under all rotations/flips with AddressSanitizer, that Pong/Breakout/Tetris/Maze/Invaders/Flappy/Pac-Man/Sand/Fireworks/Langton progress and reset, that the Pac-Man maze is fully connected with no dead ends, kaleidoscope symmetry, radar sweeps, spectrum bar shape, sprite art, day/night at four Bogota times, that 2000 mazes are perfect and solvable, the binary clock bits and "no time" pattern, demo cycling, and color stats (no near-white or washed-out pixels).
