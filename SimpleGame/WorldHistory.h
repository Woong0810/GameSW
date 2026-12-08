#pragma once
#include "CavePopulation.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>
namespace CitySave { struct Codec; }

// Authoritative results, not a random story generator. No fabricated baseline news.
// Lives for one running game, independently of streamed actors and scene rebuilds.
class WorldHistory
{
public:
    static constexpr unsigned FameThreshold = 20, KillMilestone = 20;
    static constexpr unsigned KnownFame = 8, KnownInfamy = 12;
    static constexpr size_t EventLimit = 128, EntityLimit = 64, IncidentLimit = 4096;
    static constexpr size_t GuildCaseLimit = 128, TestimonyLimit = 128;
    static constexpr unsigned GuildAssaultInfamy = 4;
    static constexpr double GuildReviewMinutes = 24.0 * 60.0;
    enum class ExpeditionStatus { Away, Missing, Returned, Destroyed };
    enum class Misdeed { Theft, CivilianAssault };
    enum class GuildFinding { Pending, Insufficient, Corroborated, Legacy };
    struct GuildCase
    {
        std::uint64_t report;
        std::wstring victim;
        bool victimSurvived;
        std::vector<std::uint64_t> witnesses; // The surviving victim, if any, is first.
        GuildFinding finding = GuildFinding::Pending;
        double verdictAt = -1.0;

        bool CanRequestReview() const { return finding == GuildFinding::Pending && verdictAt < 0; }
    };
    struct Event
    {
        std::uint64_t id = 0;
        double at = 0;
        std::string kind, origin;
        std::wstring text;
        bool playerRelated = false;
        std::uint64_t witness = 0;
        std::vector<std::uint64_t> sources;
    };
    struct Expedition
    {
        std::uint64_t id;
        std::wstring name;
        unsigned renown;
        ExpeditionStatus status;
    };
    struct Faction
    {
        std::uint64_t id;
        std::wstring name;
        int influence, announcedInfluence;
    };

    unsigned Fame() const { return m_fame; }
    unsigned Infamy() const { return m_infamy; }
    unsigned Kills() const { return m_kills; }
    unsigned Misdeeds() const { return m_misdeeds; }
    unsigned ReportedKills() const { return m_reportedKills; }
    const std::deque<Event> &Events() const { return m_events; }
    const std::deque<GuildCase> &GuildCases() const { return m_guildCases; }
    bool GuildWarrant() const { return m_guildWarrant; }

    void ApplyRumorReputation(unsigned fame, unsigned infamy)
    {
        m_fame = (std::min)(1000000u, m_fame + fame);
        m_infamy = (std::min)(1000000u, m_infamy + infamy);
    }

    void BeginExpedition() { m_expeditionVictims.clear(); }
    bool MonsterDefeated(std::uint32_t spawnId, std::uint32_t generation = 0)
    {
        // The producer calls only on the HP > 0 -> 0 player-caused transition.
        if (m_expeditionVictims.size() >= 65536 || !m_expeditionVictims.insert(CavePopulation::LifeKey(spawnId, generation)).second)
            return false;
        ++m_kills;
        return true;
    }

    bool ReportToGuild(double now, std::uint64_t clerk = 0)
    {
        if (!ValidTime(now) || m_kills < FameThreshold || m_kills / KillMilestone <= m_reportedKills / KillMilestone)
            return false;
        m_reportedKills = m_kills;
        Emit(now, "player_achievement", "guild_combat_report",
            L"바바리안이 미궁 몬스터 " + std::to_wstring(m_kills) + L"마리를 처치한 전과를 길드에 보고했대.", true,
            clerk ? std::vector<std::uint64_t>{clerk} : std::vector<std::uint64_t>{});
        return true;
    }

    // Called by confirmed crime resolution only, never by input/attack animation.
    // Incident IDs must be stable and unique for this run. Reject when dedup storage is full.
    bool ConfirmMisdeed(std::uint64_t incident, Misdeed deed, const std::wstring &victim, double now)
    {
        if (!incident || !ValidName(victim) || !ValidTime(now) ||
            (deed != Misdeed::Theft && deed != Misdeed::CivilianAssault) ||
            m_incidents.size() >= IncidentLimit || !m_incidents.insert(incident).second)
            return false;
        ++m_misdeeds;
        if (m_fame >= FameThreshold || m_infamy >= FameThreshold)
            Emit(now, "player_misdeed", "confirmed_crime",
                L"바바리안이 " + victim + (deed == Misdeed::Theft ? L"의 물건을 훔친 사건이 확인됐대." :
                    L"을 공격한 사건이 확인됐대."), true);
        return true;
    }

    bool ReportLabyrinthAssault(std::vector<std::uint64_t> sources, const std::wstring &victim,
                                const std::wstring &reporterName, bool victimSurvived, double now)
    {
        if (sources.empty() || sources.size() > TestimonyLimit || !ValidName(victim) ||
            !ValidName(reporterName) || !ValidTime(now)) return false;
        std::unordered_set<std::uint64_t> unique;
        for (const auto source : sources)
            if (!source || !unique.insert(source).second) return false;
        Emit(now, "player_misdeed", victimSurvived ? "labyrinth_victim" : "labyrinth_witness", victimSurvived
            ? victim + L"이 미궁에서 바바리안에게 먼저 공격당했다고 말했대."
            : reporterName + L"이 미궁에서 바바리안이 " + victim + L"에게 먼저 덤비는 걸 봤대.", true,
            sources);
        m_guildCases.push_back({m_sequence,victim,victimSurvived,std::move(sources)});
        if (m_guildCases.size() > GuildCaseLimit) m_guildCases.pop_front();
        return true;
    }

    bool StartGuildReview(size_t index, double now)
    {
        if (index >= m_guildCases.size() || !ValidTime(now)) return false;
        auto &entry = m_guildCases[index];
        if (!entry.CanRequestReview()) return false;
        entry.verdictAt = now + GuildReviewMinutes;
        return true;
    }

    bool ResolveGuildReview(size_t index, double now)
    {
        if (index >= m_guildCases.size() || !ValidTime(now)) return false;
        auto &entry = m_guildCases[index];
        if (entry.finding != GuildFinding::Pending || entry.verdictAt < 0 || now < entry.verdictAt)
            return false;
        entry.finding = entry.witnesses.size() >= 2 ? GuildFinding::Corroborated : GuildFinding::Insufficient;
        entry.verdictAt = -1.0;
        if (entry.finding == GuildFinding::Corroborated)
        {
            m_guildWarrant = true;
            ++m_misdeeds;
            ApplyRumorReputation(0,GuildAssaultInfamy);
        }
        return true;
    }

    bool RegisterExpedition(std::uint64_t id, const std::wstring &name, unsigned renown,
                            ExpeditionStatus status = ExpeditionStatus::Away)
    {
        if (!id || !ValidName(name) || !ValidStatus(status) || m_expeditions.size() >= EntityLimit ||
            std::any_of(m_expeditions.begin(), m_expeditions.end(), [id](const Expedition &e) { return e.id == id; }))
            return false;
        m_expeditions.push_back({id, name, renown, status});
        return true; // Initial registration never manufactures a past event.
    }
    bool ResolveExpedition(std::uint64_t id, ExpeditionStatus next, double now)
    {
        if (!ValidTime(now) || !ValidStatus(next)) return false;
        for (auto &e : m_expeditions)
            if (e.id == id)
            {
                const bool valid = (e.status == ExpeditionStatus::Away && next != ExpeditionStatus::Away) ||
                    (e.status == ExpeditionStatus::Missing &&
                        (next == ExpeditionStatus::Returned || next == ExpeditionStatus::Destroyed)) ||
                    (e.status == ExpeditionStatus::Returned && next == ExpeditionStatus::Away);
                if (!valid) return false;
                e.status = next;
                if (e.renown >= FameThreshold && next != ExpeditionStatus::Away)
                    Emit(now, "expedition_result", "expedition_status_change", e.name +
                        (next == ExpeditionStatus::Missing ? L" 탐험대의 실종이 확인됐대." :
                         next == ExpeditionStatus::Returned ? L" 탐험대가 귀환했대." : L" 탐험대의 전멸이 확인됐대."));
                return true;
            }
        return false;
    }

    bool RegisterFaction(std::uint64_t id, const std::wstring &name, int influence)
    {
        if (!id || !ValidName(name) || influence < 0 || influence > 100 || m_factions.size() >= EntityLimit ||
            std::any_of(m_factions.begin(), m_factions.end(), [id](const Faction &f) { return f.id == id; }))
            return false;
        m_factions.push_back({id, name, influence, influence});
        return true;
    }
    bool ChangeFactionInfluence(std::uint64_t id, int influence, double now)
    {
        if (!ValidTime(now) || influence < 0 || influence > 100) return false;
        for (auto &f : m_factions)
            if (f.id == id)
            {
                if (f.influence == influence) return false;
                f.influence = influence;
                // Coalesce minor updates, but keep the authoritative state current.
                if (std::abs(influence - f.announcedInfluence) >= 20)
                {
                    Emit(now, "faction_change", "faction_influence_change", f.name + L"의 영향력이 " +
                        std::to_wstring(f.announcedInfluence) + L"에서 " + std::to_wstring(influence) + L"로 바뀌었대.");
                    f.announcedInfluence = influence;
                }
                return true;
            }
        return false;
    }

private:
    friend struct CitySave::Codec;
    static bool ValidTime(double now) { return std::isfinite(now) && now >= 0; }
    static bool ValidName(const std::wstring &name) { return !name.empty() && name.size() <= 80; }
    static bool ValidStatus(ExpeditionStatus s)
    {
        return s == ExpeditionStatus::Away || s == ExpeditionStatus::Missing ||
            s == ExpeditionStatus::Returned || s == ExpeditionStatus::Destroyed;
    }
    void Emit(double now, std::string kind, std::string origin, std::wstring text,
              bool player = false, std::vector<std::uint64_t> sources = {})
    {
        const auto witness = sources.empty() ? 0 : sources.front();
        m_events.push_back({++m_sequence, now, std::move(kind), std::move(origin), std::move(text), player,
            witness, std::move(sources)});
        if (m_events.size() > EventLimit) m_events.pop_front();
    }
    unsigned m_fame = 0, m_infamy = 0, m_kills = 0, m_misdeeds = 0, m_reportedKills = 0;
    std::uint64_t m_sequence = 0;
    std::unordered_set<std::uint64_t> m_expeditionVictims;
    std::unordered_set<std::uint64_t> m_incidents;
    std::vector<Expedition> m_expeditions;
    std::vector<Faction> m_factions;
    std::deque<Event> m_events;
    std::deque<GuildCase> m_guildCases;
    bool m_guildWarrant = false;
};
