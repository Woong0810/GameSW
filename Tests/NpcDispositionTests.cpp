// Standalone regression source: link NpcSimulation.cpp; game build remains user-controlled.
#include "../SimpleGame/NpcSimulation.h"
#include <cassert>
#include <cstring>
#include <string>

int main()
{
    static_assert(static_cast<size_t>(NpcPersonality::Count) == 12, "Review personality policy");
    static_assert(static_cast<size_t>(NpcInterest::Count) == 16, "Review interest policy");
    const auto raceAllows = [](NpcRace race, NpcPersonality p) {
        if (race == NpcRace::Barbarian)
            return p == NpcPersonality::Bold || p == NpcPersonality::Loyal || p == NpcPersonality::Proud;
        if (race == NpcRace::Dwarf)
            return p == NpcPersonality::Bold || p == NpcPersonality::Loyal || p == NpcPersonality::Practical ||
                p == NpcPersonality::Ambitious || p == NpcPersonality::Meticulous || p == NpcPersonality::Proud;
        return true;
    };
    // All profession combinations, including normally forbidden jobs: no job bonus can resurrect an excluded trait.
    for (NpcRace race : {NpcRace::Human, NpcRace::Barbarian, NpcRace::Dwarf, NpcRace::Elf, NpcRace::Beastman})
        for (int job = -1; job < static_cast<int>(NpcOccupation::Count); ++job)
            for (unsigned p = 0; p < static_cast<unsigned>(NpcPersonality::Count); ++p)
            {
                NpcState sample;
                sample.race = race; sample.occupation = static_cast<NpcOccupation>(job);
                const auto personality = static_cast<NpcPersonality>(p);
                assert((NpcSimulation::PersonalityWeight(sample, personality) > 0) == raceAllows(race, personality));
            }
    NpcState boldBarbarian, loyalBarbarian;
    boldBarbarian.race = loyalBarbarian.race = NpcRace::Barbarian;
    boldBarbarian.occupation = loyalBarbarian.occupation = NpcOccupation::Explorer;
    boldBarbarian.personality = NpcPersonality::Bold;
    loyalBarbarian.personality = NpcPersonality::Loyal;
    assert(NpcSimulation::InterestWeight(boldBarbarian, NpcInterest::Food) >
           NpcSimulation::InterestWeight(loyalBarbarian, NpcInterest::Food));
    assert(NpcSimulation::InterestWeight(loyalBarbarian, NpcInterest::Fellowship) > 0);
    assert(NpcSimulation::InterestAllowed(boldBarbarian, NpcInterest::Tradition));
    const auto userInterestPool = [](NpcRace race, NpcInterest i) {
        const bool expedition = i == NpcInterest::Equipment || i == NpcInterest::Supplies ||
            i == NpcInterest::Fellowship || i == NpcInterest::Training || i == NpcInterest::Materials || i == NpcInterest::Exploration;
        const bool everyday = i == NpcInterest::Shopping || i == NpcInterest::Food || i == NpcInterest::Leisure ||
            i == NpcInterest::Earnings || i == NpcInterest::Trade;
        switch (race)
        {
        case NpcRace::Barbarian:
            return i == NpcInterest::Equipment || i == NpcInterest::Fellowship || i == NpcInterest::Training ||
                i == NpcInterest::Food || i == NpcInterest::Tradition;
        case NpcRace::Dwarf:
            return expedition || i == NpcInterest::Tradition || i == NpcInterest::Earnings || i == NpcInterest::Trade;
        case NpcRace::Human: return everyday || expedition || i == NpcInterest::Faith || i == NpcInterest::Arcane;
        case NpcRace::Elf: return everyday || expedition || i == NpcInterest::Spirits;
        case NpcRace::Beastman: return everyday || expedition || i == NpcInterest::SoulBeasts;
        }
        return false;
    };
    // Full race/profession/personality matrix: a large job bonus never bypasses either hard filter.
    for (NpcRace race : {NpcRace::Human, NpcRace::Barbarian, NpcRace::Dwarf, NpcRace::Elf, NpcRace::Beastman})
        for (int job = -1; job < static_cast<int>(NpcOccupation::Count); ++job)
            for (unsigned p = 0; p < static_cast<unsigned>(NpcPersonality::Count); ++p)
            {
                NpcState sample;
                sample.race = race; sample.occupation = static_cast<NpcOccupation>(job);
                sample.personality = static_cast<NpcPersonality>(p); sample.training = NpcTraining::Arcane;
                unsigned total = 0;
                for (unsigned i = 0; i < static_cast<unsigned>(NpcInterest::Count); ++i)
                {
                    const auto interest = static_cast<NpcInterest>(i);
                    const bool allowed = userInterestPool(race, interest) &&
                        (interest != NpcInterest::Arcane || sample.occupation == NpcOccupation::Mage) &&
                        ((interest != NpcInterest::Training && interest != NpcInterest::Exploration) ||
                            sample.occupation == NpcOccupation::Explorer);
                    assert(NpcSimulation::InterestAllowed(sample, interest) == allowed);
                    const auto affinity = NpcSimulation::InterestAffinity(sample.personality, interest);
                    const auto weight = NpcSimulation::InterestWeight(sample, interest);
                    assert((weight > 0) == (allowed && affinity > 0));
                    total += weight;
                }
                if (raceAllows(race, sample.personality)) assert(total > 0);
            }
    for (NpcRace race : {NpcRace::Human, NpcRace::Barbarian, NpcRace::Dwarf, NpcRace::Elf, NpcRace::Beastman})
        for (int job = -1; job < static_cast<int>(NpcOccupation::Count); ++job)
        {
            const auto occupation = static_cast<NpcOccupation>(job);
            if (occupation == NpcOccupation::None ? race == NpcRace::Barbarian : !NpcOccupationAllowed(race, occupation)) continue;
            NpcState npc;
            npc.race = race; npc.occupation = occupation;
            npc.training = NpcTraining::Arcane; // A marker must not bypass the profession restriction.
            for (unsigned seed = 0; seed < 512; ++seed)
            {
                auto same = npc;
                same.personality = NpcPersonality::Count; // Old/default state must not affect new interest selection.
                NpcSimulation::ConfigureStreetLife(npc, seed);
                NpcSimulation::ConfigureStreetLife(same, seed);
                assert(npc.interest == same.interest && npc.personality == same.personality && npc.random == same.random);
                assert(NpcSimulation::InterestWeight(npc, npc.interest) > 0);
                assert(NpcSimulation::InterestAllowed(npc, npc.interest));
                assert(NpcSimulation::InterestAffinity(npc.personality, npc.interest) > 0);
                assert(NpcSimulation::PersonalityWeight(npc, npc.personality) > 0);
                assert(raceAllows(race, npc.personality));
                assert(npc.autonomous == !NpcOccupationIsStationary(occupation));
                assert(npc.interest != NpcInterest::Arcane || (race == NpcRace::Human && occupation == NpcOccupation::Mage));
                assert(npc.interest != NpcInterest::Faith || race == NpcRace::Human);
                assert(npc.interest != NpcInterest::Spirits || race == NpcRace::Elf);
                assert(npc.interest != NpcInterest::SoulBeasts || race == NpcRace::Beastman);
                assert(NpcSimulation::CanVisit(npc, NpcWorkplace::MageTower) == (race == NpcRace::Human && occupation == NpcOccupation::Mage));
                assert(NpcSimulation::CanVisit(npc, NpcWorkplace::Temple) == (race == NpcRace::Human));
            }
        }
    NpcState human, barbarian, dwarf, elf, beast, mage, alchemist, smith, priest;
    human.race = NpcRace::Human; human.occupation = NpcOccupation::Explorer;
    barbarian = dwarf = elf = beast = human;
    barbarian.race = NpcRace::Barbarian; dwarf.race = NpcRace::Dwarf;
    elf.race = NpcRace::Elf; beast.race = NpcRace::Beastman;
    mage = alchemist = smith = priest = human;
    mage.occupation = NpcOccupation::Mage; alchemist.occupation = NpcOccupation::Alchemist;
    smith.race = NpcRace::Dwarf; smith.occupation = NpcOccupation::Blacksmith;
    priest.occupation = NpcOccupation::Priest;
    assert(NpcSimulation::PersonalityWeight(barbarian, NpcPersonality::Bold) > NpcSimulation::PersonalityWeight(human, NpcPersonality::Bold));
    assert(NpcSimulation::InterestWeight(barbarian, NpcInterest::Tradition) > 0);
    assert(NpcSimulation::InterestWeight(dwarf, NpcInterest::Materials) > NpcSimulation::InterestWeight(human, NpcInterest::Materials));
    assert(NpcSimulation::InterestWeight(mage, NpcInterest::Arcane) > NpcSimulation::InterestWeight(mage, NpcInterest::Food));
    assert(NpcSimulation::InterestWeight(alchemist, NpcInterest::Arcane) == 0);
    assert(NpcSimulation::InterestWeight(alchemist, NpcInterest::Materials) > NpcSimulation::InterestWeight(human, NpcInterest::Materials));
    assert(NpcSimulation::InterestWeight(smith, NpcInterest::Equipment) > NpcSimulation::InterestWeight(dwarf, NpcInterest::Equipment));
    assert(NpcSimulation::InterestWeight(priest, NpcInterest::Faith) > NpcSimulation::InterestWeight(human, NpcInterest::Faith));
    // Restrictions apply again at routing time, even with an invalid/old manually assigned interest.
    barbarian.interest = NpcInterest::Faith;
    assert(NpcSimulation::VisitWeight(barbarian, NpcWorkplace::Temple) == 0);
    barbarian.interest = NpcInterest::Arcane;
    assert(NpcSimulation::VisitWeight(barbarian, NpcWorkplace::MageTower) == 0);
    assert(NpcSimulation::VisitWeight(mage, NpcWorkplace::MageTower) > 0);
    assert(!NpcSimulation::CanVisit(human, NpcWorkplace::Count));
    assert(!NpcSimulation::InterestWeight(human, NpcInterest::Count));
    assert(!NpcSimulation::PersonalityWeight(human, NpcPersonality::Count));
    human.personality = NpcPersonality::Bold; human.interest = NpcInterest::Shopping;
    assert(NpcSimulation::InterestAllowed(human, NpcInterest::Shopping));
    assert(NpcSimulation::InterestWeight(human, NpcInterest::Shopping) == 0);
    const auto excludedVisit = NpcSimulation::VisitWeight(human, NpcWorkplace::Shop);
    human.interest = NpcInterest::Count;
    assert(NpcSimulation::VisitWeight(human, NpcWorkplace::Shop) == excludedVisit);
    assert(!NpcSimulation::InterestAffinity(NpcPersonality::Count, NpcInterest::Food));
    for (auto interest : {NpcInterest::Shopping, NpcInterest::Earnings, NpcInterest::Leisure, NpcInterest::Trade})
        assert(!NpcSimulation::InterestAffinity(NpcPersonality::Bold, interest));
    NpcState paladin = human;
    paladin.occupation = NpcOccupation::Paladin;
    assert(!NpcSimulation::InterestAllowed(paladin, NpcInterest::Training));
    assert(!NpcSimulation::InterestAllowed(paladin, NpcInterest::Exploration));
    assert(!NpcSimulation::InterestAllowed(human, NpcInterest::Count));
    NpcState invalidRace;
    invalidRace.race = static_cast<NpcRace>(-1);
    NpcSimulation::ConfigureStreetLife(invalidRace, 123);
    assert(invalidRace.interest == NpcInterest::Count); // No forbidden Shopping fallback on an empty pool.
    std::vector<NpcNavNode> graph = {{{0,0,0},{3}},{{1,0,0},{3}},{{2,0,0},{3}},{{3,0,0},{0,1,2}}};
    const std::vector<NpcVisitPoint> forbidden = {{1,NpcWorkplace::Temple},{2,NpcWorkplace::MageTower}};
    barbarian.node=0; barbarian.position=graph[0].position;
    barbarian.previousGoal=graph.size();
    for (unsigned seed=0; seed<512; ++seed)
    {
        NpcSimulation::ConfigureStreetLife(barbarian,seed);
        assert(NpcSimulation::ChooseStreetGoal(barbarian,graph,{},forbidden)==graph.size());
        assert(NpcSimulation::ChooseStreetGoal(barbarian,graph,{3},forbidden)==3);
    }
    // Each trait has measurable policy rather than being just a different name.
    for (unsigned i=0; i<static_cast<unsigned>(NpcPersonality::Count); ++i)
    {
        human.personality=static_cast<NpcPersonality>(i); human.visiting=NpcWorkplace::Shop;
        assert(NpcSimulation::SocialChance(human)>0 && NpcSimulation::SocialChance(human)<=100);
        assert(NpcSimulation::SocialCooldown(human)>0 && NpcSimulation::VisitDuration(human)>0);
        assert(std::wstring(NpcPersonalityName(human.personality))!=L"미설정");
    }
    // Specialized lines belong to their qualified speaker, even when the initiator is the listener.
    for (NpcState lead : {mage, priest, elf, beast, barbarian})
    {
        lead.interest = lead.occupation==NpcOccupation::Mage ? NpcInterest::Arcane :
            lead.occupation==NpcOccupation::Priest ? NpcInterest::Faith :
            lead.race==NpcRace::Elf ? NpcInterest::Spirits :
            lead.race==NpcRace::Beastman ? NpcInterest::SoulBeasts : NpcInterest::Fellowship;
        // Use a moving priest-shaped test speaker to exercise topic ownership, not staff AI.
        if (lead.occupation==NpcOccupation::Priest) lead.occupation=NpcOccupation::None;
        for (unsigned seed=1; seed<=64; ++seed)
        {
            NpcState a=human,b=lead;
            a.actor=1;b.actor=2;a.position={0,0,0};b.position={1.2f,0,0};
            a.autonomous=b.autonomous=true;a.activity=b.activity=NpcActivity::Rest;
            a.socialAfter=b.socialAfter=0;a.random=seed;
            a.interest=NpcInterest::Food;
            assert(NpcSimulation::BeginChat(a,b));
            assert((a.socialTopic^1u)==b.socialTopic);
            for (const auto &n : {a,b})
            {
                if (n.socialTopic==20) assert(n.occupation==NpcOccupation::Mage);
                if (n.socialTopic==18) assert(n.race==NpcRace::Human);
                if (n.socialTopic==24) assert(n.race==NpcRace::Elf);
                if (n.socialTopic==26) assert(n.race==NpcRace::Beastman);
            }
            assert(std::strcmp(NpcConversationKind(a),NpcConversationKind(b))==0);
            a.passingChat=true;
            assert(std::strcmp(NpcConversationKind(a),"greeting")==0);
        }
    }
}
