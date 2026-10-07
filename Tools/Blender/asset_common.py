"""Reusable mesh, palette-texture and preview helpers. Run inside Blender Python."""
import math
import random
from pathlib import Path

import bpy
from mathutils import Vector


TILES = ["skin", "skin_light", "skin_shadow", "hair", "leather", "fur",
         "wood", "steel", "steel_edge", "cloth", "eye", "gold", "mouth", "wrap", "stone", "empty"]


def make_collection(name, scene):
    collection = bpy.data.collections.new(name)
    scene.collection.children.link(collection)
    return collection


def move_to_collection(obj, collection):
    for previous in list(obj.users_collection):
        previous.objects.unlink(obj)
    collection.objects.link(obj)


def make_atlas(palette, output, seed=17, flat=False):
    """128x128 atlas, 16 padded 32px tiles. One shared material per humanoid."""
    size, tile_size = 128, 32
    image = bpy.data.images.new("Humanoid_PixelAtlas", width=size, height=size, alpha=True)
    pixels = [0.0] * (size * size * 4)
    rng = random.Random(seed)
    for index, tile in enumerate(TILES):
        base = palette[tile]
        for y in range(tile_size):
            for x in range(tile_size):
                # Block clusters, not filtered noise. Keep color changes restrained.
                value = rng.choice([0, 0, 0, 0, -1, 1])
                if tile in ("eye", "mouth", "empty"):
                    value = 0
                elif tile == "wood":
                    value = -1 if x % 7 == 0 or (x % 7 == 1 and y % 11 < 5) else 0
                elif tile == "fur":
                    value = -1 if (x // 2 + y // 3) % 5 == 0 else value
                elif tile == "leather":
                    value = -1 if y % 11 == 0 else value
                elif tile in ("steel", "steel_edge"):
                    value = 1 if (x + y) % 13 < 2 else 0
                # Two-pixel gutters protect nearest-filtered UV island borders.
                if min(x, y, 31-x, 31-y) < 2:
                    value = 0
                if flat:
                    value = 0
                px = (index % 4) * tile_size + x
                py = (index // 4) * tile_size + y
                offset = (py * size + px) * 4
                for channel in range(3):
                    c = max(0, min(255, base[channel] + value * 8)) / 255
                    pixels[offset + channel] = c
                pixels[offset + 3] = 1
    image.pixels.foreach_set(pixels)
    image.filepath_raw = str(Path(output) / "player_pixel_atlas.png")
    image.file_format = "PNG"
    image.save()
    image.pack()
    material = bpy.data.materials.new("Humanoid_Pixel_128")
    material.use_nodes = True
    shader = next((n for n in material.node_tree.nodes if n.type == 'BSDF_PRINCIPLED'), None)
    if shader is None:
        shader = material.node_tree.nodes.new("ShaderNodeBsdfPrincipled")
    output_node = next((n for n in material.node_tree.nodes if n.type == 'OUTPUT_MATERIAL'), None)
    if output_node is None:
        output_node = material.node_tree.nodes.new("ShaderNodeOutputMaterial")
    material.node_tree.links.new(shader.outputs['BSDF'], output_node.inputs['Surface'])
    shader.inputs["Roughness"].default_value = 0.9
    shader.inputs["Metallic"].default_value = 0
    texture = material.node_tree.nodes.new("ShaderNodeTexImage")
    texture.image = image
    texture.interpolation = "Closest"
    material.node_tree.links.new(texture.outputs["Color"], shader.inputs["Base Color"])
    return material, image


def map_uv(obj, tile):
    """Per-face planar UV islands, bounded within an atlas tile with gutters."""
    uv = obj.data.uv_layers.new(name="PixelUV")
    index = TILES.index(tile)
    for face in obj.data.polygons:
        normal = face.normal
        dominant = max(range(3), key=lambda i: abs(normal[i]))
        axes = [i for i in range(3) if i != dominant]
        coordinates = [obj.data.vertices[obj.data.loops[i].vertex_index].co for i in face.loop_indices]
        lows = [min(p[a] for p in coordinates) for a in axes]
        highs = [max(p[a] for p in coordinates) for a in axes]
        for loop, position in zip(face.loop_indices, coordinates):
            values = [(position[a] - low) / max(0.0001, high - low)
                      for a, low, high in zip(axes, lows, highs)]
            uv.data[loop].uv = (((index % 4) * 32 + 2.5 + values[0] * 27) / 128,
                                ((index // 4) * 32 + 2.5 + values[1] * 27) / 128)


class MeshFactory:
    def __init__(self, collection, material, scale=1):
        self.collection, self.material, self.scale = collection, material, scale
        self.parts = []

    def finish(self, obj, name, tile, bone):
        obj.name = name
        move_to_collection(obj, self.collection)
        obj.data.materials.clear()
        obj.data.materials.append(self.material)
        obj.data.update()
        map_uv(obj, tile)
        if bone:
            obj.vertex_groups.new(name=bone).add(list(range(len(obj.data.vertices))), 1, "REPLACE")
        obj["part_role"] = name
        obj["palette_tile"] = tile
        self.parts.append(obj)
        return obj

    def box(self, name, center, size, tile, bone, bevel=0.02):
        bpy.ops.mesh.primitive_cube_add(size=1, location=Vector(center) * self.scale)
        obj = bpy.context.object
        obj.scale = Vector(size) * self.scale
        bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
        if bevel:
            modifier = obj.modifiers.new("Single_segment_bevel", "BEVEL")
            modifier.width = bevel * self.scale
            modifier.segments = 1
            bpy.ops.object.modifier_apply(modifier=modifier.name)
        return self.finish(obj, name, tile, bone)

    def segment(self, name, start, end, width_bottom, width_top, depth_bottom, depth_top, tile, bone):
        """Octagonal tapered prism: inexpensive faceted anatomy, reusable for beams/props."""
        start, end = Vector(start), Vector(end)
        direction = end - start
        rotation = direction.to_track_quat("Z", "Y")
        ring = [(-.32, -.5), (.32, -.5), (.5, -.32), (.5, .32),
                (.32, .5), (-.32, .5), (-.5, .32), (-.5, -.32)]
        vertices = []
        for z, width, depth in ((0, width_bottom, depth_bottom), (direction.length, width_top, depth_top)):
            vertices.extend([(start + rotation @ Vector((x*width, y*depth, z))) * self.scale for x, y in ring])
        faces = [tuple(reversed(range(8))), tuple(range(8, 16))]
        faces.extend([(i, (i+1)%8, (i+1)%8+8, i+8) for i in range(8)])
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(vertices, [], faces)
        mesh.update()
        obj = bpy.data.objects.new(name, mesh)
        self.collection.objects.link(obj)
        return self.finish(obj, name, tile, bone)


def join_parts(parts, name):
    bpy.ops.object.select_all(action="DESELECT")
    for part in parts:
        part.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    obj = bpy.context.object
    obj.name = name
    # Origin at feet. Retain the rigid weights and UV islands across every part.
    bpy.context.scene.cursor.location = (0, 0, 0)
    bpy.ops.object.origin_set(type="ORIGIN_CURSOR")
    return obj


def aim(obj, target):
    obj.rotation_euler = (Vector(target) - obj.location).to_track_quat("-Z", "Y").to_euler()


def preview_setup(scene, collection, height):
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 32
    scene.cycles.use_denoising = True
    scene.render.resolution_x = scene.render.resolution_y = 640
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.view_settings.view_transform = "Standard"
    scene.world = bpy.data.worlds.new("Preview_World")
    scene.world.use_nodes = True
    nodes = scene.world.node_tree.nodes
    background = next((n for n in nodes if n.type == 'BACKGROUND'), None)
    if background is None:
        background = nodes.new('ShaderNodeBackground')
    world_output = next((n for n in nodes if n.type == 'OUTPUT_WORLD'), None)
    if world_output is None:
        world_output = nodes.new('ShaderNodeOutputWorld')
    scene.world.node_tree.links.new(background.outputs[0], world_output.inputs['Surface'])
    background.inputs[0].default_value = (.095, .12, .16, 1)
    background.inputs[1].default_value = .5
    for name, position, power, size, color in [
        ("Key", (-3, -4, 6), 650, 4, (1, .87, .73)),
        ("Fill", (4, -1, 3), 400, 4, (.63, .77, 1)),
        ("Rim", (1, 4, 5), 700, 3, (1, .78, .5))]:
        light = bpy.data.lights.new(name, "AREA")
        light.energy, light.shape, light.size, light.color = power, "DISK", size, color
        obj = bpy.data.objects.new(name, light)
        collection.objects.link(obj)
        obj.location = position
        aim(obj, (0, 0, height*.5))
    camera = bpy.data.objects.new("Preview_Camera", bpy.data.cameras.new("Orthographic"))
    collection.objects.link(camera)
    camera.data.type = "ORTHO"
    camera.data.ortho_scale = height * 1.7
    scene.camera = camera
    bpy.ops.mesh.primitive_plane_add(size=200)
    ground = bpy.context.object
    ground.name = "Preview_ground_NOT_EXPORTED"
    ground.location.z = -.025
    move_to_collection(ground, collection)
    material = bpy.data.materials.new("Preview_slate")
    material.diffuse_color = (.055, .075, .10, 1)
    material.use_nodes = True
    shader = material.node_tree.nodes.new('ShaderNodeBsdfPrincipled')
    shader.inputs['Base Color'].default_value = (.055, .075, .10, 1)
    shader.inputs['Roughness'].default_value = 1
    output = material.node_tree.nodes.new('ShaderNodeOutputMaterial')
    material.node_tree.links.new(shader.outputs['BSDF'], output.inputs['Surface'])
    ground.data.materials.append(material)
    return camera
