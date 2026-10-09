"""Read-only reference timing/collision math and C++ wiring checks.

Does not compile or execute C++, build/run the game, or inspect rendered
results. Synthetic obstacle checks test the response algorithm, not live cave
geometry; user runtime verification is still required.
"""
from pathlib import Path
import math
import re


def main():
    root = Path(__file__).resolve().parents[2]
    source = root/'SimpleGame'
    header = (source/'HitFeedback.h').read_text()
    value = lambda name: float(re.search(rf'{name} = ([.\d]+)f', header)[1])
    pause, duration, max_step, radius = [value(n) for n in
                                       ('HitStopDuration', 'KnockbackDuration', 'KnockbackStep', 'MonsterWalkRadius')]
    distances = [float(v) for v in re.findall(r'[.\d]+', header.split('KnockbackDistance[] = {')[1].split('}')[0])]
    assert (pause, duration, max_step, radius) == (.045, .16, .05, 1.25)
    assert distances == [.45, .30, .25, .40]

    def consume(remaining, dt):
        dt = max(0, dt)
        paused = min(dt, max(0, remaining))
        return max(0, remaining-dt), dt-paused

    def progress(remaining):
        t = min(1, max(0, 1-remaining/duration))
        return t*(2-t)

    assert consume(pause, -1) == (pause, 0)
    remaining, active = consume(pause, .02)
    assert abs(remaining-.025) < 1e-9 and active == 0
    remaining, active = consume(.01, .03)
    assert remaining == 0 and abs(active-.02) < 1e-9
    assert consume(-1, .02) == (0, .02)
    for fps in (30, 60, 144):
        stopped, active_time = pause, 0
        count = math.ceil(pause*fps)+2
        for _ in range(count):
            stopped, active = consume(stopped, 1/fps)
            active_time += active
        assert abs(count/fps-active_time-pause) < 1e-9

    def push(position, direction, remaining, dt, distance, walkable):
        old = remaining
        remaining = max(0, old-max(0, dt))
        travel = distance*(progress(remaining)-progress(old))
        steps = max(1, math.ceil(travel/max_step))
        travel /= steps
        assert travel <= max_step+1e-9
        x, z = position
        for _ in range(steps):
            goal = lambda amount: (x+direction[0]*amount, z+direction[1]*amount)
            # ClearWalk samples both endpoints and intervening points. Here
            # <=5cm steps need two samples; all fixtures include body clearance.
            clear = lambda amount: walkable((x, z)) and walkable(goal(amount))
            allowed, blocked = travel, not clear(travel)
            if blocked:
                low, high = 0, travel
                for _ in range(8):
                    mid = (low+high)/2
                    if clear(mid):
                        low = mid
                    else:
                        high = mid
                allowed = low
            x, z = goal(allowed)
            if blocked:
                remaining = 0
                break
        return (x, z), remaining

    for distance in distances:
        for dt in (1/30, 1/60, 1/144, 1.5):
            position, stopped, remaining = (0., 0.), pause, duration
            for _ in range(100):
                stopped, active = consume(stopped, dt)
                if remaining > 0 and active > 0:
                    position, remaining = push(position, (.6, .8), remaining, active, distance, lambda p: True)
                if stopped <= 0 and remaining <= 0:
                    break
            assert abs(math.hypot(*position)-distance) < 1e-8
    # Wall, corner, and forbidden pond/landmark footprint: neither long frames
    # nor blocked residual impulses may cross the allowed body-centre region.
    fixtures = [((1., 0.), lambda p: p[0]+radius <= 1.4, .15),
                ((.6, .8), lambda p: p[0]+radius <= 1.4 and p[1]+radius <= 1.4, .1875),
                ((1., 0.), lambda p: math.hypot(p[0]-1.6, p[1]) >= radius+.2, .15)]
    for direction, walkable, limit in fixtures:
        for dt in (1/30, 1/60, 1/144, 1.5):
            position, remaining = (0., 0.), duration
            for _ in range(100):
                position, remaining = push(position, direction, remaining, dt, .45, walkable)
                assert walkable(position)
                if remaining == 0:
                    break
            assert 0 < math.hypot(*position) <= limit+1e-8
            unchanged, _ = push(position, direction, 0, 1, .45, walkable)
            assert unchanged == position
    # Hitstop on one swing is not restarted by each target. Fully paused ticks
    # produce no swept interval, and target IDs still suppress duplicate hits.
    elapsed, stop, applied, last_ids, hits = 0., 0., False, set(), 0
    frozen = 0
    for _ in range(180):
        before = elapsed
        stop, active = consume(stop, 1/144)
        elapsed += active
        if active == 0 and applied:
            frozen += 1
            assert elapsed == before
        if min(.48, elapsed) > max(.28, before):
            for target in range(4):
                if target not in last_ids:
                    last_ids.add(target)
                    hits += 1
                    if not applied:
                        stop, applied = pause, True
    assert hits == 4 and frozen > 0
    assert abs(elapsed-(180/144-pause)) < 1e-8

    world = (source/'PrototypeWorld.cpp').read_text()
    cave = (source/'PrototypeCrystalCave.cpp').read_text()
    declarations = (source/'PrototypeWorld.h').read_text()
    assert 'HitFeedback::ConsumePause(m_playerAttackHitStop, dt)' in world
    assert 'm_playerAttackTime - playerAttackDt' in world and 'm_time += dt;' in world
    assert world.count('m_playerAttackHitStopApplied = false;') >= 2
    assert '!m_playerAttackHitStopApplied && m_playerAttackTime > 0' in cave
    assert 'monster.feedbackDt = 0;' in cave
    assert 'HitFeedback::ConsumePause(monster.hitStopTime, dt)' in cave
    assert 'monster.attackTime -= actionDt;' in cave
    assert 'monster.knockbackThisFrame || monster.knockbackTime > 0' in cave
    assert 'monsterStep > 0 && !reacting' in cave
    assert 'monster.hitTime, monster.feedbackDt' in cave
    knock = cave.split('void PrototypeWorld::UpdateCaveKnockback(')[1].split(
        'void PrototypeWorld::UpdateCaveHitFeedback(')[0]
    assert 'ClearWalk(from(), destination(travel), HitFeedback::MonsterWalkRadius)' in knock
    assert 'ClearWalk(from(), destination(mid), HitFeedback::MonsterWalkRadius)' in knock
    assert 'std::ceil(distance / HitFeedback::KnockbackStep)' in knock
    assert 'monster.knockbackTime = 0;' in knock
    assert 'monster.position.x = next.x;' in knock and 'monster.position.z = next.z;' in knock
    assert 'monster.nextAttackRangeRefresh = monster.nextVisionRefresh = monster.nextDirectCheck = 0;' in knock
    assert 'monster.route.clear();' in cave.split('void PrototypeWorld::StartCaveHitFeedback(')[1].split(
        'void PrototypeWorld::UpdateCaveKnockback(')[0]
    reset = cave.split('void PrototypeWorld::ClearCaveHitFeedback()')[1].split(
        'void PrototypeWorld::UpdateCaveCombat(')[0]
    assert 'monster.hitStopTime = monster.feedbackDt = monster.knockbackTime = 0;' in reset
    assert 'm_playerAttackHitStop = 0;' in reset
    assert 'CombatStats::PhysicalDamage(playerStats, monster.stats)' in cave
    assert 'if (m_crystalCave && m_caveMapOpen)\n        return;' in world
    print('PASS: local pause/partial-frame math; frame-independent four-species knockback.')
    print('PASS: synthetic wall/corner/footprint checks incl. 1.5s ticks; one pause and one hit per target/swing.')
    print('PASS: static clock/collision/AI suppression/cache/reset wiring. No C++ build or game runtime test.')


if __name__ == '__main__':
    main()
