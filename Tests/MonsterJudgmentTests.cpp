#include "../SimpleGame/MonsterJudgment.h"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <vector>

int main()
{
    using namespace MonsterJudgment;
    const auto goblin = Profiles[0];
    assert(goblin.fleeThreshold == 68);
    assert(Profiles[2].fleeThreshold > Profiles[1].fleeThreshold && Profiles[2].fleeThreshold > Profiles[3].fleeThreshold);

    State injured;
    for (int i = 0; i < 100; ++i)
        Damage(injured, 25, 60);
    Evaluate(injured, goblin, 1, 60, 1, 0, 1, 1, true, 0, 0);
    assert(!EnterFlee(injured, goblin));

    State againstParty, againstOne;
    Evaluate(againstParty, goblin, 60, 60, 4, 2, 2, 4, true, 0, 0);
    Evaluate(againstOne, goblin, 60, 60, 4, 2, 2, 1, true, 0, 0);
    assert(EnterFlee(againstParty, goblin) && !EnterFlee(againstOne, goblin));

    State wounded;
    Damage(wounded, 40, 60);
    Evaluate(wounded, goblin, 20, 60, 4, 2, 2, 1, true, 0, 0);
    assert(EnterFlee(wounded, goblin));

    using Action = RetreatAction;
    assert(DecideRetreat(1.f,true,3.f,true,true,0)==Action::Withdraw);
    assert(DecideRetreat(1.5f,true,3.f,true,false,0)==Action::Counter);
    assert(DecideRetreat(2.5f,true,7.f,false,true,5.f)==Action::Counter);
    assert(DecideRetreat(2.5f,false,7.f,false,true,6.f)==Action::Regroup);
    assert(DecideRetreat(4.5f,true,7.f,false,false,3.f)==Action::Counter);
    assert(DecideRetreat(4.5f,false,12.f,false,false,3.f)==Action::Regroup);
    Evaluate(againstParty, goblin, 60, 60, 4, 2, 2, 0, false, 5, 18);
    assert(againstParty.fear==0);

    // Judgment-only microbenchmark: excludes world sensing, navigation and rendering.
    volatile float checksum = 0;
    for (int count : {1, 10, 50, 100, 1596})
    {
        std::vector<State> states(count);
        constexpr int rounds = 10000;
        const auto start = std::chrono::steady_clock::now();
        for (int round = 0; round < rounds; ++round)
            for (int i = 0; i < count; ++i)
            {
                Evaluate(states[i], goblin, 35, 60, 4, round % 4, 4 - round % 4, 3, true, .25f, 0);
                checksum += states[i].fear;
            }
        const double microseconds =
            std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / rounds;
        std::printf("judgment-only monsters=%d us/pass=%.3f\n", count, microseconds);
    }
    std::printf("Monster judgment assertions passed. checksum=%.0f\n", static_cast<double>(checksum));
}
