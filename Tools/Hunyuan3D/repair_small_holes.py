"""Repair triangle/quad boundary holes in a generated simplification result."""
import json
from pathlib import Path
import sys
import trimesh

path = Path(sys.argv[1])
mesh = trimesh.load(path, force='mesh')
before = len(mesh.faces)
trimesh.repair.fill_holes(mesh)
if not mesh.is_watertight:
    raise SystemExit('Remaining boundaries require inspection; file not changed.')
mesh.export(path)
(path.parent / 'validation.json').write_text(json.dumps(dict(
    triangles=len(mesh.faces), added_triangles=len(mesh.faces)-before,
    watertight=bool(mesh.is_watertight), winding_consistent=bool(mesh.is_winding_consistent)
), indent=2), encoding='utf-8')
