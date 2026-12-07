#pragma once
#include "TownHospitality.h"

namespace LabyrinthExpedition
{
enum class Floor { CrystalCave, SecondFloor };

inline constexpr int FirstFloorMinutes = 168 * 60;
inline constexpr int SecondFloorMinutes = 240 * 60;
inline constexpr unsigned FirstFloorAscentExperience = 2;

inline constexpr double ClosesAt(double started, Floor floor)
{
    return started + (floor == Floor::CrystalCave ? FirstFloorMinutes : SecondFloorMinutes);
}

inline constexpr bool FirstFloorOpen(double started, double now)
{
    return now < ClosesAt(started, Floor::CrystalCave);
}

inline double CityReturnMinute(double started)
{
    constexpr int day = TownHospitality::MinutesPerDay;
    return (std::floor(started / day) + 1) * day + 12 * 60;
}
}
