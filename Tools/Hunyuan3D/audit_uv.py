"""Raster-check UV triangle interiors for overlap (not shared edges).

Usage: python audit_uv.py path/to/uv_audit.npz
This diagnostic reads data only and prints JSON; it does not modify textures.
"""
import argparse
import json
import numpy as np

parser = argparse.ArgumentParser()
parser.add_argument('path')
parser.add_argument('--resolution', type=int, default=2048)
args = parser.parse_args()
data = np.load(args.path)
uv = data['uv']
triangles = uv[data['loops']]
size = args.resolution
coverage = np.zeros((size, size), dtype=np.uint16)
degenerate = 0
for tri in triangles:
    a, b, c = tri * size
    lo = np.maximum(np.floor(tri.min(0) * size).astype(int), 0)
    hi = np.minimum(np.ceil(tri.max(0) * size).astype(int), size - 1)
    determinant = (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0])
    if abs(determinant) < 1e-9:
        degenerate += 1
        continue
    yy, xx = np.mgrid[lo[1]:hi[1]+1, lo[0]:hi[0]+1]
    x, y = xx + .5 - a[0], yy + .5 - a[1]
    u = (x*(c[1]-a[1])-y*(c[0]-a[0])) / determinant
    v = ((b[0]-a[0])*y-(b[1]-a[1])*x) / determinant
    inside = (u > 1e-5) & (v > 1e-5) & (u+v < 1-1e-5)
    coverage[lo[1]:hi[1]+1, lo[0]:hi[0]+1] += inside
result = dict(triangles=len(triangles), finite=bool(np.isfinite(uv).all()),
              outside_unit_square=int(np.sum((uv<0)|(uv>1))),
              degenerate_uv_triangles=degenerate,
              covered_pixels=int(np.sum(coverage>0)),
              overlapping_interior_pixels=int(np.sum(coverage>1)),
              maximum_coverage=int(coverage.max()), resolution=size)
print(json.dumps(result, indent=2))
if not result['finite'] or result['outside_unit_square'] or result['overlapping_interior_pixels']:
    raise SystemExit(1)
