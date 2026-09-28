#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>

bool PrototypeWorld::NearExchange() const
{
    const auto *actor = m_sceneGraph.Find(m_exchangeActor);
    if (m_observing || !ActorActive(m_playerActor) || !actor || !actor->Active())
        return false;

    if (m_districtWorld && (m_worldChunks.size() <= 3 || !m_worldChunks[3].active))
        return false;

    const auto target =
        actor->WorldTransform().Apply({m_exchangeApproach.x, m_exchangeApproach.y, m_exchangeApproach.z});
    return std::hypot(target.x - m_player.x, target.z - m_player.z) <= 3.5f &&
           std::abs(target.y - m_player.y) <= 1.5f && ClearInteractionPath({target.x, target.y, target.z});
}

void PrototypeWorld::UpdateEconomy(float dt)
{
    m_systemMessages.Update(dt);

    if (m_exchangeOpen && !NearExchange())
    {
        m_inventoryOpen = m_exchangeOpen = false;
        m_systemMessages.Push(L"환전소에서 벗어나 환전을 취소했습니다.");
    }
}

bool PrototypeWorld::EconomyKey(unsigned char key)
{
    if (key == 'i')
    {
        m_inventoryOpen = !m_inventoryOpen;
        m_exchangeOpen = false;
        m_exchangeResult.clear();
        CloseNpcDialogue();
        m_transportMenu = m_transportDestination = -1;
        return true;
    }

    if (!m_inventoryOpen)
        return false;

    if (key == 8)
        m_inventoryOpen = m_exchangeOpen = false;
    else if (m_exchangeOpen && key >= '1' && key <= '3')
    {
        m_exchangeGrade = key == '1' ? 9 : key == '2' ? 8 : 0;
        m_exchangeResult.clear();
    }
    else if (m_exchangeOpen && key == 'f')
        ConfirmExchange();

    return true; // Modal UI owns number keys and scene shortcuts until closed.
}

bool PrototypeWorld::InteractExchange()
{
    if (m_dialogueNpc || !NearExchange())
        return false;

    m_inventoryOpen = m_exchangeOpen = true;
    m_exchangeGrade = 0;
    m_exchangeResult.clear();
    return true;
}

void PrototypeWorld::ConfirmExchange()
{
    if (!m_exchangeOpen || !NearExchange())
        return;

    const size_t grade9 = m_exchangeGrade == 8 ? 0 : m_inventory.Count(9);
    const size_t grade8 = m_exchangeGrade == 9 ? 0 : m_inventory.Count(8);
    const auto result = m_inventory.Exchange(m_exchangeGrade, m_exchangePolicy);

    if (result.status != ExchangeStatus::Ready)
    {
        m_exchangeResult = result.status == ExchangeStatus::Empty ? L"선택한 마석이 없습니다."
                           : result.status == ExchangeStatus::UnconfiguredFee
                               ? L"적용할 수수료가 아직 정해지지 않았습니다."
                               : L"금액을 처리할 수 없어 환전을 취소했습니다.";
        m_systemMessages.Push(m_exchangeResult);
        return;
    }

    if (grade9)
        m_systemMessages.Push(L"[환전] 9등급 마석 " + std::to_wstring(grade9) + L"개를 넘겼습니다.",
                              SystemMessageKind::Loss);

    if (grade8)
        m_systemMessages.Push(L"[환전] 8등급 마석 " + std::to_wstring(grade8) + L"개를 넘겼습니다.",
                              SystemMessageKind::Loss);

    m_systemMessages.Push(L"[획득] " + std::to_wstring(result.net) + L"스톤을 받았습니다.", SystemMessageKind::Gain);
    m_exchangeResult = L"환전 완료: " + std::to_wstring(result.count) + L"개 / 지급 " + std::to_wstring(result.net) +
                       L"스톤 / 수수료 " + std::to_wstring(result.fee) + L"스톤";
}

void PrototypeWorld::PreviewStatusMessage()
{
    m_systemMessages.Push(L"[상태 알림 예시] 출혈이 발생하고 있습니다. (UI 테스트)", SystemMessageKind::Status);
}

void PrototypeWorld::DrawEconomyHud()
{
    const float w = static_cast<float>(m_renderer.Width()), h = static_cast<float>(m_renderer.Height());
    const float u = (std::min)(w / 1280.f, h / 800.f);
    const Color ink = {.035f, .045f, .055f, .98f}, white = {.94f, .93f, .86f, 1};
    const Color gold = {.95f, .78f, .43f, 1}, muted = {.65f, .73f, .73f, 1};

    if (!m_inventoryOpen)
    {
        if (NearExchange() && !m_dialogueNpc && m_transportMenu < 0)
            m_renderer.Text(32 * u, 173 * u, L"F 마석 환전 · 초년 탐험가 수수료 면제", gold, 18 * u, 640 * u);
        return;
    }

    const float x = (w - (m_exchangeOpen ? 1200 : 570) * u) * .5f, y = 180 * u;
    const auto text = [&](float px, float py, const std::wstring &value, Color color, float size = 17) {
        m_renderer.Text(px, py, value, color, size * u, 530 * u);
    };
    m_renderer.Rect(x, y, 570 * u, 430 * u, ink);
    text(x + 20 * u, y + 16 * u, L"인벤토리                         I / Backspace 닫기", white, 21);
    text(x + 20 * u, y + 52 * u, L"소유 스톤  " + std::to_wstring(m_inventory.Stones()), gold, 20);

    for (int row = 0; row < 2; ++row)
    {
        const int grade = row == 0 ? 9 : 8;
        const size_t count = m_inventory.Count(grade);
        const float sy = y + (96 + row * 110) * u;
        const bool selected = m_exchangeOpen && (!m_exchangeGrade || m_exchangeGrade == grade);
        m_renderer.Rect(x + 16 * u, sy, 538 * u, 96 * u,
                        selected ? Color{.18f, .22f, .22f, 1} : Color{.095f, .12f, .14f, 1});
        const float ix = x + 52 * u, iy = sy + 44 * u;
        const Color stone = row ? Color{.38f, .65f, .78f, 1} : Color{.55f, .71f, .54f, 1};
        m_renderer.Polygon({{ix, iy - 24 * u}, {ix + 17 * u, iy}, {ix, iy + 24 * u}, {ix - 17 * u, iy}},
                           count ? stone : muted);
        text(x + 88 * u, sy + 12 * u, std::to_wstring(grade) + L"등급 마석  × " + std::to_wstring(count), white, 20);

        StoneAmount minimum = 0, maximum = 0;
        for (const auto &item : m_inventory.MagicStones())
        {
            if (item.grade != grade)
                continue;

            minimum = minimum ? (std::min)(minimum, item.assessedValue) : item.assessedValue;
            maximum = (std::max)(maximum, item.assessedValue);
        }

        text(x + 88 * u, sy + 48 * u,
             count ? L"개별 감정가 " + std::to_wstring(minimum) + L"~" + std::to_wstring(maximum) + L"스톤"
                   : L"보유한 마석이 없습니다.",
             muted, 15);
    }

    text(x + 20 * u, y + 332 * u, L"마석 합계  " + std::to_wstring(m_inventory.Count()) + L"개", white);
    text(x + 20 * u, y + 365 * u, L"등급이 같아도 개별 마석의 감정 가치는 다를 수 있습니다.", muted, 14);
    text(x + 20 * u, y + 392 * u, L"환전소 직원에게 F로 말을 걸어 마석을 환전하세요.", muted, 14);

    if (!m_exchangeOpen)
        return;

    const float ex = x + 590 * u;
    m_renderer.Rect(ex, y, 610 * u, 430 * u, ink);
    text(ex + 20 * u, y + 16 * u, L"환전소 · 마석 가치 측정", gold, 21);
    text(ex + 20 * u, y + 55 * u, L"1: 9등급   2: 8등급   3: 전체 마석 선택", white, 16);
    const auto quote = m_inventory.Quote(m_exchangeGrade, m_exchangePolicy);
    const std::wstring selection = m_exchangeGrade ? std::to_wstring(m_exchangeGrade) + L"등급" : L"전체";
    text(ex + 20 * u, y + 95 * u, L"선택  " + selection + L" / " + std::to_wstring(quote.count) + L"개", white);
    text(ex + 20 * u, y + 133 * u, L"감정 총액  " + std::to_wstring(quote.gross) + L"스톤", white);
    text(ex + 20 * u, y + 171 * u,
         m_exchangePolicy.noviceExemption                  ? L"수수료  0스톤 · 초년 탐험가 면제"
         : quote.status == ExchangeStatus::UnconfiguredFee ? L"수수료  미설정"
                                                           : L"수수료  " + std::to_wstring(quote.fee) + L"스톤",
         muted, 16);
    text(ex + 20 * u, y + 209 * u, L"최종 지급액  " + std::to_wstring(quote.net) + L"스톤", gold, 22);

    const bool ready = quote.status == ExchangeStatus::Ready;
    m_renderer.Rect(ex + 20 * u, y + 266 * u, 260 * u, 42 * u,
                    ready ? Color{.24f, .35f, .29f, 1} : Color{.15f, .16f, .17f, 1});
    text(ex + 34 * u, y + 275 * u, ready ? L"F 환전하기" : L"환전할 수 없습니다", ready ? white : muted);
    text(ex + 310 * u, y + 275 * u, L"Backspace 취소", muted);
    text(ex + 20 * u, y + 331 * u, m_exchangeResult, gold, 14);
    text(ex + 20 * u, y + 387 * u, L"확정하면 선택한 마석이 차감되고 스톤이 지급됩니다.", muted, 14);
}

void PrototypeWorld::DrawSystemMessages()
{
    const float w = static_cast<float>(m_renderer.Width()), h = static_cast<float>(m_renderer.Height());
    const float u = (std::min)(w / 1280.f, h / 800.f);
    const float x = 20 * u, y = h - 126 * u;
    m_renderer.Rect(x, y, w - 40 * u, 110 * u, {.035f, .045f, .06f, .91f});
    m_renderer.Text(x + 12 * u, y + 5 * u, L"시스템 메시지", {.65f, .72f, .73f, 1}, 12 * u, 160 * u);
    size_t row = 0;

    for (const auto &message : m_systemMessages.Messages())
    {
        const float alpha = (std::clamp)((SystemMessageLog::Lifetime - message.age) / 2.f, 0.f, 1.f);
        Color color = {.84f, .87f, .88f, alpha};
        if (message.kind == SystemMessageKind::Gain)
            color = {.57f, .88f, .65f, alpha};
        else if (message.kind == SystemMessageKind::Loss)
            color = {.95f, .74f, .43f, alpha};
        else if (message.kind == SystemMessageKind::Status)
            color = {1, .47f, .44f, alpha};

        m_renderer.Text(x + 12 * u, y + (25 + row * 16) * u, message.text, color, 13 * u, w - 64 * u);
        ++row;
    }
}
