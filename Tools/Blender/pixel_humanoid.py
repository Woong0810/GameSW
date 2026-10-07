"""Optional illustrated barbarian silhouette, reusing the humanoid rig and atlas."""
import math
import bpy
from mathutils import Vector


def stylize(mesh, width):
    # Replace block pectorals/head/limbs with faceted volumes; preserve bone assignments.
    replacements = ('Pectoral.', 'Upper_arm.', 'Forearm.', 'Thigh.', 'Head', 'Jaw', 'Hand.')
    remove = ('Hair_cap', 'Hair_back', 'Diagonal_harness', 'Front_wrap_panel',
              'Buckle', 'Buckle_inset', 'Bracer_trim.')
    for obj in list(mesh.parts):
        name = obj['part_role']
        if name.startswith(remove):
            mesh.parts.remove(obj)
            bpy.data.objects.remove(obj, do_unlink=True)
            continue
        if name.startswith(replacements):
            corners = [obj.matrix_world @ Vector(p) for p in obj.bound_box]
            lo = Vector([min(p[i] for p in corners) for i in range(3)])
            hi = Vector([max(p[i] for p in corners) for i in range(3)])
            center, size = (lo+hi)/2, hi-lo
            tile, bone = obj['palette_tile'], obj.vertex_groups[0].name
            mesh.parts.remove(obj)
            bpy.data.objects.remove(obj, do_unlink=True)
            bpy.ops.mesh.primitive_uv_sphere_add(segments=10, ring_count=6, radius=1, location=center)
            replacement = bpy.context.object
            replacement.scale = size/2
            bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
            mesh.finish(replacement, name, tile, bone)

    # Rounded swept hair mass plus asymmetric pointed locks, not a flat block cap.
    bpy.ops.mesh.primitive_uv_sphere_add(segments=12, ring_count=6, radius=1,
                                       location=Vector((0,.035,2.12))*mesh.scale)
    hair = bpy.context.object
    hair.scale = Vector((.30,.235,.18))*mesh.scale
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    mesh.finish(hair, 'Hair_mass', 'hair', 'head')
    for i in range(13):
        angle = 2*math.pi*i/13
        start = Vector((.20*math.cos(angle), .035+.16*math.sin(angle), 2.14))
        end = start + Vector((.14*math.cos(angle)+.035, .10*math.sin(angle), .10+(i%3)*.045))
        mesh.segment('Hair_lock', start, end, .14, .002, .13, .002, 'hair', 'head')
    for i in range(5):
        mesh.segment('Fringe', (-.23+i*.10,-.14,2.15),
                     (-.18+i*.10,-.245,2.02+(i%2)*.045), .13,.005,.09,.005,'hair','head')

    # Red asymmetric leather skirt and fur edges, silver belt clasp.
    for i in range(5):
        x = (i-2)*.12*width
        mesh.segment('Skirt_panel', (x,-.217,1.02), (x+.025,-.25,.72+abs(i-2)*.035),
                     .15,.12,.045,.045,'cloth','pelvis')
    for i in range(9):
        mesh.box('Waist_fur', ((i-4)*.075*width,-.225,1.105),
                 (.087,.055,.09+(i%2)*.02),'fur','pelvis',.024)
    mesh.box('Silver_clasp', (0,-.278,1.095), (.15,.045,.145),'steel','pelvis',.045)
    mesh.box('Clasp_center', (0,-.305,1.095), (.075,.012,.08),'steel_edge','pelvis',.025)
    # Strap on the opposite shoulder, clear of the tattoo.
    mesh.segment('Chest_strap', (.32*width,-.21,1.72), (-.27*width,-.24,1.17),
                 .13,.13,.045,.045,'leather','spine')
    mesh.box('Strap_clasp', (.14*width,-.258,1.52), (.12,.03,.105),'steel','spine',.022)
    for side in (-1,1):
        suffix = 'R' if side == 1 else 'L'
        for i in range(4):
            mesh.box('Wrist_fur', (side*.65*width+(i-1.5)*.053,-.125,1.21),
                     (.066,.07,.065+(i%2)*.015),'fur','forearm.'+suffix,.018)

    # Bold tattoo spiral lies on the exposed front shoulder, assigned to the arm.
    previous = None
    for i in range(18):
        angle = i*.42
        radius = .018+i*.0045
        point = (-.49*width+math.cos(angle)*radius, -.151, 1.52+math.sin(angle)*radius)
        if previous:
            mesh.segment('Shoulder_tattoo', previous, point,.025,.025,.012,.012,'leather','upper_arm.L')
        previous = point

    # Slightly larger expressive head; move ears/eyes/hair together, not just the skull.
    pivot = Vector((0,0,1.76))*mesh.scale
    for obj in mesh.parts:
        if obj.vertex_groups and obj.vertex_groups[0].name == 'head':
            inverse = obj.matrix_world.inverted()
            for vertex in obj.data.vertices:
                point = obj.matrix_world @ vertex.co
                delta = point-pivot
                vertex.co = inverse @ (pivot + Vector((delta.x*1.15,delta.y*1.12,delta.z*1.02)))


def pixel_preview(scene, output):
    """Native Blender render, quantized colors and nearest-neighbor upscale. No AI image."""
    scene.render.resolution_x = 160
    scene.render.resolution_y = 192
    scene.render.film_transparent = True
    scene.cycles.samples = 128
    scene.cycles.use_denoising = False
    scene.cycles.filter_width = .1
    for obj in scene.objects:
        if obj.name.startswith('Preview_ground'):
            obj.hide_render = True
    scene.render.filepath = str(output/'pixel_native.png')
    bpy.ops.render.render(write_still=True)
    source = bpy.data.images.load(str(output/'pixel_native.png'), check_existing=False)
    width, height = source.size
    values = list(source.pixels)
    pixels = []
    for y in range(height):
        for x in range(width):
            index = (y*width+x)*4
            if values[index+3] > .5:
                pixels.append(tuple(round(max(0,min(1,c))*15)/15 for c in values[index:index+3])+(1,))
            else:
                edge = any(values[(ny*width+nx)*4+3]>.5
                           for nx,ny in ((x-1,y),(x+1,y),(x,y-1),(x,y+1))
                           if 0<=nx<width and 0<=ny<height)
                pixels.append((.035,.025,.03,1) if edge else (.085,.10,.13,1))
    image = bpy.data.images.new('Pixel_review_4x', width=width*4, height=height*4)
    enlarged = []
    for y in range(height*4):
        for x in range(width*4):
            enlarged.extend(pixels[(y//4)*width+x//4])
    image.pixels.foreach_set(enlarged)
    image.filepath_raw = str(output/'preview_pixel.png')
    image.file_format = 'PNG'
    image.save()
