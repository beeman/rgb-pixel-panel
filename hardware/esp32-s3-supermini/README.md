# ESP32-S3 SuperMini Case & Backplate Clamp

Print files for housing an ESP32-S3 SuperMini (`24 mm` board length) and mounting it removably on the back plate of the `rgb-pixel-panel`.

## Files

- **`esp32-s3-supermini-case.stl`** — Modified `24 mm` thin cable case (`22.0 × 28.2 × 8.5 mm`) and hexagrid lid (`22.0 × 28.2 × 3.0 mm`, `10.0 mm` total height assembled), placed side by side.
  - Derived from `stl/24mm-case.stl` in [jeroenvangrondelle/esp32-super-mini-case](https://github.com/jeroenvangrondelle/esp32-super-mini-case) ([Printables](https://www.printables.com/model/1137008-esp32-c3-super-mini-case)).
  - Changes from upstream: extracted only the thin cable case and hexagrid lid (2 parts instead of 6), centered side by side, and widened the rear cable pass-through slot from `1.5 × 4.0 mm` to `6.2 × 2.5 mm` clear opening (below the lid snap lip) to fit a `5.6 × 1.7 mm` 3-wire flat ribbon cable.
- **`esp32-s3-supermini-clamp.scad` / `esp32-s3-supermini-clamp.stl`** — Parametric glue-on snap-in clamp (`25.5 × 31.8 × 14.2 mm`) designed to glue onto the flat lower area of the back plate so the case can be snapped in and removed for updates.
  - Prints flat on `Z = 0` with no supports (all overhangs are 45°), `0.2 mm` layers, `0.4 mm` nozzle, 3–4 walls.
  - Glue with the wide rear stop facing the back-plate wire window and the open twin-stop end facing outward for USB-C access.

## Licenses

### Clamp (`esp32-s3-supermini-clamp.scad`, `esp32-s3-supermini-clamp.stl`)

Licensed under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), matching the rest of `hardware/`.

### Case (`esp32-s3-supermini-case.stl`)

Modified from [ESP32 C3/C6/S3/H2 Super Mini Case](https://github.com/jeroenvangrondelle/esp32-super-mini-case) under the BSD-3-Clause license:

> Copyright 2025, Jeroen van Grondelle
>
> Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:
>
> Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution. Neither the name of the copyright holder nor the names of its contributors may be used to endorse or promote products derived from this software without specific prior written permission.
>
> THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
