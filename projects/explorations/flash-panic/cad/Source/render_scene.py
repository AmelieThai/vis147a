"""Run after opening the .blend via blender -b <blend> -P render_scene.py -- <mode>.
Modes: proof, stills, interaction, details. No third-party Python modules are used.
"""
from pathlib import Path
import bpy, sys, tempfile
out=Path(bpy.data.filepath).resolve().parent
s=bpy.context.scene
mode=sys.argv[sys.argv.index('--')+1] if '--' in sys.argv else 'stills'
s.render.engine='CYCLES'
s.render.threads_mode='FIXED';s.render.threads=6
try:
    preferences=bpy.context.preferences.addons['cycles'].preferences
    preferences.compute_device_type='METAL';preferences.refresh_devices()
    for device in preferences.devices:
        device.use=(device.type=='METAL')
    if any(device.use for device in preferences.devices): s.cycles.device='GPU'
except Exception as e: print('Metal unavailable. Using CPU.', e)
def camera(i):
    return next(o for o in s.objects if o.type=='CAMERA' and o.name.startswith(i))
def still(name,frame,cam='01',sample=28):
    s.camera=camera(cam);s.frame_set(frame);s.cycles.samples=sample
    s.render.filepath=str(out/'Graphics'/(name+'.png'))
    bpy.ops.render.render(write_still=True)
if mode=='proof':
    s.render.resolution_percentage=50;s.cycles.samples=10
    still('proof',140,'01',8);still('proofRecoil',175,'01',8)
elif mode=='stills':
    still('hero',105,'02',64);still('rest',12);still('curious',140);still('recoil',185)
    still('hinge',15,'03',48);still('range-sensor',15,'04',48)
elif mode=='interaction':
    s.camera=camera('01');s.render.image_settings.file_format='FFMPEG'
    s.render.ffmpeg.format='MPEG4';s.render.ffmpeg.codec='H264'
    s.render.ffmpeg.constant_rate_factor='HIGH';s.render.ffmpeg.ffmpeg_preset='GOOD'
    s.cycles.samples=8
    s.render.filepath=str(out/'Film'/'interaction.mp4')
    bpy.ops.render.render(animation=True)
