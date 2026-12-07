# Case

A parametric OpenSCAD case and back plate for a WS2812-style 5050 matrix. Defaults are fitted to Bee’s measured 8×8 board: 79.9×79.9 mm, 10 mm pitch, 0.3 mm thick, 1.8 mm LEDs, 0603 caps in the gaps between LEDs.

The model is a one-piece two-colour print (white face + black grid) plus a separate back plate.

Source: [`rgb-pixel-panel.scad`](rgb-pixel-panel.scad). Exports are in [`8x8/`](8x8/), [`8x16/`](8x16/) (two 8×8 boards side-by-side), and [`8x24/`](8x24/) (three 8×8 boards side-by-side).

The 8×8 print files are also on Creality Cloud: [RGB Pixel Panel 8x8](https://www.crealitycloud.com/model-detail/rgb-pixel-panel-8x8-led-matrix-diffuser).

## Key parameters

All units are millimetres. These are the ones you are most likely to touch; everything else is at the top of the `.scad`.

| Parameter | Default | What it does |
| --- | --- | --- |
| `cols`, `rows` | 8 | LED count |
| `pitch` | 10.0 | LED centre-to-centre |
| `tiles_x`, `tiles_y` | 1 | Number of tiled square boards placed edge-to-edge (e.g. `2`, `1` for two 8×8 boards side-by-side). Seam walls stay full-height to support abutting board edges. |
| `tile_gap` | 0.0 | Optional gap between tiled boards (`0` = boards touch) |
| `pcb_size` | 79.9 | Single board size (square). Set this to your actual board, not just `cols * pitch`. |
| `pcb_size_x`, `pcb_size_y` | 0 | Optional explicit rectangular PCB width/depth (`0` derives from `pcb_size`, `tiles_x`/`tiles_y`, and `tile_gap`) |
| `pcb_thickness` | 0.3 | Bare board thickness, away from the LEDs |
| `pcb_clearance` | 0.25 | Extra pocket room each side of the board |
| `pcb_pocket_h` | 0.6 | Locating pocket depth in the grid back (3 layers) |
| `led_height` | 1.8 | LED package height above the PCB |
| `wall_thickness` | 1.0 | Cell walls (two perimeters on a 0.4 mm nozzle) |
| `grid_height` | 8.0 | Mixing depth from the PCB face to the back of the white face |
| `diffuser_thickness` | 0.6 | Solid white face; must be a multiple of the 0.2 mm layer height |
| `frame_border` | 5.0 | Outer frame around the pocket; wide enough for an M3 pilot |
| `corner_radius` | 2.0 | Outer corner radius of the print |
| `cap_relief` | true | Notch internal walls so they clear the 0603 caps |
| `cap_relief_h` | 1.3 | Relief height (clears a 1.0 mm cap plus a little) |
| `foot_size` | 2.0 | Square feet at wall crossings, where there is no cap |
| `plate_shim` | −0.3 | Leaves a flat plate with the default pocket and PCB. Raise to reduce play if needed. |
| `mount_holes_x`, `mount_holes_y` | 2 | M3 holes along each X / Y edge (`2` = corners only, `3` = corners + midpoint; use `3`, `2` for 6× M3 on 8×16) |
| `mount_hole_d` | 3.2 | M3 clearance in the back plate |
| `grid_mount_hole_d` | 2.6 | Blind M3 pilot in the grid (stops at the white face) |
| `mount_hole_inset` | 2.5 | Hole centre in from the outer edge |
| `screw_length` | 8 | Length under the head of the socket cap |
| `pad_win_from_edge` | 8.0 | Window start, in from the pad-side PCB edge |
| `pad_win_to_edge` | 42.0 | Window end, in from the pad-side PCB edge |
| `pad_win_x_from` | 4.0 | Window left edge, from the PCB’s left edge |
| `pad_win_x_to` | 0 | Window right edge, from the PCB’s left edge (`0` = symmetric, `pcb_w - pad_win_x_from`) |
| `window_corner_r` | 2.5 | Window corner radius |
| `wire_side` | `"ymax"` | Which PCB edge the pad row sits along (`ymin` or `ymax`) |

`min_plate_border` (5.0) and `hole_window_clearance` (3.0) keep the window a closed frame and leave plastic around the M3 holes; the window is shrunk automatically if a change would crowd a hole.

The default 8×8 print is 90.4×90.4 mm (`pcb_size + 2*pcb_clearance + 2*frame_border`). Face + grid is 9.2 mm thick (`diffuser_thickness + grid_height + pcb_pocket_h`). The flat back plate is 1.6 mm thick.

The 8×16 print in [`8x16/`](8x16/) holds two 79.9×79.9 mm 8×8 boards side-by-side (`159.8×79.9 mm` combined PCB, `170.3×90.4×9.2 mm` face + grid, `170.3×90.4×1.6 mm` flat back plate). The wall along the centre seam stays full-height so both abutting board edges sit flat, a single `151.8×34.0 mm` enclosed wire window exposes both pad rows plus the `DOUT→DIN` jumper between boards, and 6× M3×8 socket caps (4 corners + 2 long-edge midpoints) clamp the back plate.

The 8×24 print in [`8x24/`](8x24/) holds three 79.9×79.9 mm 8×8 boards side-by-side (`239.7×79.9 mm` combined PCB, `250.2×90.4×9.2 mm` face + grid, `250.2×90.4×1.6 mm` flat back plate). Both tile seam walls stay full-height, a `231.7×34.0 mm` enclosed wire window exposes all three pad rows and inter-board jumpers, and 8× M3×8 socket caps (4 along each long edge) clamp the back plate.

## Exporting other sizes (including 8×16, 8×24, and 16×16)

Set `cols` and `rows`, and either set `tiles_x`/`tiles_y` (for tiled 8×8 boards) or set `pcb_size` / `pcb_size_x` / `pcb_size_y` to the board you actually have. Leave `pitch` at 10 mm unless your LEDs are on a different grid. 8×16 (`170.3×90.4 mm`), 8×24 (`250.2×90.4 mm`), and 16×16 (`~170.5 mm` square at 10 mm pitch) all fit a 260 mm bed.

Export three STLs that share the same coordinate frame. Colour change is at `z = diffuser_thickness`.

```sh
# Default 8x8
openscad --export-format binstl -o 8x8/rgb-pixel-panel-8x8_face_white.stl -D 'part="face"' rgb-pixel-panel.scad
openscad --export-format binstl -o 8x8/rgb-pixel-panel-8x8_grid_black.stl -D 'part="grid"' rgb-pixel-panel.scad
openscad --export-format binstl -o 8x8/rgb-pixel-panel-8x8_backplate.stl  -D 'part="backplate"' rgb-pixel-panel.scad

# 8x16 (two 8x8 boards side-by-side, 6x M3)
openscad --export-format binstl -o 8x16/rgb-pixel-panel-8x16_face_white.stl -D 'part="face"' -D 'cols=16' -D 'rows=8' -D 'tiles_x=2' -D 'tiles_y=1' -D 'mount_holes_x=3' -D 'mount_holes_y=2' rgb-pixel-panel.scad
openscad --export-format binstl -o 8x16/rgb-pixel-panel-8x16_grid_black.stl -D 'part="grid"' -D 'cols=16' -D 'rows=8' -D 'tiles_x=2' -D 'tiles_y=1' -D 'mount_holes_x=3' -D 'mount_holes_y=2' rgb-pixel-panel.scad
openscad --export-format binstl -o 8x16/rgb-pixel-panel-8x16_backplate.stl  -D 'part="backplate"' -D 'cols=16' -D 'rows=8' -D 'tiles_x=2' -D 'tiles_y=1' -D 'mount_holes_x=3' -D 'mount_holes_y=2' rgb-pixel-panel.scad

# 8x24 (three 8x8 boards side-by-side, 8x M3)
openscad --export-format binstl -o 8x24/rgb-pixel-panel-8x24_face_white.stl -D 'part="face"' -D 'cols=24' -D 'rows=8' -D 'tiles_x=3' -D 'tiles_y=1' -D 'mount_holes_x=4' -D 'mount_holes_y=2' rgb-pixel-panel.scad
openscad --export-format binstl -o 8x24/rgb-pixel-panel-8x24_grid_black.stl -D 'part="grid"' -D 'cols=24' -D 'rows=8' -D 'tiles_x=3' -D 'tiles_y=1' -D 'mount_holes_x=4' -D 'mount_holes_y=2' rgb-pixel-panel.scad
openscad --export-format binstl -o 8x24/rgb-pixel-panel-8x24_backplate.stl  -D 'part="backplate"' -D 'cols=24' -D 'rows=8' -D 'tiles_x=3' -D 'tiles_y=1' -D 'mount_holes_x=4' -D 'mount_holes_y=2' rgb-pixel-panel.scad
```

`part="body"` is face+grid together, for a preview. `part="assembly"` and `part="section"` are preview-only.

In Creality Print, import the face and grid STLs and assemble them as one object with parts (don’t centre each STL on its own first, or the colour change won’t line up). Assign white to the face and black to the grid. The back plate is a separate print.

## Print settings

Generic FDM notes that match the model (0.2 mm layers, 0.4 mm nozzle):

- **Face + grid**, one job, face down on textured PEI. White face first, then black grid. Colour change at 0.6 mm (`diffuser_thickness`). No supports, no brim.
- **Back plate**, printed separately, back on the bed. No supports.

The cap-relief notches open upward in this orientation, so they don’t need bridges. The pocket chamfer also prints with no overhang.

## Assembly

1. Drop the board into the grid pocket, LEDs toward the grid (into the cells). The 0.6 mm pocket locates the 79.9 mm board, the 1.3 mm wall reliefs clear the caps, and the 2×2 mm feet support the PCB.
2. Dress the wires through the back-plate window (they exit out the back, not through a plate edge).
3. Seat the back plate by hand. It should rest on the frame around all four edges. Check that the PCB drops fully into the pocket and that the solder joints and wires sit inside the window before tightening the screws.
4. Fit four M3×8 socket caps through the 3.2 mm plate holes and self-tap into the 2.6 mm blind pilots in the grid. An 8 mm screw goes 1.6 mm through the plate and 6.4 mm into the 8.6 mm pilot, 2.2 mm short of the white face.

## Back-plate wire window

The pads are a single row parallel to one PCB edge (`wire_side`, default `ymax`), a bit in from that edge. The wires solder on, bend 90°, and run across the back of the board.

The plate is a closed frame: a solid border on all four sides, with an enclosed rounded window (2.5 mm corners) that the cables leave through. The default window is generous — 8–42 mm in from the pad-side PCB edge, and 4–76 mm across the board — so you can trim it later if it’s larger than you need. Flip `wire_side` to `"ymin"` if the board is rotated the other way.

## Tuning the white face

`diffuser_thickness` must stay a multiple of 0.2 mm. 0.6 mm (3 layers) is a good starting point. Try 0.4 mm (2 layers) for a brighter panel, or 0.8–1.0 mm (4–5 layers) for a more even, slightly dimmer glow.

If the PCB rattles, raise `plate_shim` a little to introduce a shallow boss, or add a thin soft pad on the inside of the plate over a clear area of the PCB. Check that the plate still seats by hand. If the corners feel thin, raise `frame_border` toward 5.5.

## License

The panel hardware in this folder (the OpenSCAD source, the panel STLs/3MFs, and the SuperMini clamp) is licensed under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The modified SuperMini case STL in [`esp32-s3-supermini/`](esp32-s3-supermini/README.md) is redistributed under BSD-3-Clause (Copyright 2025, Jeroen van Grondelle).

It is a new OpenSCAD model, not a verbatim copy, inspired by [Customisable LED matrix diffuser grid](https://www.thingiverse.com/thing:4973163) by htcam (Thingiverse thing:4973163).

What changed relative to that design:

- One-piece two-colour print: a solid white face and a black grid in a single face-down job, instead of a slide-in diffuser panel.
- A locating pocket, cap relief, and 2×2 mm feet sized for a thin 0.3 mm WS2812 board with 0603 caps between the LEDs.
- A mostly-solid back plate with M3 clearance holes and an enclosed wire window that captures the board and lets the cables leave out the back.
