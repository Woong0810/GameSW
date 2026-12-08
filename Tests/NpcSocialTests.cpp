// Standalone regression source only; not executed by this change.
// Link NpcSimulation.cpp + NpcSocial.cpp (and normal project PCH settings if needed).
#include "../SimpleGame/NpcSocial.h"
#include "../SimpleGame/NpcNameData.h"
#include <cassert>
#include <set>

int main()
{
    NpcState a, b;
    a.actor = 20;
    a.race = NpcRace::Barbarian;
    NpcSimulation::AssignIdentity(a, 7, 3, 8);
    b = a;
    b.actor = 9999;
    NpcSimulation::AssignIdentity(b, 7, 3, 8);
    assert(a.identity == b.identity && a.name == b.name && !a.name.empty());
    NpcSimulation::AssignIdentity(b, 5, 3, 8);
    assert(a.identity != b.identity);
    NpcSimulation::AssignIdentity(b, 7, 4, 8);
    assert(a.identity != b.identity);
    for (int race = 0; race < 5; ++race)
        for (bool female : {false, true})
        {
            b.race = static_cast<NpcRace>(race);
            b.female = female;
            NpcSimulation::AssignIdentity(b, 7, 2, 6);
            assert(!b.name.empty());
        }
    // Creation-only world registry: reference eligibility, exhaustion, and revisits across district resets.
    NpcNameRegistry names;
    std::set<std::wstring> unique;
    unsigned referenceSlot = 0;
    for (const auto &reference : NpcNameData::References)
    {
        NpcState named;
        named.race = reference.race;
        named.female = reference.female;
        named.occupation = reference.occupation;
        named.tribe = reference.tribe;
        NpcSimulation::AssignIdentity(named, 7, 1, referenceSlot++, &names);
        assert(named.referenceName && named.name == reference.name);
        assert(unique.insert(named.name).second);
        auto reloaded = named;
        reloaded.actor = named.actor + 9000;
        reloaded.name.clear();
        NpcSimulation::AssignIdentity(reloaded, 7, 1, referenceSlot - 1, &names);
        assert(reloaded.name == named.name && reloaded.referenceName); // Same identity, different actor/load order.
    }
    for (unsigned district : {5u, 7u})
        for (unsigned group = 0; group < 8; ++group)
            for (unsigned slot = 0; slot < 160; ++slot)
            {
                NpcState named;
                named.race = group < 4 ? static_cast<NpcRace>(group) : NpcRace::Beastman;
                named.tribe = group < 4 ? BeastTribe::RedCat : static_cast<BeastTribe>(group - 4);
                named.female = slot % 2 != 0;
                named.occupation = NpcOccupation::Explorer;
                NpcSimulation::AssignIdentity(named, district, group + 3, slot, &names);
                assert(unique.insert(named.name).second && !named.name.empty());
                if (group == 6 || group == 7) assert(!named.referenceName); // No invented tribal attribution.
            }
    bool usedCompound = false;
    for (unsigned slot = 0; slot < 1100; ++slot)
    {
        NpcState smith;
        smith.race = NpcRace::Dwarf;
        smith.occupation = NpcOccupation::Blacksmith;
        NpcSimulation::AssignIdentity(smith, 5, 18, slot, &names);
        assert(unique.insert(smith.name).second && !smith.referenceName);
        usedCompound = usedCompound || smith.name.find(L'-') != std::wstring::npos;
    }
    assert(usedCompound && names.Size() == unique.size());
    NpcSocialLedger social;
    social.Reset();
    assert(social.Rumors().empty() && social.Events().empty());
    a = {};
    a.identity = 22;
    a.name = L"테스트 A";
    a.autonomous = true;
    social.Seed(a, 0);
    assert(!a.rumors[0].rumor); // No temporary stories or implicit startup knowledge.
    WorldHistory history;
    for (unsigned i = 0; i < WorldHistory::FameThreshold; ++i) history.MonsterDefeated(i);
    assert(history.ReportToGuild(0));
    assert(social.Publish(history.Events().back(), 0));
    assert(!social.Publish(history.Events().back(), 0));
    social.Seed(a, 0);
    assert(a.rumors[0].rumor && social.Current(a.rumors[0], 0));
    assert(!social.Current(a.rumors[0], NpcSocialLedger::MemorySeconds));
    NpcState second, third, fixed;
    second.identity = 24; second.autonomous = true;
    third.identity = 25; third.autonomous = true;
    fixed.identity = 26;
    social.Seed(fixed, 0);
    assert(!fixed.rumors[0].rumor);
    social.Seed(second, 0);
    social.Seed(third, 0);
    assert(second.rumors[0].rumor && !third.rumors[0].rumor); // Two initial recipients, then chats only.
    b = {};
    b.identity = 23;
    b.name = L"테스트 B";
    assert(social.Share(a, b, 7, 1, 1));
    assert(b.rumors[0].source == a.identity && b.rumors[0].hops == 1);
    assert(!social.Share(a, b, 7, 1, 2)); // No duplicate within valid memory.
    assert(!social.Share(a, a, 7, 1, 2));
    assert(social.Events().back().kind == "rumor_shared");
    social.ApplyReputation(history);
    assert(history.Fame() == 2 && history.Infamy() == 0);
    social.ApplyReputation(history);
    assert(history.Fame() == 2);
    NpcState chain = b;
    for (unsigned hop = 2; hop <= NpcSocialLedger::HopLimit; ++hop)
    {
        NpcState next;
        next.identity = 100 + hop;
        assert(social.Share(chain, next, 7, 1, hop));
        assert(next.rumors[0].hops == hop);
        chain = next;
    }
    NpcSocialLedger testimony;
    WorldHistory assault;
    NpcState witness = a, listener = second;
    witness.rumors = {};
    listener.rumors = {};
    NpcState victim = witness;
    victim.identity = 27;
    victim.name = L"피해자";
    assert(!assault.ReportLabyrinthAssault({}, victim.name, L"목격자", false, 1));
    assert(assault.ReportLabyrinthAssault({victim.identity,witness.identity},victim.name,victim.name,true,1));
    assert(assault.Fame() == 0 && assault.Infamy() == 0 && assault.Events().back().witness == victim.identity);
    assert(assault.Misdeeds() == 0 && assault.Events().back().origin == "labyrinth_victim");
    assert(testimony.Publish(assault.Events().back(), 1));
    testimony.Seed(listener, 1);
    assert(!listener.rumors[0].rumor);
    testimony.Seed(witness, 1);
    testimony.Seed(victim, 1);
    assert(witness.rumors[0].source == witness.identity && testimony.Rumors().back().source == victim.identity);
    assert(victim.rumors[0].hops == 0 && victim.rumors[0].source == victim.identity);
    assert(!testimony.Share(victim,witness,7,12,2)); // The witness already knows.
    assert(testimony.Share(witness, listener, 7, 12, 2));
    assert(testimony.PlayerStanding(listener,2) == -1);
    testimony.ApplyReputation(assault);
    assert(assault.Infamy() == 3 && assault.Fame() == 0);
    listener.rumors = {};
    assert(testimony.Share(victim,listener,7,12,3));
    testimony.ApplyReputation(assault);
    assert(assault.Infamy() == 3); // A second retelling to the same person does not score.
    assert(assault.ReportLabyrinthAssault({witness.identity},L"사망한 탐험가",witness.name,false,4));
    assert(assault.Events().back().origin == "labyrinth_witness");
    assert(assault.StartGuildReview(0, 4) && assault.StartGuildReview(1, 4));
    assert(!assault.StartGuildReview(0, 6) && !assault.ResolveGuildReview(0, 1443));
    assert(assault.ResolveGuildReview(1, 1444) && assault.Misdeeds() == 0);
    assert(assault.GuildCases()[1].finding == WorldHistory::GuildFinding::Insufficient);
    assert(assault.ResolveGuildReview(0, 1444) && assault.Misdeeds() == 1);
    assert(assault.GuildCases()[0].finding == WorldHistory::GuildFinding::Corroborated);
    assert(!assault.ResolveGuildReview(0, 1445) && assault.Infamy() == 3 + WorldHistory::GuildAssaultInfamy);
    assert(listener.rumors[0].hops == 1);
    NpcState beyond;
    beyond.identity = 200;
    assert(!social.Share(chain, beyond, 7, 1, 6));
    for (int i = 0; i < 300; ++i)
    {
        a.visiting = NpcWorkplace::Inn;
        social.Visit(a, 7, 1, 10 + i);
    }
    assert(social.Events().size() == NpcSocialLedger::EventLimit);
    assert(social.Events().back().sequence - social.Events().front().sequence + 1 == NpcSocialLedger::EventLimit);
    assert(social.Rumors().size() <= NpcSocialLedger::RumorLimit);
    assert(social.Rumors().size() == 1); // Hundreds of visits do not manufacture gossip.
    social.Reset();
    a.rumors = {};
    assert(social.Publish(history.Events().back(), 0));
    social.Seed(a, 0);
    for (unsigned i = 0; i < NpcSocialLedger::TransferLimit; ++i)
    {
        NpcState recipient;
        recipient.identity = 1000 + i;
        assert(social.Share(a, recipient, 7, 1, 1));
    }
    beyond.rumors = {};
    assert(!social.Share(a, beyond, 7, 1, 1));
    assert(social.Find(a.rumors[0].rumor)->transfers == NpcSocialLedger::TransferLimit);
    assert(!social.Share(a, beyond, 7, 1, NpcSocialLedger::MemorySeconds + 1));
    const auto firstRumor = a.rumors[0].rumor;
    for (unsigned i = 2; i < 40; ++i)
    {
        auto event = history.Events().back();
        event.id = i;
        assert(social.Publish(event, 1));
    }
    assert(social.Rumors().size() == NpcSocialLedger::RumorLimit);
    assert(!social.Find(firstRumor) && !social.Current(a.rumors[0], 1));
    assert(!social.Publish(history.Events().back(), 1)); // Even an evicted cause cannot replay.
    auto expired = history.Events().back(); expired.id = 100;
    assert(!social.Publish(expired, NpcSocialLedger::RumorSeconds));
    social.Reset();
    assert(social.Events().empty() && social.LastSequence() == 0);
}
