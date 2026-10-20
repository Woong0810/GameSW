#include "stdafx.h"
#include "NpcSocial.h"
#include <algorithm>
#include <utility>

void NpcSocialLedger::Reset()
{
    m_sequence = 0;
    m_events.clear();
    m_rumors = {
        {1, L"오래된 미궁 지도에는 지금과 다른 통로가 그려져 있다는 이야기야.", "game_fiction_unverified"},
        {2, L"마탑의 누군가 사라진 마법 기록을 찾고 있다는 소문이 있어.", "game_fiction_unverified"},
        {3, L"신전에 오래전 탐험대의 귀환을 기다리는 사람이 있다는 이야기야.", "game_fiction_unverified"}};
}

const NpcRumor *NpcSocialLedger::Find(std::uint32_t id) const
{
    for (const auto &rumor : m_rumors)
        if (rumor.id == id)
            return &rumor;
    return nullptr;
}

bool NpcSocialLedger::Current(const NpcRumorKnowledge &knowledge, double now) const
{
    const auto *rumor = Find(knowledge.rumor);
    return rumor && now >= knowledge.learned && now - knowledge.learned < MemorySeconds &&
           now - rumor->created < RumorSeconds;
}

void NpcSocialLedger::Remember(NpcState &npc, NpcRumorKnowledge knowledge)
{
    auto *slot = &npc.rumors[0];
    for (auto &known : npc.rumors)
    {
        if (known.rumor == knowledge.rumor)
            return;
        if (!known.rumor)
        {
            slot = &known;
            break;
        }
        if (known.learned < slot->learned)
            slot = &known;
    }
    *slot = knowledge;
}

void NpcSocialLedger::Seed(NpcState &npc, double now)
{
    if (npc.identity % 11 != 0 || !npc.autonomous)
        return;
    const auto id = static_cast<std::uint32_t>(1 + npc.identity % 3);
    const auto *rumor = Find(id);
    if (rumor && now - rumor->created < RumorSeconds)
        Remember(npc, {id, npc.identity, now, 0});
}

void NpcSocialLedger::Record(std::string kind, const NpcState &a, const NpcState *b,
                            int district, int parcel, double now, std::wstring text,
                            std::uint32_t rumor, std::uint64_t source)
{
    m_events.push_back({++m_sequence, a.identity, b ? b->identity : 0, source,
                        now, district, parcel, rumor, std::move(kind), std::move(text)});
    if (m_events.size() > EventLimit)
        m_events.pop_front();
}

bool NpcSocialLedger::Share(NpcState &from, NpcState &to, int district, int parcel, double now)
{
    if (!from.identity || !to.identity || from.identity == to.identity)
        return false;
    for (const auto &known : from.rumors)
    {
        if (!Current(known, now) || known.hops >= HopLimit)
            continue;
        bool already = false;
        for (auto &memory : to.rumors)
        {
            if (!Current(memory, now))
                memory = {};
            already |= memory.rumor == known.rumor;
        }
        if (already)
            continue;
        for (auto &rumor : m_rumors)
            if (rumor.id == known.rumor && rumor.transfers < TransferLimit)
            {
                ++rumor.transfers;
                Remember(to, {rumor.id, from.identity, now, known.hops + 1});
                from.socialSpeech = rumor.text;
                to.socialSpeech = rumor.origin == "observed_event" ? L"그곳에 들렀다는 말이군." :
                    L"그런 이야기가 있었군. 아직 확인된 건 아니겠지?";
                Record("rumor_shared", from, &to, district, parcel, now,
                    from.name + L" → " + to.name + L": " + rumor.text, rumor.id, known.source);
                return true;
            }
    }
    return false;
}

void NpcSocialLedger::Conversation(NpcState &a, NpcState &b, int district, int parcel, double now)
{
    const char *kind = a.passingChat ? "greeting" : a.socialTopic == 2 ? "expedition_talk" :
                       a.socialTopic == 4 ? "food_talk" : "small_talk";
    Record(kind, a, &b, district, parcel, now,
           a.name + L" ↔ " + b.name + L": " + NpcSocialLine(a));
    if (!Share(a, b, district, parcel, now))
        Share(b, a, district, parcel, now); // One transfer per meeting, no additional proximity search.
}

void NpcSocialLedger::Visit(NpcState &npc, int district, int parcel, double now)
{
    if (npc.visiting == NpcWorkplace::PublicSpace)
        return;
    Record("facility_visit", npc, nullptr, district, parcel, now,
           npc.name + L": " + NpcVisitName(npc.visiting));
    if (m_rumors.size() < RumorLimit && npc.identity % 13 == 0)
    {
        const auto id = static_cast<std::uint32_t>(m_rumors.size() + 1);
        m_rumors.push_back({id, npc.name + L"가 " + NpcVisitName(npc.visiting) + L" 중인 모습을 봤다는 이야기야.",
                            "observed_event", npc.identity, now});
        Remember(npc, {id, npc.identity, now, 0});
    }
}
