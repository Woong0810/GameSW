#pragma once

#include <array>
#include <cstddef>

namespace CityDistricts
{
inline constexpr int First = 1, Last = 14, DefaultReturn = 7;
inline constexpr unsigned PlazaLot = 11, StationLot = 17;
inline constexpr std::size_t LotsPerDistrict = 21;
inline constexpr float WorldRadius = 2080.f;
inline constexpr float DistrictWallHeight = 140.f, OuterWallHeight = 150.f;
inline constexpr float DistrictGateWidth = 24.f, DistrictRoadWidth = 14.f;
inline constexpr std::array<std::size_t,10> FacilityTour{PlazaLot,19,5,2,3,8,StationLot,16,18,15};
constexpr std::size_t Block(int district, std::size_t lot)
{
    return static_cast<std::size_t>(district - First) * LotsPerDistrict + lot;
}
struct District
{
    int innerStart, innerEnd, outerStart, outerEnd;
    const wchar_t *name, *character;
};

inline constexpr std::array<District, Last> Plans{{
    {0, 0, 0, 0, L"1구역 카르논", L"왕궁과 황도 대로"},
    {-92, -27, -94, -28, L"2구역 컴멜비", L"알미너스 중앙 거래소"},
    {194, 268, 196, 266, L"3구역 컴멜비", L"알미너스 은행 거리"},
    {124, 194, 125, 196, L"4구역 컴멜비", L"장인과 공방 거리"},
    {58, 124, 54, 125, L"5구역 컴멜비", L"시장과 주요 시설"},
    {-27, 58, -28, 54, L"6구역 노움트리", L"농경 마을과 키아르비스"},
    {100, 146, 99, 147, L"7구역 라비기온", L"차원광장과 시민 생활권"},
    {54, 100, 56, 99, L"8구역 라비기온", L"원정 보급과 숙박 거리"},
    {12, 54, 11, 56, L"9구역 라비기온", L"노움트리 접경 주거지"},
    {-38, 12, -38, 11, L"10구역 라비기온", L"수선과 장비 상가"},
    {-86, -38, -86, -38, L"11구역 라비기온", L"여관과 탐험가 골목"},
    {-124, -86, -124, -86, L"12구역 라비기온", L"생활 시장과 행정 거리"},
    {-170, -124, -169, -124, L"13구역 라비기온", L"외성의 오래된 주거지"},
    {146, 190, 147, 191, L"14구역 라비기온", L"일반 시민 주거지"},
}};

constexpr bool Exists(int district) { return district >= First && district <= Last; }
constexpr bool HasPlaza(int district) { return district >= 7 && district <= 13; }
constexpr bool IsOuter(int district) { return district >= 7 && district <= Last; }
constexpr const District &Plan(int district) { return Plans[district - First]; }
}
