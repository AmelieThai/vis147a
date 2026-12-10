// VIS147A / Amelie Thai / Wheels for 28BYJ-48 5 V stepper motors.
// Units: mm. PART 1 = one wheel, 2 = two identical wheels, 3 = fit coupons.
// Nominal shaft: diameter 5, TWO opposed flats 3 apart, flat length 6 +/-0.2.
// Reference: https://download.mikroe.com/documents/datasheets/step-motor-5v-28byj48-datasheet.pdf
// This models the documented shaft; fit on the user's actual shafts is untested.
PART = 1;
$fn = 128;
wheel_diameter = 50;
tread_width = 10;
hub_diameter = 16;
hub_height = 16;
web_thickness = 3.2;
spoke_count = 6;
spoke_width = 5.6;
rim_radial_thickness = 3.7;
shaft_diameter = 5;
shaft_across_flats = 3;
// Total diametral/across-flats clearance, not radial clearance.
fit_clearance = 0.20;
shaft_engagement = 5.8;
entry_chamfer = 0.6;
// Optional M3 x 8 screw, lightly self-tapped in PLA, against a shaft flat.
retention_pilot_diameter = 2.6;
retention_pilot_z = 13.0;
tread_groove_count = 36;
tread_groove_width = 1.2;
tread_groove_depth = 0.65;
eps = 0.05;

assert(wheel_diameter >= 42, "Wheel diameter must be at least 42 mm");
assert(tread_width >= 8, "Tread width must be at least 8 mm");
assert(hub_height > tread_width + 4, "Hub must protrude for access to the optional screw");
assert(shaft_engagement <= 5.8 && shaft_engagement >= 4, "Keep shaft engagement 4..5.8 mm");
assert(shaft_across_flats + fit_clearance < shaft_diameter + fit_clearance);
assert(retention_pilot_z - retention_pilot_diameter/2 > hub_height - shaft_engagement,
       "Retention screw must meet the shaft, above the blind-hole floor");
assert(retention_pilot_z + retention_pilot_diameter/2 < hub_height - entry_chamfer,
       "Keep enough material above the screw hole");

module double_flat_profile(clearance) {
    intersection() {
        circle(d=shaft_diameter+clearance);
        square([shaft_diameter+clearance+2, shaft_across_flats+clearance],center=true);
    }
}

module shaft_socket(height,clearance) {
    // Blind socket opens on the motor/hub side, which faces UP for printing.
    // A solid floor stops insertion before the non-flat shaft shoulder.
    translate([0,0,height-shaft_engagement])
        linear_extrude(shaft_engagement+eps) double_flat_profile(clearance);
    hull() {
        translate([0,0,height-entry_chamfer])
            linear_extrude(eps) double_flat_profile(clearance);
        translate([0,0,height])
            linear_extrude(eps) double_flat_profile(clearance+2*entry_chamfer);
    }
}

module rim() {
    ro=wheel_diameter/2;
    ri=ro-rim_radial_thickness;
    rotate_extrude() polygon([
        [ri,0],[ro-0.4,0],[ro,0.4],
        [ro,tread_width-0.4],[ro-0.4,tread_width],[ri,tread_width]
    ]);
}

module spokes() {
    for (angle=[0:360/spoke_count:360-360/spoke_count]) rotate([0,0,angle])
        hull() for (radius=[hub_diameter/2-0.8, wheel_diameter/2-3])
            translate([radius,0,0]) cylinder(d=spoke_width,h=web_thickness,$fn=32);
}

module hub() {
    cylinder(d=hub_diameter,h=hub_height-entry_chamfer);
    translate([0,0,hub_height-entry_chamfer])
        cylinder(d1=hub_diameter,d2=hub_diameter-2*entry_chamfer,h=entry_chamfer);
    cylinder(d1=hub_diameter+4,d2=hub_diameter,h=web_thickness);
}

module wheel(clearance=fit_clearance) {
    difference() {
        union() { rim(); spokes(); hub(); }
        shaft_socket(hub_height,clearance);
        // Pilot aims at the flat, rather than at a rounded side of the shaft.
        translate([0,hub_diameter/2+eps,retention_pilot_z]) rotate([90,0,0])
            cylinder(d=retention_pilot_diameter,
                     h=hub_diameter/2-(shaft_across_flats+clearance)/2+2*eps,$fn=48);
        for (angle=[0:360/tread_groove_count:360-360/tread_groove_count])
            rotate([0,0,angle])
                translate([wheel_diameter/2-tread_groove_depth,-tread_groove_width/2,-eps])
                    cube([tread_groove_depth+2*eps,tread_groove_width,tread_width+2*eps]);
    }
}

module fit_coupon(clearance,marks) {
    height=8;
    difference() {
        cylinder(d=hub_diameter,h=height,$fn=96);
        shaft_socket(height,clearance);
        // One, two or three shallow dots identify the fit after separation.
        for (index=[0:marks-1])
            translate([(index-(marks-1)/2)*2.2,5.5,height-0.6])
                cylinder(d=1.3,h=0.6+eps,$fn=24);
    }
}

if (PART==1) translate([wheel_diameter/2,wheel_diameter/2,0]) wheel();
else if (PART==2) {
    for (index=[0:1])
        translate([wheel_diameter/2+index*(wheel_diameter+10),wheel_diameter/2,0]) wheel();
} else if (PART==3) {
    for (index=[0:2]) translate([hub_diameter/2+index*(hub_diameter+5),hub_diameter/2,0])
        fit_coupon(index*0.2,index+1);
}
