// Production helper/callback translations, not a native GLFW window or C++ build.
'use strict';
const assert=require('node:assert/strict'),fs=require('node:fs');
const read=p=>fs.readFileSync(p,'utf8');
const helper=read('SimpleGame/ApplicationInput.h'),app=read('SimpleGame/SimpleGame.cpp');
const official=read('ThirdParty/GLFW/3.5.1/include/GLFW/glfw3.h');
const tokens={};
for(let pass=0;pass<3;++pass)for(const m of official.matchAll(/^#define[ \t]+(GLFW_[A-Z0-9_]+)[ \t]+(0x[0-9a-fA-F]+|-?\d+|GLFW_[A-Z0-9_]+)[ \t]*(?:\/\*.*?\*\/)?\r?$/gm)) {
 const n=Number(m[2]);if(Number.isFinite(n))tokens[m[1]]=n;else if(m[2] in tokens)tokens[m[1]]=tokens[m[2]];
}
for(const name of ['GLFW_KEY_EQUAL','GLFW_MOD_SHIFT','GLFW_MOD_CONTROL','GLFW_KEY_LAST','GLFW_PRESS','GLFW_RELEASE'])
 assert.ok(name in tokens,name);
tokens.DebugRemoveEssenceCommand=Number(helper.match(/DebugRemoveEssenceCommand = (\d+)/)[1]);
function body(src,signature) {
 const at=src.indexOf(signature);assert.ok(at>=0,signature);const start=src.indexOf('{',at);let depth=1,i=start+1;
 while(depth){if(src[i]==='{')++depth;if(src[i]==='}')--depth;++i;assert.ok(i<=src.length);}
 return src.slice(start+1,i-1);
}
const clamp=(v,a,b)=>Math.max(a,Math.min(v,b));
function convert(s) {
 return s.replace(/static_cast<(?:int|double|unsigned char)>/g,'')
  .replace(/\(std::numeric_limits<int>::min\)\(\)/g,'-2147483648')
  .replace(/\(std::numeric_limits<int>::max\)\(\)/g,'2147483647')
  .replace(/std::isfinite/g,'Number.isFinite').replace(/std::floor/g,'Math.floor').replace(/std::trunc/g,'Math.trunc')
  .replace(/\(std::clamp\)/g,'clamp').replace(/const double /g,'const ')
  .replace(/'(\\.|[^'])'/g,(_,c)=>String(c[0]==='\\' ? {t:9,b:8,n:10,r:13}[c[1]] : c.charCodeAt(0)));
}
const names=Object.keys(tokens),values=Object.values(tokens);
function fn(sig,args,transform=s=>s) {
 const raw=Function(...names,'clamp',...args,transform(convert(body(helper,sig))));
 // C++ integer casts have no distinct negative zero.
 return (...a)=>{const value=raw(...values,clamp,...a);return value===0 ? 0 : value;};
}
const command=fn('inline unsigned char Command(',['key','modifiers']);
const pixel=fn('inline int PixelCoordinate(',['coordinate','pixels','windowUnits']);
const scroll=fn('inline int ScrollSteps(',['state','offset'],s=>s.replace(/\bremainder\b/g,'state.remainder'));
for(let i=0;i<26;++i)for(const modifiers of [0,tokens.GLFW_MOD_SHIFT,tokens.GLFW_MOD_CONTROL])
 assert.equal(command(tokens.GLFW_KEY_A+i,modifiers),97+i);
for(let i=0;i<10;++i)assert.equal(command(tokens.GLFW_KEY_0+i,0),48+i);
for(const [key,mods,value] of [['TAB',0,9],['ESCAPE',0,27],['BACKSPACE',0,8],['EQUAL',0,61],['EQUAL',tokens.GLFW_MOD_SHIFT,43],
 ['MINUS',0,45],['MINUS',tokens.GLFW_MOD_SHIFT,95],['KP_ADD',0,43],['KP_SUBTRACT',0,45],['LEFT_BRACKET',0,91],['RIGHT_BRACKET',0,93]])
 assert.equal(command(tokens['GLFW_KEY_'+key],mods),value,key);
assert.equal(command(-1,0),0);assert.equal(command(tokens.GLFW_KEY_F1,0),0);
assert.equal(command(tokens.GLFW_KEY_DELETE,0),0);
assert.equal(command(tokens.GLFW_KEY_DELETE,tokens.GLFW_MOD_CONTROL),0);
assert.equal(command(tokens.GLFW_KEY_DELETE,tokens.GLFW_MOD_SHIFT),tokens.DebugRemoveEssenceCommand);
for(const scale of [1,1.25,1.5,2])for(const x of [0,17.2,400,799.9,-.1,800])
 assert.equal(pixel(x,800*scale,800),Math.floor(x*scale));
assert.equal(pixel(4,0,800),-1);assert.equal(pixel(4,800,0),-1);
for(const v of [NaN,Infinity,-Infinity])assert.equal(pixel(v,800,800),-1);
assert.equal(pixel(1e30,800,800),2147483647);assert.equal(pixel(-1e30,800,800),-2147483648);
const remainder={remainder:0};
assert.deepEqual([.25,.25,.25,.25].map(v=>scroll(remainder,v)),[0,0,0,1]);
assert.deepEqual([-.5,-.5].map(v=>scroll(remainder,v)),[0,-1]);
assert.equal(scroll(remainder,1000),8);assert.equal(remainder.remainder,0);
assert.equal(scroll(remainder,NaN),0);
let keyBody=body(app,'void KeyCallback(').replace(/keys\[/g,'state.keys[').replace(/!focused/g,'!state.focused')
 .replace('if (!world)', 'if (state.onTitle)')
 .replace('ApplyTitleAction(titleScreen.Key(key));', 'state.titleKeys.push(key);')
 .replace('SpecialKey(key,modifiers);','state.specials.push([key,modifiers]);')
 .replace('else if (const auto command=ApplicationInput::Command(key,modifiers)) KeyDown(command,modifiers);',
 'else { const c=commandOf(key,modifiers);if(c)state.commands.push([c,modifiers]); }');
const callback=Function(...names,'commandOf','state','key','action','modifiers',keyBody);
const state={keys:[],focused:true,commands:[],specials:[],onTitle:false,titleKeys:[]};
const send=(key,action,mods=0)=>callback(...values,command,state,key,action,mods);
send(tokens.GLFW_KEY_W,tokens.GLFW_PRESS);send(tokens.GLFW_KEY_W,tokens.GLFW_REPEAT);
assert.equal(state.commands.length,1);assert.equal(state.keys[tokens.GLFW_KEY_W],true);
send(tokens.GLFW_KEY_W,tokens.GLFW_RELEASE,tokens.GLFW_MOD_SHIFT);
assert.equal(state.keys[tokens.GLFW_KEY_W],false,'release uses physical key, not modified character');
send(tokens.GLFW_KEY_F11,tokens.GLFW_PRESS);assert.deepEqual(state.specials,[[tokens.GLFW_KEY_F11,0]]);
send(tokens.GLFW_KEY_F12,tokens.GLFW_PRESS,tokens.GLFW_MOD_SHIFT);
send(tokens.GLFW_KEY_F12,tokens.GLFW_REPEAT,tokens.GLFW_MOD_SHIFT);
send(tokens.GLFW_KEY_F12,tokens.GLFW_RELEASE);
send(tokens.GLFW_KEY_F12,tokens.GLFW_PRESS);
assert.deepEqual(state.specials.slice(1),[[tokens.GLFW_KEY_F12,tokens.GLFW_MOD_SHIFT],[tokens.GLFW_KEY_F12,0]]);
assert.match(body(app,'void SpecialKey('),
 /GLFW_KEY_F12\)\s*\{\s*if \(modifiers & GLFW_MOD_SHIFT\)\s*world->ToggleDebugInvulnerability\(\);\s*else\s*world->PreviewStatusMessage\(\);/);
send(tokens.GLFW_KEY_DELETE,tokens.GLFW_PRESS);
send(tokens.GLFW_KEY_DELETE,tokens.GLFW_RELEASE);
assert.equal(state.commands.length,1);
send(tokens.GLFW_KEY_DELETE,tokens.GLFW_PRESS,tokens.GLFW_MOD_SHIFT);
send(tokens.GLFW_KEY_DELETE,tokens.GLFW_REPEAT,tokens.GLFW_MOD_SHIFT);
send(tokens.GLFW_KEY_DELETE,tokens.GLFW_RELEASE);
assert.deepEqual(state.commands.splice(1),[[tokens.DebugRemoveEssenceCommand,tokens.GLFW_MOD_SHIFT]]);
state.focused=false;send(tokens.GLFW_KEY_A,tokens.GLFW_PRESS);assert.equal(state.keys[tokens.GLFW_KEY_A],undefined);
send(-1,tokens.GLFW_PRESS);send(9999,tokens.GLFW_PRESS);assert.equal(state.commands.length,1);
state.focused=true;state.onTitle=true;
send(tokens.GLFW_KEY_ENTER,tokens.GLFW_PRESS);
send(tokens.GLFW_KEY_ENTER,tokens.GLFW_REPEAT);
send(tokens.GLFW_KEY_F11,tokens.GLFW_RELEASE);send(tokens.GLFW_KEY_F11,tokens.GLFW_PRESS);
assert.deepEqual(state.titleKeys,[tokens.GLFW_KEY_ENTER,tokens.GLFW_KEY_F11]);
assert.equal(state.specials.length,3,'title input stays outside gameplay shortcuts');
assert.match(body(app,'void KeyDown('),
 /SleepKey\(lower\)[\s\S]*?lower == ApplicationInput::DebugRemoveEssenceCommand\)\s*\{\s*world->DebugRemoveEssence\(\);\s*return;\s*\}[\s\S]*?EconomyKey/);
assert.match(body(app,'void KeyDown('), /if \(lower == 'x'\)\s*world->ToggleNpcTime\(\(modifiers & GLFW_MOD_SHIFT\) != 0\);/);
const toggleNpcTime=Function('m_crystalCave','shift','m_npcPaused',
    body(read('SimpleGame/PrototypeNpcs.cpp'),'void PrototypeWorld::ToggleNpcTime(')
        .replace('return;', 'return m_npcPaused;')
        .replace(/if \(m_crystalCave\)\s*m_systemMessages\.Push\([\s\S]*?\);/,'') + 'return m_npcPaused;');
assert.equal(toggleNpcTime(true,false,false),false,'plain X beside the loot key cannot freeze cave NPCs');
assert.equal(toggleNpcTime(true,true,false),true,'Shift+X still allows intentional debug pauses');
assert.equal(toggleNpcTime(true,true,true),false,'Shift+X resumes the cave NPC simulation');
assert.equal(toggleNpcTime(false,false,false),true,'city observation keeps its existing X shortcut');
const cave=read('SimpleGame/PrototypeCrystalCave.cpp');
assert.match(body(cave,'void PrototypeWorld::EnterCrystalCave('), /ClearCaveGeometry\(\);\s*m_npcPaused = false;[\s\S]*?UpdateCaveExplorers\(0\);/);
assert.match(body(cave,'void PrototypeWorld::DrawCaveHud('), /m_npcPaused \? std::wstring\(L"[^"\n]*Shift\+X[^"\n]*"\)/);
const focus=body(app,'void Focus(');
assert.ok(focus.includes('keys.fill(false)')&&focus.includes('world->PointerOutside()')&&focus.includes('lastTick='));
const mouse=body(app,'void Mouse(');
assert.ok(mouse.indexOf('UpdatePointer(x,y)')<mouse.indexOf('world->EconomyClick(px, py)'));
assert.ok(mouse.includes('GLFW_MOD_CONTROL')&&mouse.includes('action != GLFW_PRESS'));
const loop=body(app,'while (!glfwWindowShouldClose(window))');
assert.doesNotMatch(app, /glfwSetWindowShouldClose\(/, 'keyboard input cannot request application exit');
assert.match(read('SimpleGame/PrototypeCrystalCave.cpp'), /key == 'm' \|\| \(key == 27 && m_caveMapOpen\)/);
assert.match(read('SimpleGame/PrototypeTransport.cpp'), /if \(key == 27 \|\| key == 8\)\s*\{\s*m_transportMenu = m_transportDestination = -1/);
assert.equal((loop.match(/Display\(\)/g)||[]).length,1);assert.equal((loop.match(/glfwPollEvents\(\)/g)||[]).length,1);
assert.ok(!/glFinish|glReadPixels|sleep_for|Sleep\(|glfwSwapBuffers/.test(loop));
assert.equal((body(app,'void Display(').match(/glfwSwapBuffers\(window\)/g)||[]).length,1);
assert.ok(app.includes('glfwWaitEventsTimeout(.1)')&&app.includes('if (!focused) glfwWaitEventsTimeout(.03)'));
const resize=body(app,'void FramebufferSize(');assert.ok(resize.includes('changed && width>0 && height>0'));
assert.ok(body(app,'void UpdatePointer(').includes('ApplicationInput::PixelCoordinate'));
assert.ok(!/glut[A-Z]|GLUT_|GetAsyncKeyState|ScreenToClient|GetForegroundWindow|wglSwapInterval/.test(app));
const lifetime=body(app,'~WindowLifetime(');
assert.ok(lifetime.indexOf('Release()')<lifetime.indexOf('glfwDestroyWindow'));
assert.ok(lifetime.indexOf('glfwDestroyWindow')<lifetime.indexOf('glfwTerminate'));
console.log('GLFW input: production key/coordinate/wheel/callback translations and lifetime/loop contracts passed; no native run.');
