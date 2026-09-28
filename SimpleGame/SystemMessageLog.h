#pragma once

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
    float age = 0;
};

class SystemMessageLog
{
public:
    static constexpr float Lifetime = 12.f;
    void Push(std::wstring text, SystemMessageKind kind = SystemMessageKind::Info);
    void Update(float seconds);
    void Clear();
    const std::deque<SystemMessage> &Messages() const;

private:
    std::deque<SystemMessage> m_messages;
};
