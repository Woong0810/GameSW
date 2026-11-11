#pragma once
#include <array>
#include <cmath>
#include <string>

namespace TownHospitality
{
inline constexpr int MinutesPerDay = 24 * 60;
inline constexpr int DaysPerMonth = 30;
inline constexpr int MinutesPerMonth = DaysPerMonth * MinutesPerDay;
inline constexpr int Morning = 7 * 60;
inline constexpr int BeforeOpening = 2 * 60;

inline constexpr std::array<const wchar_t *, 4> StayNames{
    L"1일 숙박", L"3일 숙박", L"7일 숙박", L"미궁 개방 직전까지"
};
inline constexpr std::array<int, 3> FixedNights{1, 3, 7};

struct LodgingQuote
{
    double wakeMinute = 0;
    int price = 0;
};

inline double NextOpening(double now)
{
    return (std::floor(now / MinutesPerMonth) + 1) * MinutesPerMonth;
}

inline bool EntranceOpen(double now)
{
    // A full entry day gives players time to reach the plaza on the current city clock.
    return std::fmod(now, MinutesPerMonth) < MinutesPerDay;
}

inline LodgingQuote QuoteLodging(int option, double now, int district)
{
    if (option < 0 || option >= static_cast<int>(StayNames.size()))
        return {};

    int nights;
    double wake;
    if (option < static_cast<int>(FixedNights.size()))
    {
        nights = FixedNights[option];
        wake = (std::floor(now / MinutesPerDay) + nights) * MinutesPerDay + Morning;
    }
    else
    {
        wake = NextOpening(now) - BeforeOpening;
        if (wake <= now)
            return {};
        nights = static_cast<int>(std::ceil((wake - now) / MinutesPerDay));
    }
    // Chapter 20 shared lodging in Lavigion; chapter 72 room in Commelby.
    const int nightly = district == 5 ? 9000 : 300;
    return {wake, nightly * nights};
}

inline std::wstring DateTime(double minute)
{
    const auto elapsed = static_cast<long long>(minute);
    const auto month = elapsed / MinutesPerMonth + 1;
    const auto day = elapsed / MinutesPerDay % DaysPerMonth + 1;
    const auto hour = elapsed / 60 % 24;
    const auto minuteOfHour = elapsed % 60;
    return std::to_wstring(month) + L"월 " + std::to_wstring(day) + L"일 " +
        (hour < 10 ? L"0" : L"") + std::to_wstring(hour) + L":" +
        (minuteOfHour < 10 ? L"0" : L"") + std::to_wstring(minuteOfHour);
}

struct Meal
{
    const wchar_t *name;
    int price;
};
// Chapter 120 inexpensive meal, chapter 22 inn special.
inline constexpr std::array<Meal, 2> Meals{{
    {L"간단한 한 끼", 300},
    {L"고기 요리", 800},
}};
}
