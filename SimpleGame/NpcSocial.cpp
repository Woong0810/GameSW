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
    m_pendingFame = m_pendingInfamy = 0;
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
    rumor.sources = event.sources;
    if (!rumor.sources.empty()) rumor.source = rumor.sources.front();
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
        {
            if (knowledge.hops == 0) known = knowledge;
            return;
        }
        if (!known.rumor || (slot->rumor && known.learned < slot->learned))
            slot = &known;
    }
    *slot = knowledge;
}

void NpcSocialLedger::Seed(NpcState &npc, double now, int district, int parcel, bool sourcesOnly)
{
    if (!npc.identity)
        return;
    for (auto &rumor : m_rumors)
    {
        const bool firsthand = std::find(rumor.sources.begin(),rumor.sources.end(),npc.identity) != rumor.sources.end();
        if ((!firsthand && (sourcesOnly || !rumor.sources.empty() || !npc.autonomous || rumor.initialIds.size() >= 2)) ||
            now < rumor.created || now - rumor.created >= RumorSeconds)
            continue;
        const bool seeded = std::find(rumor.initialIds.begin(),rumor.initialIds.end(),npc.identity) != rumor.initialIds.end();
        if (seeded)
        {
            if (!firsthand || std::any_of(npc.rumors.begin(),npc.rumors.end(),[&](const auto &k) {
                return k.rumor == rumor.id && Current(k,now);
            }) || std::all_of(npc.rumors.begin(),npc.rumors.end(),[&](const auto &k) { return Current(k,now); }))
                continue;
        }
        if (!firsthand && std::any_of(npc.rumors.begin(), npc.rumors.end(),
                                      [&](const NpcRumorKnowledge &k) { return k.rumor == rumor.id; }))
            continue;
        if (!seeded) rumor.initialIds.push_back(npc.identity);
        if (!rumor.source) rumor.source = npc.identity;
        Remember(npc, {rumor.id, npc.identity, now, 0});
        Record("rumor_received", npc, nullptr, district, parcel, now, npc.name +
            (firsthand ? L": 사건의 직접 출처 · " : L": 사건 소식을 처음 접함 · ") +
            rumor.text, rumor.id, npc.identity);
        break; // At most one notice per checked NPC, not instant knowledge for the crowd.
    }
}

bool NpcSocialLedger::HasPlayerNewsToShare(const NpcState &npc, double now) const
{
    for (const auto &known : npc.rumors)
        if (known.rumor && known.hops < HopLimit && Current(known,now))
        {
            const auto *rumor = Find(known.rumor);
            if (rumor->transfers < TransferLimit &&
                (rumor->kind == "player_achievement" || rumor->kind == "player_misdeed")) return true;
        }
    return false;
}

int NpcSocialLedger::PlayerStanding(const NpcState &npc, double now) const
{
    int standing = 0;
    for (const auto &known : npc.rumors)
        if (known.rumor && Current(known,now))
        {
            const auto *rumor = Find(known.rumor);
            if (rumor->kind == "player_misdeed") return -1;
            if (rumor->kind == "player_achievement") standing = 1;
        }
    return standing;
}

void NpcSocialLedger::ApplyReputation(WorldHistory &history)
{
    history.ApplyRumorReputation(std::exchange(m_pendingFame,0),std::exchange(m_pendingInfamy,0));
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

bool NpcSocialLedger::Share(NpcState &from, NpcState &to, int district, int parcel, double now, bool playerNewsOnly)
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
            if (rumor.id == known.rumor && rumor.transfers < TransferLimit &&
                (!playerNewsOnly || rumor.kind == "player_achievement" || rumor.kind == "player_misdeed") &&
                std::find(rumor.sources.begin(),rumor.sources.end(),to.identity) == rumor.sources.end())
            {
                ++rumor.transfers;
                if ((rumor.kind == "player_achievement" || rumor.kind == "player_misdeed") &&
                    rumor.reputationRecipients.size() < ReputationRecipients &&
                    std::find(rumor.initialIds.begin(),rumor.initialIds.end(),to.identity) == rumor.initialIds.end() &&
                    std::find(rumor.reputationRecipients.begin(),rumor.reputationRecipients.end(),to.identity) ==
                        rumor.reputationRecipients.end())
                {
                    rumor.reputationRecipients.push_back(to.identity);
                    if (rumor.kind == "player_misdeed") m_pendingInfamy += 3;
                    else m_pendingFame += 2;
                }
                Remember(to, {rumor.id, from.identity, now, known.hops + 1});
                from.socialSpeech = rumor.text;
                if (known.hops == 0 && rumor.origin == "labyrinth_victim" && from.identity == rumor.source)
                    from.socialSpeech = NpcUsesPoliteSpeech(from) ? L"미궁에서 그 바바리안이 저한테 먼저 덤볐어요."
                        : from.race == NpcRace::Barbarian ? L"그 바바리안이 미궁에서 나한테 먼저 덤볐어."
                        : L"그 바바리안이 미궁에서 내게 먼저 덤볐네.";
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
