# RGB Pixel Panel backend

A small, generic LAN control server for the panel, with a page to watch and paint it. The board connects **out** to it over WebSocket and speaks `panel.v1` (see [`PROTOCOL.md`](PROTOCOL.md)). One shared device token, no accounts, no database: run it on your own network.

- `/v1/device`: WebSocket for the board. `Authorization: Bearer <token>` (else HTTP 401), sub-protocol `panel.v1` echoed, `hello` → `hello_ack`, `seq` per connection, ack/nack/hb handling, hb watchdog (3 × `hbSec`), pings every 15 s, a second connection replaces the first (close 4409).
- `/`: the page. A live preview and a click-to-paint editor, both drawn as the printed white-PLA diffuser (renderer: `public/diffuser.js`, a copy of `../firmware/web-preview/diffuser.js`). A Diffuser / Raw LEDs toggle switches to a dot view; clicks still map to cells through the frame border. The preview shows what the backend sent, or the device's `FRAME_REPORT` while a local mode runs, at the current brightness. The editor is sized from `hello.grid`, with a colour picker, palette, Fill, Clear and live send. Also:
  - animations streamed at 15 fps: scrolling gradient, bouncing pixel
  - mode buttons (the remote allowlist), text, brightness
  - Kill / Resume, and a config for `brightnessCap` and `reportFps`
  - device status (hello, last ack/nack, hb) and an action log
- `/ui`: WebSocket used by the page. `/api/status`: JSON status.
- `protocol.ts`: the frame codec and validators, shared by the server, `tools/fake-device.ts` and the tests.
- `server.ts` has two small auth hooks (`authorizeDevice`, `authorizeViewer`). Anyone who can reach the page can control the panel, so keep it on a trusted network or put your own auth in front.

## Run
Needs [Bun](https://bun.sh) 1.1+. There are no dependencies to install.
```bash
just backend                 # from the repo root; = cd backend && bun start, listens on 0.0.0.0:8787
# optional: cp backend/.env.example backend/.env and edit (PORT, DEVICE_TOKEN, BRIGHTNESS_CAP, REPORT_FPS, IDLE_MODE)
```
Open http://localhost:8787 (or `http://<lan-ip>:8787` from a phone). macOS may ask to allow incoming connections for `bun`: allow it, or the board can't connect.

## Point the board at it
Find your computer's LAN IP (`ipconfig getifaddr en0` on a Mac's Wi-Fi). Then any one of:
- `just remote ws://<lan-ip>:8787/v1/device` (sets it on the board through `/api/set`, uses `PANEL_HOST`)
- the board's page (`http://rgb-pixel-panel.local`), **Remote backend** card: URL `ws://<lan-ip>:8787/v1/device`, **Save URL**, tick **Connect to backend**
- at build time in `firmware/secrets.h`: `#define BACKEND_URL "ws://<lan-ip>:8787/v1/device"`

Token: the firmware's default `DEVICE_TOKEN` is `dev-token`, the same as this server's default. If you set another token in `secrets.h`, start the server with `DEVICE_TOKEN=<same> just backend`.

Within a few seconds the page shows **Connected**, the device id (`rpp-<MAC>` unless `DEVICE_ID` is set) and the grid. The panel switches to the idle mode (`demo`) and the preview mirrors it. Paint or press an animation and the board switches to `remote`.

While connected the board is *managed*: its own page refuses mode, colour and text changes (409) until you press **Release local control** there.

## Tests
```bash
just backend-test       # = diffuser sync check + bun test test/
```
`test/e2e.test.ts` starts the server on a free port with a fake device and a fake browser: token and sub-protocol rejection, `hello_ack`, paint → FRAME bytes, 15 fps animation with rising `seq`, mode/blank/resume/config, `FRAME_REPORT` → preview, hb, 4409 replace, reconnect, 16×16 grid. `test/protocol.test.ts` holds the codec golden bytes that `firmware/tests/remote_tests.inc` also checks.

Try it without a board: `just backend`, then in another shell
```bash
cd backend && bun tools/fake-device.ts --url ws://localhost:8787/v1/device --token dev-token --report-fps 5
```

## Notes
- Backend frames are capped at 15 fps (`limits.maxFrameFps`), so animations run at 15 fps. Paint sends at most about 12 per second.
- The "three flashes" rate limit for untrusted users' frames (`PROTOCOL.md` §5) is not enforced here.
- Static pictures hold on the panel (`durationMs = 0`), so nothing needs re-sending to keep them up.
- `public/diffuser.js` is a copy: edit `firmware/web-preview/diffuser.js`, then `just inline-preview` (re-inlines the board page and refreshes the copy). `just check-diffuser` fails if they differ.
