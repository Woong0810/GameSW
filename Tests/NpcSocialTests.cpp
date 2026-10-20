// Standalone regression source only; not executed by this change.
// Link NpcSimulation.cpp + NpcSocial.cpp (and normal project PCH settings if needed).
#include "../SimpleGame/NpcSocial.h"
#include <cassert>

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
    NpcState chain = b;
    for (unsigned hop = 2; hop <= NpcSocialLedger::HopLimit; ++hop)
    {
        NpcState next;
        next.identity = 100 + hop;
        assert(social.Share(chain, next, 7, 1, hop));
        assert(next.rumors[0].hops == hop);
        chain = next;
    }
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
