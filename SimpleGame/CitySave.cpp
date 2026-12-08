#include "stdafx.h"
#include "CitySave.h"
#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <string>
#include <unordered_set>

namespace CitySave
{
namespace
{
constexpr char Signature[] = "DUNGEON-STONE-CITY";
constexpr unsigned Version = 5;
constexpr std::uintmax_t FileLimit = 4 * 1024 * 1024;
constexpr size_t StoneLimit = 65536, ExplorerLimit = 4096;
constexpr double MaxCityMinutes = 52560000.; // Keeps calendar conversions inside their integer domain.

bool Between(double value, double low, double high)
{
    return std::isfinite(value) && value >= low && value <= high;
}

std::string Utf8(const std::wstring &value)
{
    if (value.empty()) return {};
    const int length = static_cast<int>(value.size());
    const int size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(), length, nullptr, 0, nullptr, nullptr);
    if (size <= 0) return {};
    std::string result(static_cast<size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(), length, result.data(), size, nullptr, nullptr);
    return result;
}

bool ReadText(std::istream &in, std::wstring &value, size_t limit)
{
    std::string bytes;
    if (!(in >> std::quoted(bytes)) || bytes.size() > limit * 4) return false;
    if (bytes.empty()) { value.clear(); return true; }
    const int length = static_cast<int>(bytes.size());
    const int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), length, nullptr, 0);
    if (size <= 0 || static_cast<size_t>(size) > limit) return false;
    value.resize(static_cast<size_t>(size));
    return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), length, value.data(), size) == size;
}

void WriteStones(std::ostream &out, const std::vector<MagicStoneItem> &stones)
{
    out << stones.size() << '\n';
    for (const auto &stone : stones)
        out << stone.grade << ' ' << stone.assessedValue << '\n';
}

bool ReadStones(std::istream &in, std::vector<MagicStoneItem> &stones, size_t limit = StoneLimit)
{
    size_t count = 0;
    if (!(in >> count) || count > limit) return false;
    stones.resize(count);
    for (auto &stone : stones)
        if (!(in >> stone.grade >> stone.assessedValue) || stone.grade < 1 || stone.grade > 9 || stone.assessedValue <= 0)
            return false;
    return true;
}

using Goods = std::array<unsigned, TownGoods::Catalog.size()>;
void WriteGoods(std::ostream &out, const Goods &goods)
{
    for (const auto quantity : goods) out << quantity << ' ';
    out << '\n';
}

bool ReadGoods(std::istream &in, Goods &goods)
{
    for (auto &quantity : goods)
        if (!(in >> quantity) || quantity > TownGoods::StackLimit) return false;
    return true;
}

void WriteGear(std::ostream &out, const std::vector<PlayerStatus::EquipmentInstance> &gear)
{
    out << gear.size() << '\n';
    for (const auto &item : gear)
        out << item.instance << ' ' << static_cast<unsigned>(item.id) << ' ' << item.durability << '\n';
}

bool ReadGear(std::istream &in, std::vector<PlayerStatus::EquipmentInstance> &gear)
{
    size_t count = 0;
    if (!(in >> count) || count > PlayerStatus::GearCapacity) return false;
    gear.resize(count);
    for (auto &item : gear)
    {
        unsigned id = 0;
        if (!(in >> item.instance >> id >> item.durability) || id >= PlayerStatus::GearCatalog.size()) return false;
        item.id = static_cast<PlayerStatus::GearId>(id);
        if (!Between(item.durability, 0., PlayerStatus::GearCatalog[id].maxDurability)) return false;
    }
    return true;
}

template<class Enum>
bool ReadEnum(std::istream &in, Enum &result, Enum max)
{
    int value = 0;
    if (!(in >> value) || value < 0 || value > static_cast<int>(max)) return false;
    result = static_cast<Enum>(value);
    return true;
}

void WriteExplorer(std::ostream &out, const ExplorerMemory &npc)
{
    const auto &p = npc.profile;
    const auto &r = npc.relation;
    out << p.identity << ' ' << std::quoted(Utf8(p.name)) << ' ' << p.greetings << ' '
        << p.appearance << ' ' << p.outfit << ' ' << p.female << ' ' << npc.deceased << ' ' << npc.secondFloor << ' '
        << p.position.x << ' ' << p.position.y << ' ' << p.position.z << ' ' << p.yaw << '\n'
        << p.referenceName << ' ' << p.citizen << ' ' << p.explorerRank << ' ' << static_cast<int>(p.socialClass) << ' '
        << static_cast<int>(p.occupation) << ' ' << static_cast<int>(p.combatRole) << ' '
        << static_cast<int>(p.fieldDuty) << ' ' << static_cast<int>(p.combatTalent) << ' '
        << static_cast<int>(p.training) << ' ' << static_cast<int>(p.personality) << ' '
        << static_cast<int>(p.interest) << '\n';
    out << r.affection << ' ' << r.trust << ' ' << r.initialized << ' ' << r.malicious << ' ' << r.metPlayer << ' '
        << r.hostileEncounter << ' ' << r.rejectedUntil << ' ' << r.lastScore << ' ' << r.contracts << ' '
        << r.witnessedAssault << ' ' << r.aidedAssault << '\n';
    WriteGear(out, npc.gear);
    WriteGoods(out, npc.goods);
    WriteStones(out, npc.stones);
}

bool ReadExplorer(std::istream &in, ExplorerMemory &npc, unsigned version)
{
    auto &p = npc.profile;
    auto &r = npc.relation;
    if (!(in >> p.identity) || !p.identity || !ReadText(in, p.name, 128) || p.name.empty() ||
        !(in >> p.greetings >> p.appearance >> p.outfit >> p.female >> npc.deceased >> npc.secondFloor
            >> p.position.x >> p.position.y >> p.position.z >> p.yaw) ||
        p.appearance < 0 || p.appearance >= 8 || p.outfit < 0 || p.outfit >= 4 ||
        !Between(p.position.x, -1.e8, 1.e8) || !Between(p.position.y, -1.e4, 1.e4) ||
        !Between(p.position.z, -1.e8, 1.e8) || !Between(p.yaw, -1.e5, 1.e5) ||
        !(in >> p.referenceName >> p.citizen >> p.explorerRank) || p.explorerRank < 1 || p.explorerRank > 9 ||
        !ReadEnum(in, p.socialClass, NpcSocialClass::Noble) || !ReadEnum(in, p.occupation, NpcOccupation::Summoner) ||
        !ReadEnum(in, p.combatRole, NpcCombatRole::Support) || !ReadEnum(in, p.fieldDuty, NpcFieldDuty::Guide) ||
        !ReadEnum(in, p.combatTalent, NpcCombatTalent::CallGhoul) || !ReadEnum(in, p.training, NpcTraining::Divine) ||
        !ReadEnum(in, p.personality, NpcPersonality::Proud) || !ReadEnum(in, p.interest, NpcInterest::SoulBeasts))
        return false;
    p.race = static_cast<NpcRace>((std::min)(p.appearance, 4));
    if (p.appearance >= 4) p.tribe = static_cast<BeastTribe>(p.appearance - 4);
    return
        (in >> r.affection >> r.trust >> r.initialized >> r.malicious >> r.metPlayer >> r.hostileEncounter
            >> r.rejectedUntil >> r.lastScore >> r.contracts) &&
        (version < 3 || (in >> r.witnessedAssault >> r.aidedAssault)) &&
        r.affection >= -100 && r.affection <= 100 && r.trust >= 0 && r.trust <= 100 &&
        Between(r.rejectedUntil, -1., MaxCityMinutes + 1440.) && Between(r.lastScore, -200., 200.) &&
        ReadGear(in, npc.gear) && ReadGoods(in, npc.goods) && ReadStones(in, npc.stones, 128);
}
}

struct Codec
{
    static void WriteInventory(std::ostream &out, const PlayerInventory &inventory)
    {
        const auto &ailments = inventory.m_ailments;
        out << inventory.m_stones << ' ' << inventory.m_torchMinutes << ' ' << inventory.m_torchOn << ' '
            << inventory.m_compassShown << ' ' << inventory.m_pocketWatchShown << '\n'
            << inventory.m_survival.m_satiety << ' ' << inventory.m_survival.m_emptyMinutes << ' '
            << inventory.m_stamina.m_missing << ' ' << ailments.bleeding << ' ' << ailments.poison << ' '
            << ailments.bleedTick << ' ' << ailments.poisonMovement << '\n';
        WriteGoods(out, inventory.m_goods);
        WriteStones(out, inventory.m_magicStones);
    }

    static bool ReadInventory(std::istream &in, PlayerInventory &inventory)
    {
        auto &ailments = inventory.m_ailments;
        return (in >> inventory.m_stones >> inventory.m_torchMinutes >> inventory.m_torchOn >>
            inventory.m_compassShown >> inventory.m_pocketWatchShown >> inventory.m_survival.m_satiety >>
            inventory.m_survival.m_emptyMinutes >> inventory.m_stamina.m_missing >> ailments.bleeding >>
            ailments.poison >> ailments.bleedTick >> ailments.poisonMovement) &&
            inventory.m_stones >= 0 && Between(inventory.m_torchMinutes, 0., TownGoods::TorchMinutes) &&
            Between(inventory.m_survival.m_satiety, 0., PlayerSurvival::Maximum) &&
            Between(inventory.m_survival.m_emptyMinutes, 0., PlayerSurvival::DamageInterval) &&
            Between(inventory.m_stamina.m_missing, 0., 1000000.) &&
            Between(ailments.bleeding, 0., 60.) && Between(ailments.poison, 0., 60.) &&
            Between(ailments.bleedTick, 0., PlayerAilments::BleedInterval) &&
            Between(ailments.poisonMovement, 0., 60.) &&
            ReadGoods(in, inventory.m_goods) &&
            inventory.m_goods[static_cast<size_t>(TownGoods::Id::Backpack)] <= 1 &&
            ReadStones(in, inventory.m_magicStones);
    }

    static void WriteStats(std::ostream &out, const PlayerStatus::Stats &stats)
    {
        out << stats.m_nextEquipment << '\n';
        WriteGear(out, stats.m_ownedEquipment);
        for (const auto instance : stats.m_equipment) out << instance << ' ';
        out << '\n';
    }

    static bool ReadStats(std::istream &in, PlayerStatus::Stats &stats)
    {
        if (!(in >> stats.m_nextEquipment) || !stats.m_nextEquipment ||
            stats.m_nextEquipment == (std::numeric_limits<std::uint64_t>::max)() ||
            !ReadGear(in, stats.m_ownedEquipment))
            return false;
        std::unordered_set<std::uint64_t> owned;
        for (const auto &item : stats.m_ownedEquipment)
            if (!item.instance || item.instance >= stats.m_nextEquipment || !owned.insert(item.instance).second)
                return false;
        stats.m_equipment = {};
        for (int slot = 0; slot < PlayerStatus::EquipmentSlotCount; ++slot)
        {
            std::uint64_t instance = 0;
            if (!(in >> instance) || stats.IsEquipped(instance) || !stats.EquipInstance(slot, instance))
                return false;
        }
        return true;
    }

    static void WriteHistory(std::ostream &out, const WorldHistory &history)
    {
        out << history.m_fame << ' ' << history.m_infamy << ' ' << history.m_kills << ' '
            << history.m_misdeeds << ' ' << history.m_reportedKills << ' ' << history.m_sequence << '\n';
        out << history.m_incidents.size() << '\n';
        for (const auto id : history.m_incidents) out << id << ' ';
        out << '\n' << history.m_expeditions.size() << '\n';
        for (const auto &expedition : history.m_expeditions)
            out << expedition.id << ' ' << std::quoted(Utf8(expedition.name)) << ' ' << expedition.renown << ' '
                << static_cast<int>(expedition.status) << '\n';
        out << history.m_factions.size() << '\n';
        for (const auto &faction : history.m_factions)
            out << faction.id << ' ' << std::quoted(Utf8(faction.name)) << ' '
                << faction.influence << ' ' << faction.announcedInfluence << '\n';
        out << history.m_events.size() << '\n';
        for (const auto &event : history.m_events)
        {
            out << event.id << ' ' << event.at << ' ' << std::quoted(event.kind) << ' ' << std::quoted(event.origin)
                << ' ' << std::quoted(Utf8(event.text)) << ' ' << event.playerRelated << ' ' << event.witness <<
                ' ' << event.sources.size();
            for (const auto id : event.sources) out << ' ' << id;
            out << '\n';
        }
        out << history.m_guildCases.size() << ' ' << history.m_guildWarrant << '\n';
        for (const auto &entry : history.m_guildCases)
        {
            out << entry.report << ' ' << std::quoted(Utf8(entry.victim)) << ' ' << entry.victimSurvived << ' '
                << static_cast<int>(entry.finding) << ' ' << entry.witnesses.size();
            for (const auto id : entry.witnesses) out << ' ' << id;
            out << ' ' << entry.verdictAt << '\n';
        }
    }

    static bool ReadHistory(std::istream &in, WorldHistory &history, unsigned version)
    {
        size_t count = 0;
        if (!(in >> history.m_fame >> history.m_infamy >> history.m_kills >> history.m_misdeeds >>
            history.m_reportedKills >> history.m_sequence >> count) || history.m_fame > 1000000 || history.m_infamy > 1000000 ||
            history.m_reportedKills > history.m_kills || count > WorldHistory::IncidentLimit) return false;
        for (size_t i = 0; i < count; ++i)
        {
            std::uint64_t id = 0;
            if (!(in >> id) || !id || !history.m_incidents.insert(id).second) return false;
        }
        if (!(in >> count) || count > WorldHistory::EntityLimit) return false;
        for (size_t i = 0; i < count; ++i)
        {
            WorldHistory::Expedition expedition{};
            int status = 0;
            if (!(in >> expedition.id) || !ReadText(in, expedition.name, 80) || !(in >> expedition.renown >> status) ||
                status < 0 || status > static_cast<int>(WorldHistory::ExpeditionStatus::Destroyed) ||
                !history.RegisterExpedition(expedition.id, expedition.name, expedition.renown,
                    static_cast<WorldHistory::ExpeditionStatus>(status))) return false;
        }
        if (!(in >> count) || count > WorldHistory::EntityLimit) return false;
        for (size_t i = 0; i < count; ++i)
        {
            WorldHistory::Faction faction{};
            if (!(in >> faction.id) || !ReadText(in, faction.name, 80) ||
                !(in >> faction.influence >> faction.announcedInfluence) ||
                faction.announcedInfluence < 0 || faction.announcedInfluence > 100 ||
                !history.RegisterFaction(faction.id, faction.name, faction.influence)) return false;
            history.m_factions.back().announcedInfluence = faction.announcedInfluence;
        }
        if (!(in >> count) || count > WorldHistory::EventLimit) return false;
        std::uint64_t previous = 0;
        for (size_t i = 0; i < count; ++i)
        {
            WorldHistory::Event event;
            size_t sources = 0;
            if (!(in >> event.id >> event.at >> std::quoted(event.kind) >> std::quoted(event.origin)) ||
                event.id <= previous || event.id > history.m_sequence || !Between(event.at, 0., 1.e9) ||
                event.kind.size() > 64 || event.origin.size() > 64 || !ReadText(in, event.text, 512) ||
                !(in >> event.playerRelated >> event.witness >> sources) || sources > 128) return false;
            event.sources.resize(sources);
            for (auto &id : event.sources) if (!(in >> id)) return false;
            previous = event.id;
            history.m_events.push_back(std::move(event));
        }
        if (version == 1) return true;
        if (!(in >> count) || count > WorldHistory::GuildCaseLimit) return false;
        if (version >= 3 && !(in >> history.m_guildWarrant)) return false;
        previous = 0;
        for (size_t i = 0; i < count; ++i)
        {
            WorldHistory::GuildCase entry{};
            size_t witnesses = 0;
            int finding = 0;
            if (!(in >> entry.report) || entry.report <= previous || entry.report > history.m_sequence ||
                !ReadText(in,entry.victim,80) || entry.victim.empty() || !(in >> entry.victimSurvived >> finding >> witnesses) ||
                !witnesses || witnesses > WorldHistory::TestimonyLimit || finding < 0 ||
                finding > static_cast<int>(version < 3 ? WorldHistory::GuildFinding::Corroborated :
                    WorldHistory::GuildFinding::Legacy)) return false;
            entry.finding = version < 3 ? WorldHistory::GuildFinding::Legacy : static_cast<WorldHistory::GuildFinding>(finding);
            if ((entry.finding == WorldHistory::GuildFinding::Corroborated && witnesses < 2) ||
                (entry.finding == WorldHistory::GuildFinding::Insufficient && witnesses >= 2)) return false;
            std::unordered_set<std::uint64_t> unique;
            entry.witnesses.resize(witnesses);
            for (auto &id : entry.witnesses)
                if (!(in >> id) || !id || !unique.insert(id).second) return false;
            if (version >= 4 && !(in >> entry.verdictAt)) return false;
            if (entry.verdictAt != -1.0 && (entry.finding != WorldHistory::GuildFinding::Pending ||
                !Between(entry.verdictAt, WorldHistory::GuildReviewMinutes, MaxCityMinutes + WorldHistory::GuildReviewMinutes)))
                return false;
            previous = entry.report;
            history.m_guildWarrant |= entry.finding == WorldHistory::GuildFinding::Corroborated;
            history.m_guildCases.push_back(std::move(entry));
        }
        return true;
    }

    static void Write(std::ostream &out, const State &state)
    {
        out << Signature << ' ' << Version << '\n' << state.gameMinutes << ' ' << state.monitorSeconds << ' '
            << state.experience << ' ' << state.rank << ' ' << state.reachedSecondFloor << ' '
            << state.survivedSecondFloor << ' ' << state.lastPublishedNews << ' ' << state.exchange.noviceExemption << ' '
            << state.exchange.feeBasisPoints.value_or(-1) << ' ' << state.exchange.discountBasisPoints << '\n';
        for (const auto killed : state.firstKills) out << killed << ' ';
        out << '\n';
        for (const auto kind : state.essences) out << (kind ? static_cast<int>(*kind) : -1) << ' ';
        out << '\n';
        WriteInventory(out, state.inventory);
        WriteStats(out, state.stats);
        WriteHistory(out, state.history);
        out << state.explorers.size() << '\n';
        for (const auto &explorer : state.explorers) WriteExplorer(out, explorer);
        out << state.returnees.size() << '\n';
        for (const auto id : state.returnees) out << id << ' ';
        out << '\n' << state.district << '\n';
    }

    static bool Read(std::istream &in, State &state)
    {
        std::string signature;
        unsigned version = 0;
        int fee = 0;
        if (!(in >> signature >> version) || signature != Signature || (version < 1 || version > Version) ||
            !(in >> state.gameMinutes >> state.monitorSeconds >> state.experience >> state.rank >>
                state.reachedSecondFloor >> state.survivedSecondFloor >> state.lastPublishedNews >>
                state.exchange.noviceExemption >> fee >> state.exchange.discountBasisPoints) ||
            !Between(state.gameMinutes, 0., MaxCityMinutes) || !Between(state.monitorSeconds, 0., 1.e9) ||
            state.rank < 7 || state.rank > 9 || (state.survivedSecondFloor && !state.reachedSecondFloor) ||
            fee < -1 || fee > 10000 || state.exchange.discountBasisPoints < 0 || state.exchange.discountBasisPoints > 10000)
            return false;
        if (fee >= 0) state.exchange.feeBasisPoints = fee;
        for (auto &killed : state.firstKills) if (!(in >> killed)) return false;
        std::array<bool, static_cast<size_t>(Essence::Kind::Count)> seen{};
        const auto capacity = PlayerProgression::Level(state.experience);
        for (size_t slot = 0; slot < state.essences.size(); ++slot)
        {
            int kind = 0;
            if (!(in >> kind) || kind < -1 || kind >= static_cast<int>(Essence::Kind::Count)) return false;
            if (kind == -1) continue;
            if (slot >= capacity || seen[static_cast<size_t>(kind)]) return false;
            seen[static_cast<size_t>(kind)] = true;
            state.essences[slot] = static_cast<Essence::Kind>(kind);
        }
        size_t count = 0;
        if (!ReadInventory(in, state.inventory) || !ReadStats(in, state.stats) || !ReadHistory(in, state.history, version) ||
            state.lastPublishedNews > state.history.m_sequence || !(in >> count) || count > ExplorerLimit)
            return false;
        state.explorers.resize(count);
        std::unordered_set<std::uint64_t> identities, living;
        for (auto &npc : state.explorers)
        {
            if (!ReadExplorer(in, npc, version) || !identities.insert(npc.profile.identity).second) return false;
            if (!npc.deceased) living.insert(npc.profile.identity);
        }
        if (!(in >> count) || count > living.size()) return false;
        state.returnees.resize(count);
        for (auto &id : state.returnees)
            if (!(in >> id) || !living.erase(id)) return false;
        if (version >= 5 && (!(in >> state.district) || !CityDistricts::HasPlaza(state.district))) return false;
        return (in >> std::ws).eof();
    }
};

Slot::Slot()
{
    const DWORD size = GetEnvironmentVariableW(L"LOCALAPPDATA", nullptr, 0);
    if (!size) return;
    std::wstring local(size, L'\0');
    const DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", local.data(), size);
    if (!length || length >= size) return;
    local.resize(length);
    const auto directory = std::filesystem::path(local) / L"DungeonAndStone" / L"Saves";
    std::error_code error;
    std::filesystem::create_directories(directory, error);
    if (error) return;
    const auto lockPath = directory / L"city.lock";
    const auto lock = CreateFileW(lockPath.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS,
                                  FILE_ATTRIBUTE_NORMAL, nullptr);
    if (lock == INVALID_HANDLE_VALUE) return;
    m_lock = lock;
    m_file = directory / L"city.sav";
}

Slot::~Slot()
{
    if (m_lock) CloseHandle(m_lock);
}

bool Slot::Present() const
{
    if (!Available()) return false;
    const auto attributes = GetFileAttributesW(m_file.c_str());
    if (attributes != INVALID_FILE_ATTRIBUTES)
    {
        std::error_code error;
        const auto size = std::filesystem::file_size(m_file, error);
        return error || size != 0;
    }
    const auto error = GetLastError();
    return error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND;
}

std::optional<State> Slot::Load() const
{
    if (!Available()) return {};
    std::error_code error;
    const auto length = std::filesystem::file_size(m_file, error);
    if (error || !length || length > FileLimit) return {};
    std::ifstream in(m_file, std::ios::binary);
    in.imbue(std::locale::classic());
    State state;
    if (!Codec::Read(in, state)) return {};
    return state;
}

bool Slot::Write(const State &state) const
{
    if (!Available()) return false;
    auto temporary = m_file;
    temporary += L".tmp";
    std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out.imbue(std::locale::classic());
    out << std::setprecision(std::numeric_limits<double>::max_digits10);
    Codec::Write(out, state);
    out.close();
    std::error_code error;
    const auto length = std::filesystem::file_size(temporary, error);
    bool ready = out && !error && length <= FileLimit;
    if (ready)
    {
        // Confirm that all live values can round-trip through the versioned reader.
        std::ifstream in(temporary, std::ios::binary);
        in.imbue(std::locale::classic());
        State validated;
        ready = Codec::Read(in, validated);
    }
    if (ready)
    {
        const auto file = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                                      FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file != INVALID_HANDLE_VALUE)
        {
            ready = FlushFileBuffers(file) != FALSE;
            CloseHandle(file);
        }
        else ready = false;
    }
    if (ready && MoveFileExW(temporary.c_str(), m_file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return true;
    std::filesystem::remove(temporary, error);
    return false;
}

bool Slot::Invalidate() const
{
    if (!Available()) return false;
    if (DeleteFileW(m_file.c_str())) return true;
    const auto error = GetLastError();
    if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) return true;
    // If the directory denies deletion but the slot itself is writable, invalidate its contents.
    const auto file = CreateFileW(m_file.c_str(), GENERIC_WRITE, 0, nullptr, TRUNCATE_EXISTING,
                                  FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    const bool flushed = FlushFileBuffers(file) != FALSE;
    CloseHandle(file);
    return flushed;
}
}
