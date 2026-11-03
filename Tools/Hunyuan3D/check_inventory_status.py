"""Read-only Python reference and C++ source/layout wiring checks.

Does not compile C++, launch the game, or validate actual OpenGL/font rendering.
"""
from collections import Counter
from pathlib import Path
import math
import re
import xml.etree.ElementTree as ET


ROOT = Path(__file__).resolve().parents[2]


def read(name):
    return (ROOT / name).read_text(encoding='utf-8')


def function(source, name, following):
    return source.split(f'PrototypeWorld::{name}(', 1)[1].split(f'PrototypeWorld::{following}(', 1)[0]


def main():
    stats = read('SimpleGame/PlayerStats.h')
    height = float(re.search(r'PlayerHeight = ([\d.]+)f', read('SimpleGame/CharacterDimensions.h'))[1]) * 100
    parsed_stats = stats.replace('CharacterDimensions::PlayerHeight * 100.f', f'{height}f')
    pattern = (r'\{Stat::(\w+),\s*Group::(\w+),\s*L"([^"]+)",\s*([.\d]+)f,\s*([.\d]+)f,'
               r'\s*L"([^"]+)",\s*(true|false),\s*(true|false)(?:,\s*L"[^"]*")?\}')
    entries = re.findall(pattern, parsed_stats)
    assert len(entries) == 35
    assert len({row[0] for row in entries}) == 35
    assert Counter(row[1] for row in entries) == {'Body': 18, 'Mind': 8, 'Ability': 9}
    enum_names = re.findall(r'^\s+(\w+),?$', stats.split('enum class Stat', 1)[1].split('};', 1)[0], re.M)
    assert [row[0] for row in entries] == enum_names[:-1]  # Enum-indexed lookup must stay aligned.
    definitions = {key: (group, name, float(weight), float(initial), group_ref, weight_ref)
                   for key, group, name, weight, initial, _, group_ref, weight_ref in entries}
    assert {key for key, row in definitions.items() if row[4] == 'true'} == {
        'Strength', 'Obsession', 'Dexterity', 'Flexibility', 'Vision', 'Smell', 'Accuracy'}
    assert {key for key, row in definitions.items() if row[5] == 'true'} == {
        'Dexterity', 'MagicResistance'}

    # Deliberately separate additive sources, muscle correction, aggregates and derived outputs.
    base = {key: row[3] for key, row in definitions.items()}

    def values(*sources):
        raw = {key: max(0, sum(source.get(key, 0) for source in sources)) for key in base}
        result = raw.copy()
        result['Strength'] *= 1 + raw['MuscleMass'] * .01
        return result

    def totals(result):
        return {group: sum(result[key] * row[2] for key, row in definitions.items() if row[0] == group)
                for group in ('Body', 'Mind', 'Ability')}

    result = values(base)
    assert totals(result) == {'Body': 25, 'Mind': 35, 'Ability': 1}
    assert result['Height'] == 210 and result['BodyWeight'] == 140
    assert totals(values(base, {'Height': 10, 'BodyWeight': 15})) == totals(result)
    attack = lambda v: math.floor(10 + v['Strength'] * 1.25 + v['Agility'] * .5 + v['Dexterity'] * .5 + .5)
    hp = lambda v: max(1, math.floor(v['Vitality'] + .5))
    stamina = lambda v: max(1, math.floor(v['Endurance'] * 10 + .5))
    carry = lambda v: 20 + v['Strength'] * 2.5
    assert attack(result) == 40 and hp(result) == 100 and carry(result) == 70
    assert attack(values(base, {'Strength': 4})) == 45
    assert attack(values(base, {'Agility': 2})) == 41
    assert attack(values(base, {'Dexterity': 2})) == 41
    assert hp(values(base, {'Vitality': 20})) == 120
    sums = totals(result)
    starter_level = float(re.search(r'BarbarianStartingItemLevel = ([\d.]+)f', stats)[1])
    assert starter_level == 24
    battle_index = lambda v, items: sum(totals(v).values()) + sum(items) / 4
    assert battle_index(result, [starter_level]) == 67
    assert battle_index(result, [starter_level, starter_level]) == 73
    assert battle_index(result, []) == 61
    assert battle_index(result, [25]) == 67.25  # No integer truncation/rounding.
    assert battle_index(values(base, {'Dexterity': 1}), [24]) == 67.5
    assert totals(values(base, {'Dexterity': 1}))['Ability'] == sums['Ability'] + .5
    assert totals(values(base, {'MagicResistance': 1}))['Ability'] == sums['Ability'] + 3
    modified = values(base, {'Strength': 2}, {'Strength': 4}, {'MuscleMass': 10}, {'Strength': -1})
    assert math.isclose(modified['Strength'], 27.5)
    assert modified['Agility'] == base['Agility']  # Strength does not increase unrelated substats.
    assert values(base, {'Strength': -100})['Strength'] == 0
    assert hp(values(base, {'Endurance': -100})) == 100
    assert stamina(values(base, {'Endurance': -100})) == 1
    assert stamina(result) == 100
    assert 'return Combat().MaxHp();' in stats
    assert 'm_equipment[MainHandSlot] = StartingAxe' in stats
    assert 'result += item->itemLevel' in stats
    assert 'float BattleIndex() const' in stats and 'ItemLevel() * .25f' in stats
    for expression in ('Raw(Stat::MuscleMass) * .01f', 'return AttackCombat(kind).AttackPower();',
                       'return Combat().MaxStamina();', 'Value(Stat::Strength) * 2.5f',
                       'Value(definition.id) * definition.weight', 'std::isfinite(value)'):
        assert expression in stats, expression

    # Documentation table must match the actual seeds/weights.
    doc = read('PLAYER_STATS_AND_INVENTORY.md')
    stat_table = doc.split('## 3.', 1)[1].split('## 4.', 1)[0]
    doc_rows = re.findall(r'^\| ([^|]+) \| ([\d.]+) \| ([\d.]+) \|', stat_table, re.M)
    documented = {name.strip(): (float(initial), float(weight)) for name, initial, weight in doc_rows}
    assert len(documented) == 35
    for _, name, weight, initial, *_ in definitions.values():
        assert documented[name] == (initial, weight), name
    for note in ('공식 회차 본문을 확보하지 못', '자체 설계', '미구현', '정지하지 않는다', '실제 3D 모델 미리보기'):
        assert note in doc, note

    layout = read('SimpleGame/InventoryUiLayout.h')

    def rect(method, **parameters):
        block = layout.split(f'static Rect {method}(', 1)[1].split('}', 1)[0]
        expressions = block.split('return {', 1)[1].split(',')
        values_ = []
        for expression in expressions:
            expression = re.sub(r'(?<=[\d.])f\b', '', expression.strip())
            expression = expression.replace('slot / 5', 'slot // 5')  # C++ integer division.
            for key, value in parameters.items():
                expression = re.sub(rf'\b{key}\b', str(value), expression)
            assert re.fullmatch(r'[\d.()+*/%\s-]+', expression), expression
            values_.append(eval(expression, {'__builtins__': {}}, {}))
        return tuple(values_)

    def contains(r, px, py):
        x, y, w, h = r
        return x <= px < x + w and y <= py < y + h

    controls = [rect('Close'), rect('ScrollUp'), rect('ScrollDown'), rect('ExchangeConfirm')]
    controls += [rect('GroupButton', group=i) for i in range(3)]
    controls += [rect('Item', slot=i) for i in range(20)]
    controls += [rect('DetailRow', row=i) for i in range(10)]
    controls += [rect('ExchangeGrade', button=i) for i in range(3)]
    controls += [rect('EquipmentButton', button=i) for i in range(2)]
    for width, height in ((640, 400), (1280, 800), (1920, 1080), (1280, 1024), (2560, 1080), (900, 1600)):
        scale = max(.01, min(width / 1280, height / 800))
        left, top = (width - 1200 * scale) * .5, (height - 800 * scale) * .5 + 100 * scale
        assert 0 <= left and left + 1200 * scale <= width
        assert top + 550 * scale <= height - 126 * scale
        # Footer raster height is conservatively budgeted at 16 local pixels.
        assert top + (556 + 16) * scale <= height - 126 * scale
        for r in controls:
            x, y, w, h = r
            assert 0 <= x and x + w <= 1200 and 0 <= y and y + h <= 550
            assert not contains(r, x + w, y) and not contains(r, x, y + h)
            screen_x, screen_y = int(left + (x + w * .5) * scale), int(top + (y + h * .5) * scale)
            assert contains(r, (screen_x - left) / scale, (screen_y - top) / scale)
    assert len({rect('Item', slot=i)[:2] for i in range(20)}) == 20
    for count in (0, 8, 9, 10, 18):
        scroll = 0
        for _ in range(100):
            scroll = min(max(0, count - 10), max(0, scroll + 1))
        assert scroll == max(0, count - 10)
        for _ in range(100):
            scroll = min(max(0, count - 10), max(0, scroll - 1))
        assert scroll == 0

    economy = read('SimpleGame/PrototypeEconomy.cpp')
    hud = read('SimpleGame/PrototypeInventoryHud.cpp')
    assert '비요른 얀델' not in hud and '바바리안 · 장비' in hud
    assert 'm_playerStats.ItemLevel()' in hud and 'StatNumber(m_playerStats.BattleIndex())' in hud
    assert 'm_playerStats.MaxStamina()' in hud and 'definition.unit' in hud
    image_path = 'Assets/UI/barbarian_portrait.png'
    assert image_path in hud
    portrait = ROOT / 'SimpleGame' / image_path
    assert portrait.read_bytes()[:8] == b'\x89PNG\r\n\x1a\n'
    loader = read('SimpleGame/PrototypeUiImage.cpp')
    assert 'GUID_WICPixelFormat32bppRGBA' in loader and 'm_uiImages.find(path)' in loader
    assert 'Flush(false, texture.texture, true)' in loader
    assert 'glUniform1i(m_uiImage, 0)' in read('SimpleGame/PrototypeRenderer.cpp')
    assert 'FragColor = texture(u_TextMask, v_TexCoord) * v_Color;' in read('SimpleGame/Shaders/Prototype.fs')
    keys = read('SimpleGame/SimpleGame.cpp')
    scene = read('SimpleGame/PrototypeScene.cpp')
    cave = read('SimpleGame/PrototypeCrystalCave.cpp')
    actors = read('SimpleGame/PrototypeActors.cpp')
    district = read('SimpleGame/PrototypeRavigion.cpp')
    assert "if (m_inventoryOpen)\n            m_caveMapOpen = false;" in economy
    assert 'm_statusGroup == group ? -1 : group' in economy
    assert 'SelectStatusGroup(key - \'1\')' in economy
    assert 'glfwSetMouseButtonCallback(window,Mouse)' in keys and 'GLFW_MOUSE_BUTTON_LEFT' in keys and 'GLFW_PRESS' in keys
    assert '!world->EconomyScroll(direction)' in keys
    for method in ('Close', 'GroupButton', 'Item', 'DetailRow', 'ScrollUp', 'ScrollDown',
                   'ExchangeGrade', 'ExchangeConfirm', 'EquipmentButton'):
        assert f'Layout::{method}(' in hud and f'Layout::{method}(' in economy, method
    assert 'if (!m_exchangeOpen)' in hud  # No misleading active stat buttons during exchange.
    assert 'm_inventory.Quote(m_exchangeGrade, m_exchangePolicy)' in hud
    assert 'm_inventory.Exchange(m_exchangeGrade, m_exchangePolicy)' in economy
    assert 'const auto playerStats = m_playerStats.AttackCombat(m_playerAttackKind);' in cave
    assert 'm_cavePlayerHp = m_playerStats.MaxHp()' in cave
    assert 'm_playerStats.ResetPrototype()' in actors
    for block in (function(cave, 'ClearCaveGeometry', 'EnterCrystalCave'),
                  function(cave, 'ReturnFromCrystalCave', 'LabyrinthKey'),
                  function(district, 'TravelDistrict', 'InteractDistrict')):
        assert 'const auto stats = m_playerStats' in block and 'm_playerStats = stats' in block
    modal = scene.split('// Do not rasterize obscured world labels', 1)[1].split('const Point player', 1)[0]
    assert 'DrawEconomyHud()' in modal and 'DrawSystemMessages()' in modal and 'return;' in modal

    for filename in ('SimpleGame.vcxproj', 'SimpleGame.vcxproj.filters'):
        project = ET.fromstring(read('SimpleGame/' + filename))
        includes = [node.attrib['Include'] for node in project.findall('.//*[@Include]')]
        for filename_ in ('PlayerStats.h', 'CombatStats.h', 'MonsterStats.h', 'InventoryUiLayout.h', 'PrototypeInventoryHud.cpp', 'PrototypeUiImage.cpp',
                          'Assets\\UI\\barbarian_portrait.png'):
            assert includes.count(filename_) == 1
    project = read('SimpleGame/SimpleGame.vcxproj')
    assert '<PrototypeUi Include="$(ProjectDir)Assets\\UI\\barbarian_portrait.png"' in project
    assert 'SourceFiles="@(PrototypeUi)" DestinationFolder="$(OutDir)Assets\\UI"' in project
    print('PASS: 35 stat definitions/docs, body 25 / mind 35 / ability 1, height/weight, '
          'equipment level 24 / battle index 67 with fractions, independent stamina, attack 40 / HP 100, '
          'layout/click boundaries at 6 resolutions, scroll bounds, modal routing, exchange, '
          'scene persistence, portrait texture and project XML. No C++ build/game run.')


if __name__ == '__main__':
    main()
