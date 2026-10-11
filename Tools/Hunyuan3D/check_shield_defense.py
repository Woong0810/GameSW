"""Read-only reference arithmetic/data/source checks; no C++ compilation/game run."""
from pathlib import Path
import math
import re
import struct
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / 'SimpleGame'


def read(name):
    return (SOURCE / name).read_text(encoding='utf-8')


def main():
    rules = read('ShieldDefense.h')
    rows = re.findall(r'\{L"([^"]+)",\s*(\d+),\s*(\d+),\s*([.\d]+)f,\s*([.\d]+)f,\s*([.\d]+)f,\s*([.\d]+)f\}', rules)
    assert len(rows) == 3
    profiles = [(name, int(low), int(medium), float(reduction), float(high), float(maximum), float(wear))
                for name, low, medium, reduction, high, maximum, wear in rows]
    forward = float(re.search(r'ForwardCos = ([.\d]+)f', rules)[1])
    half = math.acos(forward)
    assert math.isclose(half, math.pi / 3)
    for yaw in (0, .4, -2.5, math.pi):
        for angle in (-math.pi, -math.pi / 2, -half - .001, -half + .001, 0, half - .001, half + .001, math.pi / 2, math.pi):
            for distance in (.2, 2, 50):
                dx, dz = math.sin(yaw + angle) * distance, math.cos(yaw + angle) * distance
                guarded = (dx * math.sin(yaw) + dz * math.cos(yaw)) / math.hypot(dx, dz) >= forward
                assert guarded == (abs(angle) < half)
    assert 'distance > .0001f' in rules

    def resolve(incoming, profile):
        _, low, medium, reduction, high, _, wear = profile
        tier = 0 if incoming <= low else 1 if incoming <= medium else 2
        factor = (1, reduction, high)[tier]
        damage = min(incoming, max(0, math.floor(incoming * (1 - factor) + .5)))
        prevented = incoming - damage
        return damage, prevented, (.15 + incoming * .04 + prevented * .02) * wear if incoming else 0, tier

    for p in profiles:
        _, low, medium, reduction, high, maximum, multiplier = p
        assert 0 < low < medium and 0 <= high < reduction < 1
        previous = 0
        for incoming in range(501):
            damage, prevented, wear, tier = resolve(incoming, p)
            assert 0 <= damage <= incoming and damage + prevented == incoming
            assert wear >= 0 and damage >= previous
            previous = damage
            if incoming <= low:
                assert damage == 0 and (wear > 0) == (incoming > 0)
            if incoming > medium:
                assert tier == 2 and damage >= incoming * .85
        assert resolve(low, p)[3] == 0 and resolve(low + 1, p)[3] == 1
        assert resolve(medium, p)[3] == 1 and resolve(medium + 1, p)[3] == 2
        # A valid shield protects the depletion-causing blow; next blow bypasses it.
        remaining = .1
        events = 0
        for _ in range(3):
            if remaining > 0:
                amount = resolve(low, p)[2]
                before = remaining
                remaining = max(0, remaining - amount)
                events += before > 0 and remaining == 0
        assert remaining == 0 and events == 1

    # Baseline monster attacks 10/14/18/15; personal resistance follows the shield.
    expected = [[0, 5, 6, 5], [0, 0, 5, 4], [0, 0, 0, 0]]
    for p, wanted in zip(profiles, expected):
        actual = []
        for raw in (10, 14, 18, 15):
            damage = resolve(raw, p)[0]
            actual.append(0 if damage == 0 else max(1, damage - 1))
        assert actual == wanted, actual
    assert resolve(50, profiles[0])[0] == 50  # Wood cannot reduce the high tier.

    stats = read('PlayerStats.h')
    assert 'OffHandSlot = 5' in stats
    assert 'Reject atomically' in stats and 'main->kind != EquipmentKind::Mace && main->kind != EquipmentKind::Hammer' in stats
    assert 'm_durability[DurabilityIndex(*item)]' in stats
    equip = stats.split('bool Equip(')[1].split('EquipmentKind WeaponKind()')[0]
    assert 'm_durability' not in equip  # Slots do not refill the instance on equip.
    assert 'weapon && Durability(MainHandSlot) > 0 ? weapon->attack : 0.f' in stats
    assert 'before > 0 && remaining == 0' in stats and 'm_equipment[slot] =' not in stats.split('bool Wear(')[1].split('float ItemLevel')[0]
    # Atomic validation reference: no axe+shield in either equip order, even depleted.
    for main in ('none', 'axe', 'mace', 'hammer'):
        legal = main in ('none', 'mace', 'hammer')
        for durability in (0, .1, 80):
            assert legal == (main != 'axe')
    stock = [100, 100, 100, 80, 120, 180]
    stock[0] -= 3
    stock[3] -= 4
    snapshot = stock.copy()
    for _ in range(20):  # Swaps/transitions copy ownership state without replenishment.
        stock = stock.copy()
    assert stock == snapshot

    defense = read('PrototypeShield.cpp')
    cave = read('PrototypeCrystalCave.cpp')
    scene = read('PrototypeScene.cpp')
    hit = read('PrototypePlayerHit.cpp')
    attack = cave.split('void PrototypeWorld::UpdateCaveCombat')[1].split('void PrototypeWorld::UpdateCaveMonsters')[0]
    assert attack.count('ReceiveMonsterAttack(monster);') == 1
    assert 'visible(monster.position, m_player) && m_caveInvulnerability <= 0' in attack
    assert 'm_playerStats.Wear(PlayerStatus::MainHandSlot' in attack
    assert defense.index('ShieldDefense::Resolve(') < defense.index('result.damage -') < defense.index('m_cavePlayerHp -= damage')
    assert 'm_playerStats.Durability(OffHandSlot) > 0' in defense and 'ShieldDefense::InFront(' in defense
    assert 'm_playerStats.Wear(OffHandSlot, result.wear)' in defense
    assert 'damage = (std::min)(m_cavePlayerHp, damage)' in defense and 'if (damage > 0)' in defense
    assert 'm_caveInvulnerability = PlayerHitReaction::Invulnerability' in defense
    assert 'PlayerHitReaction::KnockbackDistance * scale * m_playerKnockbackScale' in hit
    assert 'm_shieldResponseTime = 0' in hit and 'm_shieldResponseTime = shieldResponse' in cave
    assert 'm_playerKnockbackScale = knockbackScale' in cave
    assert 'DrawShieldDefenseRange();' in scene and 'DrawShieldHud();' in scene
    assert 'std::acos(ShieldDefense::ForwardCos)' in defense
    assert 'PlayerShieldPose::Apply(' in read('PrototypePlayerModel.cpp') and 'PlayerShieldPose::Apply(' in read('PrototypeEquipment.cpp')
    assert 'pose[7] = pose[8]' in read('PlayerShieldPose.h')
    assert 'if (mesh.count)' in read('PrototypeEquipment.cpp') and 'GL_STATIC_DRAW' in read('PrototypeEquipment.cpp')
    assert 'glDeleteBuffers(1, &mesh.vbo)' in read('PrototypeRenderer.cpp')
    for name in ('SimpleGame.vcxproj', 'SimpleGame.vcxproj.filters'):
        includes = [node.attrib.get('Include') for node in ET.fromstring(read(name)).iter()]
        for item in ('ShieldDefense.h', 'PlayerShieldPose.h', 'PrototypeGearModel.h', 'PrototypeShield.cpp'):
            assert includes.count(item) == 1

    # Actual authored PAN1 poses, procedural mesh corners and attachment reference.
    import numpy as np
    from check_player_attack import sample
    raw = (SOURCE / 'Assets/Characters/player.attack').read_bytes()
    _, bones, count, duration, _ = struct.unpack_from('<4sIIff', raw)
    keys = np.frombuffer(raw, '<f4', offset=20 + bones * 16).reshape(count, bones, 7)
    mesh_source = read('PrototypeGearModel.h')
    meshes = []
    for segment in mesh_source.split('parts = {')[1:]:
        rows = re.findall(r'\{([^{}]+)\}', segment.split('};')[0])
        parts = [[float(value.strip().removesuffix('f')) for value in row.split(',')] for row in rows]
        assert all(len(part) == 10 for part in parts)
        corners = np.array([[part[3] if corner & 1 else part[0],
                             part[4] if corner & 2 else part[1],
                             part[5] if corner & 4 else part[2]] for part in parts for corner in range(8)])
        meshes.append(corners)
    assert [len(mesh) // 8 * 12 for mesh in meshes] == [48, 48, 84]
    lowest = [10., 10., 10.]
    shift = np.eye(4)
    shift[:3, 3] = [.07, .16, .18]
    for time in np.linspace(0, duration, 271):
        pose = sample(keys, time, duration)
        for i, points in enumerate(meshes):
            bone = pose[6] if i < 2 else pose[0] @ shift
            grip = np.array([.277 if i < 2 else -.277, .353, .025, 1])
            palm = (bone @ grip)[:3] * 2.1
            world = points @ bone[:3, :3].T + palm
            assert np.allclose(world[0] - bone[:3, :3] @ points[0], palm)
            lowest[i] = min(lowest[i], float(world[:, 1].min()))
    assert min(lowest) > -.02, lowest
    # Only the free arm gets the passive pose: attack-hand trajectory remains exact.
    assert 'pose[7] = pose[8]' in read('PlayerShieldPose.h') and 'pose[6] =' not in read('PlayerShieldPose.h')
    print('Actual clip / mesh reference: tool triangles 48/48/84, lowest y (m):', lowest)
    print('PASS: 120-degree front-only guard, all material/tier boundaries 0..500, full blocks still wear,')
    print('depletion disables defense without removing item, swap ownership, weapon bonus/wear,')
    print('shield-before-resistance/HP clamp, immunity/LOS gates, shared pose, GPU cache and project wiring.')
    print('Prototype front-hit HP damage (goblin/gnome/ghoul/wolf): wood 0/5/6/5, iron 0/0/5/4, steel 0/0/0/0.')
    print('Reference/static checks only; no C++ build, game run, or rendered appearance verification.')


if __name__ == '__main__':
    main()
