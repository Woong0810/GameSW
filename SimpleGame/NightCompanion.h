#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

// Game balance, not canonical formulas. See NIGHT_COMPANION_DESIGN.md.
namespace NightCompanion
{
inline constexpr double Shift = 120., Resume = 30.;
inline constexpr unsigned SleepTurns = 2;
enum class Phase { Follow, Prepare, PlayerSleep, NpcSleep, Threat, Swap };
struct Relation
{
    int affection = 0, trust = 40;
    bool initialized = false, malicious = false;
    bool metPlayer = false;
    bool hostileEncounter = false;
    bool witnessedAssault = false, aidedAssault = false;
    double rejectedUntil = -1;
    float lastScore = 0;
    unsigned contracts = 0;
};
inline float Acceptance(int affection, int trust, int personality, double stamina, bool malicious)
{
    return 45.f + .35f*affection + .25f*(trust-40) + personality +
        (stamina<=.4 ? 10.f : stamina<=.7 ? 5.f : 0.f) + (malicious ? 10.f : 0.f);
}
inline float Betrayal(int affection, int trust, int opportunity)
{
    return (std::clamp)(20.f-.30f*affection-.25f*(trust-40)+opportunity,0.f,60.f);
}
inline bool Accepted(int affection, int trust, float score)
{
    return affection > -40 && trust > 10 && score >= 50.f;
}
inline double ClockStep(double dt, double multiplier, double boundary)
{
    if (!std::isfinite(dt) || dt<=0) return 0;
    return (std::min)(dt*2.*multiplier,(std::max)(0.,boundary));
}
struct Contract
{
    uint64_t identity = 0;
    double slept = 0, separated = 0;
    unsigned playerTurns = 0, npcTurns = 0;
    float safeSeconds = 0;
    Phase phase = Phase::Follow;
    bool nextPlayer = true, expired = false, rest = false;
    bool guildRest = false;
    bool ambushRolled = false, ambushPending = false;
    double ambushDue = 0, ambushRetry = 0, resumeUntil = -1;
    bool betrayalRolled = false, betrayalPending = false;
    double betrayalDue = 0;
    unsigned violations = 0, dutyRewards = 0, rescueRewards = 0;
    bool warned = false, brokeDuty = false, rescued = false;
    bool manualWatch = false;
    bool awaitingAgreement = false;
    bool RecordSleep(double minutes, bool player)
    {
        if (expired || !std::isfinite(minutes) || minutes<=0) return false;
        slept=(std::min)(Shift,slept+minutes);
        if (slept<Shift-1.e-7) return false;
        if (player) playerTurns=(std::min)(SleepTurns,playerTurns+1u);
        else npcTurns=(std::min)(SleepTurns,npcTurns+1u);
        slept=0;
        const unsigned turns = guildRest ? 1u : SleepTurns;
        expired=playerTurns>=turns && npcTurns>=turns;
        return true;
    }
};
}
