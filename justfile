# rgb-pixel-panel: run `just` to see all recipes.

fqbn := "esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,CDCOnBoot=cdc,PartitionScheme=app3M_fat9M_16MB,USBMode=hwcdc"
fw := justfile_directory() / "firmware"
build_dir := "/tmp/rgb-pixel-panel-build"
host := env("PANEL_HOST", "rgb-pixel-panel.local")
be := justfile_directory() / "backend"

# Show available recipes
default:
    @just --list --unsorted

# Install the esp32 core and firmware libraries; remind about llvm (fmt/lint) and bun (backend)
deps:
    arduino-cli core update-index
    arduino-cli core install esp32:esp32
    arduino-cli lib install "Adafruit NeoPixel" "WebSockets" "ArduinoJson"
    @echo "For just fmt / just lint on macOS: brew install llvm  (binaries in /opt/homebrew/opt/llvm/bin; recipes find them there or on PATH)"
    @command -v bun >/dev/null && echo "bun found: $(bun --version)" || echo "For just backend / just backend-test: install Bun (curl -fsSL https://bun.sh/install | bash, or brew install oven-sh/bun/bun)"

# Create firmware/secrets.h from the example (won't overwrite)
secrets:
    @test -f {{fw}}/secrets.h && echo "firmware/secrets.h already exists" || (cp {{fw}}/secrets.example.h {{fw}}/secrets.h && echo "Created firmware/secrets.h, now edit WIFI_SSID and WIFI_PASSWORD")

# Compile the firmware
build:
    @test -f {{fw}}/secrets.h || (echo "Missing firmware/secrets.h, run: just secrets" && exit 1)
    arduino-cli compile --fqbn "{{fqbn}}" --build-path {{build_dir}} {{fw}}

# List connected boards and serial ports
ports:
    arduino-cli board list

# Compile and upload (auto-detects the USB port, or pass one: just flash /dev/cu.usbmodemXXXX)
flash port="": build
    #!/usr/bin/env bash
    set -euo pipefail
    p="{{port}}"
    if [ -z "$p" ]; then p=$(arduino-cli board list | awk '/usbmodem|usbserial/{print $1; exit}'); fi
    if [ -z "$p" ]; then echo "No board found, plug it in or pass a port"; exit 1; fi
    echo "Uploading to $p"
    arduino-cli upload --fqbn "{{fqbn}}" --input-dir {{build_dir}} -p "$p" {{fw}}

# Open the serial monitor (auto-detects the port, or pass one)
monitor port="":
    #!/usr/bin/env bash
    set -euo pipefail
    p="{{port}}"
    if [ -z "$p" ]; then p=$(arduino-cli board list | awk '/usbmodem|usbserial/{print $1; exit}'); fi
    if [ -z "$p" ]; then echo "No board found, plug it in or pass a port"; exit 1; fi
    arduino-cli monitor -p "$p" -c baudrate=115200

# Flash, then open the serial monitor
dev port="": (flash port) (monitor port)

# Open the panel's web UI (PANEL_HOST overrides rgb-pixel-panel.local)
open:
    open "http://{{host}}/"

# Print the panel's current state as JSON
state:
    @curl -4 -s -m 5 "http://{{host}}/api/state" | (command -v jq >/dev/null && jq . || cat)

# Switch mode, e.g. just mode fire (just modes lists them)
mode name:
    @curl -4 -s -m 5 "http://{{host}}/api/set?mode={{name}}" && echo

# List the modes the firmware knows
modes:
    @curl -4 -s -m 5 "http://{{host}}/api/modes" | (command -v jq >/dev/null && jq -r '.groups[] | "\(.name): \([.modes[].key] | join(" "))"' || cat)

# Set brightness (0-255; the firmware caps it at its max)
brightness value:
    @curl -4 -s -m 5 "http://{{host}}/api/set?brightness={{value}}" && echo

# Re-inline web-preview/diffuser.js into the firmware page (and refresh the backend copy) after editing it
inline-preview: sync-diffuser
    cd {{fw}} && python3 web-preview/inline-into-page.py

# Copy firmware/web-preview/diffuser.js (source of truth) to backend/public/diffuser.js
sync-diffuser:
    cp {{fw}}/web-preview/diffuser.js {{be}}/public/diffuser.js

# Fail if backend/public/diffuser.js differs from the firmware's copy
check-diffuser:
    diff -u {{fw}}/web-preview/diffuser.js {{be}}/public/diffuser.js && echo "backend/public/diffuser.js in sync"

# Run the LAN backend (page + panel.v1 gateway) on http://0.0.0.0:8787; env: PORT DEVICE_TOKEN BRIGHTNESS_CAP REPORT_FPS IDLE_MODE
backend:
    #!/usr/bin/env bash
    set -euo pipefail
    command -v bun >/dev/null || { echo "Bun is not installed: curl -fsSL https://bun.sh/install | bash"; exit 1; }
    cd "{{be}}"
    # The backend has no dependencies today; install only if some get added.
    if grep -q '"dependencies"' package.json && [ ! -d node_modules ]; then bun install; fi
    exec bun start

# Run the backend tests (also checks the diffuser copy is in sync)
backend-test: check-diffuser
    #!/usr/bin/env bash
    set -euo pipefail
    command -v bun >/dev/null || { echo "Bun is not installed: curl -fsSL https://bun.sh/install | bash"; exit 1; }
    cd "{{be}}"
    if grep -q '"dependencies"' package.json && [ ! -d node_modules ]; then bun install; fi
    bun test test/

# Point the board at a backend, e.g. just remote ws://192.168.1.50:8787/v1/device (just remote "" clears the override)
remote url:
    @curl -4 -s -m 5 -G "http://{{host}}/api/set" --data-urlencode "remote_url={{url}}" --data "remote=1" && echo

# Produce compile_commands.json for clangd (symlinked at the repo root) and tests/compile_flags.txt
compiledb: secrets
    arduino-cli compile --fqbn "{{fqbn}}" --only-compilation-database --build-path {{build_dir}} {{fw}}
    python3 "{{justfile_directory()}}/tools/filter-compile-db.py" {{build_dir}}/compile_commands.json {{build_dir}}/compile_commands.clang.json "{{fw}}"
    ln -sfn {{build_dir}}/compile_commands.clang.json "{{justfile_directory()}}/compile_commands.json"
    @echo "compile_commands.json -> {{build_dir}}/compile_commands.clang.json  (filtered for clangd)"
    cd {{fw}} && python3 tests/gen_parts.py
    printf '%s\n' -xc++ -std=c++17 -I. -Istubs -isystem "$(arduino-cli config get directories.user)/libraries/ArduinoJson/src" > {{fw}}/tests/compile_flags.txt
    @echo "firmware/tests/compile_flags.txt written (native sim flags for clangd)"

# Format firmware sources (skips inlined page_html.h and generated builtin.cpp)
fmt:
    #!/usr/bin/env bash
    set -euo pipefail
    cf=$("{{justfile_directory()}}/tools/clang-tool.sh" clang-format)
    root="{{justfile_directory()}}"
    mapfile -t files < <(find "$root/firmware/src" "$root/firmware/tests" "$root/firmware/firmware.ino" \
        \( -name '*.cpp' -o -name '*.h' -o -name '*.inc' -o -name '*.ino' \) \
        ! -name 'page_html.h' ! -name 'builtin.cpp' ! -name 'sim_sources.inc' \
        -print | sort)
    "$cf" -i "${files[@]}"
    echo "formatted ${#files[@]} files with $cf"

# Check formatting without writing
fmt-check:
    #!/usr/bin/env bash
    set -euo pipefail
    cf=$("{{justfile_directory()}}/tools/clang-tool.sh" clang-format)
    root="{{justfile_directory()}}"
    mapfile -t files < <(find "$root/firmware/src" "$root/firmware/tests" "$root/firmware/firmware.ino" \
        \( -name '*.cpp' -o -name '*.h' -o -name '*.inc' -o -name '*.ino' \) \
        ! -name 'page_html.h' ! -name 'builtin.cpp' ! -name 'sim_sources.inc' \
        -print | sort)
    "$cf" --dry-run --Werror "${files[@]}"

# Run clang-tidy on the firmware using a filtered compile database
lint: compiledb
    #!/usr/bin/env bash
    set -euo pipefail
    ct=$("{{justfile_directory()}}/tools/clang-tool.sh" clang-tidy)
    root="{{justfile_directory()}}"
    mapfile -t files < <(find "$root/firmware/src" "$root/firmware/firmware.ino" \
        \( -name '*.cpp' -o -name '*.ino' \) \
        ! -name 'page_html.h' ! -name 'builtin.cpp' -print | sort)
    "$ct" -p "$root" --extra-arg=-Wno-unknown-warning-option \
        --extra-arg=-Wno-unknown-argument \
        --header-filter='firmware/(src/.*|firmware\.ino)$' \
        --use-color "${files[@]}" \
        --config-file="$root/.clang-tidy"

# Remove the build output and compile_commands symlinks
clean:
    rm -rf {{build_dir}}
    rm -f "{{justfile_directory()}}/compile_commands.json"
