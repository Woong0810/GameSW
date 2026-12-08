#pragma once
#include "CityDistricts.h"

#include "Essence.h"
#include "NightCompanion.h"
#include "NpcSimulation.h"
#include "PlayerInventory.h"
#include "PlayerProgression.h"
#include "WorldHistory.h"
#include <array>
#include <filesystem>
#include <optional>
#include <vector>

namespace CitySave
{
struct ExplorerMemory
{
    NpcState profile;
    NightCompanion::Relation relation;
    bool deceased = false, secondFloor = false;
    std::vector<PlayerStatus::EquipmentInstance> gear;
    std::array<unsigned, TownGoods::Catalog.size()> goods{};
    std::vector<MagicStoneItem> stones;
};

struct State
{
    double gameMinutes = 0, monitorSeconds = 0;
    PlayerInventory inventory;
    PlayerStatus::Stats stats;
    ExchangePolicy exchange;
    WorldHistory history;
    std::uint64_t lastPublishedNews = 0;
    unsigned experience = 0;
    int rank = 9;
    int district = CityDistricts::DefaultReturn;
    bool reachedSecondFloor = false, survivedSecondFloor = false;
    std::array<bool, static_cast<size_t>(Essence::Kind::Count)> firstKills{};
    std::array<std::optional<Essence::Kind>, PlayerProgression::MaxLevel> essences{};
    std::vector<ExplorerMemory> explorers;
    std::vector<std::uint64_t> returnees;
};

// One local city checkpoint. The process owns the slot until exit.
class Slot
{
public:
    Slot();
    ~Slot();
    Slot(const Slot &) = delete;
    Slot &operator=(const Slot &) = delete;

    bool Available() const { return m_lock != nullptr; }
    bool Present() const;
    std::optional<State> Load() const;
    bool Write(const State &state) const;
    bool Invalidate() const;

private:
    std::filesystem::path m_file;
    void *m_lock = nullptr;
};
}
