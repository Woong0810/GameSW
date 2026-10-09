#include "stdafx.h"
#include "PrototypeWorld.h"
#include "InventoryUiLayout.h"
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

    // Batches remain screen-space; no extra character mesh or texture is loaded for this UI.
    m_renderer.Rect(0, 0, static_cast<float>(m_renderer.Width()), static_cast<float>(m_renderer.Height()),
                    {.015f, .02f, .025f, .55f});
    frame({0, 0, Layout::Width, 42}, panel);
    text(18, 10, L"비요른 얀델 · 장비 / 인벤토리 / 상태", gold, 21, 1050);
    button(Layout::Close(), L"I", false);
    frame({0, 48, 340, 502}, panel);
    frame({354, 48, 274, 502}, panel);
    frame({640, 48, 560, 502}, panel);

    text(18, 64, L"바바리안 · 레벨 1", white, 20, 304);
    text(18, 94, L"키 " + StatNumber(CharacterDimensions::PlayerHeight * 100) + L"cm · 정수 0 / 1", muted, 14, 304);
    text(18, 120, L"아이템 레벨 1 / 전투 지수 " + std::to_wstring(m_playerStats.BattleIndex()) + L" [임시]", gold, 14,
         304);

    // Deliberately a neutral silhouette, as in the user's reference, not a fake model preview.
    const Color silhouette{.025f, .03f, .035f, 1};
    m_renderer.Ellipse(point(170, 210), 23 * u, 29 * u, silhouette);
    m_renderer.Polygon({point(148, 194), point(151, 180), point(161, 185), point(173, 175), point(178, 184),
                        point(188, 180), point(194, 196)},
                       silhouette);
    m_renderer.Polygon({point(158, 233), point(182, 233), point(196, 244), point(214, 249), point(230, 276),
                        point(234, 337), point(217, 341), point(202, 288), point(198, 321), point(190, 342),
                        point(198, 373), point(199, 434), point(178, 434), point(169, 365), point(161, 397),
                        point(159, 434), point(138, 434), point(138, 369), point(149, 342), point(141, 320),
                        point(140, 287), point(123, 340), point(106, 337), point(112, 276), point(126, 249),
                        point(146, 244)},
                       silhouette);
    rect({133, 430, 30, 12}, silhouette);
    rect({177, 430, 29, 12}, silhouette);

    constexpr const wchar_t *slots[] = {L"투구",   L"갑옷",   L"장갑",   L"주무기", L"신발",   L"보조",
                                        L"목걸이", L"반지 1", L"반지 2", L"장신구", L"장신구", L"장신구"};
    for (int slot = 0; slot < 12; ++slot)
    {
        const float sx = slot < 6 ? 18.f : 270.f, sy = 155.f + (slot % 6) * 48;
        frame({sx, sy, 52, 44}, dark);
        text(sx + 4, sy + 28, slots[slot], muted, 10, 44);
        if (slot == 3)
        {
            m_renderer.Line(point(sx + 18, sy + 7), point(sx + 35, sy + 26), 3 * u, border);
            m_renderer.Polygon(
                {point(sx + 12, sy + 3), point(sx + 29, sy + 5), point(sx + 31, sy + 17), point(sx + 18, sy + 13)},
                {.67f, .69f, .72f, 1});
        }
    }
    text(18, 463, L"주무기: 현재 도끼 / 슬롯은 표시 전용", muted, 13, 304);
    text(18, 489, L"의복은 모델 고정 · 장비 교체는 미구현", muted, 13, 304);
    text(18, 521, L"지수·초기 스탯·미확인 공식은 임시 설계", gold, 12, 304);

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
    text(374, 238, L"영혼력 " + StatNumber(m_playerStats.Value(Stat::Soul)) + L" / 소비 미구현", muted, 13, 234);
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
    for (int slot = used; slot < 20; ++slot)
        frame(Layout::Item(slot), dark);
    text(374, 518, L"아이콘 클릭: 선택 / 등급별 묶음 표시", muted, 12, 234);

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
        text(658, 422, L"버튼 클릭 또는 1~3 선택 → F 확정 / I 닫기", muted, 14);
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
            text(cell.x + 204, cell.y + 4, StatNumber(m_playerStats.Value(definition.id)), gold, 14, 90);
            text(cell.x + 306, cell.y + 4, L"계수 " + StatNumber(definition.weight),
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
    else
    {
        text(658, 62, L"세부 능력치 접힘", gold, 20);
        text(658, 109, L"육체·정신·이능 옆 + 버튼을 누르세요.", white, 16);
        text(658, 145, L"1 / 2 / 3으로도 각 목록을 펼칠 수 있습니다.", muted, 14);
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
             L"스톤 / 일반 마석은 빨간색 · 인벤토리는 일시정지가 아닙니다",
         muted, 13, 1184);
}
