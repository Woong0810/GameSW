#include "../SimpleGame/MonsterJudgment.h"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <vector>

int main()
{
    using namespace MonsterJudgment;
    const auto goblin = Profiles[0];
    assert(goblin.fleeThreshold == 75);
    assert(Profiles[1].fleeThreshold == 92 && Profiles[3].fleeThreshold == 92);
    assert(Profiles[2].fleeThreshold == 99);

    State injured;
    for (int i = 0; i < 100; ++i)
        Damage(injured, 25, 60);
    Evaluate(injured, goblin, 1, 60, 1, 0, 1, true, 0);
    assert(injured.fear < 24 && !EnterFlee(injured, goblin));

    State survivor;
    Evaluate(survivor, goblin, 60, 60, 4, 1, 3, true, 0);
    assert(!EnterFlee(survivor, goblin));
    Evaluate(survivor, goblin, 60, 60, 4, 2, 2, true, 0);
    assert(survivor.fear == 45 && !EnterFlee(survivor, goblin));
    Evaluate(survivor, goblin, 60, 60, 4, 3, 1, true, 0);
    assert(survivor.fear == 85 && EnterFlee(survivor, goblin));

    State lone;
    Evaluate(lone, goblin, 60, 60, 1, 0, 1, true, 0);
    assert(lone.fear == 0);
    State pair;
    Evaluate(pair, goblin, 60, 60, 2, 1, 1, true, 0);
    assert(EnterFlee(pair, goblin));

    // Fear alone does not end fleeing before the hold time and safe-distance conditions.
    survivor.fear = 54;
    assert(!ExitFlee(survivor, goblin, 5, 10, 30));
    assert(!ExitFlee(survivor, goblin, 10, 7, 30));
    assert(!ExitFlee(survivor, goblin, 10, 10, 15));
    assert(ExitFlee(survivor, goblin, 10, 10, 30));

    State intelligent, simple;
    Evaluate(intelligent, goblin, 60, 60, 3, 2, 1, true, 0);
    Evaluate(simple, Profiles[2], 60, 60, 3, 2, 1, true, 0);
    assert(intelligent.estimatedThreat == 85); // Last surviving member, understood by every species.
    intelligent = {};
    simple = {};
    Evaluate(intelligent, goblin, 60, 60, 6, 4, 2, true, 0);
    Evaluate(simple, Profiles[2], 60, 60, 6, 4, 2, true, 0);
    assert(intelligent.estimatedThreat == 70 && simple.estimatedThreat == 45);

    for (int kind = 1; kind < 4; ++kind)
    {
        State resistant;
        Evaluate(resistant, Profiles[kind], 60, 60, 4, 3, 1, true, 0);
        assert(!EnterFlee(resistant, Profiles[kind]));
    }
    State calm{85, 85, 0};
    Evaluate(calm, goblin, 60, 60, 4, 3, 1, false, 10);
    assert(calm.fear == 55);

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
                Evaluate(states[i], goblin, 35, 60, 4, round % 4, 4 - round % 4, true, 0);
                checksum += states[i].fear;
            }
        const double microseconds =
            std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count() / rounds;
        std::printf("judgment-only monsters=%d us/pass=%.3f\n", count, microseconds);
    }
    std::printf("Monster judgment assertions passed. checksum=%.0f\n", static_cast<double>(checksum));
}
