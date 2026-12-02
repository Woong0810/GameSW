#pragma once
#include <algorithm>
#include <cmath>

// Prototype combat rules. Base 50% is user-defined; coefficients/durations are estimates.
namespace PlayerAilments
{
enum class Kind { Bleeding, ParalyticPoison };
inline constexpr float BaseChance = .5f;
inline constexpr float BleedSeconds = 20.f, PoisonSeconds = 8.f, BleedInterval = 2.f;
inline constexpr float PoisonMovementScale = .5f, PoisonAttackScale = .5f;

struct Resistance
{
    float physical = 1, recovery = 0, poison = 0;
};
inline float Chance(Kind kind, const Resistance &resistance)
{
    const float defence = kind == Kind::Bleeding ?
        .015f * (resistance.physical - 1.f) : .02f * resistance.poison;
    return (std::clamp)(BaseChance - defence, .05f, .95f);
}
inline float Duration(Kind kind, const Resistance &resistance)
{
    const float reduction = kind == Kind::Bleeding ? resistance.recovery : resistance.poison;
    return (kind == Kind::Bleeding ? BleedSeconds : PoisonSeconds) /
        (1 + .02f * (std::max)(kind == Kind::Bleeding ? -25.f : 0.f, reduction));
}
struct State
{
    double bleeding = 0, poison = 0, bleedTick = 0, poisonMovement = 0;
    bool Active(Kind kind) const { return (kind == Kind::Bleeding ? bleeding : poison) > 0; }
    bool Inflict(Kind kind, const Resistance &resistance, float roll, float movementDurationScale = 1.f)
    {
        if (!std::isfinite(roll) || roll < 0 || roll >= Chance(kind, resistance))
            return false;
        auto &remaining = kind == Kind::Bleeding ? bleeding : poison;
        const double duration = Duration(kind, resistance);
        remaining = (std::max)(remaining, duration);
        if (kind == Kind::ParalyticPoison)
            poisonMovement = (std::max)(poisonMovement, duration * movementDurationScale);
        return true; // Refresh duration only; never stack damage or slow multipliers.
    }
    void LimitDuration(Kind kind, double seconds)
    {
        auto &remaining = kind == Kind::Bleeding ? bleeding : poison;
        remaining = (std::min)(remaining, seconds);
    }
    bool Cure(Kind kind)
    {
        if (!Active(kind)) return false;
        (kind == Kind::Bleeding ? bleeding : poison) = 0;
        if (kind == Kind::Bleeding) bleedTick = 0;
        else poisonMovement = 0;
        return true;
    }
    void Advance(double seconds, bool active, int &hp, int maximumHp)
    {
        if (!active || hp <= 0 || maximumHp <= 0 || !std::isfinite(seconds) || seconds <= 0)
            return;
        const double elapsed = (std::min)(seconds, bleeding);
        if (elapsed > 0)
        {
            bleedTick += elapsed;
            const double ticks = std::floor((bleedTick + 1.e-9) / BleedInterval);
            bleedTick = (std::max)(0.0, bleedTick - ticks * BleedInterval);
            const int perTick = (std::max)(1, static_cast<int>(std::ceil(maximumHp * .01)));
            const int damage = static_cast<int>((std::min)(static_cast<double>(hp), ticks * perTick));
            hp -= damage;
        }
        bleeding = (std::max)(0.0, bleeding - seconds);
        poison = (std::max)(0.0, poison - seconds);
        poisonMovement = (std::max)(0.0, poisonMovement - seconds);
        if (bleeding == 0) bleedTick = 0;
    }
    float MovementScale() const { return poisonMovement > 0 ? PoisonMovementScale : 1.f; }
    float AttackScale() const { return poison > 0 ? PoisonAttackScale : 1.f; }
};
}
