#pragma once

#include <cstddef>
#include <deque>
#include <string>

enum class SystemMessageKind
{
    Info,
    Gain,
    Loss,
    Status
};

struct SystemMessage
{
    std::wstring text;
    SystemMessageKind kind;
};

class SystemMessageLog
{
public:
    static constexpr size_t Capacity = 64, VisibleRows = 5;
    void Push(std::wstring text, SystemMessageKind kind = SystemMessageKind::Info);
    void Update(float seconds);
    void Scroll(int direction);
    size_t FirstVisible() const;
    void Clear();
    const std::deque<SystemMessage> &Messages() const;

private:
    std::deque<SystemMessage> m_messages;
    size_t m_offset = 0;
    float m_repeatWindow = 0;
};
