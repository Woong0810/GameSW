#pragma once
#include <algorithm>
#include <cmath>
namespace CitySave { struct Codec; }

// User rules: labyrinth only, long expeditions, no movement below 10%.
// Costs/recovery are prototype balance, not novel formulas. See PLAYER_STAMINA.md.
namespace PlayerStamina
{
inline constexpr double MoveThreshold = .10;
inline constexpr double WalkCostPerMinute = .1125, RunCostPerMinute = .175, AttackCost = .30;
inline constexpr double BaseRecoveryPerMinute = .03, EnduranceRecoveryPerMinute = .002;
inline constexpr double SleepRecoveryFactor = 4.166666666666667; // initial endurance: 100 points / 8 game hours

inline double RecoveryPerMinute(float endurance)
{
    return BaseRecoveryPerMinute + EnduranceRecoveryPerMinute *
        (std::isfinite(endurance) ? (std::max)(0.f, endurance) : 0.f);
}

inline double SleepRecoveryPerMinute(float endurance)
{
    return RecoveryPerMinute(endurance) * SleepRecoveryFactor;
}

class State
{
public:
    void Initialize(int maximum, double ratio)
    {
        m_missing = (std::max)(0,maximum)*(1.-(std::isfinite(ratio) ? (std::clamp)(ratio,0.,1.) : 0.));
        m_sleeping = false;
        m_sleptMinutes = 0;
    }
    // Store spent points, so raising capacity does not erase expedition fatigue.
    double Current(int maximum) const
    {
        return maximum > 0 ? (std::max)(0., maximum - m_missing) : 0.;
    }
    double Ratio(int maximum) const { return maximum > 0 ? Current(maximum) / maximum : 0.; }
    bool CanMove(int maximum) const
    {
        return maximum > 0 && Current(maximum) >= maximum * MoveThreshold;
    }
    bool Sleeping() const { return m_sleeping; }
    double SleptMinutes() const { return m_sleptMinutes; }
    bool BeginSleep()
    {
        if (m_sleeping) return false;
        m_sleeping = true;
        m_sleptMinutes = 0;
        return true;
    }
    bool Wake()
    {
        const bool wasSleeping = m_sleeping;
        m_sleeping = false;
        return wasSleeping;
    }
    void Restore(double amount) { m_missing = (std::max)(0., m_missing - amount); }
    void PreserveCurrent(int previousMaximum, int maximum)
    {
        m_missing = (std::max)(0., maximum - Current(previousMaximum));
    }
    bool TryAttack(int maximum, bool preserveStamina = false, double costScale = 1.)
    {
        const double cost = AttackCost * costScale;
        if (m_sleeping || Current(maximum) < cost) return false;
        if (!preserveStamina)
            m_missing += cost;
        return true;
    }
    void Advance(double gameMinutes, bool active, int maximum, float endurance,
                 bool moving, bool running, bool preserveStamina = false, bool freezeStamina = false)
    {
        if (!active || maximum <= 0 || !std::isfinite(gameMinutes) || gameMinutes <= 0)
            return;
        if (m_sleeping)
            m_sleptMinutes += gameMinutes;
        if (freezeStamina)
            return;
        m_missing = (std::clamp)(m_missing, 0., static_cast<double>(maximum));
        if (m_sleeping)
            m_missing -= gameMinutes * SleepRecoveryPerMinute(endurance);
        else if (!preserveStamina)
        {
            const double cost = moving ? (running ? RunCostPerMinute : WalkCostPerMinute) : 0.;
            m_missing += gameMinutes * (cost - RecoveryPerMinute(endurance));
        }
        m_missing = (std::clamp)(m_missing, 0., static_cast<double>(maximum));
    }

private:
    friend struct CitySave::Codec;
    double m_missing = 0, m_sleptMinutes = 0;
    bool m_sleeping = false;
};
}
