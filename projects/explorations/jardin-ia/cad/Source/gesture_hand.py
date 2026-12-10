"""A small, keyframed, sculptural hand for the Jardin IA Blender scene.

Local coordinates: palm centre at the origin, fingers toward +Z, thumb on
the -X side.  The open hand is about 0.10 m wide and 0.16 m tall.  The palm
faces -Y and the fingers curl toward -Y.  This module does not alter the
scene frame rate, camera, lighting, or any parent transforms.
"""

import math

import bpy
from mathutils import Vector


PREFIX = "JIA_Gesture_"


def _material(name, color, metallic=0.0, roughness=0.34):
    material = bpy.data.materials.new(PREFIX + name)
    material.diffuse_color = color
    material.use_nodes = True
    shader = material.node_tree.nodes.get("Principled BSDF")
    shader.inputs["Base Color"].default_value = color
    shader.inputs["Metallic"].default_value = metallic
    shader.inputs["Roughness"].default_value = roughness
    return material


def _empty(name, parent=None, location=(0, 0, 0)):
    obj = bpy.data.objects.new(PREFIX + name, None)
    bpy.context.collection.objects.link(obj)
    obj.empty_display_type = "PLAIN_AXES"
    obj.empty_display_size = 0.006
    obj.parent = parent
    obj.location = location
    obj.rotation_mode = "XYZ"
    return obj


def _assign(obj, material):
    if material:
        obj.data.materials.append(material)
    for polygon in obj.data.polygons:
        polygon.use_smooth = True
    return obj


def _rounded_box(name, parent, location, dimensions, radius, material):
    bpy.ops.mesh.primitive_cube_add(size=1.0)
    obj = bpy.context.object
    obj.name = PREFIX + name
    obj.dimensions = dimensions
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    obj.parent = parent
    obj.location = location
    bevel = obj.modifiers.new("Soft sculpted edges", "BEVEL")
    bevel.width = radius
    bevel.segments = 6
    bevel.affect = "EDGES"
    bevel.harden_normals = True
    normal = obj.modifiers.new("Soft weighted normals", "WEIGHTED_NORMAL")
    normal.keep_sharp = True
    return _assign(obj, material)


def _capsule(name, parent, length, radius, material, taper=0.92):
    """Create a rounded, slightly tapered phalanx along its local +Z axis.

    The end hemispheres overlap their neighbours at the articulated pivot;
    neither the ends nor the joint gaps become sharp when the hand closes.
    """
    ring_segments = 20
    cap_segments = 5
    # Each tuple is (z, radius); omit the duplicated equatorial rings.
    rings = []
    for j in range(cap_segments + 1):
        theta = -math.pi / 2 + j * (math.pi / 2 / cap_segments)
        rings.append((radius * math.sin(theta), radius * math.cos(theta)))
    tip_radius = radius * taper
    rings.append((length, tip_radius))
    for j in range(1, cap_segments + 1):
        theta = j * (math.pi / 2 / cap_segments)
        rings.append((length + tip_radius * math.sin(theta),
                      tip_radius * math.cos(theta)))

    vertices = []
    for z_value, ring_radius in rings:
        for k in range(ring_segments):
            theta = k * math.tau / ring_segments
            # The modest depth compression gives the fingers a soft,
            # anatomical oval rather than a perfectly round pipe section.
            vertices.append((ring_radius * math.cos(theta),
                             0.88 * ring_radius * math.sin(theta), z_value))
    faces = []
    for j in range(len(rings) - 1):
        for k in range(ring_segments):
            next_k = (k + 1) % ring_segments
            faces.append((j * ring_segments + k,
                          j * ring_segments + next_k,
                          (j + 1) * ring_segments + next_k,
                          (j + 1) * ring_segments + k))
    mesh = bpy.data.meshes.new(PREFIX + name + "Mesh")
    mesh.from_pydata(vertices, [], faces)
    mesh.update()
    obj = bpy.data.objects.new(PREFIX + name, mesh)
    bpy.context.collection.objects.link(obj)
    obj.parent = parent
    return _assign(obj, material)


def _landmark(name, parent, material, radius=0.0020):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=16, ring_count=8, radius=radius)
    obj = bpy.context.object
    obj.name = PREFIX + name
    obj.parent = parent
    # Slightly ahead of the palm surface: a readable MediaPipe-like node.
    obj.location = (0, -0.0073, 0)
    return _assign(obj, material)


def _chain(name, root, base, lengths, radius, skin, joint):
    pivots, surfaces, landmarks = [], [], []
    previous = root
    for i, length in enumerate(lengths):
        location = base if i == 0 else (0, 0, lengths[i - 1])
        pivot = _empty(name + "_Joint_" + str(i), previous, location)
        surface = _capsule(name + "_Segment_" + str(i), pivot, length,
                           radius * (0.88 ** i), skin)
        pivots.append(pivot)
        surfaces.append(surface)
        if joint:
            landmarks.append(_landmark(name + "_Node_" + str(i), pivot,
                                       joint, radius=0.00185))
        previous = pivot
    tip = _empty(name + "_Tip", previous, (0, 0, lengths[-1]))
    if joint:
        landmarks.append(_landmark(name + "_TipNode", tip, joint, 0.0016))
    return {"pivots": pivots, "surfaces": surfaces,
            "landmarks": landmarks, "tip": tip}


def build_gesture_hand(parent=None, materials=None, frames=None):
    """Build and animate an open-palm / fist / victory demonstration hand.

    Args:
        parent: Optional Blender object. Its transform is left untouched.
        materials: Optional dict with ``skin`` and ``joint`` materials.
            Pass ``joint=None`` to hide the cyan tracking landmarks.
        frames: Optional sequence of ``(frame, pose_name)`` pairs, with pose
            names ``open``, ``fist`` or ``victory``. Defaults to 432 frames.

    Returns:
        dict containing ``root``, ``palm``, ``wrist``, ``fingers`` (a dict of
        articulated chains), ``objects`` and the ``pose_frames`` sequence.
        Move, rotate or scale ``root`` to place the complete animated hand.
    """
    materials = materials or {}
    skin = materials.get("skin")
    if skin is None:
        skin = _material("Pearl", (0.83, 0.62, 0.47, 1), 0.10, 0.28)
        shader = skin.node_tree.nodes.get("Principled BSDF")
        shader.inputs["Subsurface Weight"].default_value = 0.13
    joint = materials.get("joint") if "joint" in materials else _material(
        "TrackingCyan", (0.05, 0.74, 0.92, 1), 0.25, 0.25)

    before = set(bpy.data.objects)
    root = _empty("Root", parent)
    root["description"] = "IA input — open palm / fist / victory"
    root["local_orientation"] = "Fingers +Z, thumb -X, palm -Y"
    palm = _rounded_box("Palm", root, (0, 0, -0.001),
                        (0.069, 0.020, 0.073), 0.009, skin)
    wrist = _rounded_box("Wrist", root, (0.001, 0.001, -0.043),
                         (0.040, 0.018, 0.026), 0.007, skin)

    fingers = {}
    specs = (
        ("Index", (-0.0240, 0, 0.031), (0.029, 0.021, 0.016), 0.0068),
        ("Middle", (-0.0075, 0, 0.034), (0.032, 0.024, 0.018), 0.0070),
        ("Ring", (0.0100, 0, 0.032), (0.029, 0.022, 0.016), 0.0066),
        ("Little", (0.0250, 0, 0.027), (0.023, 0.017, 0.014), 0.0056),
        ("Thumb", (-0.030, -0.001, -0.008), (0.022, 0.019), 0.0080),
    )
    for name, base, lengths, radius in specs:
        fingers[name] = _chain(name, root, base, lengths, radius, skin, joint)

    if joint:
        _landmark("WristNode", root, joint, radius=0.0023).location = (
            0, -0.011, -0.035)

    # Rotation tuples are local Euler XYZ angles. At rest the chain extends
    # along +Z. Positive X curls the fingers forward, toward the -Y palm.
    spread = {"Index": -0.10, "Middle": -0.015,
              "Ring": 0.07, "Little": 0.15}
    pose_rotations = {"open": {}, "fist": {}, "victory": {}}
    for name in ("Index", "Middle", "Ring", "Little"):
        pose_rotations["open"][name] = (
            (0.035, spread[name], 0), (0.025, 0, 0), (0.025, 0, 0))
        curl = 1.10 if name == "Little" else 1.15
        pose_rotations["fist"][name] = (
            (curl, spread[name] * 0.16, 0), (1.40, 0, 0), (1.05, 0, 0))
        if name in ("Index", "Middle"):
            victory_spread = -0.22 if name == "Index" else 0.11
            pose_rotations["victory"][name] = (
                (0.02, victory_spread, 0), (0.01, 0, 0), (0.02, 0, 0))
        else:
            pose_rotations["victory"][name] = (
                (1.17, spread[name] * 0.10, 0), (1.45, 0, 0), (1.02, 0, 0))

    pose_rotations["open"]["Thumb"] = ((0.10, -0.94, -0.04), (0.10, 0, 0))
    pose_rotations["fist"]["Thumb"] = ((0.61, 1.13, -0.12), (0.48, 0.14, 0))
    pose_rotations["victory"]["Thumb"] = ((0.58, 1.10, -0.10), (0.48, 0.14, 0))

    pose_frames = frames or (
        (1, "open"), (36, "open"), (128, "open"),
        (166, "fist"), (264, "fist"),
        (310, "victory"), (414, "victory"), (432, "open"),
    )
    for frame, pose_name in pose_frames:
        rotations = pose_rotations[pose_name]
        for name, chain in fingers.items():
            for pivot, rotation in zip(chain["pivots"], rotations[name]):
                pivot.rotation_euler = rotation
                pivot.keyframe_insert(data_path="rotation_euler", frame=frame,
                                      group="Hand — " + name)

    # Blender 4.5 actions may be layered, so use the legacy view when it is
    # available and otherwise retain Blender's default smooth interpolation.
    for chain in fingers.values():
        for pivot in chain["pivots"]:
            action = pivot.animation_data.action if pivot.animation_data else None
            if action and hasattr(action, "fcurves"):
                for curve in action.fcurves:
                    for key in curve.keyframe_points:
                        key.interpolation = "BEZIER"
                        key.handle_left_type = "AUTO_CLAMPED"
                        key.handle_right_type = "AUTO_CLAMPED"

    # Evaluate the existing scene frame, retaining the root's zero transform.
    bpy.context.scene.frame_set(bpy.context.scene.frame_current)
    objects = list(set(bpy.data.objects) - before)
    return {"root": root, "palm": palm, "wrist": wrist,
            "fingers": fingers, "objects": objects,
            "pose_frames": tuple(pose_frames)}
