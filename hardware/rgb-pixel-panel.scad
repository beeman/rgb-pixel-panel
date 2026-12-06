// LED matrix diffuser — one-piece two-colour print + back plate
// Meshi · 3D Models, for Bee  — design v3
//
// Inspired by "Customisable LED matrix diffuser grid" by htcam
//   https://www.thingiverse.com/thing:4973163
//   License: CC BY 4.0  https://creativecommons.org/licenses/by/4.0/
// This is a new OpenSCAD model, not a verbatim copy of htcam's source.
//
// The slide-in panel design is kept as rgb-pixel-panel_slidein_v2.scad
// (the 1.4 mm groove lip sagged when printed back-down).
//
// Defaults fitted to Bee's measured 8x8 WS2812B-style 5050 matrix:
//   PCB 79.9 x 79.9 mm, pitch 10.0 mm, LEDs centred (~4.95 mm to first
//   centre). Bare board 0.3 mm (thin / flexible), LED 1.8 mm, 0603
//   '104' caps 1.0 mm in the gaps between LEDs. Internal walls have a
//   1.3 mm relief at the board side with 2x2 mm feet at the crossings.
//   A 0.6 mm locating pocket (80.4 mm) on the back holds the board.
//   The back plate is mostly solid so the floppy board is pressed flat
//   against the feet, with a cutout only over the pad strip.
//
// Units: millimetres
// Print on the SPARKX i7, face DOWN, no supports (textured PEI,
// 0.4 mm nozzle, 0.2 mm layers, Creality Print, CFS):
//   face (white)  — first layers on the bed: a solid white plate
//                   covering the full front, edge to edge, so no black
//                   border shows from the front. Default 0.6 mm = 3
//                   layers. Slot 3, white PLA.
//   grid (black)  — printed on top of the face in the same job.
//                   Cell walls, outer frame, board pocket, cap relief
//                   and feet, M3 pilots. Relief notches open UP, so
//                   they need no bridges. Slot 1, black PLA.
//   backplate     — a separate black print, BACK on the bed, 0.3 mm
//                   boss facing up. 4x M3 screws (clearance in the
//                   plate, pilots in the grid).
// Export two STLs that share this print coordinate frame and load
// them as one object with parts in Creality Print. Colour change is
// at z = diffuser_thickness (a layer multiple).
// SPARKX i7 bed is 260 x 260 mm; a 16x16 at 10 mm pitch still fits.

/* [Export] */
// Which solid to show or export
part = "assembly"; // [face, grid, body, backplate, assembly, section]

// Show a dummy PCB + LEDs in assembly / section previews
preview_pcb = true;

/* [Matrix] */
cols = 8; // [1:32]
rows = 8; // [1:32]
// LED centre-to-centre. 10.0 mm for Bee's 79.9 mm 8x8 board.
pitch = 10.0;

/* [Grid] */
// 1.0 mm = two 0.4–0.5 mm perimeters. At 10 mm pitch that leaves a
// 9.0 mm aperture and ~2.0 mm from a 5 mm LED to the wall in inner cells.
wall_thickness = 1.0;
// Mixing depth from the PCB face down to the back of the diffuser.
// 8 mm is a good starting isolation for 10 mm cells; raise toward 10
// for darker blacks / less bleed, lower toward 6 for a brighter panel.
grid_height = 8.0;

/* [Cap relief] */
// Notch the board-side end of internal walls so they clear the 0603
// caps in the gaps between LEDs. Outer frame walls stay full-height.
// Printed face-down, these notches open upward — no bridges.
cap_relief = true;
// Relief height: 1.3 mm clears a 1.0 mm cap plus 0.3 mm tolerance.
cap_relief_h = 1.3;
// Square foot at each wall crossing (the corner between four LEDs),
// where there is no cap. 2.0 mm leaves ~1.5 mm to each LED edge.
foot_size = 2.0;

/* [Diffuser] */
// Solid white face printed on the bed. Must be a multiple of the
// 0.2 mm layer height. 0.6 mm = 3 layers is a good starting point.
// Try 0.4 mm (2 layers) for a brighter panel, or 0.8–1.0 mm (4–5
// layers) for a more even, slightly dimmer glow.
diffuser_thickness = 0.6;

/* [Frame] */
// Narrow as practical while still wrapping an M3 pilot. 5.0 mm leaves
// ~1.2 mm of PLA around a 2.6 mm hole (and the same to the pocket).
// The white face covers the front, so this border is only seen from
// the side / back. Raise to 5.5 if the corners feel thin.
frame_border = 5.0;
corner_radius = 2.0;

/* [PCB] */
// Bee's caliper measurement, both directions.
pcb_size = 79.9;
pcb_clearance = 0.25;
// Locating pocket in the GRID back. 0.6 mm = 3 layers: board
// thickness (0.3) plus a shallow fence so the 79.9 mm board drops
// in and is held in XY. Pocket size is pcb_size + 2*clearance.
pcb_pocket_h = 0.6;
// 45° chamfer on the pocket opening (the top of the print): eases
// insertion. Widens upward, so it prints with no overhang.
pocket_chamfer = 0.4;
// Bare board thickness, measured away from any LED. Bee's calipers:
// 0.3 mm (thin / flexible).
pcb_thickness = 0.3;
// If a test fit is slightly loose, raise this to close the clamp gap
// (the back-plate boss moves closer to the grid feet by this amount).
plate_shim = 0.0;
// LED package height above the PCB face (Bee measured 1.8 mm).
led_height = 1.8;
led_size_x = 5.0;
led_size_y = 5.1;
// Dummy solder-joint height in previews only.
solder_joint_height = 3.0;

// Pad row on the back of the board, PARALLEL to one PCB edge
// (wire_side) and a bit in from it — not a column, and the cables
// do NOT leave through the plate edge. They solder to the pads,
// bend 90°, run across the back, and exit out the BACK through an
// enclosed window. Measured from Bee's top-down photo (caliper
// 79.9 mm along that edge) and earlier 25.0 / 36.7 mm readings.
//
// Pad-row centre line, millimetres in from the PCB's pad-side edge.
pad_row_from_edge = 19.0;
// Pad/solder radius around each hole (preview mockup).
pad_copper_half = 2.5;
// Bee: 25.0 mm from the pad-side edge to the inner end of the pads.
pad_inner_end = 25.0;
// Bee: 36.7 mm to the pads plus the 90° wire-bend / solder area.
pad_bend_extent = 36.7;
// Leftmost / rightmost pad copper, from the PCB's left (Xmin) edge.
pad_left = 10.2;
pad_right = 65.0;
//
// Generous enclosed window, in PCB coordinates. Sized bigger than
// the measured copper / bends so Bee can trim later if needed.
// From the pad-side PCB edge (inward) and from the PCB Xmin edge.
pad_win_from_edge = 8.0;
pad_win_to_edge   = 42.0;
pad_win_x_from    = 4.0;
pad_win_x_to      = 76.0;
window_corner_r = 2.5;
// Solid plate border on all four sides, including the pad-side edge.
min_plate_border = 5.0;
// Minimum plastic between the window and each M3 hole edge. If the
// requested window is closer than this, it is shrunk just enough.
hole_window_clearance = 3.0;
// "ymin" / "ymax" = which PCB edge the pad row sits along.
wire_side = "ymax"; // [ymin, ymax]

/* [Mounting] */
include_mount_holes = true;
// M3 clearance in the back plate (screw passes through).
mount_hole_d = 3.2;
// Pilot in the black grid for an M3 socket-head cap screw to thread
// into PLA. 2.6 mm is a typical FDM pilot. The hole is blind (stops
// at the white face) so the front stays solid. Bee's fasteners are
// M3x8 socket caps (8 mm is the length under the head).
// Set this to 3.2 if you switch to a through-bolt or a heat-set insert
// (inserts will want a wider corner / larger hole — bump frame_border).
grid_mount_hole_d = 2.6;
mount_hole_inset = 2.5;
// Length under the head of the socket-cap screw (ISO 4762 / DIN 912).
screw_length = 8;

/* [Hidden] */
$fn = 48;
eps = 0.05;

pocket_size = pcb_size + 2 * pcb_clearance;
outer_w = pocket_size + 2 * frame_border;
outer_d = pocket_size + 2 * frame_border;

// Print coordinates: z = 0 is the bed = the front of the white face.
z_face = 0;
z_grid = diffuser_thickness;
z_pcb  = diffuser_thickness + grid_height;
z_back = z_pcb + pcb_pocket_h;

// Clamp gap: how much of the board thickness the back-plate boss
// must leave under the feet.
pcb_gap = pcb_thickness - plate_shim;
// Boss on the back plate that enters the grid pocket and presses the
// PCB. Height is the leftover pocket depth after the board is in.
boss_h = max(0, pcb_pocket_h - pcb_gap);
boss_clearance = 0.2;

// Pocket (and PCB) origin in the grid
pocket_x0 = frame_border;
pocket_y0 = frame_border;
pcb_x0 = pocket_x0 + pcb_clearance;
pcb_y0 = pocket_y0 + pcb_clearance;

// First LED centre from the PCB edge
led0_x = (pcb_size - (cols - 1) * pitch) / 2;
led0_y = (pcb_size - (rows - 1) * pitch) / 2;

window_x0 = pcb_x0;                 // flush with the PCB edges
window_y0 = pcb_y0;
window_x1 = pcb_x0 + pcb_size;
window_y1 = pcb_y0 + pcb_size;
grid_w = pcb_size;
grid_d = pcb_size;

// Enclosed pad window on the back plate (plate coordinates).
// Start from the requested PCB extents, then clamp so the window
// stays a closed frame (min_plate_border) and keeps
// hole_window_clearance of plastic around each M3 hole.
hole_r = mount_hole_d / 2;
win_limit_min = max(min_plate_border,
                    mount_hole_inset + hole_r + hole_window_clearance);
win_limit_x_max = min(outer_w - min_plate_border,
                      outer_w - mount_hole_inset - hole_r - hole_window_clearance);
win_limit_y_max = min(outer_d - min_plate_border,
                      outer_d - mount_hole_inset - hole_r - hole_window_clearance);

wanted_x0 = pcb_x0 + pad_win_x_from;
wanted_x1 = pcb_x0 + pad_win_x_to;
wanted_y0 = (wire_side == "ymin")
    ? pcb_y0 + pad_win_from_edge
    : pcb_y0 + pcb_size - pad_win_to_edge;
wanted_y1 = (wire_side == "ymin")
    ? pcb_y0 + pad_win_to_edge
    : pcb_y0 + pcb_size - pad_win_from_edge;

pad_win_x0 = max(win_limit_min, wanted_x0);
pad_win_x1 = min(win_limit_x_max, wanted_x1);
pad_win_y0 = max(win_limit_min, wanted_y0);
pad_win_y1 = min(win_limit_y_max, wanted_y1);
pad_win_w = pad_win_x1 - pad_win_x0;
pad_win_d = pad_win_y1 - pad_win_y0;
// Actual extents back in PCB coordinates (after any clamp).
pad_win_x_from_act = pad_win_x0 - pcb_x0;
pad_win_x_to_act   = pad_win_x1 - pcb_x0;
pad_win_from_act = (wire_side == "ymin")
    ? pad_win_y0 - pcb_y0
    : pcb_y0 + pcb_size - pad_win_y1;
pad_win_to_act = (wire_side == "ymin")
    ? pad_win_y1 - pcb_y0
    : pcb_y0 + pcb_size - pad_win_y0;
pad_win_clamped = (pad_win_x0 != wanted_x0)
    || (pad_win_x1 != wanted_x1)
    || (pad_win_y0 != wanted_y0)
    || (pad_win_y1 != wanted_y1);
plate_border_pad = (wire_side == "ymax")
    ? outer_d - pad_win_y1
    : pad_win_y0;
plate_border_opp = (wire_side == "ymax")
    ? pad_win_y0
    : outer_d - pad_win_y1;
plate_border_left  = pad_win_x0;
plate_border_right = outer_w - pad_win_x1;
// Plastic from each hole edge to the nearest window edge (axis-aligned).
gap_hole_left  = pad_win_x0 - (mount_hole_inset + hole_r);
gap_hole_right = (outer_w - mount_hole_inset - hole_r) - pad_win_x1;
gap_hole_pad = (wire_side == "ymax")
    ? (outer_d - mount_hole_inset - hole_r) - pad_win_y1
    : pad_win_y0 - (mount_hole_inset + hole_r);
gap_hole_opp = (wire_side == "ymax")
    ? pad_win_y0 - (mount_hole_inset + hole_r)
    : (outer_d - mount_hole_inset - hole_r) - pad_win_y1;

backplate_h = 1.6;
backplate_total_h = backplate_h + boss_h;
// M3x8 through the back-plate border into the blind grid pilot.
pilot_depth = z_back - z_grid;
screw_engagement = screw_length - backplate_h;
screw_clearance_to_face = pilot_depth - screw_engagement;

echo(str("LED grid: ", cols, " x ", rows, " @ ", pitch, " mm pitch"));
echo(str("LED0 centre from PCB edge: ", led0_x, " x ", led0_y, " mm"));
echo(str("Cell aperture: ", pitch - wall_thickness, " mm"));
echo(str("LED-to-wall clearance (5.0 mm package): ",
         (pitch - wall_thickness - 5.0) / 2, " mm each side"));
echo(str("PCB: ", pcb_size, " x ", pcb_size, " x ", pcb_thickness, " mm"));
echo(str("White face: ", outer_w, " x ", outer_d, " x ",
         diffuser_thickness, " mm  (colour change at z = ",
         diffuser_thickness, " mm)"));
echo(str("Grid back pocket: ", pocket_size, " x ", pocket_size,
         " x ", pcb_pocket_h, " mm deep  (+",
         pcb_clearance, " mm each side)"));
echo(str("Clamp gap (pcb_thickness - plate_shim): ", pcb_gap, " mm"));
echo(str("Back-plate boss: ", boss_h, " mm into the grid pocket"));
echo(str("Cap relief: ", cap_relief, "  h=", cap_relief_h,
         " mm  foot=", foot_size, " x ", foot_size, " mm"));
echo(str("Overall (face+grid): ", outer_w, " x ", outer_d, " x ",
         z_back, " mm   frame_border=", frame_border, " mm"));
echo(str("16x16 at this pitch would be ~",
         (16 * pitch + 2 * pcb_clearance + 2 * frame_border),
         " mm square (fits a 260 mm bed)"));
echo(str("Back plate: ", outer_w, " x ", outer_d, " x ",
         backplate_total_h, " mm (solid floor + ", boss_h,
         " mm boss, enclosed pad window on ", wire_side, ")"));
echo(str("LED height ", led_height,
         " mm vs grid_height ", grid_height,
         " mm — mixing gap above LED: ",
         grid_height - led_height, " mm"));
echo(str("Pad window (enclosed): ", pad_win_w, " x ", pad_win_d,
         " mm at (", pad_win_x0, ", ", pad_win_y0, "), r=",
         window_corner_r, " mm",
         pad_win_clamped ? "  (clamped to clear M3 holes)" : ""));
echo(str("  from PCB pad-edge: ", pad_win_from_act,
         " to ", pad_win_to_act, " mm;  along X from ",
         pad_win_x_from_act, " to ",
         pad_win_x_to_act, " mm from PCB Xmin"));
echo(str("  plate borders (mm): top/pad-side ", plate_border_pad,
         ", opposite ", plate_border_opp,
         ", left ", plate_border_left,
         ", right ", plate_border_right));
echo(str("  plastic hole-edge to window (mm): pad-side ", gap_hole_pad,
         ", opposite ", gap_hole_opp,
         ", left ", gap_hole_left,
         ", right ", gap_hole_right));
echo(str("Mount: back plate ", mount_hole_d,
         " mm clearance, grid pilot ", grid_mount_hole_d,
         " mm, inset ", mount_hole_inset, " mm"));
echo(str("M3x", screw_length, " socket cap: ", backplate_h,
         " mm through the plate + ", screw_engagement,
         " mm into a ", pilot_depth, " mm blind pilot, ",
         screw_clearance_to_face, " mm short of the white face"));

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------
module rounded_plate(w, d, h, r) {
    r = max(0.01, min(r, w / 2, d / 2));
    hull() {
        for (x = [r, w - r], y = [r, d - r])
            translate([x, y, 0])
                cylinder(r = r, h = h);
    }
}

module mount_hole_centres() {
    for (x = [mount_hole_inset, outer_w - mount_hole_inset],
         y = [mount_hole_inset, outer_d - mount_hole_inset])
        translate([x, y, 0])
            children();
}

// ---------------------------------------------------------------------------
// Cell walls. Outer walls sit on the PCB margin (flush with the board
// edges) and stay full-height. Inner walls are centred on the midpoints
// between LED centres. A board-side relief clears the 0603 caps in
// those gaps; 2x2 mm feet at the crossings still rest on the PCB.
// ---------------------------------------------------------------------------
module cell_walls(z, h) {
    // Outer walls, flush with the PCB edges
    translate([window_x0, window_y0, z])
        cube([wall_thickness, grid_d, h]);
    translate([window_x1 - wall_thickness, window_y0, z])
        cube([wall_thickness, grid_d, h]);
    translate([window_x0, window_y0, z])
        cube([grid_w, wall_thickness, h]);
    translate([window_x0, window_y1 - wall_thickness, z])
        cube([grid_w, wall_thickness, h]);

    // Inner walls, centred between LEDs
    for (i = [0:cols - 2]) {
        cx = pcb_x0 + led0_x + (i + 0.5) * pitch;
        translate([cx - wall_thickness / 2, window_y0, z])
            cube([wall_thickness, grid_d, h]);
    }
    for (j = [0:rows - 2]) {
        cy = pcb_y0 + led0_y + (j + 0.5) * pitch;
        translate([window_x0, cy - wall_thickness / 2, z])
            cube([grid_w, wall_thickness, h]);
    }
}

// Relief notches at the board-side (top) end of internal walls only.
module internal_wall_relief_slots() {
    z0 = z_pcb - cap_relief_h;
    for (i = [0:cols - 2]) {
        cx = pcb_x0 + led0_x + (i + 0.5) * pitch;
        translate([cx - wall_thickness / 2 - eps, window_y0 - eps, z0])
            cube([wall_thickness + 2 * eps, grid_d + 2 * eps,
                  cap_relief_h + eps]);
    }
    for (j = [0:rows - 2]) {
        cy = pcb_y0 + led0_y + (j + 0.5) * pitch;
        translate([window_x0 - eps, cy - wall_thickness / 2 - eps, z0])
            cube([grid_w + 2 * eps, wall_thickness + 2 * eps,
                  cap_relief_h + eps]);
    }
}

// 2x2 mm pads at wall crossings, clipped to the PCB rectangle.
// Overlap the wall by eps so they fuse (print as one solid).
module wall_foot_at(cx, cy) {
    x0 = max(window_x0, cx - foot_size / 2);
    y0 = max(window_y0, cy - foot_size / 2);
    x1 = min(window_x1, cx + foot_size / 2);
    y1 = min(window_y1, cy + foot_size / 2);
    if (x1 > x0 && y1 > y0)
        translate([x0, y0, z_pcb - cap_relief_h])
            cube([x1 - x0, y1 - y0, cap_relief_h + eps]);
}

module wall_feet() {
    xs = concat(
        [window_x0 + wall_thickness / 2, window_x1 - wall_thickness / 2],
        [for (i = [0:cols - 2]) pcb_x0 + led0_x + (i + 0.5) * pitch]
    );
    ys = concat(
        [window_y0 + wall_thickness / 2, window_y1 - wall_thickness / 2],
        [for (j = [0:rows - 2]) pcb_y0 + led0_y + (j + 0.5) * pitch]
    );
    inner_x0 = window_x0 + wall_thickness / 2;
    inner_x1 = window_x1 - wall_thickness / 2;
    inner_y0 = window_y0 + wall_thickness / 2;
    inner_y1 = window_y1 - wall_thickness / 2;
    for (cx = xs, cy = ys) {
        is_outer_corner =
            (abs(cx - inner_x0) < 0.01 || abs(cx - inner_x1) < 0.01) &&
            (abs(cy - inner_y0) < 0.01 || abs(cy - inner_y1) < 0.01);
        if (!is_outer_corner)
            wall_foot_at(cx, cy);
    }
}

function aperture_x(i) = [
    (i == 0)
        ? window_x0 + wall_thickness
        : pcb_x0 + led0_x + (i - 0.5) * pitch + wall_thickness / 2,
    (i == cols - 1)
        ? window_x1 - wall_thickness
        : pcb_x0 + led0_x + (i + 0.5) * pitch - wall_thickness / 2
];
function aperture_y(j) = [
    (j == 0)
        ? window_y0 + wall_thickness
        : pcb_y0 + led0_y + (j - 0.5) * pitch + wall_thickness / 2,
    (j == rows - 1)
        ? window_y1 - wall_thickness
        : pcb_y0 + led0_y + (j + 0.5) * pitch - wall_thickness / 2
];

module cell_apertures(h, z = 0) {
    for (i = [0:cols - 1], j = [0:rows - 1]) {
        ax = aperture_x(i);
        ay = aperture_y(j);
        translate([ax[0], ay[0], z])
            cube([ax[1] - ax[0], ay[1] - ay[0], h]);
    }
}

// Locating pocket in the grid back (above z_pcb) plus a top chamfer
// that widens upward (printable, no overhang).
module pcb_pocket_cut() {
    translate([pocket_x0, pocket_y0, z_pcb])
        cube([pocket_size, pocket_size, pcb_pocket_h + eps]);
    if (pocket_chamfer > 0) {
        ch = min(pocket_chamfer, pcb_pocket_h);
        hull() {
            translate([pocket_x0, pocket_y0, z_back - ch])
                cube([pocket_size, pocket_size, eps]);
            translate([
                pocket_x0 - ch,
                pocket_y0 - ch,
                z_back
            ])
                cube([pocket_size + 2 * ch, pocket_size + 2 * ch, eps]);
        }
    }
}

// ---------------------------------------------------------------------------
// White diffuser face. Solid plate, full outer size, no holes, so the
// front is uninterrupted white from edge to edge.
// ---------------------------------------------------------------------------
module face_part() {
    rounded_plate(outer_w, outer_d, diffuser_thickness, corner_radius);
}

// ---------------------------------------------------------------------------
// Black grid + frame. Sits on the white face (z = z_grid) and runs
// to the back of the locating pocket (z = z_back).
// ---------------------------------------------------------------------------
module grid_part() {
    union() {
    difference() {
        union() {
            translate([0, 0, z_grid])
                rounded_plate(outer_w, outer_d, z_back - z_grid,
                              corner_radius);
            cell_walls(z_grid, grid_height);
        }

        pcb_pocket_cut();

        // Cell openings through the black body, down to the white face
        cell_apertures(z_back - z_grid + 2 * eps, z_grid - eps);

        if (cap_relief)
            internal_wall_relief_slots();

        if (include_mount_holes)
            mount_hole_centres()
                translate([0, 0, z_grid - eps])
                    cylinder(d = grid_mount_hole_d,
                             h = z_back - z_grid + 2 * eps);
    }
    // Feet go on after the aperture / relief cuts so the 2x2 pads
    // are not trimmed back to the wall thickness.
    if (cap_relief)
        wall_feet();
    }
}

// ---------------------------------------------------------------------------
// Mostly-solid back plate. A raised boss enters the grid's locating
// pocket and presses the 0.3 mm board against the feet. An enclosed
// rounded window over the pad row and wire bends lets the cables
// leave out the back. Solid border on all four sides. Print
// back-down: the boss faces up, no supports.
//
// Print coords: z = 0 is the outside back. The border face is at
// z = backplate_h (mates with the grid frame at z = z_back).
// The boss top is at z = backplate_h + boss_h (contacts the PCB back).
// ---------------------------------------------------------------------------
module backplate_body() {
    solid = backplate_total_h;
    bx0 = pocket_x0 + boss_clearance;
    by0 = pocket_y0 + boss_clearance;
    bw = pocket_size - 2 * boss_clearance;
    bd = pocket_size - 2 * boss_clearance;

    difference() {
        union() {
            rounded_plate(outer_w, outer_d, backplate_h, corner_radius);
            if (boss_h > 0)
                translate([bx0, by0, backplate_h])
                    cube([bw, bd, boss_h]);
        }

        // Enclosed rounded window over the pad row and wire bends.
        // Solid border on all four sides; wires leave out the back.
        translate([pad_win_x0, pad_win_y0, -eps])
            rounded_plate(pad_win_w, pad_win_d, solid + 2 * eps,
                          window_corner_r);

        if (include_mount_holes)
            mount_hole_centres()
                translate([0, 0, -eps])
                    cylinder(d = mount_hole_d, h = solid + 2 * eps);
    }
}

module backplate_part(for_print = false) {
    if (for_print)
        backplate_body();
    else
        // Border at z_back, boss pointing toward the PCB (smaller z).
        translate([0, 0, z_back + backplate_h])
            mirror([0, 0, 1])
                backplate_body();
}

module pcb_mockup() {
    color("#1a3320")
        translate([pcb_x0, pcb_y0, z_pcb])
            cube([pcb_size, pcb_size, pcb_thickness]);

    color("#c45c26")
        for (i = [0:cols - 1], j = [0:rows - 1]) {
            cx = pcb_x0 + led0_x + i * pitch;
            cy = pcb_y0 + led0_y + j * pitch;
            translate([
                cx - led_size_x / 2,
                cy - led_size_y / 2,
                z_pcb - led_height
            ])
                cube([led_size_x, led_size_y, led_height]);
        }

    // Pad row parallel to the wire_side edge, plus a lower envelope
    // for the 90° wire bends, matching Bee's photo and calipers.
    color("#c9a227") {
        // Eight pad centres (mm from the PCB Xmin edge), from the
        // top-down photo: DIN,GND,5V / GND,5V / DOUT,GND,5V.
        centres = [12.2, 15.4, 20.0, 33.1, 37.7, 48.1, 52.2, 57.6];
        pw = 2 * pad_copper_half;
        // Joints stand proud at the pad row
        for (cx = centres) {
            if (wire_side == "ymin")
                translate([
                    pcb_x0 + cx - pad_copper_half,
                    pcb_y0 + pad_row_from_edge - pad_copper_half,
                    z_pcb + pcb_thickness
                ])
                    cube([pw, pw, solder_joint_height]);
            else
                translate([
                    pcb_x0 + cx - pad_copper_half,
                    pcb_y0 + pcb_size - pad_row_from_edge - pad_copper_half,
                    z_pcb + pcb_thickness
                ])
                    cube([pw, pw, solder_joint_height]);
        }
        // Wire-bend envelope, from the inner end of the pads out
        // to pad_bend_extent (36.7 mm), so the window can be judged.
        bend_h = 2.0;
        if (wire_side == "ymin")
            translate([
                pcb_x0 + pad_left,
                pcb_y0 + pad_inner_end,
                z_pcb + pcb_thickness
            ])
                cube([pad_right - pad_left, pad_bend_extent - pad_inner_end,
                      bend_h]);
        else
            translate([
                pcb_x0 + pad_left,
                pcb_y0 + pcb_size - pad_bend_extent,
                z_pcb + pcb_thickness
            ])
                cube([pad_right - pad_left, pad_bend_extent - pad_inner_end,
                      bend_h]);
    }
}

module face_colored() {
    color("#fff3d6") face_part();
}

module grid_colored() {
    color("#1a1a1a") grid_part();
}

module backplate_colored() {
    color("#3a3a3a") backplate_part(for_print = false);
}

module assembly() {
    face_colored();
    grid_colored();
    backplate_colored();
    if (preview_pcb) pcb_mockup();
}

module section_cut() {
    // Keep the half with x >= cut_x so each coloured body stays
    // its own colour on the cut face.
    cut_x = pcb_x0 + led0_x + 3 * pitch;
    translate([cut_x, -eps, -20])
        cube([outer_w, outer_d + 2 * eps, z_back + 80]);
}

module section_view() {
    // Cut through the centre of a middle LED column so the white
    // face, walls, relief/feet, pocket, and back-plate boss show.
    cut_x = pcb_x0 + led0_x + 3 * pitch;
    translate([0, 0, -cut_x])
    rotate([0, 90, 0]) {
        intersection() { face_colored();      section_cut(); }
        intersection() { grid_colored();      section_cut(); }
        intersection() { backplate_colored(); section_cut(); }
        if (preview_pcb)
            intersection() { pcb_mockup();    section_cut(); }
    }
}

// ---------------------------------------------------------------------------
// Output
// ---------------------------------------------------------------------------
if (part == "face") {
    color("#fff3d6") face_part();
} else if (part == "grid") {
    color("#1a1a1a") grid_part();
} else if (part == "body") {
    face_colored();
    grid_colored();
} else if (part == "backplate") {
    color("#3a3a3a") backplate_part(for_print = true);
} else if (part == "section") {
    section_view();
} else {
    assembly();
}
