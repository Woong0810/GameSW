"""Parametric humanoid source. Z-up, front -Y, feet at origin, meters.

Rigid one-bone weights intentionally match the angular pixel-art prototype style.
The mesh is segmented at joints; future smooth skinning can replace this stage.
"""
import bpy
from mathutils import Vector
from asset_common import MeshFactory, join_parts


def build_humanoid(config, collection, material):
    scale = config["height_m"] / 2.2
    width = config["body_width"]
    mesh = MeshFactory(collection, material, scale)
    box, segment = mesh.box, mesh.segment
    segment("Torso", (0, 0, 1.03), (0, 0, 1.68), .51*width, .86*width, .32, .43, "skin", "spine")
    segment("Neck", (0, 0, 1.65), (0, 0, 1.84), .23, .25, .26, .25, "skin", "head")
    for side in (-1, 1):
        suffix = "R" if side == 1 else "L"
        x = side * width
        box("Pectoral."+suffix, (x*.205, -.197, 1.53), (.37*width, .12, .24), "skin_light", "spine", .045)
        segment("Thigh."+suffix, (x*.2, 0, .48), (x*.2, 0, .98), .25, .32, .28, .34, "skin", "thigh."+suffix)
        segment("Boot."+suffix, (x*.2, 0, .12), (x*.2, 0, .51), .23, .28, .27, .28, "leather", "shin."+suffix)
        box("Toe."+suffix, (x*.2, -.08, .09), (.28, .43, .18), "leather", "foot."+suffix, .035)
        box("Sole."+suffix, (x*.2, -.08, .025), (.29, .43, .05), "hair", "foot."+suffix, .005)
        box("Boot_fur."+suffix, (x*.2, 0, .48), (.29, .31, .095), "fur", "shin."+suffix, .02)
        shoulder = (x*.47, 0, 1.6)
        elbow = (x*.63, 0, 1.29)
        wrist = (x*.68, -.025, 1.04)
        segment("Upper_arm."+suffix, elbow, shoulder, .25, .34, .26, .32, "skin", "upper_arm."+suffix)
        segment("Forearm."+suffix, wrist, elbow, .20, .25, .22, .25, "skin", "forearm."+suffix)
        segment("Bracer."+suffix, (x*.676, -.02, 1.055), (x*.653, -.01, 1.2), .225, .245, .245, .27, "leather", "forearm."+suffix)
        box("Bracer_trim."+suffix, (x*.67, -.151, 1.13), (.15, .018, .035), "steel", "forearm."+suffix, 0)
        box("Hand."+suffix, (x*.69, -.025, .995), (.21, .25, .21), "skin", "hand."+suffix, .025)

    # Separate loincloth panels leave an explicit knee gap for readable leg animation.
    box("Hip_wrap", (0, 0, .98), (.62*width, .37, .26), "leather", "pelvis", .045)
    for side in (-1, 1):
        box("Front_wrap_panel", (side*.145*width, -.218, .875), (.28*width, .055, .36), "cloth", "pelvis", .015)
    box("Belt", (0, 0, 1.10), (.64*width, .42, .105), "leather", "pelvis", .012)
    box("Buckle", (0, -.225, 1.10), (.135, .035, .10), "gold", "pelvis", .008)
    box("Buckle_inset", (0, -.246, 1.10), (.065, .015, .05), "leather", "pelvis", 0)
    segment("Diagonal_harness", (-.3*width, -.23, 1.72), (.26*width, -.215, 1.12), .105, .105, .045, .045, "leather", "spine")
    if config["fur_shoulder"]:
        box("Fur_shoulder", (-.44*width, 0, 1.67), (.43, .5, .20), "fur", "upper_arm.L", .065)
        for i in range(4):
            box("Fur_tuft", ((-.58+i*.095)*width, -.23, 1.59-(i%2)*.03), (.105, .09, .12), "fur", "upper_arm.L", .017)

    box("Head", (0, -.01, 1.955), (.43, .39, .43), "skin", "head", .06)
    box("Jaw", (0, -.075, 1.79), (.35, .30, .14), "skin_shadow", "head", .04)
    if config["beard"]:
        box("Beard", (0, -.196, 1.795), (.32, .07, .17), "hair", "head", .022)
    box("Hair_cap", (0, .005, 2.151), (.46, .405, .098), "hair", "head", .025)
    box("Hair_back", (0, .164, 2.045), (.42, .065, .21), "hair", "head", .018)
    for side in (-1, 1):
        box("Ear", (side*.225, -.005, 1.94), (.075, .105, .14), "skin", "head", .016)
        box("Eyebrow", (side*.103, -.213, 2.013), (.135, .024, .044), "hair", "head", 0)
        box("Eye_white", (side*.10, -.218, 1.972), (.09, .018, .040), "wrap", "head", 0)
        box("Pupil", (side*.081, -.231, 1.973), (.035, .012, .039), "eye", "head", 0)
        if config["beard"]:
            box("Sideburn", (side*.175, -.16, 1.887), (.05, .06, .16), "hair", "head", .008)
    box("Nose", (0, -.236, 1.928), (.086, .09, .105), "skin_light", "head", .012)
    box("Mouth", (0, -.247, 1.844), (.13, .013, .018), "mouth", "head", 0)
    if config.get('style') == 'illustrated_pixel':
        from pixel_humanoid import stylize
        stylize(mesh, width)
    body = join_parts(mesh.parts, "Player_Body")

    armature = bpy.data.armatures.new("Humanoid_Skeleton")
    rig = bpy.data.objects.new("Player_Rig", armature)
    collection.objects.link(rig)
    bpy.ops.object.select_all(action="DESELECT")
    rig.select_set(True)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    bones = [("root", (0,0,0), (0,0,.25), None),
             ("pelvis", (0,0,.9), (0,0,1.14), "root"),
             ("spine", (0,0,1.14), (0,0,1.7), "pelvis"),
             ("head", (0,0,1.7), (0,0,2.18), "spine")]
    for side in (-1, 1):
        suffix = "R" if side == 1 else "L"
        x = side*width
        bones.extend([
            ("thigh."+suffix, (x*.2,0,.98), (x*.2,0,.5), "pelvis"),
            ("shin."+suffix, (x*.2,0,.5), (x*.2,0,.13), "thigh."+suffix),
            ("foot."+suffix, (x*.2,0,.13), (x*.2,-.25,.13), "shin."+suffix),
            ("upper_arm."+suffix, (x*.47,0,1.6), (x*.63,0,1.29), "spine"),
            ("forearm."+suffix, (x*.63,0,1.29), (x*.68,-.025,1.04), "upper_arm."+suffix),
            ("hand."+suffix, (x*.68,-.025,1.04), (x*.69,-.025,.90), "forearm."+suffix)])
    for name, head, tail, parent in bones:
        bone = armature.edit_bones.new(name)
        bone.head, bone.tail = Vector(head)*scale, Vector(tail)*scale
        if parent:
            bone.parent = armature.edit_bones[parent]
    bpy.ops.object.mode_set(mode="OBJECT")
    rig.show_in_front = True
    for obj in [body]:
        obj.parent = rig
        modifier = obj.modifiers.new("Humanoid_rigid_skin", "ARMATURE")
        modifier.object = rig
    rig["front_axis"] = "-Y (Blender); exporter converts Z-up to glTF Y-up"
    rig["skin_style"] = "Rigid segments; all vertices have exactly one bone influence"
    # Dedicated attachment bones: rest axes match world axes; weapons use grip at origin.
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    for side in (-1, 1):
        suffix = "R" if side == 1 else "L"
        socket = armature.edit_bones.new("socket.hand." + suffix)
        socket.head = Vector((side*.69*width, -.025, .995))*scale
        socket.tail = socket.head + Vector((0, .1, 0))*scale
        socket.parent = armature.edit_bones["hand." + suffix]
        socket.use_deform = False
    bpy.ops.object.mode_set(mode="OBJECT")
    return rig, [body]
