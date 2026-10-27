#pragma once
#include <algorithm>
#include <cmath>

// User rules: labyrinth only, long expeditions, no movement below 10%.
// Costs/recovery are prototype balance, not novel formulas. See PLAYER_STAMINA.md.
namespace PlayerStamina
{
inline constexpr double MoveThreshold = .10;
inline constexpr double WalkCostPerMinute = .1125, RunCostPerMinute = .175, AttackCost = .30;
inline constexpr double BaseRecoveryPerMinute = .03, EnduranceRecoveryPerMinute = .002;
inline constexpr double RestMultiplier = 10, RestDelayMinutes = 10;

inline double RecoveryPerMinute(float endurance)
{
    return BaseRecoveryPerMinute + EnduranceRecoveryPerMinute *
        (std::isfinite(endurance) ? (std::max)(0.f, endurance) : 0.f);
}

class State
{
public:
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
    bool RestReady() const { return m_quietMinutes >= RestDelayMinutes; }
    bool TryAttack(int maximum)
    {
        if (Current(maximum) < AttackCost) return false;
        m_missing += AttackCost;
        m_quietMinutes = 0;
        return true;
    }
    void Advance(double gameMinutes, bool active, int maximum, float endurance,
                 bool moving, bool running, bool attacking)
    {
        if (!active || maximum <= 0 || !std::isfinite(gameMinutes) || gameMinutes <= 0)
            return;
        m_missing = (std::clamp)(m_missing, 0., static_cast<double>(maximum));
        const double recovery = RecoveryPerMinute(endurance);
        if (moving || attacking)
        {
            const double cost = moving ? (running ? RunCostPerMinute : WalkCostPerMinute) : 0.;
            m_missing += gameMinutes * (cost - recovery);
            m_quietMinutes = 0;
        }
        else
        {
            // Split a frame crossing the rest boundary; no FPS-dependent full-frame bonus.
            const double waiting = (std::min)(gameMinutes, (std::max)(0., RestDelayMinutes - m_quietMinutes));
            m_missing -= recovery * (waiting + RestMultiplier * (gameMinutes - waiting));
            m_quietMinutes = (std::min)(RestDelayMinutes, m_quietMinutes + gameMinutes);
        }
        m_missing = (std::clamp)(m_missing, 0., static_cast<double>(maximum));
    }

private:
    double m_missing = 0, m_quietMinutes = RestDelayMinutes;
};
}
