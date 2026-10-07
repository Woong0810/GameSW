"""Read-only GLB structure checks; run with Blender --background --python."""
import json
import struct
import sys
from pathlib import Path


def read_glb(path):
    raw = path.read_bytes()
    magic, version, total = struct.unpack_from('<III', raw)
    assert magic == 0x46546C67 and version == 2 and total == len(raw)
    length, kind = struct.unpack_from('<II', raw, 12)
    assert kind == 0x4E4F534A
    return json.loads(raw[20:20+length])


root = Path(__file__).resolve().parents[2]
version = sys.argv[sys.argv.index('--')+1] if '--' in sys.argv else 'v001'
player = read_glb(root/f'Assets/Characters/player_barbarian/{version}/player.glb')
axe = read_glb(root/'Assets/Equipment/axe/v001/axe.glb')
assert len(player['meshes']) == len(axe['meshes']) == 1
assert len(player['materials']) == len(axe['materials']) == 1
names = {node.get('name') for node in player['nodes']}
assert {'socket.hand.R', 'socket.hand.L', 'Player_Body'} <= names
assert not any('axe' in (name or '').lower() for name in names)
assert len(player['skins']) == 1 and len(player['skins'][0]['joints']) == 18
assert not axe.get('skins') and not player.get('animations')
for document in (player, axe):
    assert all(s.get('magFilter') == 9728 for s in document['samplers'])
    for mesh in document['meshes']:
        assert len(mesh['primitives']) == 1
        assert 'TEXCOORD_0' in mesh['primitives'][0]['attributes']
print('VALIDATED: separate single-material meshes, 18 player joints including hand sockets, nearest texture filtering.')
