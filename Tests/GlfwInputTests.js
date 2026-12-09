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
 ['MINUS',0,45],['MINUS',tokens.GLFW_MOD_SHIFT,95],['KP_ADD',0,43],['KP_SUBTRACT',0,45],['LEFT_BRACKET',0,0],['RIGHT_BRACKET',0,0]])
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
 .replaceAll('!world->InSceneTransition()', '!state.transitioning')
 .replaceAll('explorationGuide.IsOpen()', 'state.guideOpen')
 .replace('explorationGuide.Key(key);', 'state.guideKeys.push(key); if (key === GLFW_KEY_P) state.guideOpen = false;')
 .replace('OpenGuide(false);', 'state.guideOpen = true;')
 .replace('keys.fill(false);', 'state.keys.fill(false);')
 .replace('world->ToggleDebugInvulnerability();','++state.invulnerabilityToggles;')
 .replace('else if (const auto command=ApplicationInput::Command(key,modifiers)) KeyDown(command,modifiers);',
 'else { const c=commandOf(key,modifiers);if(c)state.commands.push([c,modifiers]); }');
const callback=Function(...names,'commandOf','state','key','action','modifiers',keyBody);
const state={keys:[],focused:true,commands:[],invulnerabilityToggles:0,onTitle:false,transitioning:false,titleKeys:[],
 guideOpen:false,guideKeys:[]};
const send=(key,action,mods=0)=>callback(...values,command,state,key,action,mods);
send(tokens.GLFW_KEY_W,tokens.GLFW_PRESS);send(tokens.GLFW_KEY_W,tokens.GLFW_REPEAT);
assert.equal(state.commands.length,1);assert.equal(state.keys[tokens.GLFW_KEY_W],true);
send(tokens.GLFW_KEY_W,tokens.GLFW_RELEASE,tokens.GLFW_MOD_SHIFT);
assert.equal(state.keys[tokens.GLFW_KEY_W],false,'release uses physical key, not modified character');
for(let i=1;i<=12;++i) {
 const key=tokens['GLFW_KEY_F'+i];
 send(key,tokens.GLFW_PRESS);
 send(key,tokens.GLFW_RELEASE);
}
assert.equal(state.commands.length,1,'unmodified F1 through F12 are unbound');
assert.equal(state.invulnerabilityToggles,0);
send(tokens.GLFW_KEY_F12,tokens.GLFW_PRESS,tokens.GLFW_MOD_SHIFT);
send(tokens.GLFW_KEY_F12,tokens.GLFW_REPEAT,tokens.GLFW_MOD_SHIFT);
send(tokens.GLFW_KEY_F12,tokens.GLFW_RELEASE);
assert.equal(state.invulnerabilityToggles,1);
state.transitioning=true;
send(tokens.GLFW_KEY_F12,tokens.GLFW_PRESS,tokens.GLFW_MOD_SHIFT);
send(tokens.GLFW_KEY_F12,tokens.GLFW_RELEASE);
assert.equal(state.invulnerabilityToggles,1,'no debug actions during scene transitions');
state.transitioning=false;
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
assert.equal(state.invulnerabilityToggles,1,'title input stays outside gameplay shortcuts');
state.onTitle=false;
send(tokens.GLFW_KEY_P,tokens.GLFW_PRESS);
send(tokens.GLFW_KEY_P,tokens.GLFW_REPEAT);
assert.equal(state.guideOpen,true);
send(tokens.GLFW_KEY_RIGHT,tokens.GLFW_PRESS);
send(tokens.GLFW_KEY_F12,tokens.GLFW_PRESS,tokens.GLFW_MOD_SHIFT);
assert.deepEqual(state.guideKeys,[tokens.GLFW_KEY_RIGHT,tokens.GLFW_KEY_F12]);
assert.equal(state.invulnerabilityToggles,1,'the guide consumes gameplay shortcuts');
send(tokens.GLFW_KEY_P,tokens.GLFW_RELEASE);
send(tokens.GLFW_KEY_P,tokens.GLFW_PRESS);
assert.equal(state.guideOpen,false);
assert.match(body(app,'void StartPlay('),/OpenGuide\(saved == nullptr\)/);
assert.match(body(app.slice(app.indexOf('void Display()')),'void Tick(float dt)'), /explorationGuide.IsOpen\(\)/);
const guide=read('SimpleGame/ExplorationGuide.cpp');
assert.match(body(guide,'void ExplorationGuide::Key('),/GLFW_KEY_LEFT: Activate\(Button::Previous\)[\s\S]*?GLFW_KEY_RIGHT: Activate\(Button::Next\)/);
assert.match(guide,/P 키로 이 안내를 언제든지 다시 열 수/);
const guideCode = source => source.replace(/Button::(\w+)/g,'"$1"').replace(/\bm_(page|open)\b/g,'state.$1')
    .replace(/static_cast<int>\(Pages.size\(\)\)/g,guide.match(/std::array<PageTitle,(\d+)> Pages/)[1]);
const enabled = Function('state','button',guideCode(body(guide,'bool ExplorationGuide::Enabled(')));
const activate = Function('state','Enabled','PointerOutside','button',guideCode(body(guide,'void ExplorationGuide::Activate(')));
const guideState = {page:0,open:true};
const turnPage = button => activate(guideState,action=>enabled(guideState,action),()=>{},button);
turnPage('Previous'); assert.equal(guideState.page,0);
turnPage('Next'); turnPage('Next'); turnPage('Next'); assert.equal(guideState.page,2);
turnPage('Previous'); assert.equal(guideState.page,1);
turnPage('Close'); assert.equal(guideState.open,false);
const gameplayKeys=body(app,'void KeyDown(');
assert.match(gameplayKeys,
 /SleepKey\(lower\)[\s\S]*?lower == ApplicationInput::DebugRemoveEssenceCommand\)\s*\{\s*world->DebugRemoveEssence\(\);\s*return;\s*\}[\s\S]*?EconomyKey/);
assert.match(gameplayKeys,/EconomyKey\(lower\) \|\| world->TransportKey\(lower\)[\s\S]*?LabyrinthKey\(lower, \(modifiers & GLFW_MOD_CONTROL\) != 0\)/);
assert.doesNotMatch(gameplayKeys,/lower\s*[=<>!]+\s*'[0-9bjxrhntyuopkl\[\]]'/,
 'scene and observation commands must have no gameplay fallback after menus and labyrinth keys');
assert.match(gameplayKeys,/LabyrinthKey\(lower\)\) \|\| world->CityMapKey\(lower\)\)\s*return;[\s\S]*?EconomyKey\(lower\)/);
const cityMapKey=Function('state','key',convert(body(read('SimpleGame/PrototypeHud.cpp'),'bool PrototypeWorld::CityMapKey('))
    .replace(/TownService::None/g,'0').replace(/\bm_\w+\b/g,'state.$&'));
const city={m_districtWorld:true,m_crystalCave:false,m_cityMapOpen:false,m_inventoryOpen:true,
    m_dialogueNpc:0,m_townService:0,m_exchangeOpen:false,m_transportMenu:-1,m_townMealTime:0};
assert.equal(cityMapKey(city,109),true);
assert.equal(city.m_cityMapOpen,true);
assert.equal(city.m_inventoryOpen,false);
assert.equal(cityMapKey(city,102),true,'city map consumes world interaction');
assert.equal(cityMapKey(city,9),false,'Tab reaches the inventory handler');
assert.equal(cityMapKey(city,27),true);
assert.equal(city.m_cityMapOpen,false);
city.m_transportMenu=0;
assert.equal(cityMapKey(city,109),true);
assert.equal(city.m_cityMapOpen,false,'the map cannot cover the carriage menu');
city.m_crystalCave=true;
assert.equal(cityMapKey(city,109),false,'the labyrinth retains its own map handling');
const cave=read('SimpleGame/PrototypeCrystalCave.cpp');
assert.match(body(cave,'void PrototypeWorld::EnterCrystalCave('), /ClearCaveGeometry\(\);\s*m_npcPaused = false;[\s\S]*?UpdateCaveExplorers\(0\);/);
assert.doesNotMatch(body(cave,'bool PrototypeWorld::LabyrinthKey('), /key == 'c'|CaveFocus/);
assert.doesNotMatch(body(cave,'void PrototypeWorld::DrawCaveHud('), /Shift\+X|C 시야|H 범위|Ctrl\+[1-3]/);
const focus=body(app,'void Focus(');
assert.ok(focus.includes('keys.fill(false)')&&focus.includes('world->PointerOutside()')&&focus.includes('lastTick='));
const mouse=body(app,'void Mouse(');
assert.ok(mouse.indexOf('UpdatePointer(x,y)')<mouse.indexOf('world->EconomyClick(px, py)'));
assert.match(mouse,/if \(explorationGuide.IsOpen\(\)\)\s*\{[^}]*explorationGuide.Click[^}]*return;\s*\}[\s\S]*?world->StartPlayerAttack/);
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
