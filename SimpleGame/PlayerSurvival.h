#pragma once
#include <algorithm>
#include <cmath>
namespace CitySave { struct Codec; }

// Prototype balance, NOT verified novel penalties/rates. See PLAYER_SATIETY.md.
// Own this state with the inventory so scene/chunk snapshots preserve it.
namespace PlayerSurvival
{
// Three meals per game day: 100 -> 30 over 8 game hours, independent of real-time day length.
inline constexpr double Maximum = 100, LowThreshold = 30;
inline constexpr double GameMinutesPerMeal = 1440. / 3., LossPerMeal = Maximum - LowThreshold;
inline constexpr double DamageInterval = 1, DamageFraction = .01; // user-defined game-minute interval
inline constexpr float HungryMovementScale = .90f, StarvingMovementScale = .20f; // user-defined endpoints
enum class Hunger { Fed, Hungry, Starving };

class State
{
public:
    double Satiety() const { return m_satiety; }
    Hunger Stage() const
    {
        return m_satiety <= 0 ? Hunger::Starving : m_satiety <= LowThreshold ? Hunger::Hungry : Hunger::Fed;
    }
    float MovementScale() const
    {
        if (m_satiety > LowThreshold)
            return 1.f;
        const float fullness = static_cast<float>((std::clamp)(m_satiety / LowThreshold, 0., 1.));
        return StarvingMovementScale + (HungryMovementScale - StarvingMovementScale) * fullness;
    }
    bool Eat(int amount)
    {
        if (amount <= 0 || m_satiety >= Maximum)
            return false;
        m_satiety = (std::min)(Maximum, m_satiety + amount);
        m_emptyMinutes = 0;
        return true;
    }
    void Advance(double gameMinutes, bool active, int &hp, int maximumHp)
    {
        if (!active || hp <= 0 || maximumHp <= 0 || !std::isfinite(gameMinutes) || gameMinutes <= 0)
            return;
        constexpr double rate = LossPerMeal / GameMinutesPerMeal;
        const double fedMinutes = (std::min)(gameMinutes, m_satiety / rate);
        m_satiety = (std::max)(0., m_satiety - gameMinutes * rate);
        // Avoid showing 31 at the exact 30-point boundary after many short frames.
        if (std::abs(m_satiety - LowThreshold) < 1e-8)
            m_satiety = LowThreshold;
        if (m_satiety < 1e-8)
            m_satiety = 0;
        if (m_satiety > 0)
        {
            m_emptyMinutes = 0;
            return;
        }
        // Only time actually spent empty counts. No per-tick catch-up loops.
        m_emptyMinutes += gameMinutes - fedMinutes;
        const double ticks = std::floor((m_emptyMinutes + 1e-8) / DamageInterval);
        if (ticks < 1)
            return;
        m_emptyMinutes = (std::max)(0., m_emptyMinutes - ticks * DamageInterval);
        const int perTick = (std::max)(1, static_cast<int>(std::ceil(maximumHp * DamageFraction)));
        const int damage = static_cast<int>((std::min)(static_cast<double>(hp), ticks * perTick));
        hp -= damage; // Can die of starvation; never bypass inventory/death guards to resurrect.
    }

private:
    friend struct CitySave::Codec;
    double m_satiety = Maximum, m_emptyMinutes = 0;
};
}
