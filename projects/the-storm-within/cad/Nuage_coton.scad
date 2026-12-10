// The Storm Within - ossature porteuse pour nuage coton autonome.
// Unite : millimetre. Exporter chaque PART a l'echelle 1:1.
// Les STL sont orientes a plat, z >= 0. Aucune alimentation commandee ici.
// Uno + BB + pile9V + C3 interface micro sont internes. Aucun fil exterieur.
// C3 sous cage vers(-58,38), isolant3-5mm; microphone I2S a(-80,12).
// Le microVDD reste3.3V C3. Jamais9V surC3 ou sur les pixels.
// Pile9V vers l'alimentation Uno adaptee par le guide electrique ; JAMAIS9V LED.
// Couper la pile avant connexion USB / televersement. Ni 6V Vin ni MAX98357A.
PART="base_left";
$fn=72;
eps=0.04;
scale_cloud=1.35;
floor_t=2;
wall=1.8;
base_h=62;
cage_t=2.4;
pilot=2.8;
clearance=3.4;
speaker_measured=28.05;
speaker_seat=speaker_measured+0.45;
speaker_c=[0,8];
mic_c=[-80,12];
front_posts=[[-87.75,-13.5],[86.4,-13.5],[-37.8,68.85],[47.25,60.75]];
front_anchors=[[-80,-13.5],[80,-13.5],[-50,68.85],[50,60.75]];
carrier_posts=[[-42,-39],[42,-39],[-42,50],[42,50]];
joint_ys=[-40,66];
// Fenetre decalee pour ne pas supprimer le plot (86.4,-13.5).
pot_c=[60,-8];pot_window=[36,35];
strip_d=48;strip_wall=1.8;strip_height=14;
carrier_z=38;
battery_c=[0,53];battery_inside=[60,30,23];

assert(wall>=1.6 && floor_t>=1.8);
assert(speaker_seat>speaker_measured && speaker_seat<30);
assert(pot_c[0]+pot_window[0]/2 < 86.4-5);

module original_cloud(){
 union(){
  translate([-54,-8])circle(r=29);
  translate([-52,0])circle(r=28);
  translate([-28,25])circle(r=30);
  translate([8,34])circle(r=31);
  translate([43,20])circle(r=31);
  translate([58,-7])circle(r=27);
  hull(){translate([-48,-15])circle(r=26);translate([43,-15])circle(r=26);}
 }
}
module outline(){scale([scale_cloud,scale_cloud])original_cloud();}
module rounded_rect(w,d,r=4){offset(r=r)square([w-2*r,d-2*r],center=true);}
module slot2(w,h){
 if(w>=h)hull()for(x=[-(w-h)/2,(w-h)/2])translate([x,0])circle(d=h,$fn=24);
 else hull()for(y=[-(h-w)/2,(h-w)/2])translate([0,y])circle(d=w,$fn=24);
}
module post_at(p,d,h,z=0){translate([p[0],p[1],z])cylinder(d=d,h=h);}
module cut_half(side="left"){
 intersection(){children();
  if(side=="left")translate([-200,-150,-10])cube([200,300,150]);
  else translate([0,-150,-10])cube([200,300,150]);
 }
}

module base_whole(){
 difference(){
  union(){
   // Coque en une soustraction : evite des surfaces coplanaires dupliquees.
   difference(){
    linear_extrude(base_h)outline();
    translate([0,0,floor_t])linear_extrude(base_h-floor_t+eps)offset(delta=-wall)outline();
   }
   for(p=front_posts)post_at(p,8,base_h-floor_t+eps,floor_t-eps);
   for(p=carrier_posts)post_at(p,8,carrier_z-floor_t+eps,floor_t-eps);
   // Rails bas isolants. PCB maintenus par mousse et colliers universels.
   for(x=[-75,-20,4,75])translate([x-1.6,-24,floor_t-eps])cube([3.2,48,3+eps]);
   // Deux butees basses de pile, espace interieur60x30; pas de pile sous PCB.
   // Mousse isolante3mm SOUS LA PILE, au-dessus des tetes de jonctionY66.
   for(x=[-32,30])translate([x,38,floor_t-eps])cube([2,30,6+eps]);
  }
  for(p=front_posts)post_at(p,pilot,8+eps,base_h-8);
  for(p=carrier_posts)post_at(p,pilot,8+eps,carrier_z-8);
  // Joint : 4 vis depuis l'interieur, 2 barres sous le fond (z-8..0).
  for(y=joint_ys,x=[-12,12])post_at([x,y],clearance,floor_t+2*eps,-eps);
  // Sangle textile20mm. Les cartes restent au-dessus des rails et du textile.
  for(x=[-60,60],y=[-31.5,31.5])translate([x,y,-eps])
   linear_extrude(floor_t+2*eps)slot2(23,3.6);
  for(x=[-70,-45,-20,8,39,70],y=[-30,30])translate([x,y,-eps])
   linear_extrude(floor_t+2*eps)slot2(8,3.2);
  // Sangle de retenue de pile : traverse le fond avant et apres la pile.
  for(y=[35,71])translate([0,y,-eps])linear_extrude(floor_t+2*eps)slot2(12,3.2);
  // Ventilation du fond a gauche, hors empreintes des cartes et plots.
  for(x=[-98,-90],y=[-2,14])translate([x,y,-eps])
   linear_extrude(floor_t+2*eps)slot2(2.8,12);
  // Petites ouies laterales de8mm, ponts courts; ne pas couvrir de coton.
  for(y=[-20,0])translate([-115,y,8])cube([14,8,32]);
 }
}

module front_profile(){
 intersection(){
  outline();
  union(){
   difference(){outline();offset(delta=-6)outline();}
   for(x=[-80,-50,-20,20,50,80])translate([x-1.6,-100])square([3.2,210]);
   for(y=[-32,0,32,62])translate([-130,y-1.6])square([270,3.2]);
   // Matiere autour des trous de jonction, sur les deux demi-cages.
   for(y=joint_ys)translate([0,y])square([40,14],center=true);
   translate(speaker_c)circle(d=52);
   translate(mic_c)circle(d=16);
   for(p=front_posts)translate(p)circle(d=10);
   // Les disques de vis sont relies au quadrillage, jamais des ilots libres.
   for(i=[0:3])hull(){
    translate(front_posts[i])circle(d=3.2);
    translate(front_anchors[i])circle(d=3.2);
   }
  }
 }
}
module front_whole(){
 difference(){
  linear_extrude(cage_t)front_profile();
  for(p=front_posts)post_at(p,clearance,cage_t+2*eps,-eps);
  for(y=joint_ys,x=[-12,12])post_at([x,y],clearance,cage_t+2*eps,-eps);
  for(x=[-21,21])post_at([x,8],clearance,cage_t+2*eps,-eps);
  post_at(mic_c,10.4,cage_t+2*eps,-eps);
  // Grille audio : garder ces trous sans coton et sans pression sur membrane.
  for(x=[-8:4:8],y=[-8:4:8])if(x*x+y*y<=100)
   post_at([x,8+y],2.4,cage_t+2*eps,-eps);
  translate([pot_c[0],pot_c[1],-eps])linear_extrude(cage_t+2*eps)
   rounded_rect(pot_window[0],pot_window[1],3);
  // Petites fentes pour ligaturer le coton a l'exterieur de la cage.
  for(p=[[-70,62],[15,80],[85,52],[-106,-3],[-50,-48],[50,-48],[103,-17]])
   translate([p[0],p[1],-eps])linear_extrude(cage_t+2*eps)slot2(6,2.4);
 }
}

module led_carrier(){
 difference(){
  union(){
   // Plateau et bras unis en2D; une seule soustraction pour le trou central.
   linear_extrude(2)union(){
    translate(speaker_c)circle(d=strip_d);
    for(p=carrier_posts){
     translate(p)circle(d=8);
     hull(){translate(p)circle(d=5);translate(speaker_c)circle(d=5);}
    }
   }
   translate([speaker_c[0],speaker_c[1],2-eps])cylinder(d=strip_d,h=strip_height+eps);
  }
  post_at(speaker_c,strip_d-2*strip_wall,18+2*eps,-eps);
  translate([speaker_c[0]+19,speaker_c[1]-7,2])cube([12,14,strip_height+eps]);
  for(p=carrier_posts)post_at(p,clearance,2+2*eps,-eps);
 }
}

module speaker_holder(){
 difference(){
  union(){
   cylinder(d=34,h=6);
   for(x=[-21,21])hull(){translate([x,0,0])cylinder(d=8,h=6);translate([x<0?-15:15,0,0])cylinder(d=8,h=6);}
   for(y=[-20,20])hull(){translate([0,y,0])cylinder(d=10,h=2);translate([0,y<0?-14:14,0])cylinder(d=10,h=2);}
  }
  translate([0,0,-eps])cylinder(d=24,h=6+2*eps);
  translate([0,0,2])cylinder(d=speaker_seat,h=4+eps);
  for(x=[-21,21])translate([x,0,-eps])cylinder(d=pilot,h=6+2*eps);
  for(y=[-20,20])translate([0,y,-eps])linear_extrude(2+2*eps)slot2(6,3);
 }
}
module mic_holder(){
 // Support universel : plaque32x24, conduit acoustique7.2, PCB non specifique.
 // Module I2S maintenu DERRIERE par mousse et liens NON CONDUCTEURS.
 // Le port du micro doit etre aligne au conduit, sans colle ni bande dessus.
 difference(){
  union(){
   linear_extrude(2)union(){translate([4,0])rounded_rect(32,24,3);circle(d=14);}
   translate([0,0,2-eps])cylinder(d=10,h=30+eps);
  }
  translate([0,0,-eps])cylinder(d=7.2,h=32+2*eps);
  // Fentes aux bords haut/bas : passer le lien sur le bord du PCB, pas le port.
  for(y=[-8,8])translate([4,y,-eps])linear_extrude(2+2*eps)slot2(8,3);
 }
}
module joint_bar(){
 difference(){
  linear_extrude(8)rounded_rect(40,14,3);
  for(x=[-12,12])post_at([x,0],pilot,8+2*eps,-eps);
 }
}
module fit_coupon(){
 difference(){
  linear_extrude(4)rounded_rect(116,44,4);
  for(i=[0:2])translate([-38+i*38,0,-eps])cylinder(d=speaker_measured+0.25+i*0.2,h=4+2*eps);
  for(i=[0:2]){
   translate([-38+i*38,-17,-eps])cylinder(d=2.6+i*0.2,h=4+2*eps);
   for(j=[0:i])translate([-38+i*38+(j-i/2)*3,17,3.2])cylinder(d=1.4,h=1);
  }
 }
}

// Apercu d'assemblage. L'exportSTL se fait PAR PIECE, pas avec PART=assembly.
module assembly(){
 color("Ivory")base_whole();
 color("White")translate([0,0,base_h])front_whole();
 color("LightBlue")translate([0,0,carrier_z])led_carrier();
 color("Silver")translate([0,8,base_h])mirror([0,0,1])speaker_holder();
 color("Black")translate([mic_c[0],mic_c[1],base_h-2])mic_holder();
 for(y=joint_ys){
  color("Gray")translate([0,y,-8])joint_bar();
  color("Gray")translate([0,y,base_h-8])joint_bar();
 }
}
if(PART=="base_left")cut_half("left")base_whole();
else if(PART=="base_right")cut_half("right")base_whole();
else if(PART=="cage_left")cut_half("left")front_whole();
else if(PART=="cage_right")cut_half("right")front_whole();
else if(PART=="led_carrier")led_carrier();
else if(PART=="speaker_holder")speaker_holder();
else if(PART=="mic_holder")mic_holder();
else if(PART=="joint_bar")joint_bar();
else if(PART=="fit_coupon")fit_coupon();
else if(PART=="assembly")assembly();
else assert(false,"Unknown PART");
