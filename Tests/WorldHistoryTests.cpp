// Standalone regression source; game build and execution remain user-controlled.
#include "../SimpleGame/WorldHistory.h"
#include <cassert>
#include <limits>

int main()
{
    WorldHistory h;
    assert(h.Fame() == 0 && h.Events().empty());
    for (unsigned i = 0; i < 19; ++i) assert(h.MonsterDefeated(i));
    assert(!h.MonsterDefeated(0) && h.Kills() == 19 && h.Fame() == 0 && !h.ReportToGuild(1));
    assert(h.Events().empty());
    assert(h.MonsterDefeated(19) && h.Kills() == 20);
    assert(!h.ReportToGuild(std::numeric_limits<double>::quiet_NaN()));
    assert(h.Events().empty()); // Combat is not magically public knowledge.
    assert(h.ReportToGuild(10));
    assert(h.Events().back().kind == "player_achievement" && h.Events().back().playerRelated);
    assert(h.Fame() == 0);
    h.ApplyRumorReputation(20,0);
    assert(h.ReportedKills() == 20 && !h.ReportToGuild(11));
    h.BeginExpedition(); // Scene/geometry refresh must NOT call this, only new cave entry.
    assert(h.Fame() == 20 && h.MonsterDefeated(0));
    assert(h.Kills() == 21 && !h.ReportToGuild(12));
    assert(!h.ConfirmMisdeed(0, WorldHistory::Misdeed::Theft, L"피해자", 12));
    assert(!h.ConfirmMisdeed(1, WorldHistory::Misdeed::Theft, L"", 12));
    assert(h.ConfirmMisdeed(1, WorldHistory::Misdeed::Theft, L"피해자", 12));
    assert(h.Misdeeds() == 1 && h.Fame() == 20 && h.Infamy() == 0 && h.Events().back().kind == "player_misdeed");
    assert(!h.ConfirmMisdeed(1, WorldHistory::Misdeed::CivilianAssault, L"피해자", 13));

    WorldHistory world;
    using S = WorldHistory::ExpeditionStatus;
    assert(!world.ResolveExpedition(10, S::Missing, 0)); // No invented expedition.
    assert(world.RegisterExpedition(10, L"테스트 원정", 20));
    assert(!world.RegisterExpedition(10, L"중복 원정", 20) && world.Events().empty());
    assert(world.ResolveExpedition(10, S::Missing, 1));
    assert(!world.Events().back().playerRelated && world.Fame() == 0); // World news ignores player fame.
    assert(!world.ResolveExpedition(10, S::Missing, 2));
    assert(!world.ResolveExpedition(10, S::Away, 2));
    assert(world.ResolveExpedition(10, S::Returned, 3));
    const auto count = world.Events().size();
    assert(world.RegisterExpedition(11, L"무명 원정", 1));
    assert(world.ResolveExpedition(11, S::Missing, 4) && world.Events().size() == count);
    assert(!world.ChangeFactionInfluence(20, 50, 4));
    assert(world.RegisterFaction(20, L"테스트 세력", 50));
    assert(!world.ChangeFactionInfluence(20, -1, 5));
    assert(world.ChangeFactionInfluence(20, 60, 5) && world.Events().size() == count);
    assert(world.ChangeFactionInfluence(20, 70, 6));
    assert(world.Events().back().kind == "faction_change");
    for (int i = 0; i < 300; ++i) assert(world.ChangeFactionInfluence(20, i % 2 ? 20 : 80, 10 + i));
    assert(world.Events().size() == WorldHistory::EventLimit);
    assert(world.Events().back().id - world.Events().front().id + 1 == WorldHistory::EventLimit);
    WorldHistory unknown;
    assert(unknown.ConfirmMisdeed(1, WorldHistory::Misdeed::CivilianAssault, L"피해자", 1));
    assert(unknown.Fame() == 0 && unknown.Infamy() == 0 && unknown.Events().empty());
}
