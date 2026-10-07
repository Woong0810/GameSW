"""Shared normalized humanoid rig: +Y up, +Z forward; reusable for compact bodies."""
import numpy as np

BONES = [
    ('root', -1, (0, .38, 0)),
    ('thigh.L', 0, (.105, .34, 0)), ('shin.L', 1, (.12, .17, .015)),
    ('thigh.R', 0, (-.105, .34, 0)), ('shin.R', 3, (-.12, .17, .015)),
    ('upper_arm.L', 0, (.19, .625, 0)), ('forearm.L', 5, (.265, .475, .015)),
    ('upper_arm.R', 0, (-.19, .625, 0)), ('forearm.R', 7, (-.265, .475, .015)),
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
    ids = np.argsort(-result,axis=1)[:,:4]
    values = np.take_along_axis(result,ids,axis=1)
    values /= values.sum(1)[:,None]
    return ids, values

def pose(phase, blend=1., running=0.):
    a=np.zeros(9)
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
    return matrices
