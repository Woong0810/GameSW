"""Read-only reference geometry/data checks. Does not compile or run the game.

Numerical reference mirrors PlayerAttack.h; static checks verify its wiring.
Runtime rendering/behaviour still requires the user's game build and test.
"""
from pathlib import Path
import json
import re
import struct

import numpy as np
from scipy.spatial.transform import Rotation
from scipy.optimize import minimize

from check_player_attack import sample, right_handed


def point_segment(p, a, b):
    edge = b-a
    length = edge@edge
    t = np.clip((p-a)@edge/length, 0, 1) if length > 1e-10 else 0
    delta = p-(a+edge*t)
    return delta@delta


def segment_distance(p, q, a, b):
    u, v, w = q-p, b-a, p-a
    uu, vv, uv, uw, vw = u@u, v@v, u@v, u@w, v@w
    if uu < 1e-10:
        return point_segment(p, a, b)
    if vv < 1e-10:
        return point_segment(a, p, q)
    denominator = uu*vv-uv*uv
    s = np.clip((uv*vw-uw*vv)/denominator, 0, 1) if denominator > 1e-10 else 0
    t = (uv*s+vw)/vv
    if t < 0:
        t, s = 0, np.clip(-uw/uu, 0, 1)
    elif t > 1:
        t, s = 1, np.clip((uv-uw)/uu, 0, 1)
    delta = (p+u*s)-(a+v*t)
    return delta@delta


def in_triangle(p, a, b, c, normal):
    return all(np.cross(v-u, p-u)@normal >= -1e-6*(normal@normal)
               for u, v in ((a,b), (b,c), (c,a)))


def point_triangle(p, a, b, c):
    normal = np.cross(b-a, c-a)
    n2, plane = normal@normal, (p-a)@normal
    if n2 > 1e-10 and in_triangle(p-normal*(plane/n2), a,b,c,normal):
        return plane*plane/n2
    return min(point_segment(p,a,b), point_segment(p,b,c), point_segment(p,c,a))


def segment_triangle(p, q, a, b, c):
    normal = np.cross(b-a, c-a)
    denominator = (q-p)@normal
    if abs(denominator) > 1e-10:
        t = (a-p)@normal/denominator
        if 0 <= t <= 1 and in_triangle(p+(q-p)*t,a,b,c,normal):
            return 0
    return min(point_triangle(p,a,b,c), point_triangle(q,a,b,c),
               segment_distance(p,q,a,b), segment_distance(p,q,b,c), segment_distance(p,q,c,a))


def strips(path, times, start, end):
    for i in range(len(times)-1):
        a, b = max(start, times[i]), min(end, times[i+1])
        if b <= a:
            continue
        delta = path[i+1]-path[i]
        span = times[i+1]-times[i]
        yield path[i]+delta*((a-times[i])/span), path[i]+delta*((b-times[i])/span)


def hits(path, times, start, end, low, high, radius):
    for a, b in strips(path, times, start, end):
        for j in range(len(a)-1):
            if (segment_triangle(low,high,a[j],b[j],b[j+1]) <= radius**2 or
                    segment_triangle(low,high,a[j],b[j+1],a[j+1]) <= radius**2):
                return True
    return False


def main():
    root = Path(__file__).resolve().parents[2]
    header = (root/'SimpleGame/PlayerAttack.h').read_text()
    value = lambda name: float(re.search(rf'{name} = ([.\d]+)f', header)[1])
    start, end, lifetime, tolerance = [value(n) for n in ('StrikeBegin','StrikeEnd','TrailLifetime','EdgeRadius')]
    reach_scale, close_range = value('ReachScale'), value('CloseRange')
    assert reach_scale == 1.2 and close_range == 2
    settings = json.loads(Path(__file__).with_name('player_attack.json').read_text())
    assert settings['strike_begin'] == start and settings['strike_end'] == end
    steps = int(re.search(r'SweepSteps = (\d+)', header)[1])
    times = np.linspace(start,end,steps+1)
    raw = (root/'SimpleGame/Assets/Characters/player.attack').read_bytes()
    _, bones, count, duration, _ = struct.unpack_from('<4sIIff',raw)
    keys = np.frombuffer(raw,'<f4',offset=20+bones*16).reshape(count,bones,7)
    blade_file = (root/'SimpleGame/Assets/Equipment/axe.blade').read_text().split()
    assert blade_file[:2] == ['ABL1','7'] and len(blade_file) == 23
    edge = np.asarray([float(v) for v in blade_file[2:]]).reshape(7,3)
    raw = (root/'SimpleGame/Assets/Equipment/axe.mesh').read_bytes()
    _, count, _, _, hand, _, *socket = struct.unpack_from('<4sIIIIi10f',raw)
    xyz = np.frombuffer(raw,'<f4',offset=64,count=count*9).reshape(count,9)[:,:3]
    marker_error = np.linalg.norm(edge[:,None]-xyz[None],axis=2).min(axis=1).max()
    assert marker_error < .01, marker_error
    rotation = Rotation.from_quat(socket[6:]).as_matrix()
    grip = np.array(socket[3:6])
    grip[0] *= -1
    hand = 8  # Runtime forearm.R, legacy asset remains authored on forearm.L.
    path = []
    for t in times:
        pose = right_handed(sample(keys,t,duration))
        transform = pose[hand,:3,:3]@rotation
        position = (pose[hand]@np.append(grip,1))[:3]*2.1
        path.append(edge@transform.T+position)
    path = np.asarray(path)
    raw_path = path.copy()
    path[:, :, (0,2)] *= reach_scale
    assert np.allclose(path[:,:,1], raw_path[:,:,1])
    assert np.allclose(path[:,:,(0,2)], raw_path[:,:,(0,2)]*1.2)
    assert np.isfinite(path).all() and abs(end-start-.2) < 1e-8

    # Close-front assist is a fixed 2m forward semicircle, independent of
    # ribbon contact. Both branches still share the strike/wall/hit-ID gates.
    def close_front(dx, dz, heading):
        return dx*dx+dz*dz <= close_range**2 and dx*np.sin(heading)+dz*np.cos(heading) >= 0
    assert close_front(0,2,0) and not close_front(0,2.001,0)
    assert not close_front(0,-.2,0)
    for heading in (0.,.4,1.57,3.14,-2.4):
        for angle, distance, expected in ((0,1.999,True),(0,2.001,False),
                                          (np.pi/2-.001,1,True),(np.pi/2+.001,1,False),
                                          (np.pi,.3,False)):
            assert close_front(distance*np.sin(heading+angle),distance*np.cos(heading+angle),heading) == expected

    # Analytic triangle distances, including crossing, coplanar, parallel,
    # collapsed strips, vertex/edge contacts, and a capsule axis through a face.
    a,b,c = np.array([0.,0,0]),np.array([1.,0,0]),np.array([0.,0,1])
    assert segment_triangle(np.array([.2,-1,.2]),np.array([.2,1,.2]),a,b,c) == 0
    assert abs(point_triangle(np.array([.2,2,.2]),a,b,c)-4) < 1e-8
    assert segment_triangle(np.array([.2,2,.2]),np.array([.3,2,.2]),a,b,c) == 4
    assert segment_triangle(np.array([2.,0,0]),np.array([2.,1,0]),a,b,c) == 1
    assert segment_triangle(a,a,a,b,c) == 0
    assert point_triangle(np.array([0.,1,0]),a,a,a) == 1
    assert segment_distance(a,b,a,b) == 0
    assert segment_distance(a,a,b,b) == 1
    assert segment_distance(np.array([.3,0,-1]),np.array([.3,0,1]),a,b) == 0

    # Independent constrained optimization cross-check, not the same distance
    # formula: catches edge/face mistakes outside hand-picked analytic cases.
    rng, worst = np.random.default_rng(41), 0.
    for _ in range(80):
        p,q,a,b,c = rng.normal(size=(5,3))
        def objective(v):
            delta = p+(q-p)*v[0]-(a+(b-a)*v[1]+(c-a)*v[2])
            return delta@delta
        result = minimize(objective,[.5,.3,.3],bounds=[(0,1)]*3,
                          constraints=[dict(type='ineq',fun=lambda v: 1-v[1]-v[2])],
                          method='SLSQP',options=dict(ftol=1e-12,maxiter=150))
        assert result.success, result.message
        error = abs(segment_triangle(p,q,a,b,c)-result.fun)
        worst = max(worst,error)
        assert error < 1e-7, error

    point = path[28,3]
    low, high = point-np.array([0,.2,0]), point+np.array([0,.2,0])
    assert hits(path,times,start,end,low,high,.32+tolerance)
    assert not hits(path,times,0,start,low,high,.32+tolerance)
    assert not hits(path,times,end,duration,low,high,.32+tolerance)
    assert not hits(path,times,start,end,low+20,high+20,.32+tolerance)
    # Find a real close-front ground-centre outside the swept capsule surface:
    # it must be eligible through the assist despite not touching the ribbon.
    assist_only = None
    for x,z in ((-.9,.5),(-1.,.3),(-.7,.8),(0.,.3),(.3,.3)):
        near_low,near_high = np.array([x,.32,z]),np.array([x,.98,z])
        if close_front(x,z,0) and not hits(path,times,start,end,near_low,near_high,.32+tolerance):
            assist_only = (x,z)
            break
    assert assist_only is not None
    # Assist cannot bypass timing, wall rejection, or an already-used hit ID.
    assist_contact = lambda active, clear, last_id: active and clear and last_id != 1 and close_front(*assist_only,0)
    assert assist_contact(True,True,0)
    assert not assist_contact(False,True,0)
    assert not assist_contact(True,False,0)
    assert not assist_contact(True,True,1)
    # Shared strip geometry also supplies a conservative per-update broad phase.
    for a, b in strips(path,times,start,end):
        bounds = np.concatenate((a,b))
        assert np.all(bounds.min(axis=0) <= a) and np.all(bounds.max(axis=0) >= b)
    # Even one 1.5s tick processes the whole strike; partitioning the interval
    # preserves its geometry. A hit ID suppresses later contacts in that swing.
    for dt in (1/30,1/60,1/144,1.5):
        before, last_id, received, covered = 0.,0,0,0.
        while before < duration:
            after = min(duration,before+dt)
            left,right = max(start,before),min(end,after)
            if right > left:
                covered += right-left
                if last_id != 1 and hits(path,times,left,right,low,high,.32+tolerance):
                    last_id,received = 1,received+1
            before = after
        assert received == 1 and abs(covered-(end-start)) < 1e-8, (dt,received,covered)
    # The trail persists after the strike without exposing a damage interval.
    assert list(strips(path,times,end+.05-lifetime,end))
    assert not list(strips(path,times,end+.05,end+.1))
    assert hits(path,times,start,end,low,high,.32+tolerance)  # A new attack ID can hit again.

    # Synthetic full-height wall uses the same ClearSight + radial clipping
    # contract as the cave. A target geometrically touching a strip behind
    # that wall must be rejected before damage; this is not a live cave test.
    wall_x = float(point[0])*.5
    if abs(wall_x) < .001:
        wall_x = .001
    visible = lambda p: p[0]/wall_x < 1
    assert not visible(point)
    blocked_path = path.copy()
    for blade in blocked_path:
        for marker in blade:
            if not visible(marker):
                marker[0:3:2] *= (wall_x/marker[0])*.999
    assert all(visible(p) for p in blocked_path.reshape(-1,3))
    assert not (visible(point) and hits(blocked_path,times,start,end,low,high,.32+tolerance))

    # Rotating/translating/scaling player and target together preserves contact.
    for yaw in (0.,.4,1.57,3.14,-2.4):
        r = Rotation.from_rotvec([0,-yaw,0]).as_matrix()
        origin = np.array([180.,2.,-95.])
        transformed = path@r.T*1.3+origin
        assert hits(transformed,times,start,end,r@low*1.3+origin,r@high*1.3+origin,(.32+tolerance)*1.3)

    world = (root/'SimpleGame/PrototypeWorld.cpp').read_text(encoding='utf-8')
    cave = (root/'SimpleGame/PrototypeCrystalCave.cpp').read_text(encoding='utf-8')
    scene = (root/'SimpleGame/PrototypeScene.cpp').read_text(encoding='utf-8')
    equipment = (root/'SimpleGame/PrototypeEquipment.cpp').read_text(encoding='utf-8')
    project = (root/'SimpleGame/SimpleGame.vcxproj').read_text()
    assert 'axe.blade' in project
    assert world.count('UpdatePlayerAttackSweep(previousAttackTime);') == 1
    assert 'm_playerAttackPath' in world and 'm_renderer.PlayerBlade(' in world
    assert 'clipWall(PlayerAttack::ExpandReach(point, origin))' in world
    assert 'PlayerAttack::InCloseRange(' in cave and 'PlayerAttack::CloseEdge(' in world
    assert cave.index('if (closeFront)') < cave.index('return false; // Cheap AABB')
    assert 'm_playerAttackCloseEdges' in scene
    assert 'm_caveLayout.ClearSight(' in world and 'm_caveLayout.ClearSight(' in cave
    assert 'monster.lastPlayerAttack = m_playerAttackId;' in cave
    assert 'PlayerAttack::HitsCapsule(' in cave and 'PlayerAttack::Strip(' in cave
    assert 'PlayerAttack::Strip(' in scene and 'm_playerAttackPath' in scene
    assert 'elapsed - PlayerAttack::TrailLifetime' in scene
    assert 'const auto pose = PlayerCombatPose(phase, walkBlend, runBlend, elapsed,' in equipment
    assert 'PlayerShieldPose::Apply(PlayerPose(' in (root/'SimpleGame/PrototypePlayerModel.cpp').read_text(encoding='utf-8')
    assert 'const auto transform = EquipmentTransform(pose, kind);' in equipment
    for source in (world,cave,scene):
        assert 'CrossedImpact' not in source and 'PlayerAttack::InRange' not in source
        assert 'm_playerAttackImpact' not in source
    assert 'DrawPlayerAttackRange' not in scene
    player_hit = (root/'SimpleGame/PrototypePlayerHit.cpp').read_text(encoding='utf-8')
    assert 'CancelPlayerAttack();' in world and cave.count('CancelPlayerAttack();') + player_hit.count('CancelPlayerAttack();') >= 4
    print(json.dumps(dict(marker_points=7,marker_mesh_error_metres=float(marker_error),
                          sweep_steps=steps,strike=[start,end],trail_lifetime=lifetime,
                          horizontal_reach_scale=reach_scale,close_front_metres=close_range,
                          assist_only_test_position=assist_only,
                          skipped_frame_hit_once=True,rotation_scale_checks=True,
                          reference_capsule_geometry=True,static_wiring_checks=True),indent=2))
    print(f'Independent segment/triangle checks: 80; worst squared-distance error: {worst:.3g}')


if __name__ == '__main__':
    main()
