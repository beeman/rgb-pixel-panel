// Glue-on snap-in clamp for the 24 mm ESP32-S3 SuperMini thin cable case
// (22.0 x 28.2 x 10.0 mm assembled with the hexagrid lid).
//
// Designed to glue onto the flat lower area of the rgb-pixel-panel back plate
// so the SuperMini case snaps in firmly and can be popped out for updates.
// Prints flat on Z = 0 with zero supports (all overhangs are 45 deg).

// ---- Assembled SuperMini case dimensions (mm) --------------------------------
case_w = 22.0;        // Outer case width (X)
case_l = 28.2;        // Outer case length (Y)
case_h = 10.0;        // Assembled height: 8.5 mm case + 1.5 mm hexagrid lid cap

// ---- Fit clearances (mm) -----------------------------------------------------
xy_clear_w = 0.15;    // Per-side X clearance between side arms (inner = 22.3 mm)
xy_clear_l = 0.20;    // Per-end Y clearance between end stops (inner = 28.6 mm)
z_clear = 0.20;       // Vertical clearance under snap hooks (inner = 10.2 mm)

// ---- Clamp geometry (mm) -----------------------------------------------------
base_t = 1.6;         // Flat glue-down base thickness
base_corner_r = 2.0;  // Outer base corner radius

arm_t = 1.6;          // Flexible side arm thickness (~1.3% strain in PLA/PETG)
arm_len = 20.0;       // Side arm length along Y (clears case rounded corners)
hook_lip = 0.7;       // Inward retention overhang on each arm (45 deg bevel)
hook_tip_h = 0.4;     // Flat vertical tip on snap hook
hook_top_w = 1.0;     // Flat crest width at top of each arm (45 deg lead-in)

stop_t = 1.6;         // End-stop thickness along Y
rear_stop_w = 10.0;   // Cable-end stop width (centered; sits below Z=4.5 slot)
rear_stop_h = 3.5;    // Cable-end stop height above base
front_gap_w = 13.0;   // Clear center gap on USB-C end for plug overmold
front_stop_w = 2.0;   // Width of each twin front corner stop
front_stop_h = 2.5;   // Height of twin front corner stops above base

$fn = 48;

// ---- Derived values ----------------------------------------------------------
inner_w = case_w + 2 * xy_clear_w;
inner_l = case_l + 2 * xy_clear_l;
inner_h = case_h + z_clear;

base_w = inner_w + 2 * arm_t;
base_l = inner_l + 2 * stop_t;

module rounded_rect(w, l, r) {
  hull() {
    for (sx = [-1, 1], sy = [-1, 1]) {
      translate([sx * (w / 2 - r), sy * (l / 2 - r)])
        circle(r = r);
    }
  }
}

module side_arm(sign_x) {
  x_in = inner_w / 2;
  x_out = x_in + arm_t;
  x_tip = x_in - hook_lip;
  x_crest = x_out - hook_top_w;

  z0 = base_t;
  z_bevel_bot = base_t + inner_h;
  z_tip_bot = z_bevel_bot + hook_lip;
  z_tip_top = z_tip_bot + hook_tip_h;
  z_top = z_tip_top + (x_crest - x_tip); // 45 deg lead-in ramp

  // Extrude the 2D XZ cross-section along Y = [-arm_len/2, +arm_len/2]
  mirror([sign_x < 0 ? 1 : 0, 0, 0])
    rotate([90, 0, 0])
      linear_extrude(height = arm_len, center = true)
        polygon([
          [x_in,    z0],
          [x_out,   z0],
          [x_out,   z_top],
          [x_crest, z_top],
          [x_tip,   z_tip_top],
          [x_tip,   z_tip_bot],
          [x_in,    z_bevel_bot],
        ]);
}

module esp32_s3_supermini_clamp() {
  union() {
    // Flat glue-down base plate
    linear_extrude(height = base_t)
      rounded_rect(base_w, base_l, base_corner_r);

    // Left and right flexible snap-in arms
    side_arm(-1);
    side_arm(1);

    // Rear cable-end stop (takes USB-C insertion force; clears Z=4.5 cable slot)
    translate([-rear_stop_w / 2, inner_l / 2, base_t])
      cube([rear_stop_w, stop_t, rear_stop_h]);

    // Twin front corner stops (leaves 13 mm clear center channel for USB-C plug)
    for (sx = [-1, 1]) {
      x0 = sx > 0 ? front_gap_w / 2 : -(front_gap_w / 2 + front_stop_w);
      translate([x0, -(inner_l / 2 + stop_t), base_t])
        cube([front_stop_w, stop_t, front_stop_h]);
    }
  }
}

esp32_s3_supermini_clamp();
