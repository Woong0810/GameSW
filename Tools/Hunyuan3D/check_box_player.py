"""Read-only checks for the active box body and its packaged animation/socket.

Replays actual clip data without compiling or executing the C++ game.
"""
from pathlib import Path
import json
import re
import struct
import xml.etree.ElementTree as ET

import numpy as np

def box_corners(root):
    source = (root / 'SimpleGame/BoxPlayerModel.h').read_text(encoding='utf-8')
    rows = re.findall(r'\{([^{}]+)\}', source.split('Parts{{')[1].split('}};')[0])
    parts = np.array([[float(value.strip().removesuffix('f'))
                       for value in row.split(',')] for row in rows])
    expected = int(re.search(r'std::array<Part, (\d+)> Parts', source)[1])
    assert parts.shape == (expected, 10)
    assert np.all(parts[:, :3] < parts[:, 3:6])
    assert np.all((parts[:, 6:9] >= 0) & (parts[:, 6:9] <= 1))
    assert np.all(parts[:, 9] == parts[:, 9].astype(int))
    assert np.all((parts[:, 9] >= 0) & (parts[:, 9] < 11))
    points = np.array([[part[3] if corner & 1 else part[0],
                        part[4] if corner & 2 else part[1],
                        part[5] if corner & 4 else part[2], 1.]
                       for part in parts for corner in range(8)])
    return parts, points, np.repeat(parts[:, 9].astype(int), 8)


def main():
    from check_player_attack import sample

    root = Path(__file__).resolve().parents[2]
    parts, points, ids = box_corners(root)
    dimensions = (root / 'SimpleGame/CharacterDimensions.h').read_text()
    height = float(re.search(r'PlayerHeight = ([.\d]+)f', dimensions)[1])
    assert height == 2.10
    assert points[:, 1].min() == 0 and points[:, 1].max() == 1
    equipment = (root / 'SimpleGame/Assets/Equipment/axe.mesh').read_bytes()
    magic, _, _, _, hand, parent, *socket = struct.unpack_from('<4sIIIIi10f', equipment)
    assert magic == b'EQP1' and hand == 6
    grip = np.array(socket[3:6])
    palm = parts[-2]
    assert palm[9] == hand and np.all(grip >= palm[:3]) and np.all(grip <= palm[3:6])
    right_grip = grip * [-1, 1, 1]
    right_palm = parts[-1]
    assert right_palm[9] == 8 and np.all(right_grip >= right_palm[:3]) and np.all(right_grip <= right_palm[3:6])

    skeleton = None
    minimum_floor = {}
    for clip in ('walk', 'run', 'attack'):
        raw = (root / f'SimpleGame/Assets/Characters/player.{clip}').read_bytes()
        magic, bones, count, duration, distance = struct.unpack_from('<4sIIff', raw)
        assert magic == b'PAN1' and bones == 11 and count >= 2 and duration > 0 and distance > 0
        table = raw[20:20 + 16 * bones]
        skeleton = table if skeleton is None else skeleton
        assert table == skeleton
        expected_parent, *pivot = struct.unpack_from('<i3f', table, hand * 16)
        assert expected_parent == parent and np.allclose(pivot, socket[:3], atol=1e-5)
        assert len(raw) == 20 + 16 * bones + count * bones * 28
        keys = np.frombuffer(raw, '<f4', offset=20 + 16 * bones).reshape(count, bones, 7)
        lowest = 1.
        for elapsed in np.linspace(0, duration, 181):
            pose = sample(keys, elapsed, duration)
            body = np.einsum('nij,nj->ni', pose[ids], points)[:, :3] * height
            assert np.isfinite(body).all()
            lowest = min(lowest, float(body[:, 1].min()))
            # Rigid skinning preserves the hand volume: its shared weapon grip
            # stays inside the hand throughout motion, including attack.
            palm_corners = body[-16:-8]
            transformed_grip = (pose[hand] @ np.append(grip, 1))[:3] * height
            assert np.all(transformed_grip >= palm_corners.min(axis=0) - 1e-6)
            assert np.all(transformed_grip <= palm_corners.max(axis=0) + 1e-6)
        assert lowest >= -.0001, (clip, lowest)
        minimum_floor[clip] = lowest

    renderer = (root / 'SimpleGame/PrototypePlayerModel.cpp').read_text(encoding='utf-8')
    assert 'BoxPlayerModel::Vertices()' in renderer and 'GL_STATIC_DRAW' in renderer
    assert 'std::ifstream animation(path / L"player.walk"' in renderer
    assert 'std::ifstream file(' not in renderer
    assert 'glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1' in renderer
    assert 'frame = m_playerAttackAnimation.SampleOnce(attackElapsed)' in renderer
    ns = {'p': 'http://schemas.microsoft.com/developer/msbuild/2003'}
    project = ET.parse(root / 'SimpleGame/SimpleGame.vcxproj')
    assert project.find(".//p:ClInclude[@Include='BoxPlayerModel.h']", ns) is not None
    ET.parse(root / 'SimpleGame/SimpleGame.vcxproj.filters')
    print(json.dumps(dict(boxes=len(parts), triangles=len(parts) * 12,
                          height_metres=height, minimum_floor_metres=minimum_floor,
                          hand_grip_inside_box=True, clips_and_socket_compatible=True), indent=2))


if __name__ == '__main__':
    main()
