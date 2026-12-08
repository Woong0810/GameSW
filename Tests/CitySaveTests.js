'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const read = name => fs.readFileSync(path.join('SimpleGame',name),'utf8').replace(/\r\n/g,'\n');
const app = read('SimpleGame.cpp'), world = read('PrototypeWorld.cpp'), cave = read('PrototypeCrystalCave.cpp');
const codec = read('CitySave.cpp'), title = read('TitleScreen.cpp'), project = read('SimpleGame.vcxproj');
const slice = (src, start, end) => {
    const from = src.indexOf(start), to = src.indexOf(end, from + start.length);
    assert.ok(from >= 0 && to > from, start);
    return src.slice(from,to);
};

const returning = slice(cave,'void PrototypeWorld::ReturnFromCrystalCave()', 'int PrototypeWorld::NearbyCavePortal()');
assert.match(returning, /SelectDistrictWorld\(m_caveReturnDistrict\);[\s\S]*?m_inventory = inventory;[\s\S]*?m_gameMinutes = minutes;[\s\S]*?m_returnCheckpointReady = true;/);
assert.match(returning, /m_gameMinutes = minutes;[\s\S]*?UpdateGuildInvestigations\(\);\s*m_returnCheckpointReady = true;/);
assert.equal((cave.match(/m_returnCheckpointReady = true/g)||[]).length,1);
assert.match(world, /std::exchange\(m_returnCheckpointReady, false\) \|\| !m_districtWorld \|\| m_crystalCave/);
assert.equal((app.match(/citySave->Write\(/g)||[]).length,1);
assert.match(app, /if \(world->ExpeditionFailed\(\)\)[\s\S]*?citySave->Invalidate\(\)[\s\S]*?world.reset\(\)[\s\S]*?Mode::GameOver[\s\S]*?return;\s*\}\s*if \(const auto saved = world->TakeReturnCheckpoint\(\)\)\s*world->ReportReturnSave\(citySave->Write\(\*saved\)\)/);
const titleActions = slice(app,'void ApplyTitleAction(', 'void Release(');
assert.match(titleActions, /case Action::Continue:\s*if \(checkpoint\) StartPlay\(&\*checkpoint\)/);
assert.match(titleActions, /case Action::NewGame:\s*if \(citySave->Present\(\)\)\s*titleScreen.Show\(TitleScreen::Mode::ConfirmNew/);
assert.match(titleActions, /case Action::ConfirmNew:\s*if \(citySave->Invalidate\(\)\)\s*StartPlay\(nullptr\)/);
assert.match(titleActions, /case Action::ReturnToTitle:\s*ShowTitle\(\)/);
assert.match(app, /const bool playable = citySave && citySave->Available\(\) && !runInvalidationFailed;/);
assert.match(app, /if \(!world\)\s*\{\s*if \(button == GLFW_MOUSE_BUTTON_LEFT\)\s*ApplyTitleAction\(titleScreen.Click[\s\S]*?return;\s*\}/);

const restore = slice(world, 'void PrototypeWorld::RestoreReturnCheckpoint(', 'void PrototypeWorld::ReportReturnSave(');
for (const field of ['experience','rank','district','gameMinutes','firstKills','essences','inventory','stats','reachedSecondFloor','survivedSecondFloor','exchange','history','explorers'])
    assert.match(restore, new RegExp('\\bstate\\.' + field + '\\b'));
assert.match(restore, /state.returnees[\s\S]*?m_sceneTransition = SceneTransition::CaveReturn;\s*m_caveReturnDistrict = state.district;\s*SelectDistrictWorld\(m_caveReturnDistrict\);\s*m_sceneTransition = SceneTransition::None;\s*m_inventory = state.inventory;\s*m_playerStats = state.stats;\s*ApplyPlayerLevelStats\(\);\s*ApplyEssenceStats\(\)/);
const write = slice(codec, 'bool Slot::Write(', 'bool Slot::Invalidate(');
assert.match(write, /temporary \+= L"\.tmp";[\s\S]*?Codec::Write\(out, state\);[\s\S]*?Codec::Read\(in, validated\)[\s\S]*?FlushFileBuffers\(file\)[\s\S]*?MoveFileExW\(temporary.c_str\(\), m_file.c_str\(\), MOVEFILE_REPLACE_EXISTING \| MOVEFILE_WRITE_THROUGH\)/);
assert.match(codec, /CreateFileW\(lockPath.c_str\(\), GENERIC_READ \| GENERIC_WRITE, 0,/);
assert.match(codec, /signature != Signature \|\| \(version < 1 \|\| version > Version\)/);
assert.match(codec, /if \(version == 1\) return true;\s*if \(!\(in >> count\) \|\| count > WorldHistory::GuildCaseLimit\)/);
assert.match(codec, /out << history.m_guildCases.size\(\)[\s\S]*?static_cast<int>\(entry.finding\)[\s\S]*?for \(const auto id : entry.witnesses\)/);
assert.match(codec, /entry.report <= previous[\s\S]*?!unique.insert\(id\).second[\s\S]*?m_guildCases.push_back\(std::move\(entry\)\)/);
assert.match(codec, /version < 3 \? WorldHistory::GuildFinding::Legacy : static_cast<WorldHistory::GuildFinding>\(finding\)/);
assert.match(codec, /version < 3 \|\| \(in >> r.witnessedAssault >> r.aidedAssault\)/);
assert.match(codec, /if \(version >= 3 && !\(in >> history.m_guildWarrant\)\) return false/);
assert.match(codec, /constexpr unsigned Version = 5;/);
assert.match(codec, /out << '\\n' << state.district << '\\n';/);
assert.match(codec, /if \(version >= 5 && \(!\(in >> state.district\) \|\| !CityDistricts::HasPlaza\(state.district\)\)\) return false;/);
assert.match(codec, /for \(const auto id : entry.witnesses\) out << ' ' << id;\s*out << ' ' << entry.verdictAt/);
assert.match(codec, /if \(version >= 4 && !\(in >> entry.verdictAt\)\) return false;\s*if \(entry.verdictAt != -1.0 && \(entry.finding != WorldHistory::GuildFinding::Pending/);
assert.match(codec, /size\(m_file, error\);\s*if \(error \|\| !length \|\| length > FileLimit\) return/);
assert.match(codec, /slot >= capacity \|\| seen\[static_cast<size_t>\(kind\)\]/);
assert.match(codec, /stats.IsEquipped\(instance\) \|\| !stats.EquipInstance\(slot, instance\)/);

// Simulated pixel coordinates for the same content transform used for render and hit-testing.
const [panelX,panelY,panelW,panelH] = title.match(/constexpr Rect Panel\{(\d+), (\d+), (\d+), (\d+)\}/).slice(1).map(Number);
for (const [w,h] of [[1280,800],[1024,768],[1920,1080],[3440,1440],[720,480]]) {
    const scale = Math.min(w/1280,h/800), ox = (w-1280*scale)/2, oy = (h-800*scale)/2;
    for (const x of [.148,.525]) {
        const left = panelX+panelW*x, top = panelY+panelH*.621;
        const cx = ox+(left+panelW*.328/2)*scale, cy = oy+(top+panelH*.19/2)*scale;
        assert.ok(cx >= 0 && cx < w && cy >= 0 && cy < h);
        assert.ok((cx-ox)/scale > left && (cx-ox)/scale < left+panelW*.328);
    }
}
assert.match(title, /const int pressedIndex = std::exchange\(m_pressed, -1\);[\s\S]*?pressedIndex == hover \? Activate\(hover\)/);
assert.match(title, /m_mode == Mode::Title\) return m_playable && \(index == 1 \|\| m_canContinue\)/);
const pngs = Array.from(title.matchAll(/L"([^"]+\.png)"/g),match => match[1]);
assert.equal(new Set(pngs).size,12);
for (const file of pngs) {
    const png = fs.readFileSync(path.join('Assets/UI/item_icons/title_screen/v001',file));
    assert.equal(png.readUInt32BE(0),0x89504e47);
    if (file.startsWith('controls/')) assert.deepEqual([png.readUInt32BE(16),png.readUInt32BE(20)],[902,164]);
}
assert.match(project, /PrototypeTitleUi Include="[^"]*title_screen\\v001\\\*\*\\\*.png"/);
assert.match(project, /DestinationFiles="@\(PrototypeTitleUi -> '[^']*%\(RecursiveDir\)%\(Filename\)%\(Extension\)'\)"/);
console.log('City checkpoint lifecycle, bounded save format and title assets verified from source. No C++/game execution.');
