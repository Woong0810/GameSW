#include "stdafx.h"
#include "SystemMessageLog.h"
#include <algorithm>
#include <utility>

void SystemMessageLog::Push(std::wstring text, SystemMessageKind kind)
{
    if (text.empty())
        return;

    if (text.size() > 220)
        text = text.substr(0, 219) + L"…";

    if (m_repeatWindow > 0 && !m_messages.empty() && m_messages.back().text == text && m_messages.back().kind == kind)
        return;
    if (m_messages.size() == Capacity)
        m_messages.pop_front();

    m_messages.push_back({std::move(text), kind});
    m_repeatWindow = .75f;
    if (m_offset)
        m_offset = (std::min)(m_offset + 1, m_messages.size() - VisibleRows);
}

void SystemMessageLog::Update(float seconds)
{
    m_repeatWindow = (std::max)(0.f, m_repeatWindow - (std::max)(0.f, seconds));
}

void SystemMessageLog::Scroll(int direction)
{
    const size_t maxOffset = m_messages.size() > VisibleRows ? m_messages.size() - VisibleRows : 0;
    m_offset = static_cast<size_t>((std::clamp)(static_cast<int>(m_offset) + direction, 0, static_cast<int>(maxOffset)));
}

size_t SystemMessageLog::FirstVisible() const
{
    return m_messages.size() > VisibleRows ? m_messages.size() - VisibleRows - m_offset : 0;
}

void SystemMessageLog::Clear()
{
    m_messages.clear();
    m_offset = 0;
    m_repeatWindow = 0;
}

const std::deque<SystemMessage> &SystemMessageLog::Messages() const
{
    return m_messages;
}
