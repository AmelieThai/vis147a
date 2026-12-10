// ROBOT SUIVEUR DE LUMIERE / Amelie Thai / VIS147A
// Units: mm. Generic tie-mounted chassis; motor/shaft dimensions are NOT known.
// No exact motor, gearbox, wheel-hub or Uno-hole compatibility is claimed.
// PART: 0 assembly; 1 chassis; 2 front sensor bracket; 3 optional front skid;
//       4 optional 5-mm spacer; 5 flat-print layout (chassis only by default).
PART = 1;
$fn = 64;
length_mm = 168;
width_mm = 118;
plate_mm = 3;
corner_r = 7;
strap_slot = 4.0;  // Suitable for ties <=3.5 mm wide; check actual ties.
ldr_hole = 6.2;    // Clearance assumption for nominal 5-mm LDR body; tape if loose.
bolt_clearance = 3.5; // M3 loose clearance; verify printer calibration.
eps = 0.05;
assert(length_mm >= 164, "length_mm must be >=164 for the universal slot pattern");
assert(width_mm >= 110, "width_mm must be >=110 for the 100-mm sensor bracket");
assert(plate_mm >= 2.5, "plate_mm must be >=2.5");

module rounded_plate(l,w,h,r) {
    linear_extrude(h)
    hull() for(x=[r,l-r],y=[r,w-r]) translate([x,y]) circle(r=r);
}
module slot2d(total,w) {
    hull() for(x=[-(total-w)/2,(total-w)/2]) translate([x,0]) circle(d=w);
}
module slot_at(x,y,total,w,h,angle=0) {
    translate([x,y,-eps]) linear_extrude(h+2*eps) rotate(angle) slot2d(total,w);
}
module screw_at(x,y,h) {
    translate([x,y,-eps]) cylinder(d=bolt_clearance,h=h+2*eps);
}
module chassis() {
    difference() {
        rounded_plate(length_mm,width_mm,plate_mm,corner_r);
        // Front bracket fixing slots. Two M3 bolts at x18,y24/94.
        for(y=[(width_mm-70)/2,(width_mm+70)/2]) slot_at(18,y,10,bolt_clearance,plate_mm);
        // Skid flange. Two M3 bolts at x35, y49/69 for default width118.
        for(y=[width_mm/2-10,width_mm/2+10]) screw_at(35,y,plate_mm);
        // Universal tie slots under the electronics. Clear of sensor/skid holes.
        for(x=[56,86,116,144],y=[34,width_mm-34])
            slot_at(x,y,18,strap_slot,plate_mm);
        for(x=[56,86],y=[13,width_mm-13])
            slot_at(x,y,18,strap_slot,plate_mm);
        // Motors can be strapped below the rear. Axis/hub remains user-specific.
        for(x=[108,144],y=[13,width_mm-13])
            slot_at(x,y,18,strap_slot,plate_mm,90);
        // Centre wiring access, rounded corners.
        slot_at(95,width_mm/2,32,9,plate_mm);
        // Additional battery/cable ties.
        for(y=[width_mm/2-13,width_mm/2+13])
            slot_at(length_mm-15,y,13,strap_slot,plate_mm,90);
    }
}

module front_bracket() {
    // Local x0..20, y0..100, z0..43. Print flat on this base, no supports.
    difference() {
        union() {
            rounded_plate(20,100,3,3);
            translate([3,0,2.9]) cube([3,100,40.1]);
            // Rear gussets, at outer edges only. 45-ish degree slopes.
            for(y=[3,94]) hull() {
                translate([5.8,y,2.9]) cube([13,3,0.2]);
                translate([5.8,y,26]) cube([0.2,3,0.2]);
            }
            // Light separator, tapered front face, above ultrasonic position.
            // This is a small baffle between the two LDR fields of view.
            hull() {
                translate([2.9,49,29]) cube([0.2,2,14]);
                translate([-7,49,40]) cube([0.2,2,3]);
            }
        }
        for(y=[15,85]) screw_at(12,y,3);
        // Wide board tie slots. Ultrasonic board mounts against the FRONT face.
        for(y=[23,77])
            translate([2.9,y,17]) rotate([0,90,0])
                linear_extrude(3.2) slot2d(17,3.6);
        // LDR lead openings, not retention clips.
        for(y=[8,92])
            translate([2.9,y,34]) rotate([0,90,0]) cylinder(d=ldr_hole,h=3.2);
        // Small lead/cable slot above base.
        translate([2.9,50,9]) rotate([0,90,0]) linear_extrude(3.2) slot2d(13,4);
    }
}
module skid_flange(h) {
    difference() {
        rounded_plate(36,32,h,5);
        for(y=[6,26]) screw_at(18,y,h);
        // Small centre opening in spacer only.
        if(h>3) translate([18,16,-eps]) cylinder(d=10,h=h+2*eps);
    }
}
module skid() {
    union() {
        skid_flange(3);
        translate([18,16,2.9]) cylinder(r=6,h=17.1);
        translate([18,16,20]) sphere(r=8);
    }
}
module spacer() { skid_flange(5); }
module assembly() {
    color([0.07,0.25,0.55]) translate([0,0,28]) chassis();
    color([0.98,0.45,0.09]) translate([6,(width_mm-100)/2,28+plate_mm]) front_bracket();
    // Print has flange down; mounted skid is inverted below chassis.
    color([0.25,0.32,0.40]) translate([17,(width_mm-32)/2,28]) mirror([0,0,1]) skid();
}

if(PART==0) assembly();
else if(PART==1 || PART==5) chassis();
else if(PART==2) front_bracket();
else if(PART==3) skid();
else if(PART==4) spacer();
