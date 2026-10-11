#include "stdafx.h"
#include "PrototypeWorld.h"
#include "InventoryUiLayout.h"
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
        if (m_inventoryOpen)
            m_caveMapOpen = false;
        m_exchangeOpen = false;
        m_exchangeResult.clear();
        CloseNpcDialogue();
        m_transportMenu = m_transportDestination = -1;
        return true;
    }

    if (!m_inventoryOpen)
        return false;

    if (m_exchangeOpen && key >= '1' && key <= '3')
    {
        m_exchangeGrade = key == '1' ? 9 : key == '2' ? 8 : 0;
        m_exchangeResult.clear();
    }
    else if (m_exchangeOpen && key == 'f')
        ConfirmExchange();
    else if (!m_exchangeOpen && key >= '1' && key <= '3')
        SelectStatusGroup(key - '1');

    return true; // Modal UI owns number keys and scene shortcuts until closed.
}

void PrototypeWorld::SelectStatusGroup(int group)
{
    m_statusGroup = m_statusGroup == group ? -1 : group;
    m_statusScroll = 0;
    m_selectedStat = -1;

    for (size_t i = 0; i < PlayerStatus::Definitions.size(); ++i)
        if (static_cast<int>(PlayerStatus::Definitions[i].group) == m_statusGroup)
        {
            m_selectedStat = static_cast<int>(i);
            break;
        }
}

bool PrototypeWorld::EconomyScroll(int direction)
{
    if (!m_inventoryOpen)
        return false;

    if (!m_exchangeOpen && m_statusGroup >= 0)
    {
        int count = 0;
        for (const auto &definition : PlayerStatus::Definitions)
            if (static_cast<int>(definition.group) == m_statusGroup)
                ++count;

        m_statusScroll =
            (std::clamp)(m_statusScroll - direction, 0, (std::max)(0, count - InventoryUi::Layout::VisibleRows));
    }

    return true; // Never zoom the world through an open inventory.
}

bool PrototypeWorld::EconomyClick(int x, int y)
{
    if (!m_inventoryOpen)
        return false;

    const InventoryUi::Layout layout(m_renderer.Width(), m_renderer.Height());
    const float px = layout.LocalX(x), py = layout.LocalY(y);
    const auto hit = [&](InventoryUi::Rect rect) { return rect.Contains(px, py); };

    if (hit(InventoryUi::Layout::Close()))
    {
        EconomyKey('i');
        return true;
    }

    if (m_exchangeOpen)
    {
        for (int i = 0; i < 3; ++i)
            if (hit(InventoryUi::Layout::ExchangeGrade(i)))
            {
                m_exchangeGrade = i == 0 ? 9 : i == 1 ? 8 : 0;
                m_exchangeResult.clear();
            }

        if (hit(InventoryUi::Layout::ExchangeConfirm()))
            ConfirmExchange();
    }
    else
    {
        for (int i = 0; i < 2; ++i)
            if (hit(InventoryUi::Layout::EquipmentButton(i)))
                CycleTestEquipment(i == 1);

        for (int i = 0; i < 3; ++i)
            if (hit(InventoryUi::Layout::GroupButton(i)))
                SelectStatusGroup(i);

        if (hit(InventoryUi::Layout::ScrollUp()))
            EconomyScroll(1);
        if (hit(InventoryUi::Layout::ScrollDown()))
            EconomyScroll(-1);

        int row = 0;
        for (size_t i = 0; i < PlayerStatus::Definitions.size(); ++i)
        {
            if (static_cast<int>(PlayerStatus::Definitions[i].group) != m_statusGroup)
                continue;

            const int visible = row++ - m_statusScroll;
            if (visible >= 0 && visible < InventoryUi::Layout::VisibleRows &&
                hit(InventoryUi::Layout::DetailRow(visible)))
                m_selectedStat = static_cast<int>(i);
        }
    }

    int slot = 0;
    for (int grade = 9; grade >= 1; --grade)
        if (m_inventory.Count(grade))
        {
            if (hit(InventoryUi::Layout::Item(slot)))
                m_selectedStoneGrade = grade;
            ++slot;
        }

    return true;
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
    const Color gold = {.95f, .78f, .43f, 1};

    if (!m_inventoryOpen)
    {
        if (NearExchange() && !m_dialogueNpc && m_transportMenu < 0)
            m_renderer.Text(32 * u, 173 * u, L"F 마석 환전 · 초년 탐험가 수수료 면제", gold, 18 * u, 640 * u);
        return;
    }

    DrawInventoryStatus();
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
