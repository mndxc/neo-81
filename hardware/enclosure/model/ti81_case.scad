// Neo-81: TI-81 case model with the rev 1 boards in place (fit check).
//
// Open in OpenSCAD and press F5 (preview keeps the colours). Run ./export_boards.sh first:
// it puts the KiCad board meshes in ./boards/.
//
// Case frame (all mm):
//   X across the case, + to the right seen from the FRONT, 0 on the centreline.
//   Y along the case, 0 at the outside of the bottom (keypad) end, CASE_L at the top (display) end.
//   Z through the case, 0 at the seam between the shells, + toward the front (keys).
//
// Every number is tagged with its source:
//   [cal]   caliper reading (CASE_MEASUREMENTS.md or the 2025 CalcFrontShell.FCStd sketch)
//   [kicad] taken from the board files
//   [photo] scaled from a photo: expect +-1 mm or so
//   [guess] estimate that hangs together with the rest, but nobody has measured it. CHECK THESE.

/* [Show] */
show_front_shell = true;
show_back_shell  = true;
show_boards      = true;
show_panel       = true;
show_cell        = true;
show_ffc         = true;
show_keys        = true;
// Pull the shells apart along Z to see inside (0 = closed).
explode = 0;     // [0:1:40]
// Cut the whole model in half along this X plane (false = no section).
section = false;
section_x = -2.5;

/* [Outline: CalcFrontShell.FCStd sketch, caliper] */
CASE_W   = 80.8;    // [cal]
CASE_L   = 173.8;   // [cal]
R_BOTTOM = 8.305;   // [cal] corner radius, keypad end
R_TOP    = 3.65;    // [cal] corner radius, display end

/* [Thickness] */
BACK_DEPTH   = 8.5;   // [photo] seam to the outside of the back (IMG_5014)
BACK_WALL    = 1.5;   // [guess] back shell floor thickness
DEPTH_UNDER  = 10.5;  // [cal] back shell floor (inside) to the main board's back (IMG_4993/4994)
FRONT_AT_BOT = 8.6;   // [guess] seam to the front face at the keypad end
FRONT_AT_TOP = 11.0;  // [guess] seam to the front face at the display end (the case is a wedge)
SIDE_WALL    = 2.0;   // [guess] side wall around the keypad area
FRONT_SKIN   = 1.5;   // [guess] front face thickness over the keypad

/* [Display bay: CASE_MEASUREMENTS.md] */
BAY_W        = 74.47;  // [cal] interior width
BAY_TOP_Y    = 169.89; // [cal] Y of the bay's top inner wall (= bay y 0): BOARD_Y0 + 55.61 - 51.72 (posts, 2026-12-20).
                       // A ~3.9 mm wall; the IMG_5015 photo estimate (166.0, a 7.7 mm wall) was 3.89 short
BOARD_Y0     = 166.0;  // case Y of the boards' frame y 0 (rev A's assumed wall): both boards are tied to the posts
LIP_W        = 64.93;  // [cal] lip opening
LIP_H        = 42.00;  // [cal] window, inside to inside (2026-12-20; was 41.96)
WIN_TOP      = 6.53;   // [cal] top-wall bumps -> window's top edge (2026-12-20: via the post tabs; a direct 6.0 agrees on the centre)
LIP_Z_POSTS  = 3.3;    // [photo] seam to the lip at the post end (IMG_4984)
TILT         = 6;      // [photo] lip incline, degrees, deeper toward the top end
LIP_T        = 1.0;    // [guess] lip thickness
POST_PITCH   = 63.02;  // [cal] display posts, centre to centre
POST_BAY_Y   = 55.61;  // [cal] post centres from the top inner wall, 2026-12-20 (CASE_MEASUREMENTS; carrier rev B README)
POST_OD      = 4.15;   // [cal]
TAB_GAP      = 2.73;   // [cal] module pushed against the top-wall bumps -> the posts' tabs (old standoffs, toward the window)
TAB_SANDING  = 0.00;   // the tabs stay: the module rests on them

/* [Panel ER-TFT028A2-4, datasheet] */
PANEL = [69.30, 50.20, 2.80];
// The active area is 8.50 from the FPC end and 3.20 from the other, so a centred module puts the
// picture 2.65 off-centre. Decision (user, 2026-12-02): shift the module toward the FPC-end wall so
// the PICTURE is centred on the case. 2.65 puts the module 0.06 into that wall, so the wall gets a
// shallow relief (WALL_RELIEF) where the tail's root bends.
PANEL_SHIFT = 2.65;     // toward the FPC-end wall (bay x 0; case +X)
WALL_RELIEF = 0.30;     // depth filed into the FPC-end bay wall over the tail's width
PANEL_OFF_WALL = 2.73;  // module resting on the post tabs, 2.73 below the top-wall bumps (= TAB_GAP; carrier rev B's J1 is placed for it)

/* [Back shell, inside: measured 2026-12-25 from the photo of the cleared shell and IMG_4995] */
// Two camera poses solved from the 80.8 x 173.8 outline; they agree to ~1 mm.
FLOOR_W      = 65.0;   // [photo] width of the FLAT floor; outside it the sides slope up
FLOOR_Y0     = 7.0;    // [photo] flat floor starts here (keypad end)
FLOOR_Y1     = 166.8;  // [guess] and ends here (display end, hidden by the foam)
SLOPE_RISE   = 4.5;    // [photo] height of the sloped sides, inside, floor to the vertical wall
OPENING      = [-24.5, 12, 24.5, 87];   // [photo] battery-door opening, case x0 y0 x1 y1 (+-1)
LATCH        = [-9, 87, 10, 96.5];      // [photo] the door latch's notch
DOOR_DROP    = 1.0;    // [photo] door's inside below the floor (photo says 1-2; not counted on for the cell)
POST_BACK_R  = 3.7;    // [photo] the two screw posts on the back shell
FOAM_Y       = 151;    // [photo] foam strip from here to the display end
FOAM_T       = 4.0;    // [guess] its thickness

/* [Battery connector J3 with the plug in: JST S2B-PH-SM4-TB drawing] */
// KiCad has no 3D model of this part, so the exported board meshes DON'T contain it.
J3_BOX       = [154.70, 149.6, 162.60, 157.2];  // [kicad] body, main-board x0 y0 x1 y1 (opens toward y0, the cell)
J3_H         = 5.5;    // [cal] datasheet, max height off the board
J3_PLUG      = 2.0;    // [cal] datasheet: mated length 9.6 - body 7.6
J3_WIRE      = 2.0;    // [guess] room for the wires to turn

/* [Cell] */
CELL      = [50, 60, 7.3];   // [cal] Adafruit #328 lying along the case: X, Y, thickness (product page)
CELL_C    = [0, 51.5];       // its centre, case x, y: 3 mm clear on every side (battery_space.py)

$fn = 32;

// ---------------------------------------------------------------- derived
BOARD_BACK_Z = -BACK_DEPTH + BACK_WALL + DEPTH_UNDER;   // main board's back (parts side)
BOARD_T      = 1.6;                                     // [kicad]
POST_Y       = BAY_TOP_Y - POST_BAY_Y;                  // case Y of the post line
CARRIER_T    = 1.0;                                     // [kicad]

// KiCad main-board coordinates -> case. Main board x = 185.92 - bay x, y = bay y - 2.0
// (display-carrier/README.md, open item 5), in the boards' frame (y 0 = BOARD_Y0).
MAIN_CX = 148.678;                       // [kicad] board centre x (= bay centre)
MAIN_Y0 = BOARD_Y0 - 2.0;                // case Y of main-board y = 0
function main2case(p) = [p[0] - MAIN_CX, MAIN_Y0 - p[1]];
function bay2case(p)  = [BAY_W/2 - p[0], BAY_TOP_Y - p[1]];

function front_z(y) = FRONT_AT_BOT + (FRONT_AT_TOP - FRONT_AT_BOT) * y / CASE_L;

// ---------------------------------------------------------------- outline
module outline2d(inset = 0) {
    w = CASE_W/2 - inset;
    rb = max(R_BOTTOM - inset, 0.5);
    rt = max(R_TOP - inset, 0.5);
    hull() {
        translate([-w + rb, inset + rb]) circle(rb);
        translate([ w - rb, inset + rb]) circle(rb);
        translate([-w + rt, CASE_L - inset - rt]) circle(rt);
        translate([ w - rt, CASE_L - inset - rt]) circle(rt);
    }
}

// Solid between Z=z0 and the (wedge) front face.
module wedge_solid(z0, inset = 0, extra = 0) {
    hull() {
        translate([0, 0, z0]) linear_extrude(height = 0.01) outline2d(inset);
        // front face: a plane at front_z(y) + extra
        multmatrix([[1,0,0,0],[0,1,0,0],[0,(FRONT_AT_TOP-FRONT_AT_BOT)/CASE_L,1,0],[0,0,0,1]])
            translate([0, 0, FRONT_AT_BOT + extra - 0.01]) linear_extrude(height = 0.01) outline2d(inset);
    }
}

// Tilted bay frame: rotate about the post line so the lip gets deeper toward the top end.
module bay_tilt() {
    translate([0, POST_Y, LIP_Z_POSTS]) rotate([TILT, 0, 0]) translate([0, -POST_Y, -LIP_Z_POSTS]) children();
}

// ---------------------------------------------------------------- key data [kicad]
// SW positions from h7b0-board.kicad_pcb (main-board coordinates).
KEYS = [
 [120.5,56.45],[134.5,56.45],[148.5,56.45],[162.5,56.45],[176.5,56.45],
 [120.5,72.25],[134.5,72.25],[148.5,72.25],
 [120.5,82.25],[134.5,82.25],[148.5,82.25],
 [120.5,92.25],[134.5,92.25],[148.5,92.25],[162.5,92.25],[176.5,92.25],
 [120.5,102.25],[134.5,102.25],[148.5,102.25],[162.5,102.25],[176.5,102.25],
 [120.5,112.25],[134.5,112.25],[148.5,112.25],[162.5,112.25],[176.5,112.25],
 [120.5,122.25],[134.5,122.25],[148.5,122.25],[162.5,122.25],[176.5,122.25],
 [120.5,132.25],[134.5,132.25],[148.5,132.25],[162.5,132.25],[176.5,132.25],
 [120.5,142.25],[134.5,142.25],[148.5,142.25],[162.5,142.25],[176.5,142.25],
 [120.5,152.25],[134.5,152.25],[148.5,152.25],[162.5,152.25],[176.5,153.2],
];
// Cursor pad (diamond): up, left, right, down.
CURSOR = [[170.25,66.5],[159.825,74.3],[180.825,74.3],[170.25,82.25]];
KEY_CAP    = [10.0, 5.6];   // [photo] ordinary keycap
TOPROW_CAP = [10.0, 4.4];   // [photo] the GRAPH/TRACE/ZOOM/RANGE/Y= row
// Cursor keys are rectangles, not squares (IMG_4381 front, IMG_5024 inside): up/down lie across
// the case (W x H as given), left/right stand along it (H x W, rotated 90 degrees).
CURSOR_CAP = [9.6, 5.6];    // [photo] up/down; left/right are [5.6, 9.6]
// ENTER is taller than its row, extended toward the case bottom only: its top edge lines up with
// the row's (IMG_4381). Its switch sits 0.95 lower than the row's [kicad] = (7.5 - 5.6) / 2.
ENTER_KEY  = [176.5, 153.2];  // [kicad] the KEYS entry that gets ENTER_CAP
ENTER_CAP  = [10.0, 7.5];   // [photo]
// ON-key guard: a thin "[" shaped rib standing up from the front face between ON and the case's
// bottom edge, its ends turned in toward the key (IMG_4381). Stops ON being pressed by accident.
ON_KEY     = [120.5, 152.25]; // [kicad]
ON_GUARD_L = 12.2;          // [photo] length across the case (the cap is 10.0)
ON_GUARD_W = 0.8;           // [photo] rib thickness
ON_GUARD_GAP = 0.8;         // [photo] cap edge to the rib's inner face
ON_GUARD_RET = 1.0;         // [photo] how far the ends turn in toward the key
ON_GUARD_H = 1.0;           // [guess] height above the front face (keys stand 2.0 proud). MEASURE
KEY_PROUD  = 2.0;           // [photo] keycap height above the front face
KEY_GAP    = 0.4;           // hole clearance around each cap

// Board fixings [kicad]: holes and edge notches in h7b0-board's outline.
BOARD_HOLES = [[127.503,52.1,1.125],[169.853,52.1,1.125],[141.5,87.25,2.25],
               [180.228,87.4,0.875],[141.328,157.1,0.875]];
BOARD_NOTCHES = [[113.68,77.2],[113.68,117.4],[113.68,147.3],
                 [183.63,84.9],[183.63,117.4],[183.63,147.3],
                 [129.63,158.55],[167.73,158.55]];
USB_C = [148.83, 158.78];   // [kicad] J2 on the main board's back, mouth to the bottom edge

function cap_size(k) = (k[1] < 60) ? TOPROW_CAP : (k == ENTER_KEY) ? ENTER_CAP : KEY_CAP;
// up/down as given, left/right (CURSOR[1], CURSOR[2]) rotated
function cursor_size(i) = (i == 1 || i == 2) ? [CURSOR_CAP[1], CURSOR_CAP[0]] : CURSOR_CAP;

module key_shapes(grow = 0) {
    for (k = KEYS) {
        c = main2case(k);
        sz = cap_size(k);
        translate([c[0], c[1]]) offset(r = 0.8 + grow) square([sz[0]-1.6, sz[1]-1.6], center = true);
    }
    for (i = [0:3]) {
        c = main2case(CURSOR[i]);
        sz = cursor_size(i);
        translate([c[0], c[1]]) offset(r = 0.8 + grow) square([sz[0]-1.6, sz[1]-1.6], center = true);
    }
}

// The guard's footprint (case XY): the rib below the ON cap plus its two turned-in ends.
module on_guard2d() {
    c = main2case(ON_KEY);
    yi = c[1] - KEY_CAP[1]/2 - ON_GUARD_GAP;     // inner face (toward the key)
    translate([c[0] - ON_GUARD_L/2, yi - ON_GUARD_W]) square([ON_GUARD_L, ON_GUARD_W]);
    for (s = [-1, 1]) translate([c[0] + s * (ON_GUARD_L - ON_GUARD_W)/2 - ON_GUARD_W/2, yi - 0.01])
        square([ON_GUARD_W, ON_GUARD_RET + 0.01]);
}

// ---------------------------------------------------------------- front shell
module front_shell() {
    difference() {
        wedge_solid(0);
        // keypad cavity: inside the walls, up to the skin
        intersection() {
            translate([0,0,-1]) wedge_solid(-1, inset = SIDE_WALL, extra = -FRONT_SKIN);
            translate([-50, -1, -1]) cube([100, POST_Y - 3 + 1, 40]);
        }
        // display bay: between the bay walls, up to the (tilted) underside of the lip
        bay_tilt() translate([-BAY_W/2, POST_Y - 6, -20]) cube([BAY_W, BAY_TOP_Y - POST_Y + 6, 20 + LIP_Z_POSTS]);
        // relief in the FPC-end wall for the panel shift (tail root bend), over the module's full
        // 50.20 length (51 mm): a 47 mm relief left the module's corners 0.06 mm into the wall
        bay_tilt() translate([BAY_W/2 - 0.01, BAY_TOP_Y - PANEL_OFF_WALL - PANEL[1]/2 - 25.5, LIP_Z_POSTS - PANEL[2] - 0.5])
            cube([WALL_RELIEF + 0.01, 51, PANEL[2] + 0.7]);
        // window: the lip opening, straight out through the front
        bay_tilt() translate([-LIP_W/2, BAY_TOP_Y - WIN_TOP - LIP_H, LIP_Z_POSTS - 1]) cube([LIP_W, LIP_H, 20]);
        // key holes
        translate([0,0,-1]) linear_extrude(height = 40) key_shapes(KEY_GAP);
        // USB-C opening in the bottom wall [guess: no cut-out exists yet]
        uc = main2case(USB_C);
        translate([uc[0] - 5, -1, BOARD_BACK_Z - 3.4]) cube([10, SIDE_WALL + 6, 3.8]);
    }
    // ON-key guard: from just under the front face to ON_GUARD_H above it
    c_on = main2case(ON_KEY);
    translate([0, 0, front_z(c_on[1]) - 0.5]) linear_extrude(height = ON_GUARD_H + 0.5) on_guard2d();
    // display posts, from the front skin down to the carrier
    for (s = [-1, 1]) translate([s * POST_PITCH/2, POST_Y, LIP_Z_POSTS - PANEL[2]])
        difference() {
            cylinder(d = POST_OD, h = front_z(POST_Y) - (LIP_Z_POSTS - PANEL[2]) - 0.5);
            translate([0,0,-0.1]) cylinder(d = 2, h = 6);
        }
    // main-board bosses, skin down to the board's front
    for (h = concat(BOARD_HOLES, [for (n = BOARD_NOTCHES) [n[0], n[1], 1.05]])) {
        c = main2case(h);
        translate([c[0], c[1], BOARD_BACK_Z + BOARD_T])
            cylinder(d = 2 * h[2] + 2.0, h = front_z(c[1]) - BOARD_BACK_Z - BOARD_T - 0.5);
    }
}

// ---------------------------------------------------------------- back shell
// Flat floor (grown by g) at height z, sloping out to the outline (inset i) SLOPE_RISE higher.
module sloped(z, g, i, top) {
    hull() {
        translate([-FLOOR_W/2 - g, FLOOR_Y0 - g, z]) cube([FLOOR_W + 2*g, FLOOR_Y1 - FLOOR_Y0 + 2*g, 0.01]);
        translate([0, 0, z + SLOPE_RISE]) linear_extrude(height = 0.01) outline2d(i);
    }
    translate([0, 0, z + SLOPE_RISE]) linear_extrude(height = top - z - SLOPE_RISE) outline2d(i);
}
module rect4(r, z0, z1) translate([r[0], r[1], z0]) cube([r[2]-r[0], r[3]-r[1], z1 - z0]);

module back_shell() {
    fz = -BACK_DEPTH + BACK_WALL;
    difference() {
        sloped(-BACK_DEPTH, 1.0, 0, 0);
        sloped(fz, 0, SIDE_WALL, 1);
        rect4(OPENING, -20, fz + 1);
        rect4(LATCH, -20, fz + 1);
        uc = main2case(USB_C);
        translate([uc[0] - 5, -1, BOARD_BACK_Z - 3.4]) cube([10, SIDE_WALL + 6, 3.8]);
    }
    rect4(OPENING, -BACK_DEPTH, fz - DOOR_DROP);     // the door
    for (n = [BOARD_NOTCHES[6], BOARD_NOTCHES[7]]) { // screw posts, up to the main board
        c = main2case(n);
        difference() {
            intersection() {                         // not out through the sloped end
                translate([c[0], c[1], fz - 0.5]) cylinder(r = POST_BACK_R, h = DEPTH_UNDER + 0.5);
                sloped(-BACK_DEPTH, 1.0, 0, BOARD_BACK_Z);
            }
            translate([c[0], c[1], fz - 1.5]) cylinder(r = 1.1, h = DEPTH_UNDER + 3);
        }
    }
    color([0.1, 0.1, 0.1]) translate([-FLOOR_W/2, FOAM_Y, fz]) cube([FLOOR_W, FLOOR_Y1 - FOAM_Y, FOAM_T]);
}

// ---------------------------------------------------------------- boards [kicad]
module main_board() {
    translate([-MAIN_CX, MAIN_Y0, BOARD_BACK_Z]) {
        color([0.10, 0.35, 0.15]) import("boards/h7b0-board-pcb.stl");
        color([0.55, 0.55, 0.58]) import("boards/h7b0-board-parts.stl");
    }
}

// The carrier (rev B) is drawn seen from the back: bay x = kicad x - 50, boards' frame y = kicad y - 50.
// Its B side faces the panel, its parts face the back shell.
module carrier() {
    bay_tilt() translate([BAY_W/2 + 50, BOARD_Y0 + 50, LIP_Z_POSTS - PANEL[2]]) rotate([0, 180, 0]) {
        color([0.12, 0.30, 0.55]) import("boards/display-carrier-rev-b-pcb.stl");
        color([0.60, 0.60, 0.62]) import("boards/display-carrier-rev-b-parts.stl");
    }
}

module panel() {
    // Panel PANEL_OFF_WALL from the top wall (bay y 0), shifted across the bay; front face on the lip.
    bay_tilt() translate([-PANEL[0]/2 + PANEL_SHIFT, BAY_TOP_Y - PANEL_OFF_WALL - PANEL[1], LIP_Z_POSTS - PANEL[2]]) {
        color([0.85, 0.85, 0.85]) cube(PANEL);
        // active area (243 x 320), shown on the front face; AA is 8.5 from the FPC end, 3.2 from the other
        color([0.15, 0.20, 0.25]) translate([3.2, (PANEL[1]-43.2)/2, PANEL[2]]) cube([57.6, 43.2, 0.05]);
    }
}

module cell() {
    color([0.75, 0.55, 0.20, 0.85])
        translate([CELL_C[0] - CELL[0]/2, CELL_C[1] - CELL[1]/2, -BACK_DEPTH + BACK_WALL]) cube(CELL);
}

// J3 and its plug: missing from the KiCad export (no 3D model)
module j3() {
    a = main2case([J3_BOX[0], J3_BOX[3]]);
    b = main2case([J3_BOX[2], J3_BOX[1]]);
    color([0.95, 0.95, 0.90]) translate([a[0], a[1], BOARD_BACK_Z - J3_H]) cube([b[0]-a[0], b[1]-a[1], J3_H]);
    color([0.85, 0.20, 0.15]) translate([(a[0]+b[0])/2 - 2.9, b[1], BOARD_BACK_Z - J3_H + 0.5]) cube([5.8, J3_PLUG, 4.5]);
}

// FFC from carrier J2 (main ~146.1, 51.5) to main-board J4 (146.19, 96.2), 50-pin, 0.3 mm.
module ffc() {
    a = main2case([146.1, 51.5]);
    b = main2case([146.19, 94.3]);
    color([0.85, 0.65, 0.15]) hull() {
        translate([a[0] - 13, a[1] - 0.5, LIP_Z_POSTS - PANEL[2] - CARRIER_T - 1.0]) cube([26, 1, 0.3]);
        translate([b[0] - 13, b[1] - 0.5, BOARD_BACK_Z - 1.0]) cube([26, 1, 0.3]);
    }
}

module keycaps() {
    for (k = KEYS) {
        c = main2case(k);
        sz = cap_size(k);
        col = (k[1] < 60) ? [0.15,0.15,0.17] : [0.20,0.20,0.22];
        color(col) translate([c[0], c[1], BOARD_BACK_Z + BOARD_T + 1.0])
            linear_extrude(height = front_z(c[1]) + KEY_PROUD - BOARD_BACK_Z - BOARD_T - 1.0)
                offset(r = 0.8) square([sz[0]-1.6, sz[1]-1.6], center = true);
    }
    for (i = [0:3]) {
        c = main2case(CURSOR[i]);
        sz = cursor_size(i);
        color([0.15,0.35,0.75]) translate([c[0], c[1], BOARD_BACK_Z + BOARD_T + 1.0])
            linear_extrude(height = front_z(c[1]) + KEY_PROUD - BOARD_BACK_Z - BOARD_T - 1.0)
                offset(r = 0.8) square([sz[0]-1.6, sz[1]-1.6], center = true);
    }
}

// ---------------------------------------------------------------- assembly
module assembly() {
    if (show_front_shell) translate([0,0, explode]) color([0.10, 0.18, 0.45, 0.55]) front_shell();
    if (show_back_shell)  translate([0,0,-explode]) color([0.10, 0.18, 0.45, 0.55]) back_shell();
    if (show_boards) { main_board(); j3(); carrier(); }
    if (show_panel) panel();
    if (show_cell)  translate([0,0,-explode/2]) cell();
    if (show_ffc)   ffc();
    if (show_keys)  translate([0,0, explode]) keycaps();
}

if (section) intersection() { assembly(); translate([section_x, -10, -40]) cube([100, 200, 80]); }
else assembly();
