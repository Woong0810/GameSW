#pragma once
#include "PrototypeRenderer.h"
#include "Actor.h"
#include <array>
#include <cstddef>
#include <vector>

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
    Temple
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
    Temple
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
    int side = 1, variant = 0; // Street variants 0..2; dedicated temple 3.
    InteriorProp prop = InteriorProp::None;
    int npc = -1, pose = 0;
    int ancestry = 0; // Human by default, including fixed facility attendants.
    bool female = false;
    int outfit = 0;
};

struct BuildingMesh
{
    std::vector<BuildingFace> faces;
    std::vector<BuildingObstacle> obstacles;
};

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
    size_t CachedModelCount() const;

private:
    std::array<BuildingMesh, SharedModelCount> m_models;
};
