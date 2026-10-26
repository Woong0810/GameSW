// Offline wall/player bottleneck regression and production contracts, not C++ execution.
'use strict';
const assert=require('node:assert/strict'), fs=require('node:fs'), path=require('node:path');
const read=p=>fs.readFileSync(path.join(__dirname,'..',p),'utf8');
const source=read('SimpleGame/NpcSimulation.cpp');
const clamp=(v,a,b)=>Math.max(a,Math.min(b,v));
const dt=1/60, limit=1.8*dt, lane=.32;
function clear(a,b) {
    if(Math.min(a.x,b.x)<-.9 || Math.max(a.x,b.x)>.48) return false;
    const dx=b.x-a.x,dz=b.z-a.z,z=a.z-1.5,l=dx*dx+dz*dz;
    const t=l>1e-6?clamp(-(a.x*dx+z*dz)/l,0,1):0;
    return (a.x+dx*t)**2+(z+dz*t)**2>=.64**2-1e-5;
}
function step(s,withSideRecovery) {
    const before={x:s.x,z:s.z}, old=s.offset;
    s.hold=Math.max(0,s.hold-dt);
    s.probe=Math.max(0,s.probe-dt); if(!s.hold) s.slide=0;
    function restore() { s.x=before.x; s.z=before.z; s.offset=old; }
    function attempt(side,offset,advance) {
        restore();
        const q={x:before.x+side,z:before.z};
        if(Math.abs(side)>1e-6 && !clear(before,q)) return false;
        s.x=q.x; s.offset=offset;
        if(advance) {
            const dx=lane+offset-s.x,dz=6-s.z,l=Math.hypot(dx,dz),f=Math.min(1,1.4*dt/l);
            const next={x:s.x+dx*f,z:s.z+dz*f};
            if(!clear(q,next)) return false;
            s.x=next.x; s.z=next.z;
        }
        return true;
    }
    const target=s.hold>0?(withSideRecovery && s.slide?s.pass:-lane):.8;
    const side=clamp(target-old,-limit,limit);
    if(attempt(side,old+side,true)) return;
    if(withSideRecovery && s.slide && Math.abs(side)>1e-5 && attempt(side,old+side,false)) return;
    s.hold=.8;
    const inward=clamp(-before.x,-limit,limit),offset=clamp(before.x+inward-lane,-1.1,1.1);
    if(attempt(inward,offset,true)) return;
    if(withSideRecovery) {
        const preferred=target<old?-1:1; s.slide=0;
        if(s.probe<=0) {
            s.probe=.25;
            for(const direction of [preferred,-preferred]) for(const reach of [.4,.8,1.2]) {
                if(Math.abs(before.x+direction*reach)>lane+1.1+1e-4) continue;
                const q={x:before.x+direction*reach,z:before.z},ahead={x:q.x,z:q.z+.9};
                if(!clear(before,q) || !clear(q,ahead)) continue;
                const sideways=direction*limit;
                if(attempt(sideways,before.x+sideways-lane,true) || attempt(sideways,before.x+sideways-lane,false)) {
                    s.slide=direction; s.pass=before.x+direction*reach-lane; s.hold=2; return;
                }
            }
        }
    }
    if(Math.abs(inward)>1e-5 && attempt(inward,offset,false)) return;
    restore();
    if(withSideRecovery) {
        const back={x:before.x,z:before.z-Math.min(limit,1.4*dt)};
        if(clear(before,back)) s.z=back.z;
    }
}
const original={x:lane,z:0,offset:0,hold:0,slide:0,pass:0,probe:0}, fixed={...original};
for(let i=0;i<600;++i) {
    step(original,false); const before={x:fixed.x,z:fixed.z}; step(fixed,true);
    assert.ok(clear(before,fixed),'every committed leg stays clear of player and walls');
}
assert.ok(original.z<1.5,'fixture reproduces the former centerline deadlock');
assert.ok(fixed.z>5,`two-sided recovery passes the bottleneck without a new route: ${JSON.stringify(fixed)}`);
assert.ok(source.includes('for (float reach : {.4f, .8f, 1.2f})') && source.includes('for (float direction : {preferred, -preferred})'));
const recovery=source.slice(source.indexOf('void NpcSimulation::AdvanceStreet'),source.indexOf('std::uint32_t NpcSimulation::Random'));
assert.ok(!/PlanNode\(|goalNode\s*=|route\.clear|NpcActivity::Unreachable/.test(recovery.slice(recovery.indexOf('// Save only motion fields'))));
assert.ok(recovery.includes('clear(before, side)') && recovery.includes('restore();'));
assert.ok(read('SimpleGame/PrototypeNpcs.cpp').includes('NpcCollision::BoxClear(local(p), local(q)'));
const monitor=read('SimpleGame/PrototypeMonitor.cpp');
for(const field of ['blockedSeconds','routeCursor','routeLength']) assert.ok(monitor.includes(field));
const service=read('SimpleGame/PrototypeServiceBlock.cpp');
assert.ok(service.includes('shop({48, 0, 32}, -1, 0, L"마법 상점", Sign::Crystal)'));
assert.ok(service.includes('shop({76, 0, -17}, 1, 1, L"주점", Sign::Mug)'));
for(const name of ['NpcSimulation.cpp','NpcSimulation.h','PrototypeNpcs.cpp','PrototypeNpcMovement.cpp','PrototypeMonitor.cpp']) {
    const code=read(`SimpleGame/${name}`).replace(/\/\*[\s\S]*?\*\/|\/\/[^\r\n]*|(?:u8|[LuU])?"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'/g,'');
    const stack=[], match={')':'(',']':'[','}':'{'};
    for(const c of code) {
        if('([{'.includes(c)) stack.push(c);
        else if(')]}'.includes(c)) assert.equal(stack.pop(),match[c],name);
    }
    assert.equal(stack.length,0,name);
}
// This is a scalar motion model/source audit; exact screenshot and rendering need the user's build.
console.log(`NPC street recovery audit passed: original stuck z=${original.z.toFixed(2)}, fixed z=${fixed.z.toFixed(2)}; collision/route contracts and storefront placement. C++/game not executed.`);
