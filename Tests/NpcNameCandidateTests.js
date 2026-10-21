// Offline candidate-policy audit. Does not compile C++, fetch websites, or change game names.
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const root = path.join(__dirname, '..');
const read = file => JSON.parse(fs.readFileSync(path.join(root, file), 'utf8'));
const catalog = read('NPC_NAME_CATALOG.json');
const audit = read('NPC_NAME_IMPORT_AUDIT.json');
const filter = read('NPC_NAME_CANDIDATES.json');
const assignments = read('NPC_NAME_GAME_ASSIGNMENTS.json');
const assigned = new Map(assignments.assignments.map(x => [x.id, x]));
assert.equal(filter.schemaVersion, 1);
assert.equal(filter.policy.runtimeAssignmentChanged, true);
assert.equal(assigned.size, 92);
assert.equal(filter.policy.protagonistAndCompanionsAllowed, true);
assert.deepEqual(filter.policy.excludedWordCounts, [1, 3]);
assert.deepEqual(filter.policy.reservedCoreNames, ['아우릴 가비스']);
const sourceRows = new Map(filter.sourceRows.map(x => [x.row, x]));
assert.equal(sourceRows.size, audit.rows.length);
for (const row of audit.rows) {
    assert.equal(sourceRows.get(row.row).label, row.label);
    assert.equal(sourceRows.get(row.row).section, row.section);
}
const royal = new Set(filter.sources.reservedRoyalNames);
const additionalNoark = new Set(filter.sources.additionalNoarkNames);
const candidates = new Map(filter.candidates.map(x => [x.id, x]));
const excluded = new Map(filter.exclusions.map(x => [x.id, x]));
assert.equal(candidates.size, filter.candidates.length);
assert.equal(excluded.size, filter.exclusions.length);
assert.equal(candidates.size + excluded.size, catalog.records.length);
for (const entry of catalog.records) {
    assert.notEqual(candidates.has(entry.id), excluded.has(entry.id));
    const rows = (entry.suppliedRows ?? []).map(n => sourceRows.get(n));
    assert.ok(rows.every(Boolean));
    const reasons = [];
    if (entry.nameKind !== 'personal') reasons.push('alias-only');
    if (royal.has(entry.name)) reasons.push('royalty-or-suspected-royalty');
    if (entry.race === 'UndergroundNative') reasons.push('underground-native');
    const words = entry.name.trim().split(/\s+/).length;
    if (words === 1) reasons.push('one-word-name');
    if (words === 3) reasons.push('three-word-name');
    if (rows.some(x => /노아르크|오르큘리스/.test(x.affiliation)) || additionalNoark.has(entry.name))
        reasons.push('noark-current-past-or-reported');
    if (filter.policy.reservedCoreNames.includes(entry.name)) reasons.push('reserved-core-character');
    if (rows.some(x => x.section.includes('11.'))) reasons.push('historical-character-hold');
    if (reasons.length) {
        assert.deepEqual(excluded.get(entry.id)?.reasons, reasons, entry.name);
        assert.equal(excluded.get(entry.id)?.name, entry.name);
    } else {
        const candidate = candidates.get(entry.id);
        assert.ok(candidate, entry.name);
        const override = assigned.get(entry.id);
        if (override) {
            assert.equal(entry.race, 'Unknown');
            assert.equal(candidate.race, 'Human');
            assert.equal(candidate.raceEvidence, 'user-assigned');
            assert.equal(candidate.researchRace, entry.race);
            assert.equal(override.name, entry.name);
            assert.equal(override.evidence, 'user-assigned');
        }
        for (const field of override ? ['name', 'tribe', 'spelling'] : ['name', 'race', 'tribe', 'raceEvidence', 'spelling'])
            assert.equal(candidate[field], entry[field]);
    }
}
const names = new Set(filter.candidates.map(x => x.name));
for (const name of ['비요른 얀델', '아이나르 프넬린', '미샤 칼스타인', '아루아 레이븐'])
    assert.ok(names.has(name), 'Protagonist / companions allowed: ' + name);
for (const name of ['아우릴 가비스', '아멜리아 레인웨일즈', '리올 워브 드왈키',
    '준', '라그나 리타니옐 페프로크', '마루피치치', '펠릭 바커', '제이나 플라이어',
    '레이튼 브라이엇', '릭 오마누스'])
    assert.ok(!names.has(name), 'Excluded candidate leaked: ' + name);
assert.ok(names.has('에르웬 포르나치 디 테르시아'), 'Do not truncate long elf names to three words');
const actual = {
    catalogRecords: catalog.records.length,
    candidates: candidates.size,
    excludedRecords: excluded.size,
    raceClassified: filter.candidates.filter(x => ['inherited', 'explicit'].includes(x.raceEvidence)).length,
    raceReportedOnly: filter.candidates.filter(x => x.raceEvidence === 'user-supplied').length,
    racePending: filter.candidates.filter(x => x.race === 'Unknown').length,
    raceUserAssigned: filter.candidates.filter(x => x.raceEvidence === 'user-assigned').length
};
assert.deepEqual(filter.summary, actual);
assert.equal(actual.candidates, 180);
assert.equal(actual.raceClassified + actual.raceReportedOnly + actual.racePending + actual.raceUserAssigned, actual.candidates);
assert.equal(actual.racePending, 0);
assert.equal(actual.raceUserAssigned, 92);
assert.equal(actual.raceReportedOnly, 16);
const header = fs.readFileSync(path.join(root, 'SimpleGame/NpcNameData.h'), 'utf8');
assert.equal([...header.matchAll(/\{L"[^"]+", NpcRace::/g)].length, 32);
assert.equal(assignments.runtime.profileReferences, 32);
assert.equal(assignments.runtime.totalBorrowedNames, 124);
console.log('NPC name candidate policy audit passed: 180 candidates; 92 user-assigned humans (research unchanged), 16 reported-only; runtime 32 + 92.');
