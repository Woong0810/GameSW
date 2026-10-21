// Offline research-data audit only. Does not fetch websites, compile C++, or change game names.
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const root = path.join(__dirname, '..');
const catalog = JSON.parse(fs.readFileSync(path.join(root, 'NPC_NAME_CATALOG.json'), 'utf8'));
const audit = JSON.parse(fs.readFileSync(path.join(root, 'NPC_NAME_IMPORT_AUDIT.json'), 'utf8'));
const header = fs.readFileSync(path.join(root, 'SimpleGame/NpcNameData.h'), 'utf8');
const prior = JSON.parse(fs.readFileSync(path.join(root, 'NPC_NOVEL_NAME_SOURCES.json'), 'utf8'));
const refs = [...header.matchAll(/\{L"([^"]+)", NpcRace::(\w+), (true|false), NpcOccupation::(\w+)(?:, BeastTribe::(\w+))?\}/g)]
    .map(m => ({ name: m[1], race: m[2], tribe: m[5] ?? null }));
assert.equal(catalog.schemaVersion, 1);
assert.equal(catalog.policy.occupationFilter, false);
assert.equal(catalog.policy.allowInventedNames, false);
assert.equal(catalog.policy.runtimeAssignmentChanged, false);
assert.equal(catalog.policy.aliasesCountAsPeople, false);
const records = catalog.records;
const ids = new Set(), names = new Set(), aliases = new Set();
for (const entry of records) {
    assert.ok(!ids.has(entry.id)); ids.add(entry.id);
    assert.ok(!names.has(entry.name), `Duplicate person: ${entry.name}`); names.add(entry.name);
    assert.match(entry.name, /^[가-힣]+(?: [가-힣]+)*$/);
    assert.ok(!Object.hasOwn(entry, 'occupation'), 'Occupation must not filter the collection');
    assert.ok(['Human', 'Barbarian', 'Dwarf', 'Elf', 'Beastman', 'Draconian', 'UndergroundNative', 'Unknown'].includes(entry.race));
    assert.ok(Object.hasOwn(catalog.policy.raceEvidence, entry.raceEvidence));
    assert.ok(Object.hasOwn(catalog.policy.spelling, entry.spelling));
    assert.ok(['personal', 'alias-only'].includes(entry.nameKind));
    if (entry.race === 'Unknown') assert.equal(entry.raceEvidence, 'unconfirmed');
    if (entry.spelling === 'provisional') assert.ok(entry.romanizedName);
    if (entry.tribe) {
        assert.equal(entry.race, 'Beastman');
        assert.ok(['RedCat', 'BlackBear', 'BlueWolf', 'WhiteRabbit'].includes(entry.tribe));
    }
    assert.ok(entry.sources.length > 0);
    for (const id of [...entry.sources, ...entry.novelSources]) assert.ok(catalog.sources[id], `${entry.name}: missing source ${id}`);
    for (const id of entry.novelSources) assert.equal(catalog.sources[id].kind, 'novel-body');
    assert.equal(new Set(entry.aliases).size, entry.aliases.length);
    for (const alias of entry.aliases) {
        assert.match(alias, /^[가-힣]+(?: [가-힣]+)*$/);
        assert.ok(alias !== entry.name && !aliases.has(alias), `Alias assigned to two people: ${alias}`);
        aliases.add(alias);
    }
}
for (const alias of aliases) assert.ok(!names.has(alias), `Alias incorrectly counted separately: ${alias}`);
for (const source of Object.values(catalog.sources)) {
    assert.ok(['secondary', 'local-audit', 'novel-body', 'user-supplied'].includes(source.kind));
    if (['local-audit', 'user-supplied'].includes(source.kind)) assert.ok(fs.existsSync(path.join(root, source.path)));
    else assert.match(source.url, /^https:\/\//);
}
const byName = name => records.find(x => x.name === name);
for (const reference of refs) {
    const entry = byName(reference.name);
    assert.ok(entry, `Existing reference lost: ${reference.name}`);
    assert.equal(entry.race, reference.race);
    assert.equal(entry.tribe, reference.tribe);
}
for (const entry of prior.additions) assert.ok(byName(entry.name).novelSources.length > 0);
assert.equal(byName('리갈 바고스').race, 'Draconian'); // Do not assume humanoid villains are humans.
assert.equal(byName('쟈구르스 마르탄').race, 'Dwarf');
assert.equal(byName('네바르체 그린홉').race, 'Human'); // Green hair is not elf evidence.
assert.equal(byName('말라쿠 이조르').race, 'Dwarf'); // Chief collected regardless of runtime job support.
assert.equal(byName('마르파 이파엘로').race, 'Human'); // Noark names are collected, not auto-spawned.
assert.equal(byName('푸른갈기').nameKind, 'alias-only');
assert.equal(byName('타켈란 아르베논').race, 'Unknown'); // Do not invent missing race evidence.
assert.ok(byName('준').aliases.includes('준 아르셴'));
assert.ok(byName('비요른 얀델').aliases.includes('리헨 슈이츠'));
assert.ok(!names.has('곰사모님') && !names.has('주술사') && !names.has('선대 태고룡'));
const summary = {
    records: records.length,
    personalNames: records.filter(x => x.nameKind === 'personal').length,
    aliasOnly: records.filter(x => x.nameKind === 'alias-only').length,
    raceClassified: records.filter(x => ['inherited', 'explicit'].includes(x.raceEvidence)).length,
    raceReportedOnly: records.filter(x => x.raceEvidence === 'user-supplied').length,
    racePending: records.filter(x => x.race === 'Unknown').length,
    koreanSpellingPending: records.filter(x => x.spelling === 'provisional').length,
    suppliedSpellingOnly: records.filter(x => x.spelling === 'user-supplied').length,
    bodyCrosschecked: records.filter(x => x.novelSources.length).length,
    runtimeReferences: 35 // Historical research snapshot, not the current game registry.
};
assert.deepEqual(catalog.summary, summary);
assert.equal(summary.records, 314);
assert.equal(summary.runtimeReferences, 35);
assert.equal(refs.length, 32); // Three filtered names removed; 92 overrides are in a separate pool.
assert.equal(summary.raceClassified + summary.raceReportedOnly + summary.racePending, summary.records);
const retained = audit.rows.filter(x => x.action === 'retained');
const excluded = audit.rows.filter(x => x.action === 'excluded');
assert.equal(new Set(audit.rows.map(x => x.row)).size, audit.rows.length);
assert.deepEqual(audit.rows.map(x => x.row), Array.from({ length: 375 }, (_, i) => i + 1));
assert.equal(retained.length + excluded.length, audit.rows.length);
for (const row of retained) {
    const entry = byName(row.target);
    assert.equal(entry?.nameKind, 'personal', `Missing imported name: ${row.target}`);
    assert.ok(entry.suppliedRows.includes(row.row));
}
for (const entry of records) for (const row of entry.suppliedRows ?? []) {
    assert.ok(retained.some(x => x.row === row && x.target === entry.name));
}
const excludedByReason = {};
for (const row of excluded) {
    excludedByReason[row.reason] = (excludedByReason[row.reason] ?? 0) + 1;
    if (['god', 'external-name', 'community-handle', 'non-person'].includes(row.reason)) {
        const label = row.label.replace(/\s*\(.*$/, '').trim();
        assert.ok(!names.has(label) && !aliases.has(label), `Excluded name leaked: ${label}`);
    }
}
for (const name of ['이한수', '이백호', '강한별', '강현별', '레아틀라스', '토베라', '헤인델', '카루이', '베헬라']) {
    assert.ok(!names.has(name) && !aliases.has(name));
}
const normalizedCount = new Set(retained.map(x => x.target)).size;
assert.deepEqual(audit.summary, {
    inputRows: audit.rows.length,
    excludedRows: excluded.length,
    retainedRows: retained.length,
    normalizedCandidateNames: normalizedCount,
    duplicateRetainedRows: retained.length - normalizedCount,
    excludedByReason,
    conflicts: audit.conflicts.length
});
assert.equal(normalizedCount, 306);
assert.equal(excluded.length, 68);
assert.equal(audit.conflicts.length, 1);
assert.equal(audit.conflicts[0].name, '쟈구르스 마르탄');
assert.equal(byName(audit.conflicts[0].name).race, audit.conflicts[0].keptRace);
assert.equal(byName('마로앙 리리비아').raceEvidence, 'user-supplied');
console.log(`NPC research catalog audit passed: ${summary.personalNames} personal-name candidates + ${summary.aliasOnly} alias-only; research race evidence preserved; ${refs.length} current profiled references.`);
