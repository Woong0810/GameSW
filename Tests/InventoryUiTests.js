// Execute the arithmetic/rectangle expressions from the production layout headers.
// This audits layout and input contracts, not C++ execution or visual/game behavior.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const read = path => fs.readFileSync(path, 'utf8');
const layout = read('SimpleGame/InventoryUiLayout.h');
const service = read('SimpleGame/TownServiceUi.h');
const economy = read('SimpleGame/PrototypeEconomy.cpp');
const hud = read('SimpleGame/PrototypeInventoryHud.cpp');
const scene = read('SimpleGame/PrototypeScene.cpp');
const input = read('SimpleGame/SimpleGame.cpp');
const constants = {};
for (const match of layout.matchAll(/static constexpr (?:float|int) ([^;]+);/g))
    for (const field of match[1].split(',')) {
        const [key, value] = field.split('=').map(s => s.trim());
        assert.ok(Number.isFinite(Number(value)), field);
        constants[key] = Number(value);
    }
const js = expr => expr.replace(/InventoryUi::Layout::/g, '')
    .replace(/(\d+(?:\.\d*)?)f\b/g, '$1').replace(/\(std::(min|max)\)/g, 'Math.$1')
    .replace(/\bslot\s*\/\s*(\d+)\b/g, 'Math.trunc(slot / $1)'); // C++ integer grid-row division.
function evaluate(expr, args = {}) {
    const context = {...constants, ...args};
    return Function(...Object.keys(context), `return (${js(expr)});`)(...Object.values(context));
}
function rectangle(source, name, index = 0) {
    const match = source.match(new RegExp(`\\b${name}\\(([^)]*)\\)\\s*\\{\\s*return\\s*\\{([^}]+)\\};`));
    assert.ok(match, `Production rectangle ${name}`);
    const args = {};
    if (match[1].trim()) args[match[1].trim().split(/\s+/).at(-1)] = index;
    if (match[2].includes('Panel()')) args.Panel = () => rectangle(service, 'Panel');
    const [x, y, w, h] = evaluate(`[${match[2]}]`, args);
    return {x, y, w, h};
}
const containsBody = layout.match(/bool Contains\([^)]*\) const\s*\{([^}]+)\}/)[1];
const contains = (rect, px, py) => Function('x','y','w','h','px','py',containsBody)
    (rect.x, rect.y, rect.w, rect.h, px, py);
const overlaps = (a,b) => a.x < b.x+b.w && a.x+a.w > b.x && a.y < b.y+b.h && a.y+a.h > b.y;
const within = (child, parent) => child.x >= parent.x && child.y >= parent.y &&
    child.x+child.w <= parent.x+parent.w && child.y+child.h <= parent.y+parent.h;
const {Width, Height, Gap, ServiceWidth, PageSize, VisibleRows} = constants;
const panel = rectangle(service, 'Panel');
assert.equal(panel.x, Width+Gap);
assert.equal(panel.w, ServiceWidth);
assert.equal(panel.h, Height);
const info = {x:0,y:0,w:Width,h:Height};
const bag = rectangle(layout, 'Bag');
const cells = Array.from({length:PageSize}, (_,i) => rectangle(layout, 'Item',i));
const columns = Number(layout.match(/slot % (\d+)/)[1]);
for (let i=0;i<cells.length;++i)
    assert.equal(cells[i].y,cells[Math.floor(i/columns)*columns].y, 'icons in one grid row share the same baseline');
const slots = Array.from({length:12}, (_,i) => rectangle(layout, 'EquipmentSlot',i));
const groups = Array.from({length:3}, (_,i) => rectangle(layout, 'GroupButton',i));
const controls = [...cells,...slots,...groups,rectangle(layout,'Close')];
for (const [i, rect] of controls.entries()) {
    assert.ok(within(rect, info));
    assert.ok(contains(rect,rect.x+rect.w/2,rect.y+rect.h/2));
    assert.ok(!contains(rect,rect.x+rect.w,rect.y+rect.h/2), 'shared edges do not trigger two icons');
    for (const other of controls.slice(i+1)) assert.ok(!overlaps(rect,other));
}
for (const cell of cells) assert.ok(within(cell,bag));
for (let i=0;i<VisibleRows;++i)
    assert.ok(within(rectangle(layout,'DetailRow',i),rectangle(layout,'Details')));
const servicePageSize = Number(service.match(/PageSize = (\d+)/)[1]);
const storeCells = Array.from({length:servicePageSize}, (_,i)=>rectangle(service,'Item',i));
for (const [i, rect] of storeCells.entries()) {
    assert.ok(within(rect,panel));
    assert.ok(!overlaps(rect,rectangle(service,'Buy')) && !overlaps(rect,rectangle(service,'Sell')));
    for (const other of storeCells.slice(i+1)) assert.ok(!overlaps(rect,other));
}
const constructor = layout.match(/: scale\(([\s\S]*?)\),\s*left\(([\s\S]*?)\),\s*top\(([\s\S]*?)\)\s*\{/);
assert.ok(constructor);
for (const [width,height] of [[640,480],[854,480],[1024,768],[1280,720],[1280,800],[1920,1080],[2560,1440],[768,1024]])
    for (const paired of [false,true]) {
        const context = {width,height,paired};
        context.scale = evaluate(constructor[1],context);
        context.left = evaluate(constructor[2],context);
        context.top = evaluate(constructor[3],context);
        const span = paired ? Width+Gap+ServiceWidth : Width;
        assert.ok(Math.abs(context.left+(span*context.scale)/2-width/2)<1e-8, 'panel/group horizontally centered');
        assert.ok(context.left >= 0 && context.top >= 0);
        assert.ok(context.left+span*context.scale <= width);
        assert.ok(context.top+Height*context.scale < height-126*context.scale, 'system messages remain unobstructed');
        const method = (name, value) => {
            const m = layout.match(new RegExp(`\\b${name}\\((?:float|int) (\\w+)\\) const\\s*\\{\\s*return ([^;]+);`));
            assert.ok(m,name);
            return evaluate(m[2],{...context,[m[1]]:value});
        };
        for (const rect of paired ? [...controls,...storeCells] : controls) {
            const x=rect.x+rect.w/2, y=rect.y+rect.h/2;
            const localX=method('LocalX',method('X',x)), localY=method('LocalY',method('Y',y));
            assert.ok(Math.abs(localX-x)<1e-8 && Math.abs(localY-y)<1e-8);
            assert.ok(contains(rect,localX,localY), 'drawn icon is hit at its displayed center');
        }
    }
for (let count=0;count<=9+10+64;++count) {
    const indices=[];
    for(let page=0;page<Math.max(1,Math.ceil(count/PageSize));++page)
        for(let slot=0;slot<PageSize;++slot) {const at=page*PageSize+slot;if(at<count)indices.push(at);}
    assert.deepEqual(indices,Array.from({length:count},(_,i)=>i));
}
for (const removed of ['GoodUse','GearEquip','GearRemove','GearRow','EquipmentButton','Category'])
    assert.ok(!layout.includes(removed) && !hud.includes(`Layout::${removed}`) && !economy.includes(`Layout::${removed}`));
assert.ok(!economy.includes("EconomyKey('i')"));
assert.ok(economy.includes("EconomyKey('\\t')"), 'close icon uses the actual inventory key');
assert.ok(economy.includes('UseInventoryGood(item.good)') && economy.includes('EquipInventoryItem(false)'));
assert.ok(economy.includes('EquipInventoryItem(true)'));
assert.ok(economy.includes('!m_playerStats.IsEquipped(owned.instance)'), 'no duplicate equipped bag icon');
const click = economy.slice(economy.indexOf('bool PrototypeWorld::EconomyClick'),economy.indexOf('bool PrototypeWorld::InteractExchange'));
assert.equal((click.match(/ConfirmTownService\(\)/g)||[]).length,1);
assert.ok(click.indexOf('SelectServiceItem(i)') < click.indexOf('ConfirmTownService()'));
const keys = economy.slice(economy.indexOf('bool PrototypeWorld::EconomyKey'),economy.indexOf('void PrototypeWorld::SelectStatusGroup'));
const hospitalityKeys = keys.slice(keys.indexOf('else if (m_townService == TownService::Lodging'),
    keys.indexOf('else if (m_townService == TownService::Shop'));
assert.equal((keys.match(/ConfirmTownService\(\)/g)||[]).length,2);
assert.match(keys, /TownService::EssenceRemoval\)\s*\{\s*if \(key == 'f'\)\s*ConfirmTownService\(\)/);
assert.match(hospitalityKeys,/if \(key == 'f'\)\s*ConfirmTownService\(\)/,
    'F confirms hospitality and essence removal, so shops and repair cannot repeat an icon purchase');
assert.ok(economy.includes('Layout::Bag().Contains(x, y)') && economy.includes('Layout::Details().Contains(x, y)'));
assert.ok(input.includes('UpdatePointer(x,y);'));
assert.match(input, /const int px = ApplicationInput::PixelCoordinate\(x,framebufferWidth,windowWidth\);[\s\S]*?if \(world\) world->Pointer\(px,py\);/);
assert.ok(hud.includes('cell.Contains(layout.LocalX(m_pointerX), layout.LocalY(m_pointerY))'));
const modal = scene.slice(scene.indexOf('if (m_inventoryOpen || m_townService != TownService::None)'),scene.indexOf('// A small locator'));
assert.ok(modal.indexOf('DrawInventoryStatus();') < modal.indexOf('DrawTownService();'));
assert.ok(modal.indexOf('DrawTownService();') < modal.indexOf('DrawInventoryTooltip();'));
assert.ok(hud.includes('wrapped.size() < 18') && hud.includes('if (!m_pointerValid || lines.empty())'));
console.log('Inventory UI audit passed: production header geometry/coordinate round trips at 8 resolutions, icon paging and modal/action/hover contracts. C++/game/visuals not executed.');
