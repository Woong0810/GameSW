#include "stdafx.h"
#include "PrototypeWorld.h"
#include "InventoryUiLayout.h"
#include "TownServiceUi.h"
#include <iomanip>
#include <sstream>

namespace
{
std::wstring StatNumber(float value)
{
    std::wostringstream text;
    text << std::fixed << std::setprecision(std::abs(value - std::round(value)) < .001f ? 0 : 2) << value;
    return text.str();
}
}

void PrototypeWorld::DrawInventoryStatus()
{
    using namespace PlayerStatus;
    using InventoryUi::Layout;
    const Layout layout(m_renderer.Width(), m_renderer.Height());
    const float u = layout.scale;
    const Color panel{.12f, .13f, .15f, .98f}, dark{.07f, .075f, .09f, 1};
    const Color border{.48f, .38f, .28f, 1}, white{.91f, .9f, .85f, 1};
    const Color gold{.94f, .77f, .48f, 1}, muted{.66f, .68f, .69f, 1}, green{.57f, .83f, .7f, 1};

    const auto rect = [&](InventoryUi::Rect r, Color color) {
        m_renderer.Rect(layout.X(r.x), layout.Y(r.y), r.w * u, r.h * u, color);
    };
    const auto frame = [&](InventoryUi::Rect r, Color fill) {
        rect(r, border);
        rect({r.x + 1, r.y + 1, r.w - 2, r.h - 2}, fill);
    };
    const auto text = [&](float x, float y, const std::wstring &value, Color color = Color{.91f, .9f, .85f, 1},
                          float size = 15, float width = 510) {
        m_renderer.Text(layout.X(x), layout.Y(y), value, color, size * u, width * u);
    };
    const auto point = [&](float x, float y) { return Point{layout.X(x), layout.Y(y)}; };
    const auto diamond = [&](float x, float y, float radius, Color color) {
        m_renderer.Polygon(
            {point(x, y - radius), point(x + radius * .68f, y), point(x, y + radius), point(x - radius * .68f, y)},
            color);
    };
    const auto button = [&](InventoryUi::Rect r, const std::wstring &label, bool selected) {
        frame(r, selected ? Color{.26f, .23f, .19f, 1} : dark);
        const float padding = r.w < 35 ? 4.f : 8.f;
        text(r.x + padding, r.y + 6, label, selected ? gold : white, 15, r.w - padding * 2);
    };

    // UI is drawn after world post-processing so cave lighting does not tint the portrait.
    m_renderer.Rect(0, 0, static_cast<float>(m_renderer.Width()), static_cast<float>(m_renderer.Height()),
                    {.015f, .02f, .025f, .55f});
    frame({0, 0, Layout::Width, 42}, panel);
    text(18, 10, L"바바리안 · 장비 / 인벤토리 / 상태", gold, 21, 1050);
    button(Layout::Close(), L"Tab", false);
    frame({0, 48, 340, 502}, panel);
    frame({354, 48, 274, 502}, panel);
    frame({640, 48, 560, 502}, panel);

    text(18, 64, L"바바리안 · 레벨 1 · 명성 " + std::to_wstring(m_worldHistory.Fame()), white, 18, 304);
    text(18, 94, StatNumber(m_playerStats.Value(Stat::Height)) + L"cm · " +
                     StatNumber(m_playerStats.Value(Stat::BodyWeight)) + L"kg · 정수 0 / 1", muted, 14, 304);
    text(18, 120,
         L"아이템 레벨 " + StatNumber(m_playerStats.ItemLevel()) + L" / 전투 지수 " +
             StatNumber(m_playerStats.BattleIndex()),
         gold, 14, 304);

    if (!m_renderer.UiImage(L"Assets/UI/barbarian_portrait.png", layout.X(78), layout.Y(150), 184 * u, 302 * u))
        text(87, 295, L"일러스트 파일 없음", muted, 13, 166);

    constexpr const wchar_t *slots[] = {L"투구",   L"갑옷",   L"장갑",   L"주무기", L"신발",   L"보조",
                                        L"목걸이", L"반지 1", L"반지 2", L"장신구", L"장신구", L"장신구"};
    for (int slot = 0; slot < EquipmentSlotCount; ++slot)
    {
        const float sx = slot < 6 ? 18.f : 270.f, sy = 155.f + (slot % 6) * 48;
        frame({sx, sy, 52, 44}, dark);
        text(sx + 4, sy + 28, slots[slot], muted, 10, 44);
        if (slot == MainHandSlot && m_playerStats.Equipped(slot))
        {
            m_renderer.Line(point(sx + 18, sy + 7), point(sx + 35, sy + 26), 3 * u, border);
            const auto kind = m_playerStats.WeaponKind();
            if (kind == EquipmentKind::Axe)
                m_renderer.Polygon(
                    {point(sx + 12, sy + 3), point(sx + 29, sy + 5), point(sx + 31, sy + 17), point(sx + 18, sy + 13)},
                    {.67f, .69f, .72f, 1});
            else if (kind == EquipmentKind::Mace)
                m_renderer.Ellipse(point(sx + 18, sy + 8), 8 * u, 8 * u, {.67f,.69f,.72f,1});
            else if (kind == EquipmentKind::Sword || kind == EquipmentKind::Spear)
                m_renderer.Polygon({point(sx + 10, sy + 2), point(sx + 12, sy + 16),
                    point(sx + 23, sy + 21), point(sx + 20, sy + 9)}, {.73f,.77f,.82f,1});
            else
                rect({sx + 7, sy + 3, 23, 12}, {.67f,.69f,.72f,1});
        }
        if (slot == OffHandSlot && m_playerStats.ShieldEquipped())
            m_renderer.Polygon({point(sx + 14, sy + 4), point(sx + 38, sy + 4),
                                point(sx + 34, sy + 23), point(sx + 26, sy + 27), point(sx + 18, sy + 23)},
                               m_playerStats.Durability(slot) > 0 ? Color{.58f,.64f,.68f,1} : Color{.3f,.3f,.3f,1});
    }
    const auto *weapon = m_playerStats.Equipped(MainHandSlot);
    text(18, 463, std::wstring(L"주무기(오른손): ") + (weapon ? weapon->name : L"없음"), muted, 13, 304);
    const auto *shield = m_playerStats.Equipped(OffHandSlot);
    text(18, 482, std::wstring(L"보조(왼손): ") + (shield ? shield->name : L"없음") +
                    (shield ? L" · Lv " + StatNumber(shield->itemLevel) : L""), muted, 13, 304);
    text(18, 501, L"무기 " + StatNumber(m_playerStats.Durability(MainHandSlot)) + L"/" +
                     StatNumber(weapon ? weapon->maxDurability : 0.f) + L" · 방패 " +
                     StatNumber(m_playerStats.Durability(OffHandSlot)) + L"/" +
                     StatNumber(shield ? shield->maxDurability : 0.f), gold, 12, 304);
    if (!m_exchangeOpen)
    {
        button(Layout::EquipmentButton(0), L"소지장비 목록", m_inventoryGearOpen && m_statusGroup < 0);
        button(Layout::EquipmentButton(1), L"소모품 / 도구", !m_inventoryGearOpen && m_statusGroup < 0);
    }

    text(374, 59, L"상태", gold, 18, 220);
    for (int group = 0; group < 3; ++group)
    {
        const auto id = static_cast<Group>(group);
        const float y = 86.f + group * 41;
        text(374, y, GroupName(id), white, 17, 100);
        text(474, y, StatNumber(m_playerStats.Total(id)), gold, 17, 100);
        if (!m_exchangeOpen)
            button(Layout::GroupButton(group), m_statusGroup == group ? L"-" : L"+", m_statusGroup == group);
    }
    const int hp = m_crystalCave ? m_cavePlayerHp : m_playerStats.MaxHp();
    text(374, 211, L"HP " + std::to_wstring(hp) + L" / " + std::to_wstring(m_playerStats.MaxHp()), green, 15, 234);
    text(374, 235, L"포만감 " + std::to_wstring(static_cast<int>(std::ceil(m_inventory.Survival().Satiety()))) +
        L"/100 · " + (m_crystalCave ? L"미궁에서 소모" : L"도시: 정지"),
        m_inventory.Survival().Stage() == PlayerSurvival::Hunger::Fed ? muted : gold, 12, 234);
    text(374, 253, L"영혼력 " + StatNumber(m_playerStats.Value(Stat::Soul)) + L" · 소비 미구현", muted, 12, 234);
    text(374, 269, L"소지품 · 마석 " + std::to_wstring(m_inventory.Count()) + L"개", white, 16, 234);
    text(374, 292, L"소유 " + std::to_wstring(m_inventory.Stones()) + L" 스톤", gold, 15, 234);

    int used = 0;
    for (int grade = 9; grade >= 1; --grade)
    {
        const size_t count = m_inventory.Count(grade);
        if (!count)
            continue;

        const auto cell = Layout::Item(used++);
        frame(cell, m_selectedStoneGrade == grade ? Color{.26f, .2f, .19f, 1} : dark);
        const Color stone = count ? MagicStoneColor : Tint(MagicStoneColor, .4f);
        diamond(cell.x + 21, cell.y + 21, 13, stone);
        text(cell.x + 3, cell.y + 2, std::to_wstring(grade), white, 10, 36);
        text(cell.x + 18, cell.y + 29, std::to_wstring(count), white, 10, 24);
    }
    for (const auto &item : TownGoods::Catalog)
    {
        const auto cell = Layout::Item(used++);
        const auto count = m_inventory.GoodCount(item.id);
        frame(cell, m_statusGroup < 0 ? Color{.19f, .23f, .22f, 1} : dark);
        if (item.satiety > 0)
            rect({cell.x + 10, cell.y + 12, 25, 18}, count ? Color{.62f,.39f,.19f,1} : Color{.25f,.21f,.18f,1});
        else if (item.use == TownGoods::Use::Heal)
        {
            rect({cell.x + 14, cell.y + 12, 16, 20}, count ? Color{.65f, .24f, .32f, 1} : Color{.25f, .21f, .23f, 1});
            rect({cell.x + 18, cell.y + 6, 8, 8}, border);
        }
        else if (item.use == TownGoods::Use::CurePoison || item.use == TownGoods::Use::CureBleed)
            rect({cell.x + 12, cell.y + 12, 20, 20}, !count ? Color{.23f,.24f,.22f,1} :
                item.use == TownGoods::Use::CurePoison ? Color{.28f,.58f,.30f,1} : Color{.82f,.79f,.68f,1});
        else
            rect({cell.x + 12, cell.y + 12, 20, 20}, count || (item.id == TownGoods::Id::MagicTorch && m_inventory.TorchLit()) ?
                Color{.63f, .52f, .27f, 1} : Color{.24f, .23f, .20f, 1});
        text(cell.x + 2, cell.y + 1, item.shortName, white, 10, 16);
        text(cell.x + 20, cell.y + 29, std::to_wstring(count), white, 10, 24);
    }
    for (int slot = used; slot < 20; ++slot)
        frame(Layout::Item(slot), dark);
    text(374, 518, L"마석: 선택 / 물품: 해당 페이지 열기", muted, 12, 234);

    if (m_exchangeOpen)
    {
        text(658, 59, L"환전소 · 개별 마석 가치 측정", gold, 19);
        for (int i = 0; i < 3; ++i)
        {
            const int grade = i == 0 ? 9 : i == 1 ? 8 : 0;
            button(Layout::ExchangeGrade(i),
                   i == 0   ? L"1: 9등급"
                   : i == 1 ? L"2: 8등급"
                            : L"3: 전체",
                   m_exchangeGrade == grade);
        }
        const auto quote = m_inventory.Quote(m_exchangeGrade, m_exchangePolicy);
        text(658, 147, L"선택 수량  " + std::to_wstring(quote.count) + L"개", white, 18);
        text(658, 193, L"감정 총액  " + std::to_wstring(quote.gross) + L"스톤", white, 18);
        text(658, 239,
             m_exchangePolicy.noviceExemption                  ? L"수수료  0스톤 · 초년 탐험가 면제"
             : quote.status == ExchangeStatus::UnconfiguredFee ? L"수수료  미설정 (환전 불가)"
                                                               : L"수수료  " + std::to_wstring(quote.fee) + L"스톤",
             muted, 16);
        text(658, 283, L"최종 지급액  " + std::to_wstring(quote.net) + L"스톤", gold, 22);
        button(Layout::ExchangeConfirm(), quote.status == ExchangeStatus::Ready ? L"F 환전하기" : L"환전 불가",
               quote.status == ExchangeStatus::Ready);
        text(658, 391, m_exchangeResult, gold, 14);
        text(658, 422, L"버튼 클릭 또는 1~3 선택 → F 확정 / Tab 닫기", muted, 14);
        text(658, 448, L"선택한 마석만 차감하고 스톤을 지급합니다.", muted, 14);
    }
    else if (m_statusGroup >= 0)
    {
        const auto group = static_cast<Group>(m_statusGroup);
        text(658, 59, std::wstring(GroupName(group)) + L" · 세부 능력치", gold, 19);
        text(994, 63, L"휠: 스크롤 / 행: 설명", muted, 12, 186);
        int row = 0, count = 0;
        for (size_t i = 0; i < Definitions.size(); ++i)
        {
            const auto &definition = Definitions[i];
            if (definition.group != group)
                continue;
            ++count;
            const int visible = row++ - m_statusScroll;
            if (visible < 0 || visible >= Layout::VisibleRows)
                continue;
            const auto cell = Layout::DetailRow(visible);
            rect(cell, m_selectedStat == static_cast<int>(i) ? Color{.22f, .23f, .25f, 1}
                       : visible % 2                         ? Color{.14f, .15f, .17f, 1}
                                                             : panel);
            text(cell.x + 10, cell.y + 4, definition.name, white, 14, 180);
            text(cell.x + 204, cell.y + 4, StatNumber(m_playerStats.Value(definition.id)) + definition.unit, gold, 14, 90);
            text(cell.x + 306, cell.y + 4,
                 definition.weight == 0 ? L"상태 정보 · 점수 제외" : L"계수 " + StatNumber(definition.weight),
                 definition.referencedWeight ? green : muted, 12, 170);
        }
        button(Layout::ScrollUp(), L"↑", false);
        button(Layout::ScrollDown(), L"↓", false);
        text(658, 351,
             std::to_wstring(m_statusScroll + 1) + L"~" +
                 std::to_wstring((std::min)(count, m_statusScroll + Layout::VisibleRows)) + L" / " +
                 std::to_wstring(count) + L"항목 · +는 펼치기 (능력치 투자 아님)",
             muted, 12);

        if (m_selectedStat >= 0 && static_cast<size_t>(m_selectedStat) < Definitions.size())
        {
            const auto &definition = Definitions[static_cast<size_t>(m_selectedStat)];
            const auto value = [&](Source source) {
                return StatNumber(m_playerStats.Contribution(definition.id, source));
            };
            text(658, 381, definition.name, gold, 17);
            text(658, 408, definition.description, white, 13);
            text(658, 435,
                 L"기초 " + value(Source::Base) + L" / 정수 " + value(Source::Essence) + L" / 장비 " +
                     value(Source::Equipment),
                 muted, 13);
            text(658, 461,
                 L"영구 " + value(Source::Permanent) + L" / 일시 " + value(Source::Temporary) + L" / 보정 전 " +
                     StatNumber(m_playerStats.Raw(definition.id)),
                 muted, 13);
            text(658, 486,
                 std::wstring(L"분류: ") + (definition.referencedGroup ? L"참고자료 근거" : L"자체 설계") +
                     L" / 계수: " + (definition.referencedWeight ? L"참고자료 근거" : L"자체 설계"),
                 muted, 12);
        }
    }
    else if (m_inventoryGearOpen)
    {
        text(658, 62, L"소지장비 · " + std::to_wstring(m_playerStats.OwnedEquipment().size()) + L" / 64", gold, 20);
        button(Layout::Category(false), L"소모품 / 도구", false);
        button(Layout::Category(true), L"소지장비", true);
        const auto &owned = m_playerStats.OwnedEquipment();
        const int last = owned.empty() ? 0 : static_cast<int>((owned.size() - 1) / 4);
        m_gearPage = (std::clamp)(m_gearPage, 0, last);
        for (int i = 0; i < 4; ++i)
        {
            const size_t at = static_cast<size_t>(m_gearPage * 4 + i);
            if (at >= owned.size()) break;
            const auto &gear = owned[at];
            const auto *definition = GearDefinition(gear.id);
            const auto row = Layout::GearRow(i);
            frame(row, gear.instance == m_selectedEquipment ? Color{.26f,.23f,.19f,1} : dark);
            text(row.x + 8, row.y + 4, std::wstring(definition->name) + L" #" + std::to_wstring(gear.instance) +
                (m_playerStats.IsEquipped(gear.instance) ? L" [착용]" : L""), white, 14, 494);
            text(row.x + 8, row.y + 26, L"내구도 " + StatNumber(gear.durability) + L"/" + StatNumber(definition->maxDurability) +
                L" · Lv " + StatNumber(definition->itemLevel), muted, 12, 494);
        }
        if (owned.empty()) text(658, 164, L"장비가 없습니다. 장비 상점에서 구매하세요.", muted, 14);
        button(Layout::GearEquip(), L"선택 장비 착용", false);
        button(Layout::GearRemove(), L"선택 장비 해제", false);
        button(Layout::GearPrevious(), L"이전", false);
        button(Layout::GearNext(), L"다음", false);
        text(840, 470, std::to_wstring(m_gearPage + 1) + L" / " + std::to_wstring(last + 1) + L" · 휠로 이동", muted, 13, 300);
        text(658, 498, L"방패는 단독 / 메이스 / 망치만 허용 · 교체 시 내구도 유지", muted, 12);
    }
    else
    {
        text(658, 62, L"소지품 · 소모품 / 도구", gold, 20);
        button(Layout::Category(false), L"소모품 / 도구", true);
        button(Layout::Category(true), L"소지장비", false);
        text(658, 140, L"행 클릭: 사용 / 도구 확인 · 휠 또는 아래 버튼으로 페이지 이동", muted, 13);
        const int last = static_cast<int>((TownGoods::Catalog.size() - 1) / TownServiceUi::PageSize);
        m_goodPage = (std::clamp)(m_goodPage, 0, last);
        for (int row = 0; row < TownServiceUi::PageSize; ++row)
        {
            const size_t at = static_cast<size_t>(m_goodPage * TownServiceUi::PageSize + row);
            if (at >= TownGoods::Catalog.size()) break;
            const auto &item = TownGoods::Catalog[at];
            const auto cell = Layout::GoodUse(row);
            frame(cell, dark);
            text(cell.x + 8, cell.y + 4, std::wstring(item.name) + L" / 소지 " + std::to_wstring(m_inventory.GoodCount(item.id)),
                 white, 14, cell.w - 16);
            text(cell.x + 8, cell.y + 29, item.description, muted, 11, cell.w - 16);
        }
        const auto &ailments = m_inventory.Ailments();
        text(658, 428, L"출혈 " + std::to_wstring(static_cast<int>(std::ceil(ailments.bleeding))) + L"초 / 마비독 " +
            std::to_wstring(static_cast<int>(std::ceil(ailments.poison))) + L"초 · 약초/붕대는 HP 회복 없음", muted, 12);
        button(Layout::GearPrevious(), L"이전", false);
        button(Layout::GearNext(), L"다음", false);
        text(840, 470, std::to_wstring(m_goodPage + 1) + L" / " + std::to_wstring(last + 1), muted, 13, 300);
        text(658, 498, std::wstring(L"횃불 ") + (m_inventory.TorchLit() ? L"켬" : L"끔") + L" · 남은 " +
            std::to_wstring(static_cast<int>(std::ceil(m_inventory.TorchFuelMinutes()))) + L"게임 분 (3일=4,320분)", muted, 12);
    }

    if (!m_exchangeOpen)
        text(658, 520,
             L"공격 " + std::to_wstring(m_playerStats.PhysicalAttack()) + L" [적용] / 소지 한도 " +
                 StatNumber(m_playerStats.CarryCapacity()) + L"kg [미적용]",
             white, 14);

    // Selection information does not assume a fixed rate for equal-grade stones.
    const int grade = m_selectedStoneGrade;
    StoneAmount minimum = 0, maximum = 0;
    for (const auto &item : m_inventory.MagicStones())
        if (item.grade == grade)
        {
            minimum = minimum ? (std::min)(minimum, item.assessedValue) : item.assessedValue;
            maximum = (std::max)(maximum, item.assessedValue);
        }
    // Keep the existing bottom system-message region unobstructed.
    text(8, 556,
         std::to_wstring(grade) + L"등급 마석 " + std::to_wstring(m_inventory.Count(grade)) + L"개 · 개별 감정가 " +
             std::to_wstring(minimum) + L"~" + std::to_wstring(maximum) +
             L"스톤 / 물품 아이콘: 해당 페이지 · 인벤토리는 일시정지가 아닙니다",
         muted, 13, 1184);
}
