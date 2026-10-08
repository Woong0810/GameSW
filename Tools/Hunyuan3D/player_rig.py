"""Shared normalized humanoid rig: +Y up, +Z forward; reusable for compact bodies."""
import numpy as np

BONES = [
    ('root', -1, (0, .38, 0)),
    ('thigh.L', 0, (.105, .34, 0)), ('shin.L', 1, (.12, .17, .015)),
    ('thigh.R', 0, (-.105, .34, 0)), ('shin.R', 3, (-.12, .17, .015)),
    ('upper_arm.L', 0, (.19, .625, 0)), ('forearm.L', 5, (.265, .475, .015)),
    ('upper_arm.R', 0, (-.19, .625, 0)), ('forearm.R', 7, (-.265, .475, .015)),
    ('foot.L', 2, (.12, .055, .025)), ('foot.R', 4, (-.12, .055, .025)),
]

def smooth(a, b, x):
    t = np.clip((x-a)/(b-a), 0, 1)
    return t*t*(3-2*t)

def weights(positions):
    result = np.zeros((len(positions), len(BONES)))
    for i, (x,y,z) in enumerate(positions):
        w = result[i]; w[0] = 1
        # The arm/torso gap is only clear below the deltoid: feather the shoulder.
        arm = smooth(.155, .22, abs(x)) * (1-smooth(.60,.68,y)) * smooth(.28,.32,y)
        if arm > 0:
            upper = 5 if x > 0 else 7
            forearm = 1-smooth(.445,.505,y)
            w[0] -= arm; w[upper] = arm*(1-forearm); w[upper+1] = arm*forearm
        leg = (1-arm)*(1-smooth(.28,.365,y))
        # Keep central hanging cloth attached to the pelvis above the boot line.
        leg *= smooth(.025,.085,abs(x)) if y > .20 else 1
        thigh = 1 if x > 0 else 3
        shin = 1-smooth(.145,.205,y)
        w[0] -= leg; w[thigh] += leg*(1-shin); w[thigh+1] += leg*shin
        # Split rigid boots from shins so a bent knee cannot stretch the ankle.
        foot = 9 if x > 0 else 10
        foot_weight = w[thigh+1]*(1-smooth(.10,.145,y))
        w[thigh+1] -= foot_weight
        w[foot] += foot_weight
    ids = np.argsort(-result,axis=1)[:,:4]
    values = np.take_along_axis(result,ids,axis=1)
    values /= values.sum(1)[:,None]
    return ids, values

def pose(phase, blend=1., running=0.):
    a=np.zeros(len(BONES))
    for sign,thigh,arm in [(1,1,7),(-1,3,5)]:
        wave=np.sin(phase)*sign
        a[thigh]=wave*(.32+.12*running)*blend
        a[thigh+1]=-max(0.,wave)*(.48+.2*running)*blend
        a[arm]=wave*(.22+.12*running)*blend
        a[arm+1]=(.08+max(0.,-wave)*.14)*blend
    matrices=[]
    for i,(_,parent,pivot) in enumerate(BONES):
        c,s=np.cos(a[i]),np.sin(a[i]); m=np.eye(4)
        m[:3,:3]=[[1,0,0],[0,c,-s],[0,s,c]]
        p=np.array(pivot); m[:3,3]=p-m[:3,:3]@p
        if i==0: m[1,3]+=.01*blend
        matrices.append(m if parent<0 else matrices[parent]@m)
    return np.array(matrices)


# Authored in-place walk: distance travelled by a unit-height body per cycle.
WALK_DISTANCE = .36


def planted_walk(phase):
    """Bake targets offline; boots remain level and travel linearly during stance.

    This compact nine-bone rig uses translated shins, not a full foot/IK rig.
    Boot vertices stay rigid; the knee weights absorb the small displacement.
    """
    matrices = pose(phase)
    matrices[0] = np.eye(4)
    for offset, thigh in [(0., 1), (.5, 3)]:
        t = (phase / (2*np.pi) + offset) % 1
        if t < .5:
            z = WALK_DISTANCE * (.25-t)
            lift = 0.
        else:
            u = (t-.5)*2
            z = WALK_DISTANCE * (-.25 + .5*(u*u*(3-2*u)))
            lift = .035 * np.sin(np.pi*u)**2
        angle = np.arctan2(-z, .34)
        c, s = np.cos(angle), np.sin(angle)
        m = np.eye(4)
        m[:3,:3] = [[1,0,0],[0,c,-s],[0,s,c]]
        pivot = np.array(BONES[thigh][2])
        m[:3,3] = pivot-m[:3,:3]@pivot
        matrices[thigh] = m
        matrices[thigh+1] = np.eye(4)
        matrices[thigh+1,:3,3] = [0,lift,z]
    # Remove the old whole-body lift from the upper limbs as well.
    for j in [5,6,7,8]:
        matrices[j,1,3] -= .01
    matrices[9] = matrices[2]
    matrices[10] = matrices[4]
    return matrices


LOCOMOTION = {
    'Walk': {'distance': .36, 'duration': 1., 'stance': .50, 'lift': .035},
    'Run': {'distance': .72, 'duration': .55, 'stance': .30, 'lift': .09},
}


def locomotion_pose(phase, clip):
    """Offline fixed-length leg IK; phase zero is left foot touchdown.

    Foot targets are solved using the actual hip/knee/ankle rest lengths.
    Boots have separate bones; no limb scale or disconnected shin translation.
    """
    # Keep the user-preferred v003 walk exactly; Run remains independently authored.
    if clip == 'Walk':
        return planted_walk(phase)
    settings = LOCOMOTION[clip]
    distance, stance = settings['distance'], settings['stance']

    def rotation(angle, pivot, translation=(0, 0, 0)):
        c, s = np.cos(angle), np.sin(angle)
        m = np.eye(4)
        m[:3, :3] = [[1, 0, 0], [0, c, -s], [0, s, c]]
        p = np.asarray(pivot)
        m[:3, 3] = p-m[:3, :3]@p+translation
        return m

    matrices = np.tile(np.eye(4), (len(BONES), 1, 1))
    # Forward lean is authored into the run, not added as a renderer offset.
    matrices[0] = rotation(.20, BONES[0][2], (0, -.055, 0))
    for offset, thigh, arm, foot in [(0., 1, 7, 9), (.5, 3, 5, 10)]:
        t = (phase/(2*np.pi)+offset) % 1
        extent = distance*stance*.5
        if t <= stance:
            z = extent-distance*t
            lift = 0.
        else:
            u = (t-stance)/(1-stance)
            # Cubic Hermite with equal negative endpoint tangents.
            z = (-extent*(2*u**3-3*u*u+1) + extent*(-2*u**3+3*u*u)
                 - distance*(1-stance)*(2*u**3-3*u*u+u))
            lift = settings['lift']*np.sin(np.pi*u)**2
        rest_hip = np.asarray(BONES[thigh][2])
        rest_knee = np.asarray(BONES[thigh+1][2])
        rest_ankle = np.asarray(BONES[foot][2])
        hip = (matrices[0]@np.append(rest_hip,1))[:3]
        ankle = rest_ankle + [0,lift,z]
        upper = np.linalg.norm((rest_knee-rest_hip)[1:])
        lower = np.linalg.norm((rest_ankle-rest_knee)[1:])
        delta = (ankle-hip)[1:]
        reach = np.linalg.norm(delta)
        # Fail authoring rather than stretching a leg to satisfy an invalid stride.
        assert abs(upper-lower)+1e-5 < reach < upper+lower-1e-5, (t, reach, upper+lower)
        direction = delta/reach
        along = (upper*upper-lower*lower+reach*reach)/(2*reach)
        bend = np.sqrt(max(0, upper*upper-along*along))
        knee = rest_knee.copy()
        knee[1:] = hip[1:]+direction*along+np.array([direction[1],-direction[0]])*bend

        def align(rest_start, rest_end, start, end):
            source, target = (rest_end-rest_start)[1:], (end-start)[1:]
            angle = np.arctan2(source[0]*target[1]-source[1]*target[0], np.dot(source,target))
            return rotation(angle, rest_start, start-rest_start)

        matrices[thigh] = align(rest_hip,rest_knee,hip,knee)
        matrices[thigh+1] = align(rest_knee,rest_ankle,knee,ankle)
        matrices[foot] = rotation(0, rest_ankle, ankle-rest_ankle)
        # Opposite arm follows the leading leg; run keeps elbows more bent.
        swing = z/(distance*.5) * .62
        matrices[arm] = matrices[0] @ rotation(swing, BONES[arm][2])
        matrices[arm+1] = matrices[arm] @ rotation(
            -.65, BONES[arm+1][2])
    return matrices
