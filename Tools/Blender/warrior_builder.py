"""Adult stylized warrior: profile-built anatomy, not scaled chibi primitives.

Local coordinates: feet at zero, height 2.20, facing -Y. Weapons stay separate.
"""
import math
import bpy
from mathutils import Vector
from asset_common import MeshFactory, join_parts


def profile(factory, name, rings, tile, bone, sides=12):
    """Rings are (center_xyz, half_width, half_depth); useful for limbs and faces."""
    vertices = []
    for center, width, depth in rings:
        for i in range(sides):
            angle = 2*math.pi*i/sides
            vertices.append((Vector(center)+Vector((math.cos(angle)*width,
                                                   math.sin(angle)*depth,0)))*factory.scale)
    faces = [tuple(reversed(range(sides)))]
    for ring in range(len(rings)-1):
        for i in range(sides):
            a=ring*sides+i
            b=ring*sides+(i+1)%sides
            faces.append((a,b,b+sides,a+sides))
    faces.append(tuple(range((len(rings)-1)*sides,len(rings)*sides)))
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(vertices,[],faces)
    mesh.update()
    obj=bpy.data.objects.new(name,mesh)
    factory.collection.objects.link(obj)
    return factory.finish(obj,name,tile,bone)


def build_warrior(config, collection, material):
    scale=config['height_m']/2.2
    m=MeshFactory(collection,material,scale)
    s,b=m.segment,m.box
    def p(name,rings,tile,bone):
        return profile(m,name,rings,tile,bone)

    p('Torso', [((0,0,.97),.245,.135),((0,0,1.13),.23,.14),
                ((0,0,1.32),.285,.17),((0,0,1.51),.38,.195),
                ((0,.015,1.65),.38,.145),((0,.015,1.73),.145,.105)],'skin','spine')
    p('Neck',[((0,.005,1.67),.12,.10),((0,.005,1.86),.105,.10)],'skin','head')
    # Shallow pectoral planes merge into the ribcage instead of spherical bulges.
    for side in (-1,1):
        p('Chest_plane',[((side*.18,-.13,1.42),.135,.035),
                         ((side*.185,-.145,1.51),.17,.041),
                         ((side*.18,-.13,1.61),.16,.025)],'skin','spine')

    # Chin narrower than cheekbones; recessed temples and sloped forehead.
    p('Head',[((0,-.015,1.79),.083,.082),((0,-.022,1.84),.132,.116),
              ((0,-.01,1.92),.153,.135),((0,0,2.015),.151,.134),
              ((0,.012,2.09),.127,.113),((0,.012,2.115),.075,.067)],'skin','head')
    for side in (-1,1):
        b('Ear',(side*.155,.003,1.935),(.041,.069,.097),'skin','head',.014)
        # Small slitted eyes. Narrow whites prevent a toy-like wide-eyed expression.
        b('Eye_socket',(side*.064,-.124,1.969),(.091,.018,.037),'skin_shadow','head',.007)
        b('Eye_white',(side*.064,-.137,1.971),(.067,.012,.022),'wrap','head',0)
        b('Pupil',(side*.053,-.145,1.971),(.027,.008,.022),'eye','head',0)
        s('Brow',(side*.021,-.14,1.996),(side*.113,-.117,2.012),
          .023,.028,.012,.012,'hair','head')
    p('Nose',[((0,-.15,1.925),.026,.021),((0,-.153,1.942),.021,.031),
              ((0,-.119,1.986),.016,.009)],'skin','head',)
    s('Mouth',(-.037,-.129,1.876),(.035,-.129,1.874),.008,.008,.008,.008,'skin_shadow','head')
    p('Hair_mass',[((0,.025,2.013),.15,.132),((0,.022,2.09),.17,.142),
                   ((0,.025,2.145),.115,.108)],'hair','head')
    for i in range(9):
        angle=i*2*math.pi/9
        start=(.12*math.cos(angle),.025+.095*math.sin(angle),2.09)
        end=(.18*math.cos(angle)+.015,.025+.13*math.sin(angle),2.14+(i%3)*.017)
        s('Hair_lock',start,end,.085,.003,.08,.003,'hair','head')
    for i in range(4):
        s('Fringe',(-.115+i*.062,-.093,2.09),(-.087+i*.06,-.147,2.015+(i%2)*.02),
          .073,.002,.044,.003,'hair','head')

    for side in (-1,1):
        suffix='R' if side==1 else 'L'
        p('Shoulder',[((side*.41,0,1.44),.103,.11),((side*.42,0,1.56),.151,.15),
                      ((side*.40,0,1.62),.13,.125),
                      ((side*.38,0,1.665),.066,.07)],'skin','upper_arm.'+suffix)
        p('Upper_arm',[((side*.53,0,1.25),.087,.087),((side*.49,0,1.38),.13,.123),
                       ((side*.42,0,1.56),.115,.12)],'skin','upper_arm.'+suffix)
        p('Forearm',[((side*.60,-.02,1.02),.08,.077),((side*.57,-.01,1.16),.107,.105),
                     ((side*.53,0,1.28),.091,.09)],'skin','forearm.'+suffix)
        p('Bracer',[((side*.60,-.02,1.02),.087,.087),((side*.568,-.01,1.15),.112,.11)],
          'leather','forearm.'+suffix)
        p('Bracer_fur',[((side*.57,-.01,1.145),.117,.115),((side*.562,-.01,1.18),.118,.116)],
          'fur','forearm.'+suffix)
        p('Hand',[((side*.615,-.034,.884),.062,.06),((side*.618,-.036,.93),.09,.079),
                 ((side*.608,-.028,1.027),.075,.074)],'skin','hand.'+suffix)
        p('Thigh',[((side*.19,0,.51),.087,.092),((side*.178,0,.72),.137,.143),
                  ((side*.16,0,.97),.137,.142)],'skin','thigh.'+suffix)
        p('Calf',[((side*.20,0,.115),.062,.069),((side*.20,.02,.31),.105,.102),
                 ((side*.19,0,.53),.086,.09)],'skin','shin.'+suffix)
        p('Ankle_wrap',[((side*.20,0,.09),.072,.075),((side*.20,0,.205),.08,.08)],'leather','shin.'+suffix)
        b('Foot',(side*.20,-.048,.052),(.175,.28,.104),'skin','foot.'+suffix,.028)
        b('Sandal_sole',(side*.20,-.05,.015),(.18,.29,.03),'leather','foot.'+suffix,.008)
        b('Sandal_strap',(side*.20,-.105,.092),(.17,.06,.024),'leather','foot.'+suffix,.005)
    p('Hip_wrap',[((0,0,.88),.27,.155),((0,0,1.07),.25,.147)],'leather','pelvis')
    p('Belt',[((0,0,1.045),.259,.16),((0,0,1.104),.25,.151)],'leather','pelvis')
    for side in (-1,1):
        # Broad cloth tabs, not trousers: leave knees and most thighs exposed.
        s('Red_cloth',(side*.11,-.169,1.044),(side*.12,-.19,.79),
          .20,.155,.031,.035,'cloth','pelvis')
    b('Buckle',(0,-.168,1.074),(.10,.026,.071),'steel','pelvis',.013)
    strap=[(.265,-.12,1.667),(.16,-.196,1.54),(.055,-.204,1.41),
           (-.075,-.171,1.26),(-.20,-.123,1.102)]
    for start,end in zip(strap,strap[1:]):
        s('Harness',start,end,.078,.078,.022,.022,'leather','spine')
    b('Harness_clasp',(.125,-.217,1.505),(.082,.027,.07),'steel','spine',.008)
    # Tribal shoulder marks fitted to the front-facing shoulder surface.
    for j in range(3):
        previous=None
        for i in range(9):
            angle=.25+i*.30
            x=-.42+math.cos(angle)*(.07+j*.026)
            z=1.55+math.sin(angle)*(.055+j*.02)
            # Elliptical shoulder profile tapers above its widest ring.
            shoulder_width=.151 if z<=1.56 else .151-(z-1.56)*.42
            depth=.15 if z<=1.56 else .15-(z-1.56)*.42
            offset=(x+.42)/shoulder_width
            point=(x,-depth*math.sqrt(max(.05,1-offset*offset))-.004,z)
            if previous:
                s('Tattoo',previous,point,.014,.014,.008,.008,'skin_shadow','upper_arm.L')
            previous=point

    if config.get('reference_sheet'):
        from reference_body import rebuild
        rebuild(m)
    if config.get('refined'):
        from warrior_refinement import refine_parts
        refine_parts(m)
    if config.get('sprite_reference'):
        from sprite_reference import refine_sprite
        refine_sprite(m)
    body=join_parts(m.parts,'Player_Body')
    if config.get('reference_sheet'):
        from reference_body import finish_mesh
        finish_mesh(body)
    rig_data=bpy.data.armatures.new('Warrior_Skeleton')
    rig=bpy.data.objects.new('Player_Rig',rig_data)
    collection.objects.link(rig)
    bpy.ops.object.select_all(action='DESELECT')
    rig.select_set(True)
    bpy.context.view_layer.objects.active=rig
    bpy.ops.object.mode_set(mode='EDIT')
    bones=[('root',(0,0,0),(0,0,.2),None),('pelvis',(0,0,.9),(0,0,1.10),'root'),
           ('spine',(0,0,1.10),(0,0,1.69),'pelvis'),('head',(0,0,1.69),(0,0,2.11),'spine')]
    for side in (-1,1):
        suf='R' if side==1 else 'L'
        bones.extend([
            ('thigh.'+suf,(side*.16,0,.96),(side*.19,0,.52),'pelvis'),
            ('shin.'+suf,(side*.19,0,.52),(side*.20,0,.12),'thigh.'+suf),
            ('foot.'+suf,(side*.20,0,.12),(side*.20,-.18,.05),'shin.'+suf),
            ('upper_arm.'+suf,(side*.40,0,1.59),(side*.53,0,1.26),'spine'),
            ('forearm.'+suf,(side*.53,0,1.26),(side*.60,-.02,1.02),'upper_arm.'+suf),
            ('hand.'+suf,(side*.60,-.02,1.02),(side*.618,-.036,.90),'forearm.'+suf),
            ('socket.hand.'+suf,(side*.618,-.036,.95),(side*.618,.064,.95),'hand.'+suf)])
    for name,head,tail,parent in bones:
        bone=rig_data.edit_bones.new(name)
        bone.head,bone.tail=Vector(head)*scale,Vector(tail)*scale
        if parent:
            bone.parent=rig_data.edit_bones[parent]
        bone.use_deform=not name.startswith('socket.')
    bpy.ops.object.mode_set(mode='OBJECT')
    if config.get('refined'):
        from warrior_refinement import refine_rig
        refine_rig(rig,scale)
    body.parent=rig
    body.modifiers.new('Rigid_skin','ARMATURE').object=rig
    rig.show_in_front=True
    return rig,[body]
