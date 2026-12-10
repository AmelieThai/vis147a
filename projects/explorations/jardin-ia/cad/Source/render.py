"""Blender -b 'Jardin IA.blend' -P render.py -- proof|stills|animation"""
from pathlib import Path
import bpy,sys,json,time
root=Path(bpy.data.filepath).resolve().parent
mode=sys.argv[sys.argv.index('--')+1] if '--' in sys.argv else 'proof'
sc=bpy.data.scenes['01 - Jardin interactif']
bpy.context.window.scene=sc
def still(scene, frame, name, percentage=100):
    bpy.context.window.scene=scene
    scene.frame_set(frame);scene.render.resolution_percentage=percentage
    scene.render.filepath=str(root/'Rendus'/name)
    bpy.ops.render.render(write_still=True)
if mode=='proof':
    still(sc,64,'verification.png',75)
elif mode=='stills':
    for fr,name in [(64,'01 - Main ouverte.png'),(200,'02 - Poing ferme.png'),(340,'03 - Vague.png')]:
        still(sc,fr,name)
    still(bpy.data.scenes['02 - Mecanisme et entrees sorties'],64,'04 - Mecanisme.png')
elif mode=='animation':
    sc.render.resolution_percentage=100
    sc.eevee.taa_render_samples=16
    frames=root/'Animation'/'Images';frames.mkdir(exist_ok=True)
    t=time.time()
    # Every second native frame gives a 12 fps preview. The .blend retains 24 fps keys.
    for frame in range(1,433,2):
        target=frames/f'{(frame-1)//2:04d}.png'
        if target.exists():continue
        sc.frame_set(frame);sc.render.filepath=str(target)
        bpy.ops.render.render(write_still=True)
        if frame%24==1:print('PROGRESS',frame,'/432',round(time.time()-t,1),flush=True)
    print('ANIMATION_IMAGES_DONE',flush=True)
elif mode=='validate':
    names=[o.name for o in bpy.data.objects if o.name.startswith('FLEUR ')]
    d={'scenes':[s.name for s in bpy.data.scenes], 'flowers':names,'frames':sc.frame_end,'fps':sc.render.fps,'angles':{}}
    for fr in [64,200,340]:
        sc.frame_set(fr);d['angles'][fr]=[round(bpy.data.objects[n].rotation_euler.z,3) for n in names]
    assert len(names)==3
    assert len(set(tuple(x) for x in d['angles'].values()))==3
    (root/'Verification.json').write_text(json.dumps(d,indent=2))
    print(json.dumps(d,indent=2))
