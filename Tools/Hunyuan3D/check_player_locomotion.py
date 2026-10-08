"""Validate compiled clips against the actual skin, without building the game."""
from pathlib import Path
import json
import struct
import subprocess
import numpy as np
from scipy.spatial.transform import Rotation
from player_rig import LOCOMOTION, BONES

root = Path(__file__).resolve().parents[2]
mesh = (root/'SimpleGame/Assets/Characters/player.mesh').read_bytes()
_, n, w, h, bones = struct.unpack_from('<4sIIII', mesh)
vertices = np.frombuffer(mesh, '<f4', offset=20+16*bones, count=n*17).reshape(n,17)
ids = vertices[:,9:13].astype(int)
weights = vertices[:,13:17]
assert np.allclose(weights.sum(1), 1) and np.all((ids>=0)&(ids<bones))
points = np.column_stack((vertices[:,:3], np.ones(n)))


def matrices(keys):
    result = np.tile(np.eye(4), (len(keys),1,1))
    result[:,:3,:3] = Rotation.from_quat(keys[:,3:]).as_matrix()
    result[:,:3,3] = keys[:,:3]
    return result


def deform(keys):
    m = matrices(keys)
    return sum(np.einsum('nij,nj->ni',m[ids[:,k]],points)*weights[:,k,None]
               for k in range(4))[:,:3]


def mix(a, b, t):
    result = a*(1-t)+b*t
    sign = np.where(np.sum(a[:,3:]*b[:,3:],axis=1)<0, -1, 1)
    result[:,3:] = a[:,3:]*(1-t)+b[:,3:]*sign[:,None]*t
    result[:,3:] /= np.linalg.norm(result[:,3:],axis=1)[:,None]
    return result


def sample(keys, phase):
    frame = (phase % 1)*(len(keys)-1)
    index = min(int(frame), len(keys)-2)
    return mix(keys[index], keys[index+1], frame-index)


clips = {}
reports = {}
for clip, settings in LOCOMOTION.items():
    data = (root/f'SimpleGame/Assets/Characters/player.{clip.lower()}').read_bytes()
    magic, b, count, duration, distance = struct.unpack_from('<4sIIff', data)
    assert magic == b'PAN1' and b == bones and count >= 2
    assert len(data) == 20+16*b+count*b*28
    assert mesh[20:20+16*b] == data[20:20+16*b]
    assert abs(distance-settings['distance']) < 1e-5
    assert abs(duration-settings['duration']) < 1e-5
    keys = np.frombuffer(data, '<f4', offset=20+16*b).reshape(count,b,7)
    assert np.isfinite(keys).all()
    assert np.allclose(np.linalg.norm(keys[:,:,3:],axis=2),1,atol=1e-5)
    assert np.allclose(matrices(keys[0]),matrices(keys[-1]),atol=1e-5)
    lowest = min(float(deform(key)[:,1].min()) for key in keys)
    assert lowest >= -1e-4, (clip, lowest)
    drift = 0.
    for sign, offset in [(1,0),(-1,.5)]:
        sole = (vertices[:,0]*sign>.03)&(vertices[:,1]<.02)
        assert sole.any()
        ground = []
        # Stay one sample inside contact transitions where baking smooths motion.
        for phase in np.linspace(offset+.04, offset+settings['stance']-.04, 12):
            posed = deform(sample(keys, phase))[sole]
            posed[:,2] += phase*distance
            ground.append(posed)
        drift = max(drift, float(np.abs(np.asarray(ground)-ground[0]).max()))
    assert drift < 1e-4, (clip, drift)
    reports[clip] = dict(samples=count, duration=duration, distance=distance,
                        lowest_vertex=lowest, stance_drift=drift, bytes=len(data))
    clips[clip] = keys

# The run must differ geometrically, not just by playback rate.
walk, run = clips['Walk'], clips['Run']
assert np.linalg.norm(deform(sample(walk,.25))-deform(sample(run,.25)),axis=1).max() > .08
for phase in np.linspace(0,1,25):
    for blend in [0,.25,.5,.75,1]:
        keys = mix(sample(walk,phase),sample(run,phase),blend)
        posed = deform(keys)
        assert np.isfinite(posed).all() and posed[:,1].min() > -1e-4
        assert np.allclose(np.linalg.det(matrices(keys)[:,:3,:3]),1,atol=1e-5)

# Check physical joint continuity and fixed segment lengths over the entire run,
# including between exported samples. Rigid transforms alone did not catch the
# old disconnected-shin bug.
joint_gap = 0.
length_error = 0.
for phase in np.linspace(0,1,241):
    pose = matrices(sample(run,phase))
    for thigh, foot in [(1,9),(3,10)]:
        hip, knee, ankle = [np.append(BONES[j][2],1) for j in [thigh,thigh+1,foot]]
        for parent, child, pivot in [(0,thigh,hip),(thigh,thigh+1,knee),(thigh+1,foot,ankle)]:
            joint_gap = max(joint_gap,float(np.linalg.norm((pose[parent]@pivot-pose[child]@pivot)[:3])))
        h,k,a = [(pose[j]@p)[:3] for j,p in [(thigh,hip),(thigh+1,knee),(foot,ankle)]]
        length_error = max(length_error,abs(np.linalg.norm(k-h)-np.linalg.norm(knee[:3]-hip[:3])),
                           abs(np.linalg.norm(a-k)-np.linalg.norm(ankle[:3]-knee[:3])))
assert joint_gap < .0015, joint_gap
assert length_error < .0015, length_error

# The previously approved walk must deform identically despite added foot bones.
baseline = 'd598887'
old_mesh = subprocess.check_output(['git','show',f'{baseline}:SimpleGame/Assets/Characters/player.mesh'],cwd=root)
old_clip = subprocess.check_output(['git','show',f'{baseline}:SimpleGame/Assets/Characters/player.walk'],cwd=root)
_,on,_,_,ob = struct.unpack_from('<4sIIII',old_mesh)
old_v = np.frombuffer(old_mesh,'<f4',offset=20+16*ob,count=on*17).reshape(on,17)
_,cb,cn,_,_ = struct.unpack_from('<4sIIff',old_clip)
old_keys = np.frombuffer(old_clip,'<f4',offset=20+16*cb).reshape(cn,cb,7)
assert np.array_equal(vertices[:,:9],old_v[:,:9])
old_ids,old_w = old_v[:,9:13].astype(int),old_v[:,13:17]
walk_error = 0.
for phase in np.linspace(0,1,25):
    m = matrices(sample(old_keys,phase))
    old_pose = sum(np.einsum('nij,nj->ni',m[old_ids[:,k]],points)*old_w[:,k,None]
                   for k in range(4))[:,:3]
    walk_error = max(walk_error,float(np.abs(deform(sample(walk,phase))-old_pose).max()))
assert walk_error < 1e-5, walk_error

glb = (root/'Assets/Characters/player_hunyuan/rig_v005/player.glb').read_bytes()
size = struct.unpack_from('<I', glb, 12)[0]
document = json.loads(glb[20:20+size])
assert {a['name'] for a in document['animations']} == {'Walk','Run'}
print(json.dumps({'clips': reports, 'loop_seams': True, 'blended_poses': 'finite, grounded, rigid',
                  'run_joint_gap':joint_gap,'run_length_error':float(length_error),'walk_change':walk_error,
                  'glb_actions': ['Walk','Run']}, indent=2))
