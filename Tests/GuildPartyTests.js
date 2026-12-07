'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const read = name => fs.readFileSync(path.join(__dirname, '..', 'SimpleGame', name), 'utf8');

const header = read('PrototypeWorld.h');
const guild = read('PrototypeGuildParty.cpp');
const entry = read('PrototypeCrystalCave.cpp');
const population = read('PrototypeCavePopulation.cpp');
const economy = read('PrototypeEconomy.cpp');
const interaction = read('PrototypeNpcInteraction.cpp');
const combat = read('PrototypeNightCompanion.cpp');
const limit = Number(header.match(/GuildCompanionLimit = (\d+)/)[1]);
const perExplorer = Number(header.match(/GuildBondPricePerExplorer = (\d+)/)[1]);
assert.equal(limit + 1, 5);
assert.equal(perExplorer * 2, 15000);
assert.equal(perExplorer * (limit + 1), 37500);

const alert = combat.slice(combat.indexOf('void PrototypeWorld::SenseGuildPartyThreat'),
    combat.indexOf('size_t PrototypeWorld::FindGuildPartyThreat'));
assert.match(alert, /if \(sees\(m_player,true\) \|\| std::any_of/);
assert.match(alert, /npc\.guildPartySlot && npc\.hp > 0 && !npc\.hostile && !npc\.waitingProtected && sees\(npc\.position,false\)/);
assert.match(alert, /!CaveInVision\(monster,target,player\)[\s\S]*?--sightBudget;\s*return CaveCombatSight\(monster.position,target\)/);
assert.match(entry, /shareThreats && active && monster\.hp > 0 && !reacting\)\s*SenseGuildPartyThreat\(monster, sightBudget\)/);
assert.match(combat, /guildMember && partyThreat < m_caveMonsters.size\(\)\)\s*\{\s*prey = partyThreat;\s*target = m_caveMonsters\[prey\]\.position;/);
assert.match(combat, /prey == partyThreat && prey < m_caveMonsters.size\(\)[\s\S]*?holdRange = .4f/);
const findThreat = combat.match(/size_t PrototypeWorld::FindGuildPartyThreat\(\) const\s*\{([\s\S]*?)\n\}/)[1];
const target = new Function('m_caveMonsters', 'm_caveProtection', 'HasCaveGuildParty', 'm_caveAiTime', 'm_player',
    findThreat.replaceAll('.size()', '.length').replace('const auto &monster', 'const monster')
        .replace('(std::numeric_limits<float>::max)()', 'Infinity')
        .replace(/\b(?:size_t|float)\b/g, 'let').replaceAll('const let', 'const'));
const enemy = (x, threat, hp = 10, active = true) => ({position: {x, z: 0}, partyThreatUntil: threat, hp, active});
const player = {x: 0, z: 0};
const threats = [enemy(2, 15, 0), enemy(3, 15, 10, false), enemy(5, 10), enemy(22, 15), enemy(14, 15)];
assert.equal(target(threats, 0, () => true, 10, player), 4, 'a living shared threat outside the old personal radius is selected');
assert.equal(target(threats, 1, () => true, 10, player), threats.length, 'entry protection still applies');
assert.equal(target(threats, 0, () => false, 10, player), threats.length, 'unbonded explorers do not inherit the alert');
assert.equal(target(threats, 0, () => true, 15, player), threats.length, 'a lost threat expires');

const active = new Function('m_gameMinutes', 'm_guildBondUntil',
    header.match(/bool GuildBondActive\(\) const \{ ([^}]+) \}/)[1]);
const now = 900;
const ends = now + 24 * 60;
assert.equal(active(now, -1), false);
assert.equal(active(ends - 0.01, ends), true);
assert.equal(active(ends, ends), false);

assert.match(interaction, /GuildClerk\)\s*OpenGuildParty\(\*found\)/);
assert.match(economy, /if \(GuildPartyKey\(key\)\) return true/);
assert.match(economy, /if \(GuildPartyClick\(x,y\)\) return true/);
assert.match(guild, /!GuildBondActive\(\) && key == 'f' && !m_guildPartyMembers\.empty\(\)/);
assert.match(guild, /m_guildApplicantPage\*GuildCompanionLimit\+static_cast<size_t>\(key-'1'\)/);
assert.match(guild, /m_guildPartyMembers\.size\(\) < GuildCompanionLimit\) m_guildPartyMembers\.push_back/);
assert.match(guild, /Role::Ranged, Duty::Guide, Talent::SpiritArrow/);
const appraisal = guild.slice(guild.indexOf('bool PrototypeWorld::GuildPromotionEligible()'),
    guild.indexOf('void PrototypeWorld::ApplyGuildPromotion()'));
const requiredItemLevel=Number(guild.match(/RequiredItemLevel = (\d+)\.f/)[1]);
const bestRank=Number(guild.match(/BestAvailableRank = (\d+)/)[1]);
const eligible = new Function('m_reachedSecondFloor','m_explorerRank','m_survivedSecondFloor','itemLevel',
    'm_absorbedEssences','RequiredItemLevel','BestAvailableRank',appraisal.slice(appraisal.indexOf('{')+1,appraisal.lastIndexOf('}'))
        .replace(/float itemLevel[\s\S]*?itemLevel \+= item->itemLevel;/,'')
        .replace(/std::any_of\(m_absorbedEssences[\s\S]*?return (held && held->grade <= 8); \}\)/,
            'm_absorbedEssences.some(held => $1)')
        .replaceAll('const bool','const').replaceAll('->','.'));
const assess=(rank,reached,returned,gear,...essenceGrades)=>eligible(reached,rank,returned,gear,
    essenceGrades.map(grade => grade ? {grade} : null),requiredItemLevel,bestRank);
assert.equal(assess(9,false,false,80,8),false);
assert.equal(assess(9,true,false,47,9),false);
assert.equal(assess(9,true,false,48,9),true);
assert.equal(assess(9,true,false,24,8),true);
assert.equal(assess(9,true,false,24,9,0,8),true);
assert.equal(assess(8,true,false,56,8),false);
assert.equal(assess(8,true,true,56,9),false);
assert.equal(assess(8,true,true,56,8),true);
assert.equal(assess(7,true,true,56,8),false);
assert.match(guild,/if \(!GuildPromotionEligible\(\)\) return;\s*--m_explorerRank;/);
assert.match(guild,/m_playerStats\.Equipped\(slot\); item && m_playerStats\.Durability\(slot\)>0/);
assert.match(guild,/if \(m_explorerRank > candidate.explorerRank\)[\s\S]*?return true;[\s\S]*?m_guildPartyMembers.push_back/);
assert.match(guild,/return GuildPartyKey\(m_guildRankDialogue \? 27 : 'r'\)/);
assert.match(population,/9-npc.profile.explorerRank[\s\S]*?npc.stats.vitality \+= 20.f/);
for(const job of ['Mage','Priest','Paladin','AbilityUser','Summoner'])
    assert.ok(guild.includes(`{Job::${job},`), `${job} is recruitable`);
assert.match(guild, /if \(!m_inventory.Spend\(fee\)\)[\s\S]*?else\s*\{\s*m_guildBondUntil = m_gameMinutes \+ TownHospitality::MinutesPerDay/);
assert.match(guild, /Walkable\(spot.x,spot.z,1.25f\)[\s\S]*?ClearWalk[\s\S]*?<1.8f[\s\S]*?positions.size\(\) == m_guildPartyMembers.size\(\)/);
assert.match(entry, /if \(bonded\)[\s\S]*?partySpawns = GuildPartySpawns[\s\S]*?if \(partySpawns.empty\(\)\)[\s\S]*?return;[\s\S]*?ClearCaveGeometry\(\)/);
assert.match(entry, /explorerProfiles = m_guildPartyMembers[\s\S]*?CreateCaveExplorers\(explorerProfiles,partySpawns\)/);
assert.match(population, /if \(party\) spawn=partySpawns\[i\][\s\S]*?guildPartySlot = static_cast<unsigned>\(i\+1\);\s*npc.waitingProtected = false/);
assert.match(combat, /nightPartner \? \.1f : \.25f[\s\S]*?monster.hp<=0 \|\| !monster.active[\s\S]*?ClearSight/);
const expiry = guild.slice(guild.indexOf('void PrototypeWorld::UpdateGuildBond'), guild.indexOf('void PrototypeWorld::ClearGuildParty'));
assert.match(expiry, /m_guildBondUntil = -1/);
assert.doesNotMatch(expiry, /ClearGuildParty|m_guildPartyMembers\.clear/);
assert.match(entry, /void PrototypeWorld::ReturnFromCrystalCave\(\)[\s\S]*?guildPartySlot != 0[\s\S]*?ClearGuildParty\(\)/);
assert.match(read('SimpleGame.vcxproj'), /ClCompile Include="PrototypeGuildParty.cpp"/);
console.log('Guild party fee, bond-expiry boundary, entry placement, combat and return source contracts passed.');
