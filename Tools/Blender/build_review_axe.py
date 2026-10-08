"""Reusable, metre-scale rigid axe builder. Run with Blender Python.

This is an independent revision, not a replacement for build_weapon.py/v001.
The preview stage is excluded from the exported GLB. No game files are edited.
"""

import argparse
import json
import math
import random
import sys
from pathlib import Path

import bmesh
import bpy
from mathutils import Vector

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from asset_common import aim, join_parts, make_collection, move_to_collection

TILES = ("steel", "edge", "wood", "leather", "collar", "dark_steel")


def linear_color(value):
    value /= 255.0
    return value / 12.92 if value <= .04045 else ((value + .055) / 1.055) ** 2.4


def make_material(config, output):
    """Single nearest-filtered palette atlas, without baked studio highlights.

    Shared tile UVs are deliberate material reuse, not overlapping projected
    reference views. A second atlas stores glTF's roughness/metallic channels.
    """
    size, tile_size = 128, 32
    rng = random.Random(config["seed"])
    colors, properties = [], []
    for y in range(size):
        for x in range(size):
            tile = (y // tile_size) * 4 + x // tile_size
            role = TILES[tile] if tile < len(TILES) else "dark_steel"
            tx, ty = x % tile_size, y % tile_size
            delta = 0
            if 3 <= tx <= 28 and 3 <= ty <= 28:
                if role == "wood":
                    delta = -7 if tx in (7, 8, 18, 25) else 2
                elif role == "leather":
                    delta = rng.choice((0, 0, 0, -3, 3)) if tx % 3 == 0 else 0
                elif role == "steel":
                    delta = ((tx // 6 + ty // 8) % 3 - 1) * 3
            base = config["palette"][role]
            colors.extend([linear_color(max(0, min(255, c + delta))) for c in base] + [1])
            metallic = .85 if role in ("steel", "edge", "collar", "dark_steel") else 0
            roughness = .50 if role == "edge" else (.68 if metallic else .9)
            properties.extend((1, roughness, metallic, 1))

    def texture(name, pixels, color_space):
        image = bpy.data.images.new(name, width=size, height=size, alpha=True)
        image.colorspace_settings.name = color_space
        image.pixels.foreach_set(pixels)
        image.filepath_raw = str(output / (name + ".png"))
        image.file_format = "PNG"
        image.save()
        image.pack()
        return image

    base = texture("axe_basecolor", colors, "sRGB")
    mr = texture("axe_metalrough", properties, "Non-Color")
    material = bpy.data.materials.new("Axe_PixelPalette")
    material.use_nodes = True
    nodes, links = material.node_tree.nodes, material.node_tree.links
    shader = next(n for n in nodes if n.type == "BSDF_PRINCIPLED")
    albedo = nodes.new("ShaderNodeTexImage")
    albedo.image, albedo.interpolation = base, "Closest"
    links.new(albedo.outputs["Color"], shader.inputs["Base Color"])
    properties_node = nodes.new("ShaderNodeTexImage")
    properties_node.image, properties_node.interpolation = mr, "Closest"
    channels = nodes.new("ShaderNodeSeparateColor")
    channels.mode = "RGB"
    links.new(properties_node.outputs["Color"], channels.inputs["Color"])
    links.new(channels.outputs["Green"], shader.inputs["Roughness"])
    links.new(channels.outputs["Blue"], shader.inputs["Metallic"])
    return material


def assign_uv(obj, roles):
    uv = obj.data.uv_layers.new(name="EquipmentAtlas")
    for polygon, role in zip(obj.data.polygons, roles):
        tile = TILES.index(role)
        normal = polygon.normal
        drop = max(range(3), key=lambda axis: abs(normal[axis]))
        axes = [axis for axis in range(3) if axis != drop]
        points = [obj.data.vertices[obj.data.loops[i].vertex_index].co for i in polygon.loop_indices]
        lows = [min(p[axis] for p in points) for axis in axes]
        spans = [max(p[axis] for p in points) - low for axis, low in zip(axes, lows)]
        for loop, point in zip(polygon.loop_indices, points):
            u, v = [(point[axis] - low) / max(span, 1e-8)
                    for axis, low, span in zip(axes, lows, spans)]
            uv.data[loop].uv = ((tile % 4 * 32 + 3.5 + u * 25) / 128,
                                (tile // 4 * 32 + 3.5 + v * 25) / 128)


class EquipmentBuilder:
    def __init__(self, collection, material):
        self.collection, self.material = collection, material
        self.parts = []

    def finish(self, name, obj, roles):
        obj.name = name
        move_to_collection(obj, self.collection)
        obj.data.materials.clear()
        obj.data.materials.append(self.material)
        bm = bmesh.new()
        bm.from_mesh(obj.data)
        bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
        bm.to_mesh(obj.data)
        bm.free()
        obj.data.update()
        if isinstance(roles, str):
            roles = [roles] * len(obj.data.polygons)
        assign_uv(obj, roles)
        obj.vertex_groups.new(name=name).add(list(range(len(obj.data.vertices))), 1, "REPLACE")
        self.parts.append(obj)
        return obj

    def mesh(self, name, vertices, faces, roles):
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(vertices, [], faces)
        mesh.update()
        obj = bpy.data.objects.new(name, mesh)
        self.collection.objects.link(obj)
        return self.finish(name, obj, roles)

    def box(self, name, center, dimensions, role, bevel):
        bpy.ops.mesh.primitive_cube_add(size=1, location=center)
        obj = bpy.context.object
        obj.scale = dimensions
        bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
        modifier = obj.modifiers.new("Structural_Bevel", "BEVEL")
        modifier.width, modifier.segments = bevel, 1
        bpy.ops.object.modifier_apply(modifier=modifier.name)
        return self.finish(name, obj, role)

    def tube(self, name, centers, radii, role, sides=10):
        vertices = [(x + rx * math.cos(2 * math.pi * i / sides),
                     ry * math.sin(2 * math.pi * i / sides), z)
                    for (x, z), (rx, ry) in zip(centers, radii) for i in range(sides)]
        faces = [tuple(reversed(range(sides))),
                 tuple(range(len(vertices) - sides, len(vertices)))]
        for ring in range(len(centers) - 1):
            start = ring * sides
            faces.extend((start + i, start + (i + 1) % sides,
                          start + sides + (i + 1) % sides, start + sides + i)
                         for i in range(sides))
        return self.mesh(name, vertices, faces, role)


def inward_profile(points, distance):
    """Offset this simple clockwise x/z polygon toward its interior."""
    result = []
    for i, point in enumerate(points):
        current = Vector(point)
        incoming = (current - Vector(points[i - 1])).normalized()
        outgoing = (Vector(points[(i + 1) % len(points)]) - current).normalized()
        a = Vector((incoming.y, -incoming.x))
        b = Vector((outgoing.y, -outgoing.x))
        bisector = (a + b).normalized()
        result.append(tuple(current + bisector * min(distance / max(.25, bisector.dot(a)), distance * 3)))
    return result


def blade(builder, config, head_z):
    # Natural convex cutting arc and a concave bearded underside, not a box.
    profile = [(.024, .590), (.065, .598), (.107, .619), (.150, .660),
               (.168, .620), (.181, .565), (.185, .510), (.178, .455),
               (.161, .410), (.144, .380), (.120, .421), (.095, .451),
               (.072, .487), (.045, .505), (.020, .506)]
    sx, sz = config["head_width_m"] / .24, config["blade_height_m"] / .28
    profile = [(x * sx, head_z + (z - .52) * sz) for x, z in profile]
    inset = inward_profile(profile, .010 * min(sx, sz))
    n, thickness = len(profile), config["blade_thickness_m"]
    vertices = []
    for sign in (-1, 1):
        vertices.extend((x, sign * (thickness * .09 if 3 <= i <= 9 else thickness * .36), z)
                        for i, (x, z) in enumerate(profile))
        vertices.extend((x, sign * thickness / 2, z) for x, z in inset)
    faces = [tuple(range(n, 2 * n)), tuple(range(3 * n, 4 * n))]
    roles = ["steel", "steel"]
    for side in (0, 2 * n):
        for i in range(n):
            j = (i + 1) % n
            faces.append((side + i, side + j, side + n + j, side + n + i))
            roles.append("edge" if 3 <= i <= 8 else "steel")
    for i in range(n):
        j = (i + 1) % n
        faces.append((i, j, 2 * n + j, 2 * n + i))
        roles.append("edge" if 3 <= i <= 8 else "steel")
    return builder.mesh("Cutting_Blade", vertices, faces, roles)


def shaft_x(z, bottom, top):
    t = (z - bottom) / (top - bottom)
    return -.006 * (1 - t) ** 2


def grip_wrap(builder, bottom, top, radius, shaft_bottom, shaft_top):
    """Closed shallow helical ribbon; readable wrap without huge ridges."""
    turns, steps = 8, 128
    pitch = (top - bottom) / turns
    vertices = []
    for i in range(steps + 1):
        t = i / steps
        angle = t * turns * 2 * math.pi
        z = bottom + t * (top - bottom)
        for radial, dz in ((radius, -pitch * .43), (radius, pitch * .43),
                           (radius - .0012, pitch * .43), (radius - .0012, -pitch * .43)):
            zz = max(bottom, min(top, z + dz))
            vertices.append((shaft_x(zz, shaft_bottom, shaft_top) + radial * math.cos(angle),
                             radial * math.sin(angle), zz))
    faces = [(3, 2, 1, 0), tuple(range(steps * 4, steps * 4 + 4))]
    for i in range(steps):
        for j in range(4):
            faces.append((i * 4 + j, i * 4 + (j + 1) % 4,
                          (i + 1) * 4 + (j + 1) % 4, (i + 1) * 4 + j))
    return builder.mesh("Leather_Winding", vertices, faces, "leather")


def build_axe(collection, material, config):
    builder = EquipmentBuilder(collection, material)
    bottom = -config["grip_to_butt_m"]
    peak = bottom + config["overall_length_m"]
    head_z = peak - config["blade_height_m"] / 2
    shaft_top = peak - .04
    radius = config["shaft_diameter_m"] / 2
    centers = [(shaft_x(bottom + (shaft_top - bottom) * t, bottom, shaft_top),
                bottom + (shaft_top - bottom) * t) for t in (0, .03, .15, .33, .58, .8, .94, 1)]
    radii = [(radius * r, radius * r * .91) for r in (.94, 1, 1.03, 1.04, 1, .98, .99, .94)]
    builder.tube("Wood_Shaft", centers, radii, "wood")
    blade(builder, config, head_z)
    sx = config["head_width_m"] / .24
    builder.box("Head_Eye", (0, 0, head_z + .029), (.062 * sx, .056, .09), "steel", .005)
    builder.box("Blunt_Poll", (-.043 * sx, 0, head_z + .029), (.024 * sx, .047, .053), "steel", .004)
    builder.box("Head_Collar", (0, 0, head_z - .031), (.046, .044, .030), "collar", .003)
    for sign in (-1, 1):
        bpy.ops.mesh.primitive_uv_sphere_add(segments=8, ring_count=4,
                                           location=(0, sign * .022, head_z - .031))
        obj = bpy.context.object
        obj.scale = (.0045, .002, .0045)
        bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
        builder.finish("Collar_Rivet_" + str(sign), obj, "edge")

    grip_bottom = bottom + .027
    grip_top = grip_bottom + config["grip_length_m"]
    builder.tube("Leather_Grip_Base", [(shaft_x(z, bottom, shaft_top), z)
                                       for z in (grip_bottom, grip_top)],
                 [(radius + .001, radius + .001)] * 2, "leather", sides=12)
    grip_wrap(builder, grip_bottom, grip_top, radius + .0022, bottom, shaft_top)
    builder.tube("Butt_Cap", [(shaft_x(z, bottom, shaft_top), z)
                              for z in (bottom, bottom + .005, bottom + .026)],
                 [(radius * .94, radius * .94), (radius * 1.1, radius * 1.1),
                  (radius * 1.1, radius * 1.1)], "collar")
    axe = join_parts(builder.parts, config["name"])
    axe["origin_role"] = "grip center"
    axe["units"] = "metres"
    return axe


def validate_mesh(axe, config):
    axe.data.calc_loop_triangles()
    assert len(axe.data.loop_triangles) < 4000, "Unexpected polygon budget growth"
    assert len(axe.data.materials) == 1
    bm = bmesh.new()
    bm.from_mesh(axe.data)
    nonmanifold = sum(not edge.is_manifold for edge in bm.edges)
    bm.free()
    assert nonmanifold == 0, f"Open/invalid shell edges: {nonmanifold}"
    assert all(math.isfinite(c) for vertex in axe.data.vertices for c in vertex.co)
    assert all(polygon.area > 1e-12 for polygon in axe.data.polygons), "Degenerate face"
    height = max(v.co.z for v in axe.data.vertices) - min(v.co.z for v in axe.data.vertices)
    assert abs(height - config["overall_length_m"]) < 1e-6
    return {"triangles": len(axe.data.loop_triangles), "vertices": len(axe.data.vertices),
            "nonmanifold_edges": nonmanifold, "measured_overall_length_m": height,
            "bounds_m": [list(min(v.co[i] for v in axe.data.vertices) for i in range(3)),
                         list(max(v.co[i] for v in axe.data.vertices) for i in range(3))]}


def setup_preview(scene, collection, axe):
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 24
    scene.cycles.use_denoising = True
    scene.render.resolution_x, scene.render.resolution_y = 640, 960
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.view_settings.view_transform = "AgX"
    scene.world = bpy.data.worlds.new("Neutral_Studio")
    scene.world.use_nodes = True
    nodes, links = scene.world.node_tree.nodes, scene.world.node_tree.links
    background = next((node for node in nodes if node.type == "BACKGROUND"), None)
    if background is None:
        background = nodes.new("ShaderNodeBackground")
    output_node = next((node for node in nodes if node.type == "OUTPUT_WORLD"), None)
    if output_node is None:
        output_node = nodes.new("ShaderNodeOutputWorld")
    links.new(background.outputs[0], output_node.inputs["Surface"])
    background.inputs[0].default_value = (.35, .36, .38, 1)
    background.inputs[1].default_value = .7
    target = Vector((.055, 0, .26))
    for name, position, power, size in (("Key", (1, -2, 2.4), 180, 2),
                                        ("Fill", (-2, -1, .7), 110, 2),
                                        ("Back", (0, 2, 1.8), 160, 2)):
        data = bpy.data.lights.new(name, "AREA")
        data.energy, data.shape, data.size = power, "DISK", size
        light = bpy.data.objects.new(name, data)
        collection.objects.link(light)
        light.location = position
        aim(light, target)
    camera = bpy.data.objects.new("Review_Camera", bpy.data.cameras.new("Orthographic"))
    collection.objects.link(camera)
    camera.data.type = "ORTHO"
    height = axe.dimensions.z
    camera.data.ortho_scale = height * 1.2
    scene.camera = camera
    return camera


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--preset", type=Path, default=HERE / "presets/axe_review.json")
    parser.add_argument("--output", type=Path, default=HERE.parents[1] / "Assets/Equipment/axe/v002")
    parser.add_argument("--render", action="store_true")
    parser.add_argument("--overwrite", action="store_true", help="Only for explicitly regenerating script-owned output")
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else [])
    config = json.loads(args.preset.read_text(encoding="utf-8"))
    for key in ("overall_length_m", "blade_height_m", "head_width_m", "blade_thickness_m",
                "grip_to_butt_m", "grip_length_m", "shaft_diameter_m"):
        if not 0 < config[key] < 3:
            raise ValueError("Invalid equipment dimension: " + key)
    # A bearded blade extends beside the shaft; only its mounting collar
    # must clear the grip. Do not require the entire blade above the grip.
    if (config["overall_length_m"] <= config["blade_height_m"] or
            config["overall_length_m"] - config["blade_height_m"] / 2 - .046
            <= .027 + config["grip_length_m"]):
        raise ValueError("Handle too short for this blade and grip")
    output = args.output.resolve()
    if ((output / "axe.blend").exists() or (output / "axe.glb").exists()) and not args.overwrite:
        raise FileExistsError("Preserve existing revisions; choose a new --output")
    output.mkdir(parents=True, exist_ok=True)
    scene = bpy.data.scenes.new("Axe_Review_v002")
    bpy.context.window.scene = scene
    scene.unit_settings.system = "METRIC"
    asset = make_collection("EXPORT_Equipment", scene)
    material = make_material(config, output)
    axe = build_axe(asset, material, config)
    statistics = validate_mesh(axe, config)
    bpy.ops.object.select_all(action="DESELECT")
    axe.select_set(True)
    bpy.context.view_layer.objects.active = axe
    bpy.ops.export_scene.gltf(filepath=str(output / "axe.glb"), export_format="GLB",
                             use_selection=True, use_active_scene=True,
                             export_animations=False, export_yup=True)
    stage = make_collection("PREVIEW_ONLY", scene)
    camera = setup_preview(scene, stage, axe)
    low, high = statistics["bounds_m"]
    target = Vector(((low[0] + high[0]) / 2, 0, (low[2] + high[2]) / 2))
    views = {"side": (0, -3, 0), "front": (3, 0, 0),
             "back": (0, 3, 0), "three_quarter": (1.9, -3, .35)}
    for name, offset in views.items():
        camera.location = target + Vector(offset)
        aim(camera, target)
        if args.render:
            scene.render.filepath = str(output / ("preview_" + name + ".png"))
            bpy.ops.render.render(write_still=True)
    camera.location = target + Vector(views["three_quarter"])
    aim(camera, target)
    bpy.ops.wm.save_as_mainfile(filepath=str(output / "axe.blend"))
    manifest = {"preset": config, "statistics": statistics, "mesh_count": 1, "material_count": 1,
                "skinned": False, "runtime_applied": False,
                "origin": "grip center, inside lower leather wrap",
                "blender_axes": "handle +Z, blade +X, thickness Y",
                "gltf_axes": "handle +Y, blade +X, thickness Z",
                "source": "Tools/Blender/build_review_axe.py",
                "reference": "concept_review.png",
                "preview": "Blender render of the exported asset geometry, not generated concept art"}
    (output / "manifest.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    print("AXE_REVIEW_OK", json.dumps(statistics))


if __name__ == "__main__":
    main()
