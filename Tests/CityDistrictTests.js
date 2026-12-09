'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const crypto = require('node:crypto');
const read = name => fs.readFileSync('SimpleGame/' + name, 'utf8');

const definitions = read('CityDistricts.h');
const plans = [...definitions.matchAll(/\{(-?\d+), (-?\d+), (-?\d+), (-?\d+), L"(\d+)구역/g)]
    .map(match => match.slice(1).map(Number));
assert.deepEqual(plans.map(p => p[4]), Array.from({length: 14}, (_, i) => i + 1));
const [firstPlaza, lastPlaza] = definitions.match(/HasPlaza.*district >= (\d+) && district <= (\d+)/).slice(1).map(Number);
assert.deepEqual([firstPlaza, lastPlaza], [7, 13]);

const planSource = read('PrototypeDistrictPlan.cpp');
const floats = list => list.split(',').map(n => parseFloat(n));
const levels = floats(planSource.match(/float levels\[\] = \{([^}]+)/)[1]);
const seams = [...planSource.match(/float seams\[4\]\[8\] = \{([\s\S]*?)\};/)[1].matchAll(/\{([^}]+)\}/g)]
    .map(m => floats(m[1]));
const mix = (a, b, t) => a + (b - a) * t;
const polar = (r, degrees) => [r * Math.cos(degrees*Math.PI/180), r * Math.sin(degrees*Math.PI/180)];
const arc = (radius, begin, end) => Array.from({length: Math.abs(end-begin)+1},
    (_, i) => polar(radius, begin+i*(end >= begin ? 1 : -1)));
const cross = ([ax, az], [bx, bz], [x, z]) => (bx-ax)*(z-az)-(bz-az)*(x-ax);
const inside = (polygon, [x,z]) => polygon.reduce((was, [ax, az], i) => {
    const [bx,bz] = polygon[(i+1)%polygon.length];
    return (az>z) !== (bz>z) && x < (bx-ax)*(z-az)/(bz-az)+ax ? !was : was;
}, false);
const imperial = 4*90*Math.sqrt(.7);
const city = read('PrototypeDistrictWorld.cpp');
const towerHeight = Number(read('PrototypeBuildingLibrary.h').match(/\bHeight = ([\d.]+);/)[1]);
const districtWallHeight = Number(definitions.match(/DistrictWallHeight = ([\d.]+)f/)[1]);
const outerWallHeight = Number(definitions.match(/OuterWallHeight = ([\d.]+)f/)[1]);
assert.ok(districtWallHeight > towerHeight && outerWallHeight > towerHeight);
assert.match(city,/AddCityWall\(m_boundary[^\n]+CityDistricts::OuterWallHeight\)/);
assert.match(city,/AddCityWall\(previous,next,CityDistricts::DistrictWallHeight\)/);
const coreSource = read('PrototypeDistrictCore.cpp');
const amenities = [...coreSource.matchAll(/case (\d+):[^]*?core\.half = \{([\d.]+), 0, ([\d.]+)\}/g)]
    .map(hit => hit.slice(1).map(Number));
const outlines = new Map();
let count = 0;
for (const [a,b,c,d,number] of plans) {
    const outer = number >= 7;
    const near = outer ? 700 : imperial, far = outer ? 1040 : 700;
    const boundary = number === 1 ? arc(imperial,0,359) : [...arc(far,c,d), ...arc(near,b,a)];
    outlines.set(number,boundary.map(p => p.map(value => 2*value)));
    const point = (t,u) => {
        if (number === 1) return [-224+448*u, -198+396*t];
        const inner = polar(near,mix(a,b,u)), outer = polar(far,mix(c,d,u));
        return inner.map((value,i) => mix(value,outer[i],t));
    };
    assert.ok(inside(boundary, number === 5 ? point(.965,seams[3][6]) : point(.035,seams[0][3])));
    for (let row=0; row<3; ++row) for (let col=0; col<7; ++col) {
        const lot = row*7+col;
        const corners = [point(levels[row],seams[row][col]), point(levels[row+1],seams[row+1][col]),
            point(levels[row+1],seams[row+1][col+1]), point(levels[row],seams[row][col+1])];
        if (cross(...corners.slice(0,3)) < 0) corners.reverse();
        const inset = corners.map(([x,z],i) => {
            const [px,pz] = corners[(i+3)%4], [nx,nz] = corners[(i+1)%4];
            const ax=x-px, az=z-pz, bx=nx-x, bz=nz-z;
            const u=[x-9*az/Math.hypot(ax,az),z+9*ax/Math.hypot(ax,az)];
            const v=[x-9*bz/Math.hypot(bx,bz),z+9*bx/Math.hypot(bx,bz)];
            const t=((v[0]-u[0])*bz-(v[1]-u[1])*bx)/(ax*bz-az*bx);
            return [2*(u[0]+ax*t),2*(u[1]+az*t)];
        });
        assert.ok(inset.every(([x,z],i) => inside(boundary,[x/2,z/2]) &&
            cross(inset[i],inset[(i+1)%4],inset[(i+2)%4]) > 0), `district ${number}, lot ${lot+1}`);
        const core = amenities.find(spec => spec[0] === lot);
        if (core && number !== 5 && number !== 7) {
            const center = [0,1].map(i => inset.reduce((sum,p) => sum+p[i]/4,0));
            const axis = Math.atan2(inset[2][1]-inset[1][1]+inset[3][1]-inset[0][1],
                inset[2][0]-inset[1][0]+inset[3][0]-inset[0][0]);
            const xHalf = core[1]+3+(lot === 5 ? 3 : 0), zHalf = core[2]+3;
            const cos = Math.cos(axis), sin = Math.sin(axis);
            const scale = Math.min(1,...inset.map(([x,z],i) => {
                const [endX,endZ] = inset[(i+1)%4], dx=endX-x, dz=endZ-z;
                return cross([x,z],[endX,endZ],center) /
                    (Math.abs(dx*sin-dz*cos)*xHalf + Math.abs(dx*cos+dz*sin)*zHalf);
            }));
            assert.ok(scale > .65 && scale <= 1, `district ${number}, lot ${lot+1}, scale ${scale}`);
        }
        ++count;
    }
}
assert.equal(count,294);
const adjacent = new Map(plans.map(p => [p[4],new Set()]));
const gateHalf = Number(definitions.match(/DistrictGateWidth = ([\d.]+)f/)[1])/2;
const roadHalf = Number(definitions.match(/DistrictRoadWidth = ([\d.]+)f/)[1])/2;
const walls = [], gates = [];
const wallRun = (from,to,step,point) => {
    const count = Math.ceil((to-from)/step);
    let p = point(from);
    for (let i=1; i<=count; ++i) {
        const q = point(mix(from,to,i/count));
        walls.push([p,q]);
        p = q;
    }
};
const connect = (a,b,center,normal,along) => {
    adjacent.get(a).add(b);
    adjacent.get(b).add(a);
    gates.push({a,b,center,normal,along});
};
const curved = (a,b,radius,start,end) => {
    const middle = (start+end)/2, halfAngle = Math.asin(gateHalf/radius)*180/Math.PI;
    assert.ok(start < middle-halfAngle && middle+halfAngle < end);
    wallRun(start,middle-halfAngle,2,d=>polar(radius,d));
    wallRun(middle+halfAngle,end,2,d=>polar(radius,d));
    connect(a,b,polar(radius,middle),polar(1,middle),polar(1,middle+90));
};
const straight = (a,b,start,end) => {
    const delta = end.map((v,i)=>v-start[i]), distance = Math.hypot(...delta);
    const along = delta.map(v=>v/distance);
    const point = t=>start.map((v,i)=>v+t*along[i]);
    wallRun(0,distance/2-gateHalf,50,point);
    wallRun(distance/2+gateHalf,distance,50,point);
    connect(a,b,point(distance/2),[-along[1],along[0]],along);
};
const innerRadius = 2*imperial, middleRadius = 1400, outerRadius = 2080;
for (const [a,b,,,number] of plans.slice(1,6)) curved(1,number,innerRadius,a,b);
for (const [a,b,c,d,i] of plans) {
    if (i === 1) continue;
    for (const [e,f,g,h,j] of plans) {
        if (j <= i) continue;
        if ((i>=7) === (j>=7)) {
            const inner = i>=7 ? middleRadius : innerRadius, outer = i>=7 ? outerRadius : middleRadius;
            if ((a-f)%360 === 0) straight(i,j,polar(inner,a),polar(outer,c));
            else if ((b-e)%360 === 0) straight(i,j,polar(inner,b),polar(outer,d));
        } else {
            for (const shift of [-360,0,360]) {
                const low = Math.max(c,e+shift), high = Math.min(d,f+shift);
                if (high > low) curved(i,j,middleRadius,low,high);
            }
        }
    }
}
const reached = new Set([7]);
for (const id of reached) for (const neighbor of adjacent.get(id)) reached.add(neighbor);
assert.equal(reached.size,14);
assert.deepEqual([...adjacent.get(14)].sort((a,b)=>a-b),[4,7,13]);
assert.ok(adjacent.get(7).has(5));
assert.ok(adjacent.get(6).has(9));
const hitsWall = point => walls.some(([a,b]) => {
    const dx=b[0]-a[0], dz=b[1]-a[1], length=Math.hypot(dx,dz);
    const x=point[0]-a[0], z=point[1]-a[1];
    const along=(dx*x+dz*z)/length, across=(dx*z-dz*x)/length;
    return Math.hypot(Math.max(0,-along-.05,along-length-.05),Math.max(0,Math.abs(across)-2)) < .4;
});
for (const {a,b,center,normal,along} of gates) {
    const at = (d,s)=>center.map((v,i)=>v+d*normal[i]+s*along[i]);
    const ends = [at(-18,0),at(18,0)];
    assert.ok(ends.some(p=>inside(outlines.get(a),p)) && ends.some(p=>inside(outlines.get(b),p)), `${a}–${b} throat`);
    for (let d=-18; d<=18; ++d) {
        for (const side of [-roadHalf,0,roadHalf]) assert.ok(!hitsWall(at(d,side)), `${a}–${b} road obstruction`);
    }
    for (const side of [-1,1]) assert.ok(hitsWall(at(0,side*(gateHalf+3))), `${a}–${b} missing wall`);
}
assert.match(city,/m_cityWallGrid\[z\*CityWallCells\+x\].push_back\(obstacle\)/);
assert.match(read('PrototypeWorld.cpp'),/m_cityWallGrid\[z\*CityWallCells\+x\][^]*?blocked\(m_obstacles\[wall\]\)/);
const cityMove = city.slice(city.indexOf('void PrototypeWorld::UpdatePlayerDistrict()'),
    city.indexOf('void PrototypeWorld::BuildDistrictLandmark('));
assert.match(cityMove,/DistrictAt\(m_player.x,m_player.z\)[^]*?m_activeDistrict = index\+1;/);
assert.doesNotMatch(cityMove,/m_player\s*=|ResetActors|SelectDistrictWorld|\.Spend\(/);
const travelSource = read('PrototypeRavigion.cpp');
const travel = travelSource.slice(travelSource.indexOf('void PrototypeWorld::TravelDistrict('),
    travelSource.indexOf('bool PrototypeWorld::InteractDistrict('));
assert.match(travel,/m_activeDistrict = destination;[^]*?VisitDistrictCore\(CityDistricts::StationLot\);/);
assert.doesNotMatch(travel,/SelectDistrictWorld|ResetActors|m_inventory\s*=|m_playerStats\s*=/);
assert.doesNotMatch(travelSource,/OpenDistrictCarriage|m_districtGate/);
assert.match(city,/playerDistance < 95[^]*?playerDistance < 35[^]*?LoadDistrictChunk/);
assert.match(city,/!chunk.active[^]*?m_sceneGraph.Remove\(roots\)[^]*?RememberCityNpc\(npc\)/);
assert.match(read('PrototypeNpcs.cpp'),/m_cityNpcMemory.find\(npc.identity\)[^]*?npc.rumors = saved->second.rumors/);
const hud = read('PrototypeHud.cpp');
assert.match(read('PrototypeDistrictPlan.cpp'),/Tri\(boundary\[indices\[0\]\][^;]*;\s*if \(connected\)\s*CityDistrict\(number\)\.groundFillEnd = m_faces.size\(\);/);
assert.match(city,/ConnectDistrictRoads\(\);\s*m_cityMapRoadCount = m_roads.size\(\);/);
assert.match(hud,/void PrototypeWorld::DrawCityMap\(\)[^]*?runtime\.groundFaceBegin[^]*?runtime\.groundFillEnd[^]*?m_cityMapRoadCount[^]*?project\(m_player\)/);
assert.match(hud,/center.x\+point.x\*scale,center.y\+point.z\*scale/);
assert.match(read('PrototypeScene.cpp'),/else if \(m_cityMapOpen\)\s*DrawCityMap\(\);\s*else\s*DrawCaveMap\(\);/);

// Check the endpoint mapping used for ranges, including touching removals and empty spans.
const spans = [[2,4],[4,6],[9,10]];
const keep = Array.from({length:14},(_,i)=>i).filter(i=>!spans.some(([a,b])=>a<=i && i<b));
const remap = i => i-spans.reduce((discarded,[a,b])=>discarded+(b<=i?b-a:0),0);
for (const [index,old] of keep.entries()) assert.equal(remap(old),index);
assert.equal(remap(14),keep.length);
assert.match(city,/BuildBlockNpcs\(index\)/);
assert.match(city,/case 11:\s*if \(CityDistricts::HasPlaza\(m_activeDistrict\)\)\s*BuildRavigionPlaza\(\);/);
assert.match(read('PrototypeRavigion.cpp'),/!CityDistricts::HasPlaza\(m_activeDistrict\)/);
assert.match(read('PrototypeCrystalCave.cpp'),/m_caveReturnDistrict = m_districtWorld && CityDistricts::HasPlaza\(m_activeDistrict\)[\s\S]*?ClearCaveGeometry\(\)/);
assert.match(read('PrototypeTransport.cpp'),/m_inventory.Spend\(BarbarianFare\)[\s\S]*?TravelDistrict\(m_transportDestination/);
assert.equal(new Set(Array.from({length:2},(_,page) => Array.from({length:7},(_,key) => page*7+key+1)).flat()).size,14);

const manifest = JSON.parse(read('Assets/Remaining/v001/manifest.json'));
const pack = fs.readFileSync('SimpleGame/Assets/Remaining/v001/geometry.pack');
assert.equal(pack.subarray(0,4).toString(),'RMV1');
assert.equal(manifest.pack_sha256, crypto.createHash('sha256').update(pack).digest('hex'));
assert.equal(pack.readUInt32LE(4),manifest.assets.filter(asset => asset.representation === 'mesh').length);
const ids = new Set();
let offset = 8;
while (offset < pack.length) {
    const id = pack.readUInt32LE(offset), faces = pack.readUInt32LE(offset+4);
    assert.ok(!ids.has(id) && faces >= 1 && faces <= 15000);
    ids.add(id);
    offset += 8+faces*56;
}
assert.equal(offset,pack.length);
for (const key of ['carnon_palace_core','gnome_windmill_tower','gnome_bridge_cart_deck','kiarbis_estate_front','district_npc_farm_apron'])
    assert.ok(ids.has(manifest.assets.find(asset => asset.key === key).id),key);
console.log(`Verified 14 district boundaries, 294 parcels, ${gates.length} open gates, and carriage/portal wiring.`);
