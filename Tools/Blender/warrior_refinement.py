"""v005 proportion and silhouette pass. Shared warp keeps mesh and rest bones aligned."""
import math
import bpy
from mathutils import Vector
from asset_common import map_uv


def warp(point, scale):
    p = Vector(point)/scale
    blend = max(0,min(1,(p.z-1.73)/.10))
    width = .93+(1.13-.93)*blend
    p.x *= width
    p.y *= .95+.12*blend
    p.z = p.z*.84 if p.z<1.79 else 1.79*.84+(p.z-1.79)*1.16
    # The new tallest lock is 2.19 before the warp. Normalize to configured height.
    return p*(2.2/(1.79*.84+.40*1.16))*scale


def refine_parts(factory):
    for obj in list(factory.parts):
        role=obj['part_role']
        if role.startswith(('Chest_plane','Hair_mass','Hair_lock','Fringe')):
            factory.parts.remove(obj)
            bpy.data.objects.remove(obj,do_unlink=True)

    # Broad layered locks, avoiding the radial crown of pointed spikes.
    from warrior_builder import profile
    profile(factory,'Hair_mass',[
        ((0,.034,1.993),.153,.132),((-.012,.02,2.08),.174,.143),
        ((-.015,.025,2.137),.132,.104),((-.035,.033,2.15),.065,.048)],'hair','head')

    def lock(name, base, tip, width, depth):
        # Triangular side silhouette, with a raised ridge on its front surface.
        x,y,z=base
        points=[(x-width/2,y,z),(x+width/2,y,z),tip,
                (x,y-depth,z+.014),(x,y+depth*.3,z)]
        faces=[(0,3,2),(3,1,2),(0,4,1,3),(0,2,4),(4,2,1)]
        data=bpy.data.meshes.new(name)
        data.from_pydata([Vector(p)*factory.scale for p in points],[],faces)
        data.update()
        obj=bpy.data.objects.new(name,data)
        factory.collection.objects.link(obj)
        factory.finish(obj,name,'hair','head')

    for i,(base,tip,w,d) in enumerate([
        ((-.095,.025,2.125),(-.14,.012,2.19),.13,.075),
        ((-.015,.035,2.13),(.04,.025,2.18),.15,.08),
        ((.07,.01,2.11),(.18,-.015,2.15),.14,.08),
        ((.12,.025,2.065),(.21,.018,2.065),.09,.085),
        ((-.14,.035,2.058),(-.185,.038,2.044),.08,.07),
        ((-.098,-.10,2.085),(-.145,-.144,2.015),.10,.028),
        ((-.022,-.115,2.085),(-.079,-.152,2.025),.115,.03),
        ((.055,-.114,2.082),(.012,-.155,2.035),.10,.024),
        ((.115,-.09,2.06),(.125,-.12,1.995),.085,.025),
    ]):
        lock('Swept_lock_'+str(i),base,tip,w,d)

    # Broad, restrained anatomical contour marks on the chest's front surface.
    torso=[(.97,.245,.135),(1.13,.23,.14),(1.32,.285,.17),
           (1.51,.38,.195),(1.65,.38,.145)]
    def chest_point(x,z):
        for (za,wa,da),(zb,wb,db) in zip(torso,torso[1:]):
            if za<=z<=zb:
                t=(z-za)/(zb-za)
                width,depth=wa+(wb-wa)*t,da+(db-da)*t
                # Match the twelve-sided front ring by linear interpolation along x.
                ring=[(width*math.cos(i*math.pi/6),depth*math.sin(i*math.pi/6)) for i in range(6,13)]
                for (xa,ya),(xb,yb) in zip(ring,ring[1:]):
                    if xa<=x<=xb:
                        y=ya+(yb-ya)*(x-xa)/max(.00001,xb-xa)
                        return (x,y-.004,z)
        return (x,-.17,z)
    for side in (-1,1):
        points=[chest_point(side*x,z) for x,z in ((.04,1.425),(.11,1.414),(.20,1.435),(.29,1.47))]
        for a,b in zip(points,points[1:]):
            factory.segment('Chest_contour',a,b,.011,.011,.007,.007,'skin_shadow','spine')
        points=[chest_point(side*x,z) for x,z in ((.055,1.606),(.13,1.59),(.22,1.61))]
        for a,b in zip(points,points[1:]):
            factory.segment('Clavicle',a,b,.009,.009,.007,.007,'skin_shadow','spine')

    for obj in factory.parts:
        inv=obj.matrix_world.inverted()
        for vertex in obj.data.vertices:
            vertex.co=inv @ warp(obj.matrix_world @ vertex.co,factory.scale)
        # Smooth the large anatomical surfaces, keeping hair and equipment planes crisp.
        if obj['part_role'] in ('Torso','Neck','Head','Shoulder','Upper_arm','Forearm',
                               'Thigh','Calf','Hand','Hair_mass'):
            for polygon in obj.data.polygons:
                polygon.use_smooth=len(polygon.vertices)==4
        obj.data.update()


def refine_rig(rig, scale):
    bpy.context.view_layer.objects.active=rig
    bpy.ops.object.mode_set(mode='EDIT')
    for bone in rig.data.edit_bones:
        head,tail=warp(bone.head,scale),warp(bone.tail,scale)
        bone.head,bone.tail=head,tail
    bpy.ops.object.mode_set(mode='OBJECT')
