"""Legacy v002 procedural-rig checks. For runtime v003 use check_player_animation.py."""
from pathlib import Path
import argparse
import struct
import json
import numpy as np
from player_rig import BONES, pose

p=argparse.ArgumentParser(); p.add_argument('package',type=Path); a=p.parse_args()
data=a.package.read_bytes()
magic,n,w,h,b=struct.unpack_from('<4sIIII',data)
assert magic==b'PLY2' and b==9 and n%3==0
assert len(data)==20+16*b+n*17*4+w*h*4
for i,(_,parent,pivot) in enumerate(BONES):
    actual=struct.unpack_from('<i3f',data,20+16*i)
    assert actual[0]==parent and np.allclose(actual[1:],pivot)
v=np.frombuffer(data,dtype='<f4',offset=20+16*b,count=n*17).reshape(n,17)
assert np.isfinite(v).all()
j=v[:,9:13].astype(int); weights=v[:,13:17]
assert np.all((j>=0)&(j<9)) and np.all(weights>=0) and np.allclose(weights.sum(1),1)
points=np.column_stack((v[:,:3],np.ones(n)))
def deform(matrices):
    return sum(np.einsum('nij,nj->ni',matrices[j[:,k]],points)*weights[:,k,None] for k in range(4))[:,:3]
assert np.allclose(deform(pose(0,0)),v[:,:3],atol=1e-6)
assert np.allclose(deform(pose(0)),deform(pose(2*np.pi)),atol=1e-6)
lowest=1.; displacement=0.
for phase in np.linspace(0,2*np.pi,49):
    for running in [0,1]:
        moved=deform(pose(phase,1,running)); assert np.isfinite(moved).all()
        lowest=min(lowest,float(moved[:,1].min()))
        displacement=max(displacement,float(np.linalg.norm(moved-v[:,:3],axis=1).max()))
print(json.dumps(dict(triangles=n//3,bones=b,texture=[w,h],weight_sums_valid=True,
    bind_pose_identity=True,cycle_seam_valid=True,lowest_foot=lowest,
    maximum_vertex_displacement=displacement),indent=2))
