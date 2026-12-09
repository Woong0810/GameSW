// Renderer geometry expression/source-contract audit; no OpenGL or C++ execution.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const hudLayout=fs.readFileSync('SimpleGame/CaveHudLayout.h','utf8');
const hudCoordinates=Object.fromEntries([...hudLayout.matchAll(/\b(\w+) = ([\d.]+)/g)].map(m=>[m[1],Number(m[2])]));
const read = name => fs.readFileSync(`SimpleGame/${name}`, 'utf8').replace(/CaveHud::(\w+)/g,(_,key)=>{
    assert.ok(key in hudCoordinates,key); return String(hudCoordinates[key]);
});
const image = read('PrototypeUiImage.cpp');
const hud = read('PrototypeInventoryHud.cpp');
const economy = read('PrototypeEconomy.cpp');
const renderHeader = read('PrototypeRenderer.h');
const widget = read('UiAssets.h');
const input = read('SimpleGame.cpp');
const single = image.slice(image.indexOf('bool PrototypeRenderer::UiImage('),image.indexOf('bool PrototypeRenderer::UiNineSlice('));
const rhs = single.match(/const float right = ([^;]+);/)[1];
for(const portion of [0,.001,.1,.25,.5,.9,1])
    for(const w of [1,10,280,320,1920]) {
        const x=17.25;
        const right=Function('x','w','portion',`return ${rhs};`)(x,w,portion);
        assert.ok(Math.abs(right-x-w*portion) < 1e-9);
    }
assert.ok(single.includes('vertex(right, y, portion, 0)'));
assert.ok(single.includes('vertex(right, y + h, portion, 1)'));
assert.ok(single.includes('if (portion == 0)') && single.includes('!std::isfinite(portion)'));
assert.ok(image.includes('const auto &texture = CachedUiImage(path)'));
assert.equal((image.match(/LoadUiImage\(path\)/g)||[]).length,1,'one shared load/cache entry path');
assert.ok(image.includes('m_uiImages.emplace(path, texture)'), 'failed loads are negatively cached');
assert.ok(image.includes('glGenerateMipmap(GL_TEXTURE_2D)'));
const nine = image.slice(image.indexOf('bool PrototypeRenderer::UiNineSlice('));
for(const width of [1,2,20,44,360,1920])
    for(const height of [1,2,14,28,44,384,1080]) {
        const border=10, sourceBorder=20, texture={width:720,height:768}, x=3,y=7;
        const evaluate = expr => Function('border','sourceBorder','width','height','texture','x','y','bx','by','su','sv',
            `return ${expr.replace(/\(std::min\)/g,'Math.min').replace(/(\d+(?:\.\d*)?)f\b/g,'$1')};`);
        const dimensions = nine.match(/const float bx = ([^,]+\([^;]+?\)), by = ([^;]+);/);
        assert.ok(dimensions);
        const bx=evaluate(dimensions[1])(border,sourceBorder,width,height,texture,x,y);
        const by=evaluate(dimensions[2])(border,sourceBorder,width,height,texture,x,y);
        const arrays=nine.match(/const float xs\[\] = \{([^}]+)\};\s*const float ys\[\] = \{([^}]+)\};/);
        const xs=evaluate(`[${arrays[1]}]`)(border,sourceBorder,width,height,texture,x,y,bx,by);
        const ys=evaluate(`[${arrays[2]}]`)(border,sourceBorder,width,height,texture,x,y,bx,by);
        for(const axis of [xs,ys]) for(let i=1;i<4;++i) assert.ok(axis[i]>=axis[i-1]);
        assert.equal(xs.at(-1)-xs[0],width);assert.equal(ys.at(-1)-ys[0],height);
        assert.ok(xs[1]-xs[0] <= border && ys[1]-ys[0] <= border);
    }
for(const asset of ['ui_inventory_window','ui_stats_detail_overlay','ui_hover_tooltip',
    'ui_bag_slot_normal','ui_bag_slot_hover','ui_equipment_slot_normal','ui_equipment_slot_hover',
    'ui_shop_slot_normal','ui_shop_slot_hover','ui_close_tab_button','ui_stat_toggle_normal','ui_stat_toggle_hover'])
    assert.ok(hud.includes(`Asset::${asset}`),asset);
for(const asset of ['ui_shop_window','ui_repair_window','ui_exchange_window','ui_message_log_panel',
    'ui_trade_tab_active','ui_trade_tab_inactive','ui_button_normal','ui_button_hover','ui_button_pressed','ui_button_disabled'])
    assert.ok(economy.includes(`Asset::${asset}`),asset);
assert.ok(widget.includes('ratio = std::isfinite(ratio)'));
assert.ok(widget.includes('tint, ratio, true'));
assert.ok(input.includes('world->PointerButton(action == GLFW_PRESS)'));
assert.ok(read('PrototypeWorld.cpp').includes('m_pointerLeftDown = false'));
assert.ok(renderHeader.includes('Color tint = {1, 1, 1, 1}, float portion = 1.f, bool stretch = false'));
for (const code of [hud,read('PrototypePlayerHit.cpp')]) {
    assert.ok(code.includes('ui_bar_fill_stamina') && code.includes('stamina.Ratio(staminaMaximum)'), 'actual stamina ratio');
}
// Enlarged status icons: one screen-space rectangle for draw and hover, including paired/modal scaling.
const worldHeader = read('PrototypeWorld.h'), scene = read('PrototypeScene.cpp');
const constants = Object.fromEntries([...worldHeader.matchAll(/\b((?:Info|Hud)Status(?:X|Y|Size)) = ([\d.]+)/g)]
    .map(m => [m[1],Number(m[2])]));
assert.equal(constants.InfoStatusSize,32); assert.equal(constants.HudStatusSize,36);
assert.ok(constants.InfoStatusY >= 250 && constants.InfoStatusY+constants.InfoStatusSize < 289);
assert.ok(constants.HudStatusY >= 175 && constants.HudStatusY+constants.HudStatusSize < hudCoordinates.TorchY);
const infoStamina = worldHeader.match(/InfoStaminaBar\(\) \{ return \{([^}]+)\};/)[1].split(',').map(Number);
assert.deepEqual(infoStamina,[374,215,234,16]);
const hitHud = read('PrototypePlayerHit.cpp'),shieldHud = read('PrototypeShield.cpp');
const resourceRows = [...hitHud.matchAll(/UiAssets::Asset::ui_bar_fill_(?:hp|stamina|satiety|durability),36,(\d+)\+offset,width,(\d+)/g)]
    .map(m=>[Number(m[1]),Number(m[2])]);
const durabilityRow = shieldHud.match(/const float y = (\d+)\+CaveHudOffset\(\);\s*UiAssets::Bar\(m_renderer,UiAssets::Asset::ui_bar_fill_durability,36,y,140,(\d+)/);
resourceRows.push([Number(durabilityRow[1]),Number(durabilityRow[2])]);
assert.equal(resourceRows.length,5);
assert.match(hitHud, /soulRatio = soulMaximum > 0 \? soul \/ static_cast<float>\(soulMaximum\) : 0.f;\s*UiAssets::Bar\([^;]*soulRatio/);
for(let i=1;i<resourceRows.length;++i)
    assert.ok(resourceRows[i-1][0]+resourceRows[i-1][1] < resourceRows[i][0], 'HUD resource rows do not overlap');
assert.ok(resourceRows.at(-1)[0]+resourceRows.at(-1)[1] < constants.HudStatusY);
assert.ok(hudCoordinates.TorchY + 20 < hudCoordinates.PanelY + hudCoordinates.PanelHeight);
assert.ok(hudCoordinates.PanelY + hudCoordinates.PanelHeight < hudCoordinates.LootY);
const boundsBody = hud.match(/InventoryUi::Rect PrototypeWorld::UiStatusBounds\([^)]*\)\s*\{\s*return \{([^}]+)\};/)[1];
const bounds = Function('x','y','size','index',`return [${boundsBody.replace('static_cast<float>(index)','index').replace(/(\d+(?:\.\d*)?)f\b/g,'$1')}];`);
for (const scale of [.6,.75,1,1.35,2]) for (const origin of [0,100,644]) {
    const [x,y,size] = [origin+constants.InfoStatusX*scale,constants.InfoStatusY*scale,constants.InfoStatusSize*scale];
    for(let i=0;i<4;++i) {
        const r=bounds(x,y,size,i);
        assert.equal(r[2],32*scale);assert.equal(r[3],32*scale);
        assert.ok(r[1]+r[3] <= 289*scale, 'icons leave room for wallet and bag');
        if(i<3) assert.ok(r[0]+r[2] < bounds(x,y,size,i+1)[0]);
        assert.ok(r[0]+r[2] <= origin+628*scale);
    }
}
assert.ok(hud.includes('const auto rect = UiStatusBounds(x,y,size,i)'));
assert.ok(hud.includes('UiStatusBounds(x,y,size,i).Contains('));
assert.ok(hud.includes('DrawUiTooltip(icons[i].description,icons[i].path)'));
assert.ok(hud.includes('DrawUiStatusTooltip(layout.X(InfoStatusX),layout.Y(InfoStatusY),InfoStatusSize*layout.scale)'));
assert.ok(scene.indexOf('DrawUiStatusTooltip(HudStatusX,HudStatusY+offset,HudStatusSize)') > scene.indexOf('DrawShieldHud();'));
assert.ok(scene.includes(`InventoryUi::Rect{36,${hudCoordinates.StaminaY}+offset,`));
assert.ok(scene.includes('if (m_crystalCave && m_showHud && !m_caveMapOpen)'));
assert.ok(hud.includes('survival.MovementScale()') && hud.includes('붕대를 사용하면 출혈 해제') && hud.includes('약초를 사용하면 마비독 해제'));
assert.ok(read('SimpleGame.vcxproj').includes('$(ProjectDir)Assets\\UI\\runtime\\*.png'));
console.log('UI asset render audit passed: clipped-fill expressions, bounded nine-slice geometry, cached image paths, states and build-copy contracts. C++/OpenGL/game not executed.');
