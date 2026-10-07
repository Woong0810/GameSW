"""Validate the compiled Walk asset and actual mesh sole contact, without C++ build."""
from pathlib import Path
import json
import struct
import numpy as np
from scipy.spatial.transform import Rotation

root = Path(__file__).resolve().parents[2]
data = (root/'SimpleGame/Assets/Characters/player.walk').read_bytes()
magic, bones, count, duration, distance = struct.unpack_from('<4sIIff', data)
assert magic == b'PAN1' and bones == 9 and count >= 2
assert len(data) == 20+16*bones+count*bones*28
keys = np.frombuffer(data, '<f4', offset=20+16*bones).reshape(count,bones,7)
assert np.isfinite(keys).all()
assert np.allclose(np.linalg.norm(keys[:,:,3:],axis=2),1,atol=1e-5)
matrices = np.tile(np.eye(4),(count,bones,1,1))
matrices[:,:,:3,:3] = Rotation.from_quat(keys[:,:,3:].reshape(-1,4)).as_matrix().reshape(count,bones,3,3)
matrices[:,:,:3,3] = keys[:,:,:3]
assert np.allclose(matrices[0],matrices[-1],atol=1e-5)

mesh = (root/'SimpleGame/Assets/Characters/player.mesh').read_bytes()
_,n,w,h,b = struct.unpack_from('<4sIIII',mesh)
assert b == bones and mesh[20:20+16*b] == data[20:20+16*b]
vertices = np.frombuffer(mesh,'<f4',offset=20+16*b,count=n*17).reshape(n,17)
ids = vertices[:,9:13].astype(int)
weights = vertices[:,13:17]
assert np.allclose(weights.sum(1),1) and np.all((ids>=0)&(ids<b))
points = np.column_stack((vertices[:,:3],np.ones(n)))
poses = []
for m in matrices:
    posed = sum(np.einsum('nij,nj->ni',m[ids[:,k]],points)*weights[:,k,None] for k in range(4))[:,:3]
    assert np.isfinite(posed).all()
    poses.append(posed)
poses = np.array(poses)
drift = 0.
for sign,start,end in [(1,0,(count-1)//2),(-1,(count-1)//2,count-1)]:
    sole = (vertices[:,0]*sign>.03)&(vertices[:,1]<.02)
    assert sole.any()
    # Add forward world translation. A planted sole should remain stationary.
    ground = poses[start:end+1,sole].copy()
    ground[:,:,2] += (np.arange(start,end+1)*distance/(count-1))[:,None]
    drift = max(drift,float(np.abs(ground-ground[0]).max()))
assert drift < 1e-5, drift
assert poses[:,:,1].min() >= -1e-5
print(json.dumps({'samples':count,'duration_seconds':duration,'cycle_distance_per_height':distance,
 'loop_seam_valid':True,'max_stance_sole_drift_unit_height':drift,
 'lowest_vertex':float(poses[:,:,1].min()),'clip_bytes':len(data)},indent=2))
