#pragma once
#include "PrototypeRenderer.h"
#include "Actor.h"
#include "NpcSimulation.h"
#include <array>
#include <cstddef>
#include <map>
#include <vector>

// Game-scale dimensions, not a canon measurement. The novel describes a black,
// windowless tower taller than the city wall and a laboratory on floor 31.
namespace MageTowerDimensions
{
inline constexpr float BodyHeight = 108;
inline constexpr float Height = 128;
}

struct BuildingVector
{
    float x, y, z;
};

struct BuildingFace
{
    std::array<BuildingVector, 3> vertices;
    Color color;
    ActorId actor = 0;
    bool visible = true;
    bool walkablePaving = false; // Authored floor metadata follows face/actor/district transforms.
    bool caveFloor = false;
    std::array<uint8_t, 3> caveFloorMix{}; // Sampled at each world-space corner when the chunk is built.
};

struct BuildingObstacle
{
    BuildingVector base;
    float width, depth, height, angle;
    bool enabled = true;
    ActorId actor = 0;
};

enum class BuildingBlock
{
    StreetSample,
    Market,
    Workshops,
    Services,
    Guild,
    Exchange,
    Branch,
    Station,
    Lodging,
    Logistics,
    DistrictInfill,
    Temple,
    MageTower
};
enum class BuildingUse
{
    Unassigned,
    Shop,
    Residence,
    Inn,
    Workshop,
    Administration,
    GuildWing,
    Exchange,
    GuildBranch,
    Warehouse,
    Wholesale,
    Temple,
    MageTower
};

// Local geometry is immutable after creation. Side stays in the key to preserve
// mirrored facade details and the prototype's baked face shading exactly.
enum class InteriorProp
{
    None,
    Crates,
    Timber,
    Workbench,
    Laundry
};

struct BuildingModelKey
{
    int side = 1, variant = 0; // Street 0..2; temple 3; mage tower 4.
    InteriorProp prop = InteriorProp::None;
    int npc = -1, pose = 0;
    int ancestry = 0; // Human by default, including fixed facility attendants.
    bool female = false;
    int outfit = 0;
};

struct BuildingEntrance
{
    BuildingVector position = {0, 0, 0}, outward = {-1, 0, 0};
    float halfWidth = 0; // Door frame half-width; zero means this mesh has no entrance.
};

struct BuildingMesh
{
    std::vector<BuildingFace> faces;
    std::vector<BuildingObstacle> obstacles;
    BuildingEntrance entrance;
};

struct RafdoniaAsset
{
    BuildingMesh mesh;
    std::vector<unsigned> materialSlots;
    BuildingVector minimum{}, maximum{};
    bool opaque = true;
};

struct NpcVisual
{
    const BuildingMesh *mesh = nullptr;
    size_t modelId = 0;
    BuildingVector weaponGrip{};
};
enum class DistrictNpcLook { Guard, Merchant, Farmer, Herder, Miller, Standard };

struct BuildingPlacement
{
    BuildingModelKey model;
    BuildingVector position;
    float angle = 0;
    BuildingVector scale = {1, 1, 1};
    int district = 0; // 0 identifies the isolated street sample, not a city district.
    BuildingBlock block = BuildingBlock::StreetSample;
    BuildingUse use = BuildingUse::Unassigned;
    int parcel = -1; // District plan lot index; -1 denotes an isolated sample.
    // Explicit authored courtyard, in model-local coordinates. Not an arbitrary road/paving surface.
    std::array<BuildingVector, 4> servicePlaza{};
    bool hasServicePlaza = false;
    NpcOccupation serviceOccupation = NpcOccupation::Count; // Count: infer from facility use.
    ShopKind shop = ShopKind::None;
    RemainingModels::Asset remainingAsset = RemainingModels::Asset::None; // Render-only placement.
    bool useProxyFaces = false; // Keep simple CPU bounds while drawing the shared visual mesh.
};

struct BuildingInstance
{
    BuildingPlacement placement;

    // meshFaceEnd never includes per-facility attachments; faceEnd does.
    size_t faceBegin, meshFaceEnd, faceEnd, obstacleBegin, obstacleEnd, fadeGroup;
    bool active = true;
};

class PrototypeBuildingLibrary
{
public:
    static size_t ModelIndex(BuildingModelKey key);
    const BuildingMesh &Get(BuildingModelKey key);
    BuildingEntrance GetEntrance(const BuildingPlacement &placement);
    static std::vector<BuildingVector> EntranceSidePositions(const BuildingEntrance &entrance, float radius);
    static std::vector<BuildingVector> PlazaEdgePositions(const BuildingPlacement &placement, float radius);
    size_t CachedModelCount() const;
    const RafdoniaAsset *EnvironmentVisual(RafdoniaModels::Environment id);
    const RafdoniaAsset *RemainingVisual(RemainingModels::Asset id);
    const RafdoniaAsset *LabyrinthVisual(LabyrinthModels::Prop id);
    NpcVisual RafdoniaNpc(int ancestry, bool female, int occupation, int outfit, int pose,
                          DistrictNpcLook look = DistrictNpcLook::Standard);

private:
    std::array<BuildingMesh, SharedModelCount> m_models;
    void LoadRafdonia();
    bool m_rafdoniaAttempted = false;
    bool m_labyrinthAttempted = false;
    std::map<unsigned, RafdoniaAsset> m_rafdoniaParts;
    std::map<unsigned, RafdoniaAsset> m_labyrinthProps;
    std::map<size_t, BuildingMesh> m_rafdoniaNpcs;
};
