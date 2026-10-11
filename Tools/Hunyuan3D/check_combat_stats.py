"""Read-only reference balance/wiring checks; no C++ build or game execution."""
from pathlib import Path
import math
import re


ROOT = Path(__file__).resolve().parents[2]


def main():
    player = (ROOT / 'SimpleGame/PlayerStats.h').read_text(encoding='utf-8')
    shared = (ROOT / 'SimpleGame/CombatStats.h').read_text(encoding='utf-8')
    monsters = (ROOT / 'SimpleGame/MonsterStats.h').read_text(encoding='utf-8')
    cave = (ROOT / 'SimpleGame/PrototypeCrystalCave.cpp').read_text(encoding='utf-8')
    constants = {name: float(re.search(rf'{name} \* ([.\d]+)f', shared)[1])
                 for name in ('strength', 'agility', 'dexterity')}
    keys = ('Strength', 'Agility', 'Dexterity', 'Vitality', 'Endurance', 'PhysicalResistance')
    initial = [float(re.search(rf'\{{Stat::{key},[^\n]+?,\s*[.\d]+f,\s*([.\d]+)f,', player)[1])
               for key in keys]
    initial.append(float(re.search(r'StartingAxe\{[^}]+,\s*([.\d]+)f\}', player)[1]))
    data = re.findall(r'\{([\d.f, ]+)\}', monsters.split('Profiles{{', 1)[1].split('}};', 1)[0])
    profiles = [[float(v.strip().removesuffix('f')) for v in row.split(',')] for row in data]
    assert len(profiles) == 4 and all(len(row) == 7 for row in profiles)

    def attack(stats):
        return max(1, math.floor(stats[6] + sum(stats[i] * constants[key]
                                               for i, key in enumerate(constants)) + .5))

    def damage(attacker, defender):
        return max(1, math.floor(attack(attacker) - max(0, defender[5]) + .5))

    assert attack(initial) == 40
    outcomes = []
    for index, enemy in enumerate(profiles):
        hp, hit = int(enemy[3]), damage(initial, enemy)
        hits = math.ceil(hp / hit)
        assert hits in ((1, 2) if index in (0, 1) else (2, 3))
        sequence = [hp]
        for _ in range(hits):
            hp -= min(hp, hit)
            sequence.append(hp)
        assert sequence[-1] == 0 and all(value > 0 for value in sequence[:-1])
        outcomes.append((hit, hits, attack(enemy), damage(enemy, initial)))
    assert outcomes == [(39, 1, 10, 9), (38, 2, 14, 13), (35, 3, 18, 17), (37, 2, 15, 14)]

    stronger = initial.copy()
    stronger[0] += 4
    assert attack(stronger) == 45
    unequipped = initial.copy()
    unequipped[6] = 0
    assert attack(unequipped) == 30
    armored = initial.copy()
    armored[5] = 1000
    assert all(damage(enemy, armored) == 1 for enemy in profiles)
    assert 'monster.stats = MonsterStatus::For(spawn.monster)' in cave
    assert 'monster.hp = monster.stats.MaxHp()' in cave
    assert 'MonsterJudgment::Damage(monster.judgment, receivedDamage, monster.stats.MaxHp())' in cave
    assert 'profile, monster.hp, monster.stats.MaxHp()' in cave
    assert 'CombatStats::PhysicalDamage(playerStats, monster.stats)' in cave
    defense = (ROOT / 'SimpleGame/PrototypeShield.cpp').read_text(encoding='utf-8')
    assert 'ReceiveMonsterAttack(monster);' in cave
    assert 'CombatStats::PhysicalDamage(monster.stats, playerStats)' in defense
    assert 'm_cavePlayerDamage' not in cave and 'attack.damage' not in cave
    print('PASS: shared stat/weapon/resistance balance; goblin 1, gnome 2, ghoul 3, wolf 2 hits; '
          'monster attacks 10/14/18/15, player defense, death clamping, Fear max HP and runtime wiring.')
    print('Reference/static checks only; no C++ build/game run.')


if __name__ == '__main__':
    main()
