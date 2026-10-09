"""Read-only synthetic loot/economy reference cases and C++ wiring assertions.

Does not compile or execute C++ or the game. User playtesting is still required.
"""
from dataclasses import dataclass
from pathlib import Path
import re


@dataclass
class Loot:
    x: float = 0
    z: float = 0
    grade: int = 9
    value: int = 20
    delay: float = 0
    dropped: bool = False
    collected: bool = False


def hash32(value):
    value = (value + 0x9E3779B9) & 0xFFFFFFFF
    value = ((value ^ (value >> 16)) * 0x85EBCA6B) & 0xFFFFFFFF
    value = ((value ^ (value >> 13)) * 0xC2B2AE35) & 0xFFFFFFFF
    return (value ^ (value >> 16)) & 0xFFFFFFFF


def nearest(loot, radius, blocked=(), enabled=True):
    result, best = len(loot), radius * radius
    if not enabled:
        return result
    for i, item in enumerate(loot):
        distance = item.x ** 2 + item.z ** 2
        if (item.dropped and not item.collected and item.delay <= 0
                and distance <= best and i not in blocked):
            result, best = i, distance
    return result


def function(source, name, following):
    return source.split(f'PrototypeWorld::{name}(', 1)[1].split(f'PrototypeWorld::{following}(', 1)[0]


def main():
    root = Path(__file__).resolve().parents[2]
    cave = (root / 'SimpleGame/PrototypeCrystalCave.cpp').read_text(encoding='utf-8')
    world = (root / 'SimpleGame/PrototypeWorld.cpp').read_text(encoding='utf-8')
    header = (root / 'SimpleGame/PrototypeWorld.h').read_text(encoding='utf-8')
    actors = (root / 'SimpleGame/PrototypeActors.cpp').read_text(encoding='utf-8')
    scene = (root / 'SimpleGame/PrototypeScene.cpp').read_text(encoding='utf-8')
    inventory = (root / 'SimpleGame/PlayerInventory.cpp').read_text(encoding='utf-8')
    economy = (root / 'SimpleGame/PrototypeEconomy.cpp').read_text(encoding='utf-8')
    inventory_hud = (root / 'SimpleGame/PrototypeInventoryHud.cpp').read_text(encoding='utf-8')
    exchange = (root / 'SimpleGame/PrototypeExchangeBlock.cpp').read_text(encoding='utf-8')
    keys = (root / 'SimpleGame/SimpleGame.cpp').read_text(encoding='utf-8')
    radius = float(re.search(r'LootPickupRadius = ([.\d]+)f', cave)[1])
    delay = float(re.search(r'LootRevealDelay = ([.\d]+)f', cave)[1])
    assert radius == 2 and delay == .3
    visual_scale = float(re.search(r'LootVisualScale = ([.\d]+)f', cave)[1])
    assert visual_scale == 2 and abs(.38 * visual_scale - .76) < 1e-6
    rgb = re.search(r'MagicStoneColor\{([.\d]+)f, ([.\d]+)f, ([.\d]+)f, 1\}', header)
    red, green, blue = map(float, rgb.groups())
    assert red > 5 * green and red > 5 * blue
    assert 'count ? MagicStoneColor : Tint(MagicStoneColor, .4f)' in inventory_hud
    assert 'MagicStoneColor, false)' in exchange

    # Reserved slots and per-monster idempotency: no oldest-item replacement.
    loot = [Loot() for _ in range(12)]
    values = [18 + hash32(170103 ^ i) % 5 for i in range(1000)]
    assert set(values) == {18, 19, 20, 21, 22}
    for _ in range(4):
        for i, item in enumerate(loot):
            if not item.dropped:
                item.dropped, item.delay, item.value = True, delay, values[i]
    assert len(loot) == sum(item.dropped for item in loot) == 12
    for fps in (30, 60, 144):
        remaining = delay
        for _ in range(fps):
            remaining = max(0, remaining - 1 / fps)
        assert remaining == 0

    # Delayed, nearest, distance, blocked wall and modal/dead/attack gating.
    loot = [Loot(x=1, dropped=True, delay=delay), Loot(x=2, dropped=True),
            Loot(x=2.001, dropped=True), Loot(x=.5, dropped=True, collected=True)]
    assert nearest(loot, radius) == 1
    assert nearest(loot, radius, blocked=(1,)) == len(loot)
    loot[0].delay = 0
    assert nearest(loot, radius) == 0
    assert nearest(loot, radius, blocked=(0,)) == 1
    assert nearest(loot, radius, enabled=False) == len(loot)

    # Synthetic transaction conservation: deposit does not mint currency;
    # exchange consumes exactly selected stones and cannot pay twice.
    bag, wallet = [(8, 95)], 10000
    for _ in range(5):
        index = nearest(loot, radius)
        if index < len(loot):
            item = loot[index]
            bag.append((item.grade, item.value))
            item.collected = True
    assert bag == [(8, 95), (9, 20), (9, 20)] and wallet == 10000
    gross = sum(value for grade, value in bag if grade == 9)
    for rate in (0, 125, 1000, 10000):
        fee = (gross // 10000) * rate + (gross % 10000) * rate // 10000
        assert fee == gross * rate // 10000 and 0 <= fee <= gross
    bag = [item for item in bag if item[0] != 9]
    wallet += gross  # Existing novice exemption.
    assert wallet == 10040 and bag == [(8, 95)]
    assert sum(value for grade, value in bag if grade == 9) == 0

    drop = function(cave, 'DropCaveMagicStone', 'UpdateCaveLoot')
    assert 'monster.hp != 0' in drop and 'm_caveLoot[slot].dropped' in drop
    assert 'monster.spawn.grade != 9' in drop and 'loot.position = monster.position' in drop
    assert '18 + static_cast<StoneAmount>' in drop
    combat = function(cave, 'UpdateCaveCombat', 'UpdateCaveMonsters')
    lethal = combat.split('if (monster.hp == 0)', 1)[1]
    assert lethal.index('DropCaveMagicStone(monster)') < lethal.index('ObserveCaveDeath(')
    assert cave.count('DropCaveMagicStone(monster);') == 1
    assert 'm_caveLoot.assign(m_caveMonsters.size(), CaveLoot{})' in cave
    assert 'std::vector<CaveLoot> m_caveLoot' in header
    near = function(cave, 'NearestCaveLoot', 'CollectCaveLoot')
    for guard in ('m_observing', 'm_caveMapOpen', 'm_inventoryOpen', 'm_cavePlayerHp <= 0',
                  'm_playerAttackTime > 0', '!ActorActive(m_playerActor)', 'loot.collected', 'loot.delay > 0',
                  'ClearSight', 'distance > best'):
        assert guard in near, guard
    collect = function(cave, 'CollectCaveLoot', 'BuildCaveLoot')
    assert collect.index('AddMagicStone') < collect.index('loot.collected = true')
    assert 'SystemMessageKind::Gain' in collect and 'Exchange(' not in collect
    deposit = inventory.split('PlayerInventory::AddMagicStone', 1)[1].split('PlayerInventory::Spend', 1)[0]
    assert 'item.grade < 1 || item.grade > 9 || item.assessedValue <= 0' in deposit
    assert 'm_magicStones.push_back(item)' in deposit and 'm_stones' not in deposit
    assert "if (key == 'z')" in cave and 'CollectCaveLoot();' in cave
    assert "if (key == 'f')" in cave and 'PortalNames[i]' in cave
    assert 'const bool first = !keys[lower]' in keys and 'world->EconomyKey(lower)' in keys
    assert 'UpdateCaveLoot(dt)' in world and 'BuildCaveLoot();' in scene
    reset = function(cave, 'ClearCaveGeometry', 'EnterCrystalCave')
    assert reset.index('auto loot = std::move(m_caveLoot)') < reset.index('ResetActors()')
    assert reset.index('ResetActors()') < reset.index('m_caveLoot = std::move(loot)')
    assert 'm_caveLoot.clear();' in actors
    cycle = function(cave, 'CycleCaveTestRegion', 'CaveFocus')
    assert 'm_caveLoot.clear' not in cycle
    returning = function(cave, 'ReturnFromCrystalCave', 'LabyrinthKey')
    assert 'loot.dropped && !loot.collected' in returning
    assert 'const auto inventory = m_inventory' in returning and 'm_inventory = inventory' in returning
    assert 'm_inventory.Exchange(m_exchangeGrade, m_exchangePolicy)' in economy
    render = function(cave, 'BuildCaveLoot', 'UpdateCaveCombat')
    assert 'side < 4' in render and render.count('Tri(') == 2
    assert 'ActorScope' not in render and 'loot.collected || loot.delay > 0' in render
    assert 'Tint(MagicStoneColor, facet)' in render
    for axis in ('x', 'y', 'z'):
        assert f'v.{axis} * LootVisualScale' in render
    assert 'Scale() * .5f * LootVisualScale' in render
    assert 'm_faces.resize(cityFaces)' in scene
    print('PASS: synthetic loot lifecycle, pickup guards, inventory/exchange conservation, '
          'reserved slots, streaming/reset and static Z/render wiring. No game build/run.')


if __name__ == '__main__':
    main()
