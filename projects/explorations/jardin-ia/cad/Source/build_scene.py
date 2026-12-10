"""Blender 4.5: editable, animated concept model of the three-flower installation.
Run: Blender --background --python build_scene.py
This is a keyframed interaction study, not a live AI or electronics simulation.
"""
from pathlib import Path
import bpy
import math
import sys
from mathutils import Vector

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'Source'))
PI = math.pi
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete(use_global=False)
for col in list(bpy.data.collections):
    if col.name != 'Collection':
        bpy.data.collections.remove(col)
scene = bpy.context.scene
scene.name = '01 - Jardin interactif'
default = bpy.data.collections.get('Collection')
default.name = '00 - Atelier'

def collection(name):
    col = bpy.data.collections.new(name)
    scene.collection.children.link(col)
    return col

flowers_col = collection('01 - Trois fleurs et pivots')
case_col = collection('02 - Capot du socle')
mech_col = collection('03 - Moteurs et electronique')
env_col = collection('04 - Studio et eclairage')
ui_col = collection('05 - Legendes de simulation')
hand_col = collection('06 - Geste de demonstration')
service_col = collection('07 - Vue mecanique')
current_col = flowers_col

def move_col(obj, col=None):
    for c in list(obj.users_collection):
        c.objects.unlink(obj)
    (col or current_col).objects.link(obj)
    return obj

def material(name, color, metallic=0, rough=.45, emission=0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    n = m.node_tree.nodes.get('Principled BSDF')
    n.inputs['Base Color'].default_value = (*color[:3], 1)
    n.inputs['Metallic'].default_value = metallic
    n.inputs['Roughness'].default_value = rough
    if emission:
        n.inputs['Emission Color'].default_value = (*color[:3], 1)
        n.inputs['Emission Strength'].default_value = emission
    return m

M = {
    'case': material('Graphite - polymere satine', (.032,.048,.045), .12, .3),
    'ivory': material('Ivoire - PLA mat', (.78,.79,.69), 0, .6),
    'green': material('Sauge - PLA des cols', (.18,.30,.19), 0, .38),
    'leaf': material('Feuilles - vert sombre', (.08,.20,.13), 0, .6),
    'pink': material('Petales - corail', (.88,.25,.18), 0, .42),
    'peach': material('Petales - abricot', (.95,.55,.22), 0, .45),
    'cream': material('Petales - jaune pale', (.89,.77,.38), 0, .48),
    'center': material('Coeurs - brun profond', (.095,.055,.028), 0, .58),
    'seed': material('Graines - ocre', (.48,.27,.08), .12, .5),
    'servo': material('Microservos - bleu', (.025,.11,.28), .12, .3),
    'metal': material('Vis et axes - acier', (.37,.43,.45), .8, .25),
    'pcb': material('Circuit Arduino - vert', (.015,.16,.105), .15, .4),
    'chip': material('Composants - noir', (.018,.022,.025), .12, .4),
    'copper': material('Cuivre', (.62,.29,.08), .75, .3),
    'red': material('Cables - rouge', (.62,.045,.028)),
    'yellow': material('Cables - signal', (.94,.62,.035)),
    'black': material('Cables - masse', (.012,.017,.019)),
    'lens': material('Lentille', (.012,.035,.055), .55, .09),
    'led': material('Voyant vert', (.16,.8,.48), 0, .25, 1.8),
    'floor': material('Fond studio - vert brume', (.24,.32,.28), 0, .8),
    'ink': material('Typographie - encre', (.025,.06,.045), 0, .8, 1),
    'white': material('Typographie - creme', (.89,.91,.82), 0, .8, 1),
    'muted': material('Typographie - secondaire', (.31,.39,.32), 0, .8, 1),
    'panel': material('Carte du geste - ivoire', (.77,.81,.71), 0, .8, 1),
    'accent': material('Accent - orange', (.75,.22,.09), 0, .5, 1),
    'skin': material('Main - porcelaine', (.80,.51,.34), .05, .38),
    'joint': material('Reperes de la main', (.06,.43,.35), .25, .3, .5),
}

# Overlay typography must remain legible independently of studio light exposure.
for key in ['ink','white','muted','panel','accent']:
    m=M[key]; nt=m.node_tree; color=nt.nodes.get('Principled BSDF').inputs['Base Color'].default_value[:]
    nt.nodes.clear();out=nt.nodes.new('ShaderNodeOutputMaterial');em=nt.nodes.new('ShaderNodeEmission')
    em.inputs['Color'].default_value=color;em.inputs['Strength'].default_value=1
    nt.links.new(em.outputs[0],out.inputs['Surface'])

def assign(o, mat):
    o.data.materials.append(M[mat] if isinstance(mat,str) else mat)
    return o

def cube(name, loc, size, mat, bevel=0, parent=None, col=None):
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc)
    o=bpy.context.object; o.name=name; move_col(o,col)
    o.dimensions=size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    if bevel:
        mod=o.modifiers.new('Rayons de fabrication','BEVEL'); mod.width=bevel; mod.segments=3
        o.modifiers.new('Normales ponderees','WEIGHTED_NORMAL')
    assign(o,mat)
    if parent: o.parent=parent
    return o

def cylinder(name, loc, radius, depth, mat, parent=None, rot=None, col=None, vertices=32):
    bpy.ops.mesh.primitive_cylinder_add(vertices=vertices, radius=radius, depth=depth, location=loc)
    o=bpy.context.object; o.name=name; move_col(o,col); assign(o,mat)
    if rot: o.rotation_euler=rot
    if parent:o.parent=parent
    mod=o.modifiers.new('Aretes douces','BEVEL'); mod.width=min(.0007,radius*.12); mod.segments=2
    o.modifiers.new('Normales','WEIGHTED_NORMAL')
    return o

def sphere(name, loc, scale, mat, parent=None, col=None):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=12, radius=1, location=loc)
    o=bpy.context.object;o.name=name;move_col(o,col);o.scale=scale;assign(o,mat)
    for p in o.data.polygons:p.use_smooth=True
    if parent:o.parent=parent
    return o

def empty(name, loc=(0,0,0), col=None, parent=None):
    o=bpy.data.objects.new(name,None);(col or current_col).objects.link(o);o.location=loc
    o.empty_display_type='ARROWS';o.empty_display_size=.02
    if parent:o.parent=parent
    return o

def curve(name, pts, radius, mat, parent=None, col=None):
    cr=bpy.data.curves.new(name,'CURVE');cr.dimensions='3D';cr.bevel_depth=radius;cr.bevel_resolution=2
    spl=cr.splines.new('BEZIER');spl.bezier_points.add(len(pts)-1)
    for bp, p in zip(spl.bezier_points,pts):
        bp.co=p;bp.handle_left_type='AUTO';bp.handle_right_type='AUTO'
    o=bpy.data.objects.new(name,cr);(col or current_col).objects.link(o);assign(o,mat)
    if parent:o.parent=parent
    return o

def import_stl(name, path, mat, loc=(0,0,0), parent=None, rot=None, offset=(0,0,0)):
    bpy.ops.wm.stl_import(filepath=str(path))
    o=bpy.context.object;o.name=name;move_col(o)
    for v in o.data.vertices:v.co=Vector((v.co.x*.001+offset[0],v.co.y*.001+offset[1],v.co.z*.001+offset[2]))
    o.location=loc
    if rot:o.rotation_euler=rot
    assign(o,mat)
    if parent:o.parent=parent
    o['Source']='STL EEMENTOR - light-seeking-sunflower'
    return o

FONT='/System/Library/Fonts/Supplemental/Arial.ttf'
BOLD='/System/Library/Fonts/Supplemental/Arial Bold.ttf'
regular=bpy.data.fonts.load(FONT);bold=bpy.data.fonts.load(BOLD)
def text(name, body, loc, size, mat='ink', parent=None, align='LEFT', boldface=False, rot=None, col=None):
    cr=bpy.data.curves.new(name,'FONT');cr.body=body;cr.size=size;cr.align_x=align;cr.font=bold if boldface else regular
    cr.space_character=1.1;cr.extrude=0
    o=bpy.data.objects.new(name,cr);(col or current_col).objects.link(o);o.location=loc;assign(o,mat)
    if parent:o.parent=parent
    if rot:o.rotation_euler=rot
    return o

def camera(name, loc, target, scale):
    cr=bpy.data.cameras.new(name);o=bpy.data.objects.new(name,cr);env_col.objects.link(o)
    o.location=loc;o.rotation_euler=(Vector(target)-o.location).to_track_quat('-Z','Y').to_euler()
    cr.type='ORTHO';cr.ortho_scale=scale;cr.lens=50;cr.clip_start=.001;cr.clip_end=30
    return o

# A compact common pedestal; the mechanism view removes only the cover.
current_col=mech_col
cube('Fond du socle', (0,0,.008),(.38,.13,.012),'case',.006)
for x in [-.164,.164]:
    for y in [-.046,.046]: cylinder('Pied elastomere',(x,y,.001),.008,.008,'black')
cube('Arduino Nano - circuit',(-.055,0,.022),(.045,.019,.0016),'pcb',.001)
cube('Arduino - microcontroleur',(-.055,0,.025),(.008,.008,.002),'chip',.0005)
cube('Port USB Arduino',(-.078,0,.025),(.008,.009,.004),'metal',.0004)
for side in [-1,1]:
    cube('Barrette Arduino',(-.055,side*.009,.024),(.035,.002,.003),'chip',.0003)
    for i in range(12): cylinder('Broche',(-.071+i*.0028,side*.009,.020),.0003,.005,'metal',vertices=8)
cube('Distribution alimentation',(.033,0,.023),(.025,.018,.002),'pcb',.001)
for x in [.025,.034,.043]: cube('Bornier',(x,0,.027),(.006,.010,.006),'green',.0005)

current_col=case_col
cube('Socle - capot amovible',(0,0,.033),(.39,.14,.048),'case',.012)
cube('Plateau ivoire',(0,0,.059),(.367,.121,.006),'ivory',.008)
# Mounting seams and front-mounted camera + potentiometer, visible during interaction.
for x in [-.17,.17]:
    for y in [-.049,.049]: cylinder('Vis du capot',(x,y,.063),.0017,.001,'metal')

current_col=flowers_col
refs=ROOT/'References'
stand_path=next(refs.glob('radar-servo-stand*.stl'))
flower_rigs=[]
stem_heights=[.0,.023,.009]
for i,(x,color,zextra) in enumerate(zip([-.12,0,.12],['pink','cream','peach'],stem_heights),1):
    z0=.063+zextra
    if zextra:
        cube(f'{i} - Rehausse imprimee',(x,.008,.063+zextra/2),(.069,.054,zextra),'ivory',.003)
    import_stl(f'{i} - Support servo STL',stand_path,'ivory',loc=(x,.008,z0),offset=(-.032,-.024,0))
    servo_z=z0+.019
    # Servo body is mounted to the rigid support; only its output and flower turn.
    cube(f'{i} - Microservo SG90',(x,.008,servo_z),(.023,.012,.025),'servo',.0015,col=mech_col)
    cube(f'{i} - Flasque servo',(x,.008,servo_z+.004),(.032,.012,.002),'servo',.0007,col=mech_col)
    for sx in [-.014,.014]: cylinder(f'{i} - Vis servo',(x+sx,.008,servo_z+.006),.0011,.002,'metal',col=mech_col)
    rig=empty(f'FLEUR {i} - axe servo Z',(x,.008,z0+.032));flower_rigs.append(rig)
    rig['Sortie']=f'Servo {i}'
    rig['Mouvement']='Rotation sur un seul axe vertical. Pas de mecanisme de floraison.'
    cylinder(f'{i} - Palonnier',(0,0,0),.007,.003,'ivory',parent=rig)
    head=import_stl(f'{i} - Col imprime STL',refs/'sunflower-head.stl','green',loc=(0,0,.002),parent=rig)
    petals=import_stl(f'{i} - Fleur imprimee STL',refs/'sunflower-petals.stl',color,loc=(0,-.016,.075),parent=rig,rot=(PI/2,0,0))
    petals.data.materials.append(M['green'])
    for face in petals.data.polygons:
        if face.center.y < -.033 and abs(face.center.x)<.015:face.material_index=1
    # The centre is a decorative removable cap over the original STL.
    sphere(f'{i} - Coeur de fleur',(0,-.024,.075),(.013,.004,.013),'center',parent=rig)
    for j in range(47):
        r=.0105*math.sqrt((j+.5)/47);a=j*2.399963
        sphere(f'{i} - Graine {j}',(r*math.cos(a),-.0278,.075+r*math.sin(a)),(.0007,.00045,.0007),'seed',parent=rig)
    for side in [-1,1]:
        leaf=sphere(f'{i} - Feuille {side}',(side*.017,.001,.029),(.017,.002,.006),'leaf',parent=rig)
        leaf.rotation_euler[1]=side*-.40
    text(f'{i} - Numero',f'0{i}',(x,-.037,.066),.005,'muted',rot=(0,0,0),col=flowers_col)
    for k,(dy,mat) in enumerate([(-.002,'red'),(0,'black'),(.002,'yellow')]):
        curve(f'{i} - Faisceau {mat}',[(x,.011+dy,servo_z-.005),(x,.033+dy,.032),(.035,.025+dy,.022)],.00055,mat,col=mech_col)

# A low-profile camera in the front face; visible physical input.
current_col=mech_col
cube('ESP32 camera - carte',(-.125,-.071,.036),(.025,.002,.026),'pcb',.001)
cube('ESP32 camera - boitier',(-.125,-.073,.036),(.029,.008,.029),'case',.004)
cylinder('Camera - bague',(-.125,-.079,.039),.008,.007,'chip',rot=(PI/2,0,0))
cylinder('Camera - lentille',(-.125,-.083,.039),.0057,.001,'lens',rot=(PI/2,0,0))
sphere('Reflet lentille',(-.127,-.0836,.041),(.001,.0002,.001),'white')
cylinder('Voyant camera',(-.111,-.079,.047),.001,.001,'led',rot=(PI/2,0,0),vertices=12)
# Potentiometer on the front, with a moving index mark.
cylinder('Potentiometre - embase',(.132,-.074,.036),.010,.004,'metal',rot=(PI/2,0,0))
knob=empty('POTENTIOMETRE - amplitude',(.132,-.081,.036),col=mech_col)
cylinder('Bouton de reglage',(0,-.002,0),.008,.012,'case',parent=knob,rot=(PI/2,0,0))
cube('Index du potentiometre',(0,-.0085,.005),(.0009,.0003,.0038),'ivory',.0002,parent=knob)
for fr,angle in [(1,-.5),(264,-.5),(292,.6),(414,.6),(432,-.5)]:
    knob.rotation_euler[1]=angle;knob.keyframe_insert(data_path='rotation_euler',frame=fr)
text('Label camera','CAM',(-.125,-.078,.016),.003,'ivory',align='CENTER',rot=(PI/2,0,0),col=mech_col)
text('Label potentiometre','AMPLITUDE',(.132,-.078,.016),.003,'ivory',align='CENTER',rot=(PI/2,0,0),col=mech_col)
text('Nom sur socle','JARDIN / 03',(0,-.072,.032),.007,'ivory',align='CENTER',rot=(PI/2,0,0),col=mech_col)

# Keyframed responses: follow open palm, turn away from fist, perform a sequential wave.
keyframes=[(1,[-22,-12,8]),(32,[-22,-12,8]),(64,[20,25,30]),(100,[-20,-15,-10]),(130,[-12,-6,4]),
           (148,[-12,-6,4]),(176,[-74,77,83]),(224,[-74,77,83]),(264,[-74,77,83]),
           (292,[-15,0,15]),(310,[40,0,-25]),(328,[-25,40,0]),(346,[0,-25,40]),
           (364,[40,0,-25]),(382,[-25,40,0]),(400,[0,-25,40]),(416,[-22,-12,8]),(432,[-22,-12,8])]
for fr,angles in keyframes:
    for rig,deg in zip(flower_rigs,angles):
        rig.rotation_euler[2]=math.radians(deg);rig.keyframe_insert(data_path='rotation_euler',frame=fr)
for rig in flower_rigs:
    for fc in rig.animation_data.action.fcurves:
        for kp in fc.keyframe_points:
            kp.interpolation='BEZIER';kp.handle_left_type='AUTO_CLAMPED';kp.handle_right_type='AUTO_CLAMPED'

current_col=env_col
cube('Sol',(0,0,-.013),(200,200,.012),'floor')
world=bpy.data.worlds.new('Studio ambiant');world.use_nodes=True;world.node_tree.nodes['Background'].inputs[0].default_value=(.43,.52,.46,1);world.node_tree.nodes['Background'].inputs[1].default_value=.5
scene.world=world
def area(name,loc,target,power,size,color):
    d=bpy.data.lights.new(name,'AREA');d.energy=power;d.shape='DISK';d.size=size;d.color=color
    o=bpy.data.objects.new(name,d);env_col.objects.link(o);o.location=loc;o.rotation_euler=(Vector(target)-o.location).to_track_quat('-Z','Y').to_euler()
area('Grande boite douce',(-.45,-.65,1.0),(0,0,.08),12,.9,(1,.90,.76))
area('Contre jour',(.30,.45,.8),(0,0,.12),18,.6,(.83,.93,1))
area('Remplissage',(.65,-.15,.35),(0,0,.1),4,.5,(1,.75,.55))
hero=camera('Camera - simulation',(.57,-.95,.63),(.075,0,.10),.66)
scene.camera=hero

# Camera-attached exhibition captions: editable native text, with no inference claims.
current_col=ui_col
text('Titre','JARDIN RÉACTIF',(-.305,.152,-1),.021,'ink',parent=hero,boldface=True)
text('Sous titre','Trois fleurs / trois moteurs / reconnaissance de gestes',(-.304,.134,-1),.0062,'muted',parent=hero)
text('Mention simulation','SIMULATION 3D  /  VIS 147A',(-.305,-.164,-1),.0053,'ink',parent=hero)
text('Mention animation','Gestes et reactions pre-animes',(.305,-.164,-1),.0053,'muted',parent=hero,align='RIGHT')

# Gesture card on the right. All its elements are separate from the physical artwork.
cube('Carte - fond',(.233,.012,-.99),(.145,.230,.003),'panel',.008,parent=hero,col=ui_col)
text('Carte - titre','ENTREE CAMERA',(.233,.111,-.97),.0056,'muted',parent=hero,align='CENTER',boldface=True)
text('Carte - chaine','GESTE  >  IA  >  SERVOS',(.233,-.082,-.97),.0044,'muted',parent=hero,align='CENTER')
text('Carte - note','demonstration animee',(.233,-.093,-.97),.0042,'muted',parent=hero,align='CENTER')

def visible_between(obj,start,end):
    for fr,hide in [(1,True),(start,False),(end,False),(end+1,True)]:
        if start==1 and fr==1:hide=False
        obj.hide_render=hide;obj.hide_viewport=hide
        obj.keyframe_insert(data_path='hide_render',frame=fr)
        obj.keyframe_insert(data_path='hide_viewport',frame=fr)

for j,(a,b,title,desc) in enumerate([
    (1,144,'01  MAIN OUVERTE','Les fleurs suivent la main.'),
    (145,288,'02  POING FERME','Les fleurs se detournent.'),
    (289,432,'03  SIGNE V','Une vague, fleur apres fleur.'),
]):
    t=text(f'Etat {j}',title,(-.304,-.121,-.97),.0105,'ink',parent=hero,boldface=True)
    visible_between(t,a,b)
    t=text(f'Reaction {j}',desc,(-.304,-.137,-.97),.0065,'ink',parent=hero)
    visible_between(t,a,b)
    t=text(f'Geste carte {j}',title[4:],(.233,-.064,-.97),.006,'ink',parent=hero,align='CENTER',boldface=True)
    visible_between(t,a,b)

hand_root=empty('MAIN DEMO - ancree au cadre',(.231,-.032,-.935),col=hand_col,parent=hero)
hand_root.rotation_euler=(-PI/2,0,0);hand_root.scale=(.78,.78,.78)
try:
    from gesture_hand import build_gesture_hand
    before=set(bpy.data.objects)
    build_gesture_hand(hand_root,{'skin':M['skin'],'joint':M['joint']},[(1,'open'),(36,'open'),(128,'open'),(166,'fist'),(264,'fist'),(310,'victory'),(432,'victory')])
    for o in set(bpy.data.objects)-before:move_col(o,hand_col)
except ImportError:
    print('GESTURE HAND HELPER MISSING - add helper and rerun')
    raise

for name,fr in [('01 Main ouverte - suivi',1),('02 Poing ferme - retrait',145),('03 Signe V - vague',289)]:
    scene.timeline_markers.new(name,frame=fr)
scene['Description']='Etude animee du projet: 3 fleurs, 3 servos, camera et potentiometre.'
scene['Limite']='Pas de camera live, de modele IA execute ou de validation du montage physique dans Blender.'

# Technical scene: remove the cover in a separate view layer, exposing real input/output roles.
service=bpy.data.scenes.new('02 - Mecanisme et entrees sorties')
for col in [flowers_col,mech_col,env_col,service_col]:service.collection.children.link(col)
service.world=world
tech=camera('Camera - mecanisme',(.40,-.56,.62),(0,0,.085),.51)
service.camera=tech
current_col=service_col
text('Technique - titre','SOUS LE SOCLE',(-.235,.124,-1),.014,'ink',parent=tech,boldface=True,col=service_col)
text('Technique - sous titre','Vue de principe / capot retire',(-.235,.111,-1),.006,'muted',parent=tech,col=service_col)
text('Technique - entree1','ENTREE 1  /  CAMERA',(-.235,-.103,-1),.0065,'ink',parent=tech,col=service_col)
text('Technique - entree2','ENTREE 2  /  POTENTIOMETRE',(-.235,-.115,-1),.0065,'ink',parent=tech,col=service_col)
text('Technique - sorties','SORTIES 1-3  /  TROIS SERVOMOTEURS',(.235,-.103,-1),.0065,'ink',parent=tech,align='RIGHT',col=service_col)
text('Technique - IA','Le Mac interprete les gestes ; l Arduino commande les servos.',(.235,-.115,-1),.0049,'muted',parent=tech,align='RIGHT',col=service_col)

def configure(sc):
    sc.render.engine='BLENDER_EEVEE_NEXT'
    sc.eevee.taa_render_samples=32
    if hasattr(sc.eevee,'use_gtao'):sc.eevee.use_gtao=True
    sc.render.resolution_x=1280;sc.render.resolution_y=720;sc.render.resolution_percentage=100
    sc.render.fps=24;sc.frame_start=1;sc.frame_end=432
    sc.render.image_settings.file_format='PNG';sc.render.image_settings.color_mode='RGB'
    sc.render.film_transparent=False
    sc.view_settings.view_transform='AgX'
    sc.render.threads_mode='FIXED';sc.render.threads=6
    sc.unit_settings.system='METRIC';sc.unit_settings.length_unit='MILLIMETERS'
    sc.render.image_settings.color_depth='8'

for sc in [scene,service]:configure(sc)
scene.view_layers[0].layer_collection.children[service_col.name].exclude=True
scene.frame_set(64);service.frame_set(64)
bpy.context.window.scene=scene
# Open directly in a useful camera view; space plays the interaction.
for screen in bpy.data.screens:
    for area_ in screen.areas:
        if area_.type=='VIEW_3D':
            area_.spaces.active.region_3d.view_perspective='CAMERA'
            area_.spaces.active.shading.type='MATERIAL'
            area_.spaces.active.overlay.show_overlays=False
try:bpy.ops.file.pack_all()
except Exception:pass
bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'Jardin IA.blend'))
print('SAVED',ROOT/'Jardin IA.blend')
