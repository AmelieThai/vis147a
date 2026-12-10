"""Generate Flash Panic, a parametric, animated concept model. Blender 4.5.
Run with Blender -b -P build_scene.py. All dimensions in Blender units, 1 BU = 100 mm.
Local +X points toward the visitor. Angles are measured from the upright arm.
"""
from pathlib import Path
import math
import bpy
from mathutils import Vector
from math import radians, sin, cos, pi

OUT = Path(__file__).resolve().parents[1]
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
sc.unit_settings.system = 'METRIC'
sc.unit_settings.scale_length = .1
sc.unit_settings.length_unit = 'MILLIMETERS'
sc.render.engine = 'CYCLES'
sc.cycles.samples = 12
sc.cycles.use_denoising = True
sc.world = bpy.data.worlds.new('Studio ambient')
sc.world.use_nodes = True
sc.world.node_tree.nodes['Background'].inputs['Color'].default_value = (.75, .75, .75, 1)
sc.world.node_tree.nodes['Background'].inputs['Strength'].default_value = .32
sc.view_settings.view_transform = 'AgX'
sc.view_settings.look = 'AgX - Medium High Contrast'
sc.render.resolution_x = 1920
sc.render.resolution_y = 1080
sc.render.resolution_percentage = 100
sc.render.film_transparent = False
sc.render.image_settings.file_format = 'PNG'
sc.render.fps = 24
sc.frame_start, sc.frame_end = 1, 288
sc.render.threads_mode = 'AUTO'
sc.render.image_settings.color_mode = 'RGB'
sc.render.image_settings.color_depth = '8'

def col(name):
    c=bpy.data.collections.new(name); sc.collection.children.link(c); return c
base=col('01  Enclosure and range sensor')
mech=col('02  Servo and tilting arm')
optics=col('03  Shade and LED assembly')
visitor=col('04  Moving hand silhouette')
stage=col('05  Photographic studio')
cams=col('06  Cameras')
def move(o,c):
    for old in list(o.users_collection):old.objects.unlink(o)
    c.objects.link(o)
    return o
def empty(name,c,loc=(0,0,0),parent=None):
    o=bpy.data.objects.new(name,None);c.objects.link(o);o.parent=parent;o.location=loc;o.empty_display_size=.13
    return o
def srgb(x):
    v=x/255
    return v/12.92 if v<=.04045 else ((v+.055)/1.055)**2.4
def rgb(h):
    return tuple(srgb(int(h[i:i+2],16)) for i in (0,2,4))+(1,)
def mat(name,h,rough=.47,metal=0):
    m=bpy.data.materials.new(name);m.diffuse_color=rgb(h);m.use_nodes=True
    p=m.node_tree.nodes.get('Principled BSDF')
    p.inputs['Base Color'].default_value=rgb(h);p.inputs['Roughness'].default_value=rough;p.inputs['Metallic'].default_value=metal
    return m
graphite=mat('Graphite  |  satin shell','33363a',.33,.32)
deep=mat('Charcoal  |  inner shell','202124',.45,.14)
black=mat('Black rubber  |  hinge and feet','151618',.66)
brushed=mat('Brushed alloy  |  arm','a3a4a0',.34,.76)
steel=mat('Bead blasted aluminium','797974',.33,.7)
ink=mat('Deep gray  |  print and hand contours','47443d',.64)
printmat=mat('Bone  |  screen printing','e7e1d6',.63)
amber=mat('Safety amber  |  index marks','e2ab48',.43,.1)
skin=mat('Pale linen  |  cut paper hand','d9cdba',.77)
paper=mat('Warm ivory  |  studio sweep','e7ddc9',.81)
meshmat=mat('Steel grille  |  transducers','93938b',.5,.58)
diff=mat('Amber LED diffuser  |  animated','fff1ca',.35)
diff_bs=diff.node_tree.nodes['Principled BSDF']
diff_bs.inputs['Emission Color'].default_value=rgb('ffb832')
socket=diff_bs.inputs['Emission Strength']
def obj(name,c,loc,matl,parent,rot):
    o=bpy.context.object;o.name=name;move(o,c);o.parent=parent;o.location=loc;o.rotation_euler=rot
    if matl:o.data.materials.append(matl)
    return o
def bevel(o,w,steps=3):
    if w:
        b=o.modifiers.new('Machined edges','BEVEL');b.width=w;b.segments=steps
        b.harden_normals=True
        n=o.modifiers.new('Planar normals','WEIGHTED_NORMAL');n.keep_sharp=True
    return o
def box(name,c,loc,dim,matl,r=.012,parent=None,rot=(0,0,0)):
    bpy.ops.mesh.primitive_cube_add(size=1)
    o=bpy.context.object
    for v in o.data.vertices:
        for axis in range(3):v.co[axis]*=dim[axis]
    o=obj(name,c,loc,matl,parent,rot)
    return bevel(o,r,4)
def cyl(name,c,loc,rad,depth,matl,axis='Y',parent=None,r=.006,count=48):
    bpy.ops.mesh.primitive_cylinder_add(vertices=count,radius=rad,depth=depth)
    o=obj(name,c,loc,matl,parent,{'X':(0,pi/2,0),'Y':(pi/2,0,0),'Z':(0,0,0)}[axis])
    for p in o.data.polygons:p.use_smooth=(len(p.vertices)==4)
    return bevel(o,r,3)
def curve(name,c,coords,matl,thick=.008,parent=None):
    cu=bpy.data.curves.new(name,'CURVE');cu.dimensions='3D';cu.resolution_u=16;cu.bevel_resolution=3;cu.bevel_depth=thick
    sp=cu.splines.new('BEZIER');sp.bezier_points.add(len(coords)-1)
    for b,co in zip(sp.bezier_points,coords):
        b.co=co;b.handle_left_type=b.handle_right_type='AUTO'
    o=bpy.data.objects.new(name,cu);c.objects.link(o);o.parent=parent;o.data.materials.append(matl);return o
def label(name,txt,loc,size,matl,c,parent=None):
    cu=bpy.data.curves.new(name,'FONT');cu.body=txt;cu.size=size;cu.extrude=.0003;cu.offset=0;cu.align_y='CENTER'
    cu.space_character=1.05
    o=bpy.data.objects.new(name,cu);c.objects.link(o);o.parent=parent;o.location=loc;o.rotation_euler[0]=pi/2;o.data.materials.append(matl)
    return o
# Base has a removable fitted lid, recessed bottom, and a chassis seam.
box('Footing and underside lip',base,(0,0,.045),(1.71,.83,.07),black,.035)
box('Electronics enclosure  180 x 90 x 40 mm',base,(0,0,.205),(1.8,.9,.35),graphite,.045)
box('Recessed lid seam',base,(0,0,.368),(1.765,.871,.022),black,.032)
box('Top service plate',base,(0,0,.388),(1.78,.876,.024),graphite,.027)
for xx in (-.77,.77):
    for yy in (-.337,.337):cyl('Service plate fastener',base,(xx,yy,.402),.023,.008,steel,'Z',r=.002,count=12)
label('Project mark','FLASH PANIC',(-.76,-.4507,.235),.105,printmat,base)
label('Specification mark','STUDIO LIGHT   /   PROXIMITY STUDY',(-.753,-.4507,.135),.037,printmat,base)
for i in range(4):box('Panel ventilation slot',base,(.43+i*.074,-.452,.192),(.031,.006,.13),deep,.009)
box('Sensor facade',base,(.903,0,.224),(.016,.70,.245),deep,.030)
for yy in (-.17,.17):
    cyl('Ultrasonic receiver / transmitter outer cup',base,(.922,yy,.228),.095,.029,steel,'X',r=.006)
    cyl('Transducer black recess',base,(.942,yy,.228),.078,.013,black,'X',r=.002)
    cyl('Transducer grille',base,(.951,yy,.228),.062,.007,meshmat,'X',r=.001)
    for a in range(-3,4):
        for b in range(-3,4):
            if a*a+b*b<11: cyl('Perforation',base,(.956,yy+a*.016,.228+b*.016),.0045,.002,deep,'X',r=0,count=8)
# Local origin of moving hierarchy = servo shaft centre.
root=empty('SERVO PIVOT  |  animated  +Y toward sensor',mech,(-.39,0,.58))
root['arm_cc_mm']=138
root['servo_angles_deg']='rest +5 | invite +30 | recoil -24'
box('Lower fork mounting plate',mech,(-.39,0,.424),(.42,.49,.045),deep,.019)
for yy in (-.17,.17):
    box('Lower yoke',mech,(-.39,yy,.507),(.28,.062,.174),graphite,.021)
    cyl('Outer fixed hinge shell',mech,(-.39,yy,.58),.143,.069,graphite,r=.009)
    sgn=1 if yy>0 else -1
    cyl('Hinge bearing ring',mech,(-.39,yy+sgn*.039,.58),.104,.013,brushed,r=.003)
    cyl('Fixed hinge face',mech,(-.39,yy+sgn*.047,.58),.083,.012,deep,r=.002)
    cyl('Hex socket',mech,(-.39,yy+sgn*.055,.58),.032,.007,steel,r=.002,count=6)
for yy in (-.085,.085):
    box('Aluminium arm cheek',mech,(0,yy,.69),(.151,.046,1.38),brushed,.021,root)
    box('Recessed graphite arm inlay',mech,(0,yy+(-.024 if yy<0 else .024),.69),(.064,.002,1.006),graphite,.001,root)
    for zz in (.1,1.28):cyl('Arm tip fastener',mech,(0,yy+(-.025 if yy<0 else .025),zz),.023,.005,steel,parent=root,r=.001,count=12)
box('Central cable channel',mech,(.012,0,.69),(.074,.131,1.22),deep,.012,root)
cyl('Head trunnion',mech,(0,0,1.38),.121,.365,graphite,parent=root,r=.011)
for yy in (-.19,.19):
    cyl('Head bearing outer face',mech,(0,yy,1.38),.073,.018,steel,parent=root,r=.004)
    cyl('Head axle cap',mech,(0,yy+(-.011 if yy<0 else .011),1.38),.03,.008,deep,parent=root,r=.001,count=6)
# Rotationally symmetric reflector shell with a real, open front and internal diffuser.
head=empty('SHADE  |  fixed to moving arm',optics,(.01,0,1.415),root)
head.rotation_euler[1]=radians(2)
def lathe(name,section,matl,c,parent):
    v=[];f=[];segments=80
    for xx,rr in section:
        for i in range(segments):
            a=2*pi*i/segments;v.append((xx,rr*cos(a),rr*sin(a)))
    for j in range(len(section)-1):
        for i in range(segments):
            a=j*segments+i;b=j*segments+(i+1)%segments;f.append((a,b,b+segments,a+segments))
    me=bpy.data.meshes.new(name);me.from_pydata(v,[],f);me.materials.append(matl);o=bpy.data.objects.new(name,me);c.objects.link(o);o.parent=parent
    for p in me.polygons:p.use_smooth=True
    return o
lathe('Spun reflector housing', [(-.13,.001),(-.13,.125),(-.11,.16),(-.04,.184),(.065,.20),(.25,.245),(.44,.312),(.48,.322),(.494,.321),(.501,.315),(.493,.307),(.455,.305),(.30,.25),(.1,.18),(.02,.11)],graphite,optics,head)
for xx,rr in [(-.05,.186),(.01,.195),(.072,.207),(.136,.219)]:
    lathe('Cooling fin',[(xx-.009,rr-.002),(xx-.006,rr+.013),(xx+.004,rr+.014),(xx+.010,rr-.002)],deep,optics,head)
lathe('Amber keyed trim',[(.452,.315),(.455,.318),(.462,.318),(.465,.315)],amber,optics,head)
cyl('Opal diffusion disc',optics,(.454,0,0),.294,.020,diff,'X',head,r=.006,count=96)
lathe('Inside reflector baffle',[(.443,.294),(.449,.300),(.474,.303),(.489,.308)],brushed,optics,head)
ld=bpy.data.lights.new('LED wash  |  response','SPOT');light=bpy.data.objects.new('LED beam  |  animated energy',ld);optics.objects.link(light);light.parent=head;light.location=(.507,0,0);light.rotation_euler=(0,-pi/2,0);ld.color=rgb('ffd188')[:3];ld.spot_size=radians(69);ld.spot_blend=.7;ld.shadow_soft_size=.18
# A cut-paper silhouette represents the viewer. Location is the fingertip so sensor distance is explicit.
hand=empty('VISITOR  |  fingertip distance',visitor)
pts=[(0,0),(.10,.086),(.28,.195),(.48,.323),(.68,.447),(.86,.512),(1.06,.504),(1.26,.458),(1.56,.419),(1.63,.132),(1.63,-.119),(1.38,-.144),(1.15,-.167),(.93,-.273),(.82,-.279),(.786,-.211),(.695,-.257),(.623,-.23),(.605,-.135),(.52,-.166),(.461,-.119),(.487,-.014),(.595,.111),(.700,.207),(.49,.153),(.29,.064),(.092,-.022),(.025,-.027)]
cc=bpy.data.curves.new('Hand profile','CURVE');cc.dimensions='2D';cc.resolution_u=16;cc.extrude=.026;cc.bevel_depth=.01;cc.bevel_resolution=3;cc.fill_mode='BOTH'
sp=cc.splines.new('BEZIER');sp.bezier_points.add(len(pts)-1);sp.use_cyclic_u=True
for p,(x,z) in zip(sp.bezier_points,pts):
    p.co=(x,z,0);p.handle_left_type=p.handle_right_type='AUTO'
o=bpy.data.objects.new('Viewer  |  folded paper hand',cc);visitor.objects.link(o);o.parent=hand;o.rotation_euler[0]=pi/2;o.data.materials.append(skin)
for name,flat in [('Index nail',[(.05,.023),(.085,.061),(.138,.081)]),('First knuckle',[(.37,.205),(.401,.222),(.413,.251)]),('Thumb joint',[(.71,.203),(.764,.227),(.831,.301)]),('Palm crease',[(.826,-.143),(.851,-.055),(.93,.032)]),('Wrist',[(1.23,.390),(1.206,.322),(1.213,.258)])]:
    curve(name,visitor,[(x,-.038,z) for x,z in flat],ink,.0035,hand)
# Studio and camera.
box('Seamless ivory tabletop',stage,(0,0,-.07),(200,200,.14),paper,.015)
def aim(o,point):o.rotation_euler=(Vector(point)-o.location).to_track_quat('-Z','Y').to_euler()
def area(name,loc,target,power,size,color):
    d=bpy.data.lights.new(name,'AREA');o=bpy.data.objects.new(name,d);stage.objects.link(o);o.location=loc;aim(o,target);d.energy=power;d.shape='DISK';d.size=size;d.color=color
area('Softbox / warm key',(-3,-4,6),(0,0,1),450,4.5,(1,.94,.85))
area('Silk / frontal fill',(3,-2,3),(0,0,1),150,4,(.84,.91,1))
area('Strip / shoulder edge',(-1,2.7,4.2),(0,0,1.29),540,2.8,(1,.96,.84))
def camera(name,loc,point,scale):
    ca=bpy.data.cameras.new(name);cam=bpy.data.objects.new(name,ca);cams.objects.link(cam);cam.location=loc;aim(cam,point);ca.type='ORTHO';ca.ortho_scale=scale;ca.clip_end=300;return cam
sc.camera=camera('01  Interaction wide',(4.2,-9,3.45),(.50,0,1.00),4.64)
hero=camera('02  Catalogue portrait',(3.3,-7.4,3.08),(-.035,0,1.03),3.98)
detail=camera('03  Pivot detail',(1.8,-6.4,3.16),(-.27,0,.69),1.78)
detail2=camera('04  Range sensor detail',(4.6,-3.2,2.2),(.72,0,.29),1.35)
# Timeline: 12 seconds. Keep Bezier auto-clamped for a gentle lunge and decisive flinch.
poses=[(1,5,.55,7),(42,5,.55,7),(65,5,.55,7),(104,30,4.8,123),(141,30,4.8,123),(150,30,4.8,123),(157,-24,.025,.3),(198,-24,.025,.3),(213,-24,.025,.3),(249,5,.55,7),(288,5,.55,7)]
for frame,angle,glow,energy in poses:
    root.rotation_euler[1]=radians(angle);root.keyframe_insert(data_path='rotation_euler',frame=frame,index=1)
    socket.default_value=glow;socket.keyframe_insert(data_path='default_value',frame=frame)
    ld.energy=energy;ld.keyframe_insert(data_path='energy',frame=frame)
for frame,x in [(1,4.98),(42,4.98),(60,3.89),(96,2.51),(125,2.47),(148,1.83),(155,1.57),(194,1.56),(203,1.6),(218,2.26),(246,4.18),(265,4.98),(288,4.98)]:
    hand.location=(x,-.004,.23);hand.keyframe_insert(data_path='location',frame=frame)
for frame,name in [(1,'AT REST'),(104,'LEANS IN'),(157,'PULLS BACK'),(249,'AT REST AGAIN')]:sc.timeline_markers.new(name,frame=frame)
sc.frame_set(1)
for a in bpy.context.screen.areas:
    if a.type=='VIEW_3D':a.spaces.active.region_3d.view_perspective='CAMERA'
sc.render.filepath='//Film/animation'
sc['project']='Flash Panic / VIS 147A / animated design study'
sc['fabrication']='Nominal design envelope only. Validate torque, clearances and wiring on the physical prototype.'
sc['scale']='1 scene unit = 100 mm'
bpy.ops.object.select_all(action='DESELECT')
bpy.context.view_layer.objects.active=root;root.select_set(True)
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'Flash Panic.blend'))
