# rgb-pixel-panel

An 8×8 WS2812 RGB pixel panel: a thin 79.9 mm matrix, a one-piece two-colour printed case, and ESP32-S3 firmware with a web UI.

The case is printed face-down in one job — a solid white face that diffuses the LEDs, then a black grid on top that keeps each pixel in its own cell — so the whole front is white, with no black border. A separate back plate drops into the grid, clamps the flexible 0.3 mm board flat, and leaves an enclosed window for the wires. Four M3×8 socket caps thread into pilots in the grid.

![Front of the case](docs/images/front.png)

![Assembly from the back, with the wire window](docs/images/assembly_back.png)

Print files for the 8×8 version are on Creality Cloud: [RGB Pixel Panel 8x8](https://www.crealitycloud.com/model-detail/rgb-pixel-panel-8x8-led-matrix-diffuser).

More previews live in [`docs/images/`](docs/images/): the grid back and board pocket, a section through the white face, the full assembly, and the back plate on its own.

## Repo layout

```
rgb-pixel-panel/
  hardware/                 OpenSCAD model and print files
    rgb-pixel-panel.scad    parametric case + back plate
    8x8/                    STLs and a 2-colour 3MF for the default 8×8 board
    8x16/                   STLs and a 2-colour 3MF for two 8×8 boards side-by-side (6× M3)
    8x24/                   STLs and a 2-colour 3MF for three 8×8 boards side-by-side (8× M3)
    esp32-s3-supermini/     ESP32-S3 SuperMini case and glue-on snap-in clamp
    README.md               parameters, print, and assembly notes
  firmware/                 ESP32-S3 Arduino firmware (web UI, 39 modes, demo/show)
    README.md               modes, API, wiring, and details
  backend/                  generic LAN control server (Bun): panel.v1 gateway, paint + preview page
    PROTOCOL.md             the device <-> backend wire protocol
    README.md               run it, point the board at it, tests
  tools/                    helper scripts for the lint and clangd setup
  docs/images/              render previews
  justfile                  shortcuts: run `just` to list them
  LICENSE                   MIT, for the code
```

## Firmware

[`firmware/`](firmware/) is an Arduino sketch for the ESP32-S3 (tested on a VCC-GND YD-ESP32-S3 N16R8). It serves a web UI at `http://rgb-pixel-panel.local` with 39 modes (colors, flags, text, games, simulations, ambient effects), a looping demo, a scripted show mode for recording, and a live preview of how the panel looks through the printed face. See [`firmware/README.md`](firmware/README.md) for the full mode list and HTTP API.

### Wiring

| Panel pad | ESP32-S3 pin |
|---|---|
| DIN | GPIO4 (`esp32-s3-n16r8`) / GPIO13 (`esp32-s3-supermini`) |
| 5V | 5V |
| GND | GND |

Use the DIN/GND/5V pads on the input side of the panel; DOUT is for chaining. Power the panel from 5V, not 3V3. The 3.3 V data signal works in practice; if it flickers, add a 330 Ω series resistor or a 74AHCT125 level shifter.

### Build and flash

The repo has a [`justfile`](justfile): run `just` to list recipes, e.g. `just deps`, `just secrets`, `just flash`, `just monitor`, `just state`, `just mode fire`. The manual steps are below.

The default target is `esp32-s3-n16r8` for the YD-ESP32-S3 N16R8 (16 MB flash, 8 MB octal PSRAM). For the ESP32-S3 SuperMini with the ESP32-S3FH4R2 (4 MB flash, 2 MB quad PSRAM), select `board=esp32-s3-supermini`:

```sh
just board=esp32-s3-supermini build
just board=esp32-s3-supermini flash /dev/cu.usbmodemXXXX
```

The `esp32-s3-n16r8` target uses GPIO4 for DIN and `esp32-s3-supermini` uses GPIO13; they build into separate directories. The SuperMini flash recipe uses native USB reset at 115200 baud. Rotation is saved on each controller. Set it to 270° in the web UI if that matches how your matrix is mounted. If both controllers are connected, pass the intended serial port when flashing. If both are on Wi-Fi, use the IP from each board's serial log for testing so the shared mDNS name doesn't select the other panel.

Needs [arduino-cli](https://arduino.github.io/arduino-cli/), the esp32 core 3.x/4.x, and these libraries:

```sh
arduino-cli core install esp32:esp32
arduino-cli lib install "Adafruit NeoPixel" "WebSockets" "ArduinoJson"
```

Add your Wi-Fi credentials (`secrets.h` is gitignored):

```sh
cd firmware
cp secrets.example.h secrets.h   # then edit WIFI_SSID / WIFI_PASSWORD
```

Compile and upload (replace the port with yours, from `arduino-cli board list`):

```sh
FQBN='esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,CDCOnBoot=cdc,PartitionScheme=app3M_fat9M_16MB,USBMode=hwcdc'
arduino-cli compile --fqbn "$FQBN" .
arduino-cli upload  --fqbn "$FQBN" -p /dev/cu.usbmodemXXXX .
arduino-cli monitor -p /dev/cu.usbmodemXXXX -c baudrate=115200
```

Without Wi-Fi credentials, or if the network can't be reached, the board starts an `RGB-Pixel-Panel-XXXX` hotspot (XXXX from the board's MAC) and serves the same UI at `http://192.168.4.1`.

## Backend

[`backend/`](backend/) is a small [Bun](https://bun.sh) server for your own network. The board connects **out** to it over WebSocket (protocol `panel.v1`, specified in [`backend/PROTOCOL.md`](backend/PROTOCOL.md)); the server's page shows a live preview of how the panel looks through the printed face, a click-to-paint editor, animations, mode buttons, text, brightness and a kill switch. There is no login: anyone who can reach it can control the panel, so run it on a trusted network.

```sh
just backend                                     # http://localhost:8787 (needs Bun; no packages to install)
just remote ws://<your-lan-ip>:8787/v1/device    # tell the board where it is (PANEL_HOST picks the board)
just backend-test                                # backend tests (e2e with a fake device)
```

The board's default device token is `dev-token`, the same as the backend's default. To change it, set `DEVICE_TOKEN` in `firmware/secrets.h` and start the backend with the same `DEVICE_TOKEN=... just backend`. You can also set the URL on the board's page (**Remote backend** card) or as `BACKEND_URL` in `secrets.h`. The default device id is `rpp-<MAC>`. See [`backend/README.md`](backend/README.md) for details.

`backend/public/diffuser.js` is a copy of `firmware/web-preview/diffuser.js` (the source of truth). After editing it run `just inline-preview`, which re-inlines the board page and refreshes the copy; `just check-diffuser` (part of `just backend-test`) fails if they drift.

## Development

Editor support and lint live at the repo root:

- `just compiledb` — writes a filtered `compile_commands.json` (gitignored; it has absolute paths) and symlinks it at the **repo root** so [clangd](https://clangd.llvm.org/) can find it. Do not put a copy inside `firmware/`: arduino-cli would treat it as a sketch file. `firmware/.clangd` points `CompilationDatabase` at the parent folder. The filter expands gcc `@response` files, drops xtensa-gcc-only flags, remaps build-dir sketch paths back to `firmware/`, and retargets host clang so it can parse ESP-IDF headers. Root `.clangd` also lists those flags under `CompileFlags.Remove` as a fallback.
- `just fmt` / `just fmt-check` — `clang-format` over `firmware/src`, `firmware/firmware.ino` and `firmware/tests` (skips the inlined `page_html.h` and generated `builtin.cpp`). Style is in `.clang-format` (2-space indent, LLVM-based).
- `just lint` — `clang-tidy` on the firmware using that filtered database. Config is `.clang-tidy`. clangd is also set to flag unused includes (`Diagnostics.UnusedIncludes: Strict`) without nagging about Arduino's transitive includes.

On macOS, install the tools with Homebrew and leave them on PATH, or rely on the recipes to look in the default llvm prefix:

```sh
brew install llvm   # clang-format and clang-tidy at /opt/homebrew/opt/llvm/bin
```

`just deps` reminds you of that step. The recipes also accept versioned binaries such as `clang-format-19`.

`just backend-test` runs the backend's tests (`bun test`). The firmware's native sim (`firmware/tests/`, build line in [`firmware/README.md`](firmware/README.md)) also checks the `panel.v1` codec and session against the same golden bytes.

`firmware/tests/` is the native sim, not the ESP32 build, so clangd uses `firmware/tests/compile_flags.txt` there (host C++17 with the stubs), which `just compiledb` also writes.

## Licensing

Firmware and other code in this repo are [MIT](LICENSE), © 2026 Bram Borggreve.

The hardware (`hardware/rgb-pixel-panel.scad` and the STLs) is [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). It is a new OpenSCAD model inspired by [Customisable LED matrix diffuser grid](https://www.thingiverse.com/thing:4973163) by htcam — see [`hardware/README.md`](hardware/README.md) for what changed.
