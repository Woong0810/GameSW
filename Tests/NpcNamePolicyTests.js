// Executable vocabulary/contract audit + arithmetic fixture model. Does NOT compile/execute C++ or the game.
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const root = path.join(__dirname, '..');
const data = fs.readFileSync(path.join(root, 'SimpleGame/NpcNameData.h'), 'utf8');
const cpp = fs.readFileSync(path.join(root, 'SimpleGame/NpcSimulation.cpp'), 'utf8');
const header = fs.readFileSync(path.join(root, 'SimpleGame/NpcSimulation.h'), 'utf8');
function rows(name, count, columns) {
    const body = data.match(new RegExp(`\\b${name}\\[\\d+\\]\\[\\d+\\] = \\{([\\s\\S]*?)\\n\\};`))?.[1];
    assert.ok(body, `Missing ${name}`);
    const result = [...body.matchAll(/\{([^{}]+)\}/g)].map(m => [...m[1].matchAll(/L"([^"]+)"/g)].map(s => s[1]));
    assert.equal(result.length, count);
    for (const row of result) {
        assert.equal(row.length, columns);
        assert.equal(new Set(row).size, columns, `${name}: duplicate vocabulary in one profile`);
        for (const value of row) assert.ok(value && !/\d/.test(value));
    }
    return result;
}
const male = rows('Male', 8, 32), female = rows('Female', 8, 32), family = rows('Family', 8, 32);
const proMale = rows('ProfessionalMale', 5, 8), proFemale = rows('ProfessionalFemale', 5, 8);
const registers = ['Everyday', 'Scholarly', 'Civic', 'Temple', 'Trade', 'Martial'];
const jobRegisters = new Map();
const registerBody = cpp.match(/NpcNameData::Register NameRegister[\s\S]+?\n\}/)?.[0];
assert.ok(registerBody);
let pending = [];
for (const match of registerBody.matchAll(/case NpcOccupation::(\w+)|return R::(\w+);/g)) {
    if (match[1]) pending.push(match[1]);
    else { for (const job of pending) jobRegisters.set(job, match[2]); pending = []; }
}
assert.equal(jobRegisters.get('Mage'), 'Scholarly');
assert.equal(jobRegisters.get('Administrator'), 'Civic');
assert.equal(jobRegisters.get('Priest'), 'Temple');
assert.equal(jobRegisters.get('Merchant'), 'Trade');
assert.equal(jobRegisters.get('Explorer'), 'Martial');
const references = [...data.matchAll(/\{L"([^"]+)", NpcRace::(\w+), (true|false), NpcOccupation::(\w+)(?:, BeastTribe::(\w+))?\}/g)]
    .map(m => ({ name: m[1], race: m[2], female: m[3] === 'true', job: m[4], tribe: m[5] ?? 'RedCat' }));
const research = JSON.parse(fs.readFileSync(path.join(root, 'NPC_NOVEL_NAME_SOURCES.json'), 'utf8'));
const assignments = JSON.parse(fs.readFileSync(path.join(root, 'NPC_NAME_GAME_ASSIGNMENTS.json'), 'utf8'));
const filter = JSON.parse(fs.readFileSync(path.join(root, 'NPC_NAME_CANDIDATES.json'), 'utf8'));
const removed = new Set(assignments.runtime.existingReferencesRemoved);
const poolBody = data.match(/UserAssignedHumanNames\[\] = \{([\s\S]*?)\n\};/)?.[1];
assert.ok(poolBody);
const humanPool = [...poolBody.matchAll(/L"([^"]+)"/g)].map(x => x[1]);
assert.equal(humanPool.length, 92);
assert.equal(new Set(humanPool).size, 92);
assert.deepEqual(humanPool, assignments.assignments.map(x => x.name));
for (const entry of assignments.assignments) {
    assert.equal(entry.race, 'Human');
    assert.equal(entry.researchRace, 'Unknown');
    assert.equal(entry.evidence, 'user-assigned');
}
assert.equal(research.baselineReferenceCount, 22);
assert.equal(research.additions.length, 13);
assert.equal(references.length, research.baselineReferenceCount + research.additions.length - removed.size);
const reserved = new Set([...references.map(x => x.name), ...humanPool]);
assert.equal(reserved.size, references.length + humanPool.length);
for (const entry of filter.exclusions) assert.ok(!reserved.has(entry.name), 'Filtered name leaked into game: ' + entry.name);
assert.ok(!reserved.has('비요른 얀델') && !reserved.has('마르파 이파엘로')); // Protagonist/Noark not ambient locals.
for (const reference of references) assert.match(reference.name, /^[가-힣]+(?: [가-힣]+)*$/, 'Display names must be Korean');
assert.equal(new Set(research.additions.map(x => x.name)).size, research.additions.length);
const evidenceNames = new Set();
const translatedAliases = new Set();
for (const entry of research.additions) {
    const reference = references.find(x => x.name === entry.name);
    if (removed.has(entry.name)) { assert.ok(!reference); continue; }
    assert.ok(reference, `Research record not wired into game: ${entry.name}`);
    assert.equal(reference.race, entry.race);
    assert.equal(reference.female, entry.female);
    assert.equal(reference.job, entry.occupation);
    assert.ok(entry.evidence && entry.novelSources.length > 0);
    assert.ok(entry.aliases.length > 0);
    for (const alias of entry.aliases) {
        assert.ok(!translatedAliases.has(alias), `Translation alias counted as multiple people: ${alias}`);
        translatedAliases.add(alias);
    }
    for (const id of entry.novelSources) {
        const source = research.sources[id];
        assert.ok(source && source.kind === 'novel-body' && source.pageTitle && source.language === 'en');
        assert.match(source.url, /^https:\/\//);
    }
    evidenceNames.add(entry.name);
}
for (const reference of references.slice(research.baselineReferenceCount))
    assert.ok(evidenceNames.has(reference.name), `New reference lacks novel-body research: ${reference.name}`);
assert.ok(!reserved.has('준') && !reserved.has('준 아르셴')); // One-/three-word policy now excludes both.
for (const wrong of ['릭 앤더슨', '메리 제인', '푸른갈기', '네바르체 그린홉']) assert.ok(!reserved.has(wrong));
const races = ['Human', 'Barbarian', 'Dwarf', 'Elf'];
const tribes = ['RedCat', 'BlackBear', 'BlueWolf', 'WhiteRabbit'];
const group = p => p.race === 'Beastman' ? 4 + tribes.indexOf(p.tribe) : races.indexOf(p.race);
const style = p => p.race === 'Human' ? registers.indexOf(jobRegisters.get(p.job) ?? 'Everyday') : 0;
const identity = (district, parcel, slot) => (BigInt(district) << 40n) | (BigInt(parcel) << 20n) | BigInt(slot + 1);
function seed(p, id) {
    let x = (Number(id & 0xffffffffn) ^ Number(id >> 32n) ^ Math.imul(group(p) + 1, 0x9e3779b9) ^
        (p.female ? 0x85ebca6b : 0) ^ Math.imul(style(p), 0xc2b2ae35)) >>> 0;
    x = Math.imul(x ^ (x >>> 16), 0x7feb352d) >>> 0;
    x = Math.imul(x ^ (x >>> 15), 0x846ca68b) >>> 0;
    return (x ^ (x >>> 16)) >>> 0;
}
function vocabulary(p) {
    const given = [...(p.female ? female : male)[group(p)]];
    if (style(p)) given.push(...(p.female ? proFemale : proMale)[style(p) - 1]);
    const parents = p.race === 'Barbarian' ? (p.female ? female : male)[1] : family[group(p)];
    return { given, parents };
}
function candidate(p, id, probe) {
    const { given, parents } = vocabulary(p), count = given.length, capacity = count * 32, hash = seed(p, id);
    let stride = (hash >>> 16) | 1;
    function gcd(a, b) { while (b) [a, b] = [b, a % b]; return a; }
    while (gcd(stride, capacity) !== 1) stride += 2;
    const rank = Number((BigInt(hash) + BigInt(stride) * BigInt(probe % capacity)) % BigInt(capacity));
    const first = rank % count, parent = Math.floor(rank / count);
    const second = p.race === 'Barbarian' && first === parent ? (parent + 1) % 32 : parent;
    return given[first] + (probe >= capacity ? '-' + given[(first + Math.floor(probe / capacity)) % count] : '') + ' ' + parents[second];
}
class Registry {
    cache = new Map(); used = new Set();
    assign(p, id) {
        if (this.cache.has(id)) return this.cache.get(id);
        const reference = references.find(r => r.race === p.race && r.female === p.female && r.job === p.job &&
            (p.race !== 'Beastman' || r.tribe === p.tribe) && !this.used.has(r.name));
        let name = reference?.name;
        let borrowed = !!reference;
        if (!name && p.race === 'Human') {
            const start = seed(p, id) % humanPool.length;
            for (let offset = 0; offset < humanPool.length; ++offset) {
                const choice = humanPool[(start + offset) % humanPool.length];
                if (!this.used.has(choice)) { name = choice; borrowed = true; break; }
            }
        }
        if (!name) {
            const count = vocabulary(p).given.length;
            for (let probe = 0; probe < count * count * 32; ++probe) {
                const choice = candidate(p, id, probe);
                if (!reserved.has(choice) && !this.used.has(choice)) { name = choice; break; }
            }
        }
        assert.ok(name, 'Fixture unexpectedly exhausted even compound names');
        const result = { name, reference: borrowed };
        this.cache.set(id, result); this.used.add(name); return result;
    }
}
const registry = new Registry();
references.forEach((p, slot) => assert.deepEqual(registry.assign(p, identity(7, 1, slot)), { name: p.name, reference: true }));
const poolRegistry = new Registry();
for (let slot = 0; slot < humanPool.length; ++slot) {
    const id = identity(7, 2, slot);
    const p = { race: 'Human', female: !!(slot % 2), job: 'Cook' };
    const result = poolRegistry.assign(p, id);
    assert.ok(humanPool.includes(result.name));
    assert.equal(result.reference, true);
    assert.strictEqual(poolRegistry.assign(p, id), result);
}
assert.equal(poolRegistry.used.size, humanPool.length);
const exhausted = poolRegistry.assign({ race: 'Human', female: false, job: 'Cook' }, identity(5, 2, 0));
assert.equal(exhausted.reference, false);
assert.ok(!humanPool.includes(exhausted.name));
for (const district of [5, 7]) for (let g = 0; g < 8; ++g) for (let slot = 0; slot < 160; ++slot) {
    const p = { race: g < 4 ? races[g] : 'Beastman', tribe: g < 4 ? 'RedCat' : tribes[g - 4], female: !!(slot % 2), job: 'Explorer' };
    const id = identity(district, g + 3, slot), value = registry.assign(p, id);
    assert.strictEqual(registry.assign(p, id), value); // Reload never consumes a second name.
    if (p.race !== 'Human') assert.ok(!humanPool.includes(value.name), 'Human override leaked to another race');
    if (g >= 6) assert.equal(value.reference, false);
}
let compound = 0;
for (let slot = 0; slot < 1100; ++slot) {
    const name = registry.assign({ race: 'Dwarf', female: false, job: 'Blacksmith' }, identity(5, 18, slot));
    assert.equal(name.reference, false);
    compound += name.name.includes('-');
}
assert.ok(compound > 0);
assert.equal(registry.cache.size, references.length + 3660);
assert.equal(registry.used.size, registry.cache.size);
for (let g = 0; g < 8; ++g) for (const isFemale of [false, true]) {
    const p = { race: g < 4 ? races[g] : 'Beastman', tribe: g < 4 ? 'RedCat' : tribes[g - 4], female: isFemale, job: 'Explorer' };
    const firsts = new Set();
    for (let slot = 0; slot < 160; ++slot) firsts.add(candidate(p, identity(7, 20, slot), 0).split(' ')[0]);
    assert.ok(firsts.size >= 28, `First-name variety too low: group=${g} female=${isFemale} count=${firsts.size}`);
    if (g === 1) for (let slot = 0; slot < 100; ++slot) {
        const parts = candidate(p, identity(7, 20, slot), 0).split(' ');
        assert.ok((isFemale ? female : male)[1].includes(parts[1]));
        assert.notEqual(parts[0], parts[1]);
    }
}
// Keep the fixture arithmetic/model explicitly tied to production policy and integration.
for (const constant of ['0x9e3779b9u', '0x85ebca6bu', '0xc2b2ae35u', '0x7feb352du', '0x846ca68bu']) assert.ok(cpp.includes(constant));
assert.ok(cpp.includes('npc.tribe == entry.tribe') && cpp.includes('npc.occupation == entry.occupation'));
assert.ok(cpp.includes('npc.name.empty() && npc.race == NpcRace::Human'));
assert.ok(cpp.includes('UserAssignedHumanNames[(start + offset) % count]'));
assert.ok(cpp.includes('m_owners.find(name) != m_owners.end()'));
assert.ok(cpp.includes('m_assigned.find(npc.identity)') && cpp.includes('m_owners.find(candidate)'));
assert.ok(header.includes('NpcNameRegistry *names = nullptr'));
for (const file of ['PrototypeNpcs.cpp', 'PrototypeMonitor.cpp'])
    assert.ok(fs.readFileSync(path.join(root, 'SimpleGame', file), 'utf8').includes('&m_npcNames'));
assert.ok(!fs.readFileSync(path.join(root, 'SimpleGame/PrototypeActors.cpp'), 'utf8').includes('m_npcNames.clear'));
console.log(`NPC name vocabulary/contract audit passed: ${references.length} profiled + ${humanPool.length} user-assigned human names, 8 ancestry groups, ${registry.cache.size} unique fixture names; pool coverage/reload/exhaustion tested; C++ not executed.`);
