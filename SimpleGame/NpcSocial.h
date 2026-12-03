#pragma once
#include "NpcSimulation.h"
#include "WorldHistory.h"
#include <array>
#include <deque>
#include <string>
#include <vector>

struct NpcSocialEvent
{
    std::uint64_t sequence = 0, first = 0, second = 0, source = 0;
    double at = 0;
    int district = 0, parcel = 0;
    std::uint32_t rumor = 0;
    std::string kind;
    std::wstring text;
};

struct NpcRumor
{
    std::uint32_t id = 0;
    std::wstring text;
    std::string origin;
    std::uint64_t source = 0;
    double created = 0;
    unsigned transfers = 0;
    std::uint64_t cause = 0;
    std::string kind;
    std::vector<std::uint64_t> sources, initialIds, reputationRecipients;
};

class NpcSocialLedger
{
public:
    static constexpr size_t EventLimit = 256, RumorLimit = 16;
    static constexpr unsigned HopLimit = 4, TransferLimit = 128;
    static constexpr unsigned ReputationRecipients = 8;
    static constexpr double MemorySeconds = 600, RumorSeconds = 1800;
    void Reset();
    void Seed(NpcState &npc, double now, int district = 0, int parcel = 0, bool sourcesOnly = false);
    bool Publish(const WorldHistory::Event &event, double now);
    void Conversation(NpcState &a, NpcState &b, int district, int parcel, double now);
    void Visit(NpcState &npc, int district, int parcel, double now);
    bool Share(NpcState &from, NpcState &to, int district, int parcel, double now, bool playerNewsOnly = false);
    const NpcRumor *Find(std::uint32_t id) const;
    bool Current(const NpcRumorKnowledge &knowledge, double now) const;
    bool HasPlayerNewsToShare(const NpcState &npc, double now) const;
    int PlayerStanding(const NpcState &npc, double now) const;
    void ApplyReputation(WorldHistory &history);
    const std::deque<NpcSocialEvent> &Events() const { return m_events; }
    const std::vector<NpcRumor> &Rumors() const { return m_rumors; }
    std::uint64_t LastSequence() const { return m_sequence; }
private:
    void Remember(NpcState &npc, NpcRumorKnowledge knowledge);
    void Record(std::string kind, const NpcState &a, const NpcState *b, int district, int parcel,
                double now, std::wstring text, std::uint32_t rumor = 0, std::uint64_t source = 0);
    std::deque<NpcSocialEvent> m_events;
    std::vector<NpcRumor> m_rumors;
    std::uint64_t m_sequence = 0;
    std::uint32_t m_nextRumor = 0;
    std::uint64_t m_lastCause = 0;
    unsigned m_pendingFame = 0, m_pendingInfamy = 0;
};
