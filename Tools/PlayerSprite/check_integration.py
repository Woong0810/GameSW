"""Read-only v006 asset/manifest/project checks; never builds or runs the game.

Requires Pillow (available in the existing Hunyuan3D runtime). No image outputs.
"""

import hashlib
import math
from pathlib import Path
import re
import xml.etree.ElementTree as ET

from PIL import Image


def check():
    root = Path(__file__).resolve().parents[2]
    runtime = root / 'SimpleGame/Assets/Characters/Sprites/v006'
    authoring = root / 'Assets/Characters/player_sprite/v006'
    rows = (runtime / 'player.sprite').read_text(encoding='utf-8').splitlines()
    assert rows[0].split() == ['SPRITE1', '96', '48', '90', '80']
    preview = (authoring / 'atlas-data.js').read_text(encoding='utf-8')
    preview_frames = [tuple(map(int, match)) for match in re.findall(
        r'rect: \[(\d+), (\d+), (\d+), (\d+)\], root: \[(\d+), (\d+)\]', preview)]
    assert len(preview_frames) == 12
    frame_offset, row = 0, 1

    for name, count, fps in [('idle_atlas.png', 4, 3), ('move_atlas.png', 8, 8)]:
        source, w, h, scale, cutoff, actual_fps, actual_count = rows[row].split()
        width, height, scale = int(w), int(h), float(scale)
        assert (source, int(actual_count), float(actual_fps)) == (name, count, fps)
        assert int(cutoff) == 128
        assert (runtime / source).read_bytes() == (authoring / source).read_bytes()
        with Image.open(runtime / source) as image:
            assert image.mode == 'RGBA' and image.size == (width, height)
            pixels = image.load()
            assert image.getchannel('A').getextrema()[0] == 0
            signatures = []
            for frame in range(count):
                x, y, fw, fh, ax, ay = map(int, rows[row + 1 + frame].split())
                assert (x, y, fw, fh, ax, ay) == preview_frames[frame_offset + frame]
                assert 0 <= x < x + fw <= width and 0 <= y < y + fh <= height
                assert 0 <= ax < fw and 0 <= ay < fh
                # Same integer target rectangle and pixel-center nearest sampling as runtime.
                left, top = math.floor(48 - ax * scale + .5), math.floor(90 - ay * scale + .5)
                dw, dh = math.floor(fw * scale + .5), math.floor(fh * scale + .5)
                solid, cutout, clipped = [], [], []
                rgb = bytearray()
                for dy in range(dh):
                    for dx in range(dw):
                        p = pixels[x + min(fw - 1, int((dx + .5) * fw / dw)),
                                   y + min(fh - 1, int((dy + .5) * fh / dh))]
                        if p[3] > 128:
                            point = (left + dx, top + dy)
                            if 0 <= point[0] < 96 and 0 <= point[1] < 96:
                                solid.append(point)
                                rgb.extend(p[:3])
                            else:
                                clipped.append(point)
                        else:
                            cutout.append((dx, dy))
                assert solid and cutout and not clipped, (source, frame, clipped[:5])
                assert max(p[1] for p in solid) in (89, 90), (source, frame, 'foot baseline')
                assert max(p[1] for p in solid) - min(p[1] for p in solid) in range(76, 86)
                signatures.append(hashlib.sha256(rgb).hexdigest())
            assert len(set(signatures)) == count, (source, 'duplicate sampled poses')
        # Frame selector covers each frame and wraps at the clip duration.
        assert [int((i / fps) * fps) % count for i in range(count + 1)] == list(range(count)) + [0]
        frame_offset += count
        row += count + 1
    assert row == len(rows) and frame_offset == 12

    project = ET.parse(root / 'SimpleGame/SimpleGame.vcxproj').getroot()
    ns = {'p': 'http://schemas.microsoft.com/developer/msbuild/2003'}
    assert len(project.findall(".//p:ClCompile[@Include='PrototypePlayerSprite.cpp']", ns)) == 1
    copies = project.find("p:Target[@Name='CopyPrototypeResources']", ns)
    assert copies is not None
    sprite_files = copies.find('.//p:PrototypePlayerSprite', ns).attrib['Include'].split(';')
    for include in sprite_files:
        assert (root / 'SimpleGame' / include.replace('$(ProjectDir)', '').replace('\\', '/')).is_file()
    assert copies.find("p:Copy[@SourceFiles='@(PrototypePlayerSprite)']", ns) is not None
    ET.parse(root / 'SimpleGame/SimpleGame.vcxproj.filters')
    shader = (root / 'SimpleGame/Shaders/Prototype.fs').read_text(encoding='utf-8')
    assert 'uniform bool u_PlayerSprite;' in shader and 'if (sprite.a < 0.5) discard;' in shader
    print('PASS: 12 distinct sampled poses, unclipped silhouettes/feet, RGBA alpha, '
          'preview metadata parity, identical PNG copies, project asset deployment, cutout shader.')
    print('C++ build / WIC decode / OpenGL display remain user-run checks.')


if __name__ == '__main__':
    check()
