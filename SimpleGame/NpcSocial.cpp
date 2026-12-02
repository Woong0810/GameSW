#include "stdafx.h"
#include "NpcSocial.h"
#include <algorithm>
#include <cmath>
#include <utility>

void NpcSocialLedger::Reset()
{
    m_sequence = 0;
    m_nextRumor = 0;
    m_lastCause = 0;
    m_events.clear();
    m_rumors.clear();
}

bool NpcSocialLedger::Publish(const WorldHistory::Event &event, double now)
{
    if (event.id <= m_lastCause || event.text.empty() || !std::isfinite(now) || !std::isfinite(event.at) ||
        event.at < 0 || now < event.at || now - event.at >= RumorSeconds ||
        std::any_of(m_rumors.begin(), m_rumors.end(), [&](const NpcRumor &r) { return r.cause == event.id; }))
        return false;
    if (m_rumors.size() == RumorLimit) m_rumors.erase(m_rumors.begin());
    NpcRumor rumor;
    rumor.id = ++m_nextRumor; // Never reuse an evicted ID while NPCs still remember it.
    rumor.text = event.text;
    rumor.origin = event.origin;
    rumor.witness = event.witness;
    rumor.created = event.at;
    rumor.cause = event.id;
    rumor.kind = event.kind;
    m_rumors.push_back(std::move(rumor));
    m_lastCause = event.id;
    return true;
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
    return rumor && now >= rumor->created && now >= knowledge.learned && now - knowledge.learned < MemorySeconds &&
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

void NpcSocialLedger::Seed(NpcState &npc, double now, int district, int parcel)
{
    if (!npc.identity || !npc.autonomous)
        return;
    for (auto &rumor : m_rumors)
    {
        if (rumor.initialRecipients >= (rumor.witness ? 1u : 2u) ||
            (rumor.witness && rumor.witness != npc.identity) ||
            now < rumor.created || now - rumor.created >= RumorSeconds)
            continue;
        if (std::find(rumor.initialIds.begin(), rumor.initialIds.end(), npc.identity) != rumor.initialIds.end())
            continue;
        if (std::any_of(npc.rumors.begin(), npc.rumors.end(), [&](const NpcRumorKnowledge &k) { return k.rumor == rumor.id; }))
            continue;
        rumor.initialIds[rumor.initialRecipients++] = npc.identity;
        if (!rumor.source) rumor.source = npc.identity;
        Remember(npc, {rumor.id, npc.identity, now, 0});
        Record("rumor_received", npc, nullptr, district, parcel, now, npc.name +
            (rumor.witness ? L": 미궁에서 겪은 일의 증언 · " : L": 사건 소식을 처음 접함 · ") +
            rumor.text, rumor.id, npc.identity);
        break; // At most one notice per checked NPC, not instant knowledge for the crowd.
    }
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
                to.socialSpeech = to.race == NpcRace::Barbarian ? L"그런 일이 있었다고? 잘 들었다!" :
                    NpcUsesPoliteSpeech(to) ? L"그랬어요? 알려 주셔서 고마워요." :
                    L"그런 일이 있었군. 알려 줘서 고맙네.";
                Record("rumor_shared", from, &to, district, parcel, now,
                    from.name + L" → " + to.name + L": " + rumor.text, rumor.id, known.source);
                return true;
            }
    }
    return false;
}

void NpcSocialLedger::Conversation(NpcState &a, NpcState &b, int district, int parcel, double now)
{
    const char *kind = NpcConversationKind(a);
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
}
