"""Reference-sheet anatomy and clothing pass, preserved for humanoid reuse."""
import math
import bpy
from mathutils import Vector
from asset_common import map_uv


def rebuild(factory):
    from warrior_builder import profile
    remove=('Bracer','Ankle_wrap','Sandal','Foot','Hand','Hip_wrap','Belt','Red_cloth',
            'Buckle','Harness','Tattoo','Chest_plane','Hair_lock','Fringe','Hair_mass')
    for obj in list(factory.parts):
        if obj['part_role'].startswith(remove):
            factory.parts.remove(obj)
            bpy.data.objects.remove(obj,do_unlink=True)

    def p(name,rings,tile,bone,sides=12):
        return profile(factory,name,rings,tile,bone,sides)

    # Shape chest and abdominal relief into the torso surface itself.
    torso=next(o for o in factory.parts if o['part_role']=='Torso')
    factory.parts.remove(torso)
    bpy.data.objects.remove(torso,do_unlink=True)
    rings=[]
    for z,w,d in [( .97,.235,.143),(1.06,.235,.147),(1.14,.239,.149),
                   (1.22,.26,.157),(1.30,.28,.165),(1.38,.31,.179),
                   (1.44,.35,.183),(1.52,.385,.19),(1.60,.375,.16),
                   (1.66,.30,.132),(1.72,.14,.102)]:
        rings.append(((0,0,z),w,d))
    torso=p('Anatomical_torso',rings,'skin','spine',24)
    for vertex in torso.data.vertices:
        q=vertex.co/factory.scale
        if q.y<0:
            front=max(0,-q.y/.19)**1.5
            chest=.058*math.exp(-((abs(q.x)-.17)/.115)**2-((q.z-1.53)/.11)**2)
            abs_bulge=sum(.030*math.exp(-((abs(q.x)-.08)/.066)**2-((q.z-z)/.044)**2)
                          for z in (1.16,1.25,1.34))
            q.y-=front*(chest+abs_bulge)
        else:
            q.y+=.023*math.exp(-((abs(q.x)-.16)/.12)**2-((q.z-1.51)/.15)**2)
        vertex.co=q*factory.scale

    for side in (-1,1):
        p('Pectoral',[((side*.165,-.151,1.418),.10,.024),
                      ((side*.169,-.17,1.455),.151,.071),
                      ((side*.168,-.163,1.54),.161,.088),
                      ((side*.165,-.112,1.63),.131,.034)],'skin','spine',10)
        for z in (1.16,1.25,1.34):
            p('Abdominal',[((side*.079,-.142,z-.04),.065,.018),
                           ((side*.080,-.169,z),.078,.039),
                           ((side*.079,-.143,z+.043),.067,.018)],'skin','spine',8)
        p('Shoulderblade',[((side*.145,.13,1.40),.075,.014),
                           ((side*.16,.158,1.51),.12,.036),
                           ((side*.17,.105,1.62),.09,.014)],'skin','spine',8)

    for side in (-1,1):
        suf='R' if side==1 else 'L'
        p('Palm',[((side*.625,-.02,.892),.068,.032),((side*.623,-.018,.953),.075,.043),
                  ((side*.606,-.018,1.035),.058,.045)],'skin','hand.'+suf,8)
        for i in range(4):
            x=side*(.574+i*.034)
            end=.807+abs(i-1)*.017
            p('Finger',[((x,-.046,end),.013,.014),((x,-.043,end+.025),.018,.018),
                        ((x,-.021,.905),.019,.021)],'skin','hand.'+suf,6)
        factory.segment('Thumb',(side*.56,-.018,.978),(side*.537,-.044,.897),
                        .043,.031,.040,.029,'skin','hand.'+suf)
        p('Bare_foot',[((side*.20,-.052,.016),.086,.13),((side*.20,-.06,.059),.091,.135),
                        ((side*.20,-.015,.113),.06,.071),((side*.20,0,.15),.061,.068)],'skin','foot.'+suf)
        for i in range(5):
            x=side*(.132+i*.032)
            factory.box('Toe',(x,-.178+(i*.009),.033),(.036-i*.002,.082-i*.009,.054-i*.004),
                        'skin','foot.'+suf,.013)

    # Cloth is a separate surface, with shaped front/back hems and broad folded ridges.
    vertices=[]
    n=24
    for row in range(4):
        t=row/3
        for i in range(n):
            a=2*math.pi*i/n
            front=abs(math.sin(a))
            bottom=.93-.25*front**3
            z=1.085*(1-t)+bottom*t
            fold=.012*math.cos(a*8)*math.sin(t*math.pi/2)
            vertices.append(Vector(((.26+.026*t+fold)*math.cos(a),
                                    (.169+.04*t+fold)*math.sin(a),z))*factory.scale)
    faces=[(r*n+i,r*n+(i+1)%n,(r+1)*n+(i+1)%n,(r+1)*n+i) for r in range(3) for i in range(n)]
    data=bpy.data.meshes.new('Wrapped_cloth')
    data.from_pydata(vertices,[],faces)
    data.update()
    cloth=bpy.data.objects.new('Wrapped_cloth',data)
    factory.collection.objects.link(cloth)
    factory.finish(cloth,'Wrapped_cloth','cloth','pelvis')
    for z in (1.051,1.079,1.105):
        p('Waist_fold',[((0,0,z-.013),.263,.174),((0,0,z+.013),.258,.169)],'cloth','pelvis',24)

    # Short swept hair with broad roots, layered pointed ends.
    p('Hair_cap',[((0,.026,2.01),.153,.135),((0,.025,2.09),.17,.146),
                  ((-.02,.025,2.143),.125,.11)],'hair','head',12)
    for row in range(3):
        for i in range(7):
            a=2*math.pi*i/7+.25*row
            x=.12*math.cos(a)
            y=.028+.104*math.sin(a)
            z=2.055+row*.033
            end=(x+.04+.043*math.cos(a),y+.036*math.sin(a),z+.054)
            factory.segment('Hair_lock',(x,y,z),end,.078,.002,.075,.002,'hair','head')
    for i in range(5):
        x=-.125+i*.055
        factory.segment('Fringe',(x,-.091,2.09),(x+.03,-.15,2.011+(i%2)*.02),
                        .067,.002,.043,.003,'hair','head')

    # Use actual skin polygon faces for tattoo patches. No floating tube geometry.
    tattoo_targets={'Shoulder','Upper_arm','Forearm'}
    for obj in list(factory.parts):
        role=obj['part_role']
        if role not in tattoo_targets:
            continue
        coords=[v.co/factory.scale for v in obj.data.vertices]
        left=sum(v.x for v in coords)/len(coords)<0
        patches=[]
        points=[]
        for face in obj.data.polygons:
            if len(face.vertices)!=4:
                continue
            local=[coords[i] for i in face.vertices]
            # Subdivide only the ink sampling mesh, not the underlying body.
            for u0 in range(4):
                for v0 in range(8):
                    def at(u,v):
                        return local[0]*(1-u)*(1-v)+local[1]*u*(1-v)+local[2]*u*v+local[3]*(1-u)*v
                    c=at((u0+.5)/4,(v0+.5)/8)
                    ink=False
                    if left and role=='Shoulder':
                        r=math.sqrt(((c.z-1.655)/.24)**2+(c.y/.19)**2)
                        ink=(.25<r<.40 or .56<r<.70 or .87<r<1.02)
                    elif left:
                        angle=math.atan2(c.y, c.x-(-.49 if role=='Upper_arm' else -.57))
                        ink=(role=='Upper_arm' and 1.405<c.z<1.455) or (abs(math.sin(angle*2+c.z*16))<.37)
                    else:
                        ink=role=='Upper_arm' and (1.386<c.z<1.411 or 1.447<c.z<1.472)
                    if ink:
                        base=len(points)
                        points.extend([(at(u,v)*factory.scale+face.normal*.0007*factory.scale)
                                       for u,v in ((u0/4,v0/8),((u0+1)/4,v0/8),((u0+1)/4,(v0+1)/8),(u0/4,(v0+1)/8))])
                        patches.append((base,base+1,base+2,base+3))
        if patches:
            mesh=bpy.data.meshes.new('Skin_ink')
            mesh.from_pydata(points,[],patches)
            mesh.update()
            ink=bpy.data.objects.new('Skin_ink',mesh)
            factory.collection.objects.link(ink)
            factory.finish(ink,'Skin_ink','stone' if left else 'cloth',obj.vertex_groups[0].name)
    for obj in factory.parts:
        if obj['palette_tile']=='skin' or obj['part_role']=='Hair_cap':
            for face in obj.data.polygons:
                face.use_smooth=len(face.vertices)==4


def finish_mesh(body):
    # Remove coincident vertices generated along ink patch boundaries.
    bpy.ops.object.select_all(action='DESELECT')
    body.select_set(True)
    bpy.context.view_layer.objects.active=body
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.mesh.remove_doubles(threshold=.00001)
    bpy.ops.object.mode_set(mode='OBJECT')
