"""Reusable sprite-inspired costume and anatomy pass, in original warrior coordinates."""
import math
import bpy
from warrior_builder import profile


def refine_sprite(m):
    removed = ('Chest_plane', 'Ankle_wrap', 'Sandal_', 'Red_cloth', 'Buckle',
               'Tattoo', 'Bracer_fur', 'Harness_clasp')
    for obj in list(m.parts):
        if obj['part_role'].startswith(removed):
            m.parts.remove(obj)
            bpy.data.objects.remove(obj, do_unlink=True)

    # Broad integrated muscle planes, no stacks of spheres.
    for side in (-1, 1):
        profile(m, 'Pectoral', [((side*.17,-.133,1.425),.12,.040),
            ((side*.18,-.148,1.47),.166,.062),
            ((side*.17,-.139,1.56),.172,.070),
            ((side*.16,-.118,1.62),.137,.040)], 'skin', 'spine', 16)
        for j in range(3):
            z=1.19+j*.077
            profile(m,'Abdominal_plane',[((side*.060,-.139,z),.048,.014),
                ((side*.060,-.155,z+.03),.060,.023),
                ((side*.060,-.146,z+.065),.051,.013)],'skin','spine',12)
        suffix='R' if side==1 else 'L'
        for z,x,r in [(1.175,.563,.119),(1.022,.600,.094)]:
            profile(m,'Bracer_fur',[((side*x,-.01,z-.014),r,.118 if z>1.1 else .094),
                ((side*x,-.01,z+.018),r,.118 if z>1.1 else .094)],'wrap','forearm.'+suffix)
            for i in range(12):
                a=i*math.tau/12
                m.segment('Fur_tuft',(side*x+r*math.cos(a),-.01+r*math.sin(a),z),
                    (side*x+r*1.08*math.cos(a),-.01+r*1.08*math.sin(a),z-.029),
                    .025,.002,.022,.003,'wrap','forearm.'+suffix)
        profile(m,'Bracer_red_band',[((side*.58,-.014,1.105),.110,.110),
            ((side*.574,-.014,1.14),.115,.114)],'cloth','forearm.'+suffix)
        profile(m,'Leather_shorts',[((side*.15,0,.81),.153,.167),
            ((side*.14,0,.94),.166,.167)],'leather','pelvis')
        profile(m,'Shorts_fur',[((side*.15,0,.803),.157,.172),
            ((side*.15,0,.825),.157,.172)],'wrap','pelvis')
    profile(m,'Waist_fur',[((0,0,1.091),.255,.159),
        ((0,0,1.116),.25,.158)],'wrap','pelvis',24)
    # Red front panel has a pointed hem, plus thickness for the side view.
    verts=[(-.14,-.187,1.05),(.14,-.187,1.05),(.103,-.215,.79),
           (0,-.22,.69),(-.11,-.215,.79)]
    mesh=bpy.data.meshes.new('Front_panel')
    mesh.from_pydata([(x*m.scale,y*m.scale,z*m.scale) for x,y,z in verts],[],[(0,1,2,3,4)])
    obj=bpy.data.objects.new('Front_panel',mesh)
    m.collection.objects.link(obj)
    m.finish(obj,'Front_panel','cloth','pelvis')
    solid=obj.modifiers.new('Cloth_thickness','SOLIDIFY');solid.thickness=.009*m.scale
    bpy.context.view_layer.objects.active=obj
    bpy.ops.object.modifier_apply(modifier=solid.name)
    # Round silver buckle facing forward.
    for i in range(16):
        a,b=i*math.tau/16,(i+1)*math.tau/16
        m.segment('Buckle_rim',(.052*math.cos(a),-.205,1.075+.052*math.sin(a)),
            (.052*math.cos(b),-.205,1.075+.052*math.sin(b)),
            .012,.012,.012,.012,'steel_edge','pelvis')
    m.box('Buckle_center',(0,-.194,1.075),(.075,.018,.075),'steel','pelvis',.025)
    for x,z in [( .125,1.505)]:
        for dx in (-.04,.04):
            m.segment('Clasp',(x+dx,-.225,z-.042),(x+dx,-.225,z+.042),.014,.014,.014,.014,'steel_edge','spine')
        for dz in (-.042,.042):
            m.segment('Clasp',(x-.04,-.225,z+dz),(x+.04,-.225,z+dz),.014,.014,.014,.014,'steel_edge','spine')
    # Tattoo arcs on the actual polygon surface: front-facing shoulder cap.
    for ring in range(3):
        radius=.042+ring*.032
        for i in range(18):
            a,b=i*math.tau/18,(i+1)*math.tau/18
            def point(t):
                x=-.42+radius*math.cos(t);z=1.56+radius*.73*math.sin(t)
                width=.151 if z<1.56 else .151-(z-1.56)*.42
                return (x,-width*math.sqrt(max(.08,1-((x+.42)/width)**2))-.006,z)
            m.segment('Tattoo',point(a),point(b),.012,.012,.007,.007,'stone','upper_arm.L')
    for z in (1.31,1.35):
        profile(m,'Red_arm_band',[((.505,0,z),.117,.114),
            ((.502,0,z+.023),.12,.118)],'cloth','upper_arm.R')
    for obj in m.parts:
        role=obj['part_role']
        if role in ('Eye_white','Pupil','Eye_socket'):
            center=sum((v.co for v in obj.data.vertices),obj.data.vertices[0].co*0)/len(obj.data.vertices)
            for v in obj.data.vertices:
                v.co.z=center.z+(v.co.z-center.z)*.55
        if role=='Harness':
            # Widen the strap across its narrow cross-section.
            for v in obj.data.vertices:
                v.co.x*=1.015
        if obj['part_role'] in ('Torso','Head','Neck','Shoulder','Upper_arm','Forearm',
                                'Thigh','Calf','Pectoral','Abdominal_plane'):
            for face in obj.data.polygons:
                face.use_smooth=True
