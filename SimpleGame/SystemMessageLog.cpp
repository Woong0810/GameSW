#include "stdafx.h"
#include "SystemMessageLog.h"
#include <algorithm>
#include <utility>

void SystemMessageLog::Push(std::wstring text, SystemMessageKind kind)
{
    if (text.empty())
        return;

    if (!m_messages.empty() && m_messages.back().text == text && m_messages.back().age < .75f)
        return; // Repeated input must not flood the screen.

    if (text.size() > 220)
        text = text.substr(0, 219) + L"…";

    if (m_messages.size() == 5)
        m_messages.pop_front();

    m_messages.push_back({std::move(text), kind, 0});
}

void SystemMessageLog::Update(float seconds)
{
    for (auto &message : m_messages)
        message.age += (std::max)(0.f, seconds);

    while (!m_messages.empty() && m_messages.front().age >= Lifetime)
        m_messages.pop_front();
}

void SystemMessageLog::Clear()
{
    m_messages.clear();
}

const std::deque<SystemMessage> &SystemMessageLog::Messages() const
{
    return m_messages;
}
