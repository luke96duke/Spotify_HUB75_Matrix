// Spotify Matrix Rev. 0.2 PD, all dimensions in mm.
// F6 renders the rear cover. Export an STL after measuring the panel.

// Panel outside dimensions and nominal radial clearance for the printed rim.
panel_w = 192;
panel_h = 192;
side_clearance = 0.6;
wall = 3;
floor = 3;
// Starting values only. Measure clearance with PCB, plugs, and PD module in place.
inside_depth = 24;  // Space from the inside floor to the back of the panel.
rim_overlap = 2;    // How far the rim reaches around the panel toward its front.
panel_origin = [wall + side_clearance, wall + side_clearance];
cover_w = panel_w + 2 * panel_origin.x;
cover_h = panel_h + 2 * panel_origin.y;
cover_height = floor + inside_depth + rim_overlap;

// Viewed from the rear, measured from the panel's lower left corner, all in mm.
// Example syntax: [[x1, y1], [x2, y2], ...]. Enter real panel measurements.
panel_holes = [];
panel_mount_offset = 0; // Relative to the panel back: recessed (+), protruding (-).
panel_post_height = inside_depth + panel_mount_offset;
panel_screw_clearance = 3.4; // For M3; adjust to the thread in the panel.
panel_sleeve_d = 9;
panel_posts = [for (p = panel_holes) panel_origin + p];

// Position of the lower left corner of the PCB, notch and antenna toward +Y.
pcb_origin = [(cover_w - 76.2) / 2, (cover_h - 63.5) / 2];
pcb_standoff = 5;
pcb_screw_clearance = 3.4;
pcb_post_d = 8;
show_pcb_preview = true;

// Slot for the input cable. Mount the separate PD module with strain relief.
// x is measured from the left outside edge, slot is in the +Y wall.
cable_x = 126;
cable_w = 17;
cable_h = 12;

// Four M3 holes from Spotify_Matrix_Carrier.kicad_pcb, Rev. 0.2 PD.
// KiCad's y axis points down, so y is reflected relative to the board height.
pcb_holes = [[3.81, 59.436], [72.39, 46.482],
             [3.81, 3.81], [72.39, 3.81]];
$fn = 48;
eps = 0.05;

assert(panel_w > 0 && panel_h > 0 && side_clearance >= 0);
assert(wall > 0 && floor > 0 && rim_overlap >= 0);
assert(panel_post_height > 0 && panel_post_height <= inside_depth + rim_overlap);
assert(panel_sleeve_d > panel_screw_clearance);
assert(inside_depth > pcb_standoff && inside_depth > cable_h);
assert(pcb_origin.x >= wall && pcb_origin.y >= wall);
assert(pcb_origin.x + 76.2 <= cover_w - wall && pcb_origin.y + 63.5 <= cover_h - wall);
assert(cable_x >= wall && cable_x + cable_w <= cover_w - wall);

for (p = panel_posts) {
    assert(p.x >= panel_sleeve_d / 2 && p.x <= cover_w - panel_sleeve_d / 2 &&
           p.y >= panel_sleeve_d / 2 && p.y <= cover_h - panel_sleeve_d / 2,
           "Panel screw sleeve extends outside the cover.");
    assert(p.x < pcb_origin.x - panel_sleeve_d / 2 ||
           p.x > pcb_origin.x + 76.2 + panel_sleeve_d / 2 ||
           p.y < pcb_origin.y - panel_sleeve_d / 2 ||
           p.y > pcb_origin.y + 63.5 + panel_sleeve_d / 2,
           "Panel screw sleeve overlaps PCB. Move pcb_origin.");
}

if (len(panel_holes) == 0)
    echo("Panel hole coordinates missing. Preview only until measured.");

module support(p, diameter, height) {
    translate([p.x, p.y, floor - eps])
        cylinder(d = diameter, h = height + eps);
}

module through_hole(p, diameter, height) {
    translate([p.x, p.y, -eps])
        cylinder(d = diameter, h = height + 2 * eps);
}

module vents(y) {
    for (x = [cover_w / 2 - 42 : 12 : cover_w / 2 + 42])
        // Skip a slot if a panel mounting sleeve crosses it.
        if (len([for (p = panel_posts)
                 if (abs(x - p.x) < panel_sleeve_d / 2 + 2 &&
                     abs(y - p.y) < panel_sleeve_d / 2 + 12) 1]) == 0)
            hull() {
                translate([x, y - 10, -eps]) cylinder(d = 4, h = floor + 2 * eps);
                translate([x, y + 10, -eps]) cylinder(d = 4, h = floor + 2 * eps);
            }
}

difference() {
    union() {
        difference() {
            cube([cover_w, cover_h, cover_height]);
            translate([wall, wall, floor])
                cube([cover_w - 2 * wall, cover_h - 2 * wall, inside_depth + rim_overlap + eps]);
        }
        for (p = pcb_holes)
            support(pcb_origin + p, pcb_post_d, pcb_standoff);
        for (p = panel_posts)
            support(p, panel_sleeve_d, panel_post_height);
    }

    for (p = pcb_holes)
        through_hole(pcb_origin + p, pcb_screw_clearance, floor + pcb_standoff);
    for (p = panel_posts)
        through_hole(p, panel_screw_clearance, floor + panel_post_height);

    translate([cable_x, cover_h - wall - eps, floor + inside_depth - cable_h])
        cube([cable_w, wall + 2 * eps, cable_h + rim_overlap + eps]);
    vents(cover_h * 0.19);
    vents(cover_h * 0.81);
}

// Preview only. PCB geometry does not appear in the rendered export.
if (show_pcb_preview)
    %difference() {
        translate([pcb_origin.x, pcb_origin.y, floor + pcb_standoff])
            cube([76.2, 63.5, 1.6]);
        translate([pcb_origin.x + 12.192, pcb_origin.y + 55.88, floor + pcb_standoff - eps])
            cube([19.558, 7.62 + eps, 1.6 + 2 * eps]);
    }
