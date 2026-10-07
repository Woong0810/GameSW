"""Three-head-tall game humanoid; independent proportions, shared mesh/atlas tools."""
import bpy
from mathutils import Vector
from asset_common import MeshFactory, join_parts


def build_chibi(config, collection, material):
    scale = config['height_m']/1.98
    m = MeshFactory(collection, material, scale)
    b, s = m.box, m.segment
    s('Chest', (0,0,.69),(0,0,1.20), .51,.72,.32,.38,'skin','spine')
    b('Neck',(0,0,1.22),(.22,.25,.20),'skin_shadow','head',.035)
    # One broad face plane keeps the small eyes readable at game resolution.
    b('Head',(0,-.01,1.53),(.67,.51,.61),'skin','head',.075)
    for side in (-1,1):
        suffix = 'R' if side == 1 else 'L'
        b('Ear',(side*.351,-.005,1.48),(.095,.13,.19),'skin','head',.025)
        b('Eye_white',(side*.145,-.273,1.55),(.112,.018,.087),'wrap','head',.008)
        b('Eye',(side*.13,-.287,1.547),(.053,.014,.083),'eye','head',.002)
        brow = b('Brow',(side*.143,-.282,1.625),(.145,.02,.039),'hair','head',.005)
        brow.rotation_euler.y = side*-.18
        b('Boot',(side*.18,-.035,.135),(.27,.36,.27),'leather','foot.'+suffix,.033)
        b('Sole',(side*.18,-.04,.023),(.28,.38,.046),'hair','foot.'+suffix,.006)
        s('Leg',(side*.18,0,.23),(side*.18,0,.62),.22,.26,.25,.28,'skin','thigh.'+suffix)
        b('Boot_cuff',(side*.18,0,.28),(.275,.29,.075),'fur','shin.'+suffix,.019)
        s('Upper_arm',(side*.53,0,.93),(side*.42,0,1.13),.28,.32,.30,.33,'skin','upper_arm.'+suffix)
        b('Shoulder',(side*.435,0,1.14),(.32,.36,.22),'leather','upper_arm.'+suffix,.06)
        s('Forearm',(side*.60,-.01,.73),(side*.53,0,.95),.25,.27,.26,.28,'skin','forearm.'+suffix)
        b('Bracer',(side*.575,-.02,.80),(.27,.29,.19),'leather','forearm.'+suffix,.033)
        b('Bracer_fur',(side*.56,-.02,.89),(.28,.30,.060),'fur','forearm.'+suffix,.014)
        b('Fist',(side*.615,-.03,.65),(.26,.29,.23),'skin','hand.'+suffix,.045)
        b('Glove_band',(side*.615,-.165,.68),(.265,.025,.075),'leather','hand.'+suffix,.006)
    b('Nose',(0,-.283,1.48),(.066,.035,.065),'skin_light','head',.012)
    b('Mouth',(.025,-.276,1.385),(.104,.012,.018),'skin_shadow','head',0)
    b('Hair_mass',(0,.018,1.80),(.71,.55,.245),'hair','head',.045)
    b('Hair_back',(0,.24,1.61),(.64,.10,.36),'hair','head',.025)
    # Broad geometric locks; their outline matters more than individual strands.
    for i in range(7):
        x = -.30+i*.10
        s('Fringe',(x,-.245,1.79),(x+.047,-.285,1.67+(i%3)*.032),
          .15,.015,.07,.025,'hair','head')
    for i in range(7):
        x = -.30+i*.10
        s('Hair_tip',(x,.01,1.865),(x+.04,.015,1.94+(i%3)*.02),
          .13,.008,.28,.05,'hair','head')
    for side in (-1,1):
        s('Side_lock',(side*.32,.045,1.81),(side*.405,.04,1.82),.14,.008,.21,.04,'hair','head')
        b('Sideburn',(side*.306,-.206,1.58),(.055,.075,.18),'hair','head',.008)
    b('Hip_wrap',(0,0,.61),(.54,.34,.27),'leather','pelvis',.035)
    b('Belt',(0,0,.755),(.59,.40,.09),'leather','pelvis',.012)
    for side in (-1,1):
        s('Red_skirt',(side*.135,-.225,.72),(side*.145,-.24,.35),
          .235,.18,.045,.045,'cloth','pelvis')
    b('Buckle',(0,-.226,.755),(.14,.03,.125),'steel','pelvis',.025)
    b('Buckle_center',(0,-.246,.755),(.075,.013,.065),'steel_edge','pelvis',.015)
    s('Chest_strap',(.25,-.203,1.215),(-.24,-.20,.80),.135,.135,.036,.036,'leather','spine')
    b('Strap_clasp',(.12,-.23,1.10),(.115,.035,.095),'steel','spine',.012)
    # Clear chest marks instead of rounded protruding pectoral primitives.
    for side in (-1,1):
        s('Chest_line',(side*.04,-.201,1.03),(side*.235,-.201,1.05),.014,.014,.009,.009,'skin_shadow','spine')
    body = join_parts(m.parts,'Player_Body')
    skeleton = bpy.data.armatures.new('Chibi_Skeleton')
    rig = bpy.data.objects.new('Player_Rig',skeleton)
    collection.objects.link(rig)
    bpy.ops.object.select_all(action='DESELECT')
    rig.select_set(True)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode='EDIT')
    bones = [('root',(0,0,0),(0,0,.15),None),
             ('pelvis',(0,0,.53),(0,0,.78),'root'),
             ('spine',(0,0,.78),(0,0,1.20),'pelvis'),
             ('head',(0,0,1.20),(0,0,1.81),'spine')]
    for side in (-1,1):
        suffix='R' if side==1 else 'L'
        bones += [
            ('thigh.'+suffix,(side*.18,0,.60),(side*.18,0,.33),'pelvis'),
            ('shin.'+suffix,(side*.18,0,.33),(side*.18,0,.13),'thigh.'+suffix),
            ('foot.'+suffix,(side*.18,0,.13),(side*.18,-.2,.13),'shin.'+suffix),
            ('upper_arm.'+suffix,(side*.42,0,1.13),(side*.53,0,.93),'spine'),
            ('forearm.'+suffix,(side*.53,0,.93),(side*.60,-.01,.73),'upper_arm.'+suffix),
            ('hand.'+suffix,(side*.60,-.01,.73),(side*.615,-.03,.58),'forearm.'+suffix),
            ('socket.hand.'+suffix,(side*.615,-.03,.65),(side*.615,.07,.65),'hand.'+suffix)]
    for name,head,tail,parent in bones:
        bone=skeleton.edit_bones.new(name)
        bone.head,bone.tail=Vector(head)*scale,Vector(tail)*scale
        if parent:
            bone.parent=skeleton.edit_bones[parent]
        bone.use_deform=not name.startswith('socket.')
    bpy.ops.object.mode_set(mode='OBJECT')
    body.parent=rig
    body.modifiers.new('Rigid_skin','ARMATURE').object=rig
    rig.show_in_front=True
    return rig,[body]
