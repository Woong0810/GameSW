#include "stdafx.h"
#include "PrototypeWorld.h"
#include "DistrictLandmarks.generated.h"
#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <utility>

namespace
{
using Environment = RafdoniaModels::Environment;
struct PackedFace
{
    std::array<BuildingVector, 3> points;
    Color color;
    uint32_t material;
};
static_assert(sizeof(PackedFace) == 56);

Environment Exterior(const BuildingPlacement &p)
{
    if (p.model.prop == InteriorProp::Crates) return Environment::Crate;
    if (p.model.prop == InteriorProp::Workbench) return Environment::Worktable;
    if (p.model.prop != InteriorProp::None) return Environment::None;
    if (p.model.variant == 3) return Environment::Temple;
    if (p.model.variant == 4) return Environment::MageTower;
    switch (p.use)
    {
    case BuildingUse::Shop: return Environment::Shop;
    case BuildingUse::Inn: return p.block == BuildingBlock::Services ? Environment::Tavern : Environment::Inn;
    case BuildingUse::Workshop: return Environment::Smithy;
    case BuildingUse::GuildWing: case BuildingUse::GuildBranch: return Environment::BranchGuild;
    case BuildingUse::Administration: return Environment::Administration;
    case BuildingUse::Exchange: return Environment::Exchange;
    case BuildingUse::Warehouse: case BuildingUse::Wholesale: return Environment::Warehouse;
    case BuildingUse::Residence:
        if (p.district == 6) return Environment::FarmHouse;
        if (p.district == 1) return Environment::NobleHouse;
        [[fallthrough]];
    default:
        constexpr Environment houses[] = {Environment::HouseNarrow, Environment::HouseWorn, Environment::HouseTall};
        return houses[(std::clamp)(p.model.variant,0,2)];
    }
}

BuildingVector FitScale(const RafdoniaAsset &asset, BuildingVector size)
{
    return {size.x / (asset.maximum.x-asset.minimum.x), size.y / (asset.maximum.y-asset.minimum.y),
            size.z / (asset.maximum.z-asset.minimum.z)};
}

BuildingVector ApplyVisual(BuildingVector point, BuildingVector position, BuildingVector scale, float c, float s)
{
    const float x = point.x*scale.x, z = point.z*scale.z;
    return {position.x + x*c - z*s, position.y + point.y*scale.y, position.z + x*s + z*c};
}

float Srgb(float value)
{
    return value <= .0031308f ? 12.92f*value : 1.055f*std::pow(value,1.f/2.4f)-.055f;
}

void NpcPose(BuildingVector &point, int pose)
{
    const auto pitch = [&](float angle, float y, float z) {
        const float dy = point.y-y, dz = point.z-z, c = std::cos(angle), s = std::sin(angle);
        point.y = y + c*dy - s*dz;
        point.z = z + s*dy + c*dz;
    };
    if ((pose == 1 || pose == 2) && point.y < .72f)
    {
        const float stride = (pose == 1 ? .19f : -.19f) * (point.x >= 0 ? 1.f : -1.f);
        pitch(stride * (std::clamp)((.72f-point.y)*6.f,0.f,1.f),.72f,0);
        point.y = (std::max)(0.f,point.y);
    }
    else if (pose == 3 && point.x > .26f && point.y > .65f && point.y < 1.23f)
        pitch(-.75f*(std::clamp)((point.x-.26f)*7.f,0.f,1.f),1.17f,0);
}
}

namespace
{
std::map<unsigned, RafdoniaAsset> ReadGeometry(const std::filesystem::path &path, const char *signature,
                                              unsigned first, unsigned last, bool supplemental)
{
    std::ifstream file(path,std::ios::binary | std::ios::ate);
    const auto size = file.tellg();
    if (size < std::streamoff{8} || size > std::streamoff{16*1024*1024})
        return {};
    file.seekg(0);
    char magic[4]{};
    uint32_t assets = 0;
    file.read(magic,4);
    file.read(reinterpret_cast<char *>(&assets),4);
    std::map<unsigned,RafdoniaAsset> loaded;
    const auto readModels = [&] {
        if (!file || std::memcmp(magic,signature,4) || !assets || assets > 300) return false;
        for (uint32_t a=0; a<assets; ++a)
        {
            uint32_t id=0, count=0;
            file.read(reinterpret_cast<char *>(&id),4);
            file.read(reinterpret_cast<char *>(&count),4);
            const bool validId = id >= first && id <= last;
            if (!file || !validId || !count || count > 15000 || loaded.count(id)) return false;
            std::vector<PackedFace> source(count);
            file.read(reinterpret_cast<char *>(source.data()),static_cast<std::streamsize>(count*sizeof(PackedFace)));
            if (!file) return false;
            auto &asset = loaded[id];
            asset.mesh.faces.reserve(count);
            asset.materialSlots.reserve(count);
            asset.minimum = asset.maximum = source.front().points.front();
            for (const auto &face : source)
            {
                if (face.material > (supplemental ? 1u : 4u) ||
                    !(supplemental ? face.color.a >= 0 && face.color.a <= 1 : face.color.a == 1) ||
                    !(face.color.r >= 0 && face.color.r <= 1 && face.color.g >= 0 && face.color.g <= 1 &&
                      face.color.b >= 0 && face.color.b <= 1)) return false;
                for (const auto &p : face.points)
                {
                    if (!(std::abs(p.x) < 200 && std::abs(p.y) < 200 && std::abs(p.z) < 200)) return false;
                    asset.minimum = {(std::min)(asset.minimum.x,p.x),(std::min)(asset.minimum.y,p.y),(std::min)(asset.minimum.z,p.z)};
                    asset.maximum = {(std::max)(asset.maximum.x,p.x),(std::max)(asset.maximum.y,p.y),(std::max)(asset.maximum.z,p.z)};
                }
                asset.mesh.faces.push_back({face.points,face.color});
                asset.materialSlots.push_back(face.material);
                asset.opaque = asset.opaque && face.color.a >= .999f;
            }
            if (id < static_cast<unsigned>(Environment::Count) &&
                (asset.minimum.x == asset.maximum.x || asset.minimum.y == asset.maximum.y ||
                 asset.minimum.z == asset.maximum.z)) return false;
        }
        return file.peek() == std::char_traits<char>::eof();
    };
    if (!readModels()) return {};
    return loaded;
}
}

void PrototypeBuildingLibrary::LoadRafdonia()
{
    if (m_rafdoniaAttempted) return;
    m_rafdoniaAttempted = true;
    wchar_t module[32768]{};
    const DWORD length = GetModuleFileNameW(nullptr,module,32768);
    if (!length || length >= 32768) return;
    const auto root = std::filesystem::path(module).parent_path();
    m_rafdoniaParts = ReadGeometry(root / L"Assets/Rafdonia/v003/geometry.pack", "RFV1", 1, 900, false);
    if (m_rafdoniaParts.empty())
        std::cerr << "[RAFDONIA] Missing/invalid geometry.pack; using the existing models.\n";
    else
        std::cout << "[RAFDONIA] Loaded v003 geometry, " << m_rafdoniaParts.size() << " shared source meshes.\n";
    auto supplemental = ReadGeometry(root / L"Assets/Remaining/v001/geometry.pack", "RMV1",
        RemainingModels::FirstId, RemainingModels::FirstId + RemainingModels::Count - 1, true);
    if (supplemental.empty())
        std::cerr << "[REMAINING] Missing/invalid v001 geometry.pack; using the existing models.\n";
    else
        std::cout << "[REMAINING] Loaded v001 geometry, " << supplemental.size() << " shared source meshes.\n";
    m_rafdoniaParts.merge(supplemental);
}

const RafdoniaAsset *PrototypeBuildingLibrary::EnvironmentVisual(Environment id)
{
    if (id == Environment::None) return nullptr;
    LoadRafdonia();
    const auto found = m_rafdoniaParts.find(static_cast<unsigned>(id));
    return found == m_rafdoniaParts.end() ? nullptr : &found->second;
}

const RafdoniaAsset *PrototypeBuildingLibrary::RemainingVisual(RemainingModels::Asset id)
{
    if (id == RemainingModels::Asset::None) return nullptr;
    LoadRafdonia();
    const auto found = m_rafdoniaParts.find(static_cast<unsigned>(id));
    return found == m_rafdoniaParts.end() ? nullptr : &found->second;
}

const RafdoniaAsset *PrototypeBuildingLibrary::LabyrinthVisual(LabyrinthModels::Prop id)
{
    if (!m_labyrinthAttempted)
    {
        m_labyrinthAttempted = true;
        wchar_t module[32768]{};
        const auto length = GetModuleFileNameW(nullptr, module, static_cast<DWORD>(std::size(module)));
        if (length && length < std::size(module))
            m_labyrinthProps = ReadGeometry(std::filesystem::path(module).parent_path() / L"Assets/Labyrinth/v001/geometry.pack",
                "LBV1", LabyrinthModels::FirstProp, LabyrinthModels::FirstProp + LabyrinthModels::PropCount - 1, true);
        if (m_labyrinthProps.empty())
            std::cerr << "[LABYRINTH] Missing or invalid prop geometry pack.\n";
        else
            std::cout << "[LABYRINTH] Loaded " << m_labyrinthProps.size() << " shared prop meshes.\n";
    }
    const auto found = m_labyrinthProps.find(static_cast<unsigned>(id));
    return found == m_labyrinthProps.end() ? nullptr : &found->second;
}

NpcVisual PrototypeBuildingLibrary::RafdoniaNpc(int ancestry, bool female, int occupation, int outfit, int pose,
                                               DistrictNpcLook districtLook)
{
    LoadRafdonia();
    if (m_rafdoniaParts.empty()) return {};
    if (districtLook != DistrictNpcLook::Standard)
    {
        const size_t index = static_cast<size_t>(districtLook)*2 + static_cast<size_t>(female);
        const auto &entry = DistrictLandmarks::Npcs[index];
        if (entry.ancestry == ancestry && entry.gender == static_cast<int>(female))
        {
            const size_t modelId = DistrictNpcModelBegin + index*4 + static_cast<size_t>((std::clamp)(pose,0,3));
            BuildingVector grip{.425f,.785f,.045f};
            NpcPose(grip,pose);
            grip = {grip.x*entry.scale.x,grip.y*entry.scale.y,grip.z*entry.scale.z};
            const auto cached = m_rafdoniaNpcs.find(modelId);
            if (cached != m_rafdoniaNpcs.end()) return {&cached->second,modelId,grip};
            BuildingMesh model;
            bool complete = true;
            for (unsigned id : entry.parts)
            {
                if (!id) continue;
                const auto found = m_rafdoniaParts.find(id);
                if (found == m_rafdoniaParts.end())
                {
                    complete = false;
                    break;
                }
                for (auto face : found->second.mesh.faces)
                {
                    for (auto &p : face.vertices)
                    {
                        NpcPose(p,pose);
                        p = {p.x*entry.scale.x,p.y*entry.scale.y,p.z*entry.scale.z};
                    }
                    model.faces.push_back(face);
                }
            }
            if (complete)
                return {&m_rafdoniaNpcs.emplace(modelId,std::move(model)).first->second,modelId,grip};
        }
    }
    using namespace RafdoniaModels;
    std::array<size_t,std::size(Recipes)> matches{};
    size_t count=0, explorer=std::size(Recipes);
    for (size_t i=0; i<std::size(Recipes); ++i)
    {
        const auto &r = Recipes[i];
        if (r.ancestry != ancestry || r.gender != static_cast<int>(female)) continue;
        if (r.occupation == static_cast<int>(NpcOccupation::Explorer) && explorer == std::size(Recipes))
            explorer = i;
        if (r.occupation == occupation) matches[count++] = i;
    }
    const unsigned look = static_cast<unsigned>((std::clamp)(outfit,0,3));
    const size_t recipe = count ? matches[look%count] : explorer;
    if (recipe >= std::size(Recipes)) return {};
    const Recipe &r = Recipes[recipe];
    BuildingVector grip{.425f,.785f,.045f}; // Centre of the shared hand part in its unscaled A-pose.
    NpcPose(grip,pose);
    grip = {grip.x*r.scale[0],grip.y*r.scale[1],grip.z*r.scale[2]};
    const size_t modelId = RafdoniaNpcBegin + recipe*16 + look*4 + static_cast<size_t>((std::clamp)(pose,0,3));
    const auto cached = m_rafdoniaNpcs.find(modelId);
    if (cached != m_rafdoniaNpcs.end()) return {&cached->second,modelId,grip};
    const size_t palette = (static_cast<size_t>(r.palette) + look) % std::size(Palettes);
    std::array<Color,4> tints{};
    for (size_t i=0; i<tints.size(); ++i)
    {
        const auto &tint = i == 3 ? Skin[r.skin] : Palettes[palette][i];
        tints[i] = {Srgb(tint[0]),Srgb(tint[1]),Srgb(tint[2]),1};
    }
    BuildingMesh model;
    for (const unsigned index : r.parts)
    {
        if (!index) continue;
        const auto part = m_rafdoniaParts.find(index);
        if (part == m_rafdoniaParts.end()) return {};
        const auto &asset = part->second;
        for (size_t i=0; i<asset.mesh.faces.size(); ++i)
        {
            auto face = asset.mesh.faces[i];
            for (auto &p : face.vertices)
            {
                NpcPose(p,pose);
                p = {p.x*r.scale[0],p.y*r.scale[1],p.z*r.scale[2]};
            }
            const unsigned slot = asset.materialSlots[i];
            if (slot)
            {
                const auto &tint = tints[slot-1];
                face.color = {face.color.r*tint.r,face.color.g*tint.g,face.color.b*tint.b,1};
            }
            model.faces.push_back(face);
        }
    }
    const auto inserted = m_rafdoniaNpcs.emplace(modelId,std::move(model));
    return {&inserted.first->second,modelId,grip};
}

bool PrototypeWorld::DrawRafdoniaBuilding(const BuildingPlacement &placement, float opacity)
{
    if (placement.remainingAsset != RemainingModels::Asset::None)
    {
        const auto *asset = m_buildingLibrary.RemainingVisual(placement.remainingAsset);
        const size_t model = RemainingModelBegin + static_cast<unsigned>(placement.remainingAsset) - RemainingModels::FirstId;
        if (asset && placement.useProxyFaces)
        {
            DrawRafdoniaGeometry(model,*asset,placement,opacity);
            return true;
        }
        return opacity >= .999f && asset && asset->opaque && m_renderer.PrepareBuildingModel(model,asset->mesh) &&
               m_renderer.QueueBuildingMesh(model,placement,opacity);
    }
    using Asset = RemainingModels::Asset;
    const Asset looseProp = placement.model.prop == InteriorProp::Timber ? Asset::stacked_firewood :
                            placement.model.prop == InteriorProp::Laundry ? Asset::laundry_line : Asset::None;
    if (const auto *asset = m_buildingLibrary.RemainingVisual(looseProp))
    {
        DrawRafdoniaGeometry(RemainingModelBegin + static_cast<unsigned>(looseProp) - RemainingModels::FirstId,
                             *asset,placement,opacity);
        return true;
    }
    const Environment id = Exterior(placement);
    const auto *asset = m_buildingLibrary.EnvironmentVisual(id);
    if (!asset) return false;
    const auto &legacy = m_buildingLibrary.Get(placement.model);
    if (legacy.obstacles.empty()) return false;
    const auto &footprint = legacy.obstacles.front();
    auto visual = placement;
    if (placement.model.prop == InteriorProp::Crates)
    {
        const float c = std::cos(placement.angle), s = std::sin(placement.angle);
        visual.scale = FitScale(*asset,{1.1f*placement.scale.x,.88f*placement.scale.y,.95f*placement.scale.z});
        for (const V offset : {V{-.65f,0,0},V{.65f,0,.2f},V{-.65f,.85f,0}})
        {
            visual.position = ApplyVisual(offset,placement.position,placement.scale,c,s);
            visual.position.y -= asset->minimum.y*visual.scale.y;
            DrawRafdoniaGeometry(RafdoniaEnvironmentBegin + static_cast<unsigned>(id),*asset,visual,opacity);
        }
        return true;
    }
    if (placement.model.prop != InteriorProp::None)
    {
        visual.scale = FitScale(*asset,{footprint.width*placement.scale.x,footprint.height*placement.scale.y,
                                       footprint.depth*placement.scale.z});
        visual.position.y -= asset->minimum.y*visual.scale.y;
    }
    else
    {
        // Measure the authored front wall at the door, before any overhanging roof or porch.
        constexpr float front[] = {0,3.14f,2.54f,3.54f,3.14f,3.14f,3.14f,3.14f,2.89f,3.14f,
                                   5.14f,4.14f,4.14f,4.14f,3.14f,12.43f,12.02f};
        const float doorDepth = front[static_cast<unsigned>(id)];
        visual.angle += static_cast<float>(placement.model.side)*1.57079632679f;
        visual.scale = FitScale(*asset,{footprint.depth*placement.scale.z,footprint.height*placement.scale.y,
                                       footprint.width*placement.scale.x});
        visual.scale.z = footprint.width*placement.scale.x/(doorDepth-asset->minimum.z);
        const float depth = std::abs(legacy.entrance.position.x)*placement.scale.x - doorDepth*visual.scale.z;
        visual.position.x -= std::sin(visual.angle)*depth;
        visual.position.z += std::cos(visual.angle)*depth;
        visual.position.y -= asset->minimum.y*visual.scale.y;
    }
    DrawRafdoniaGeometry(RafdoniaEnvironmentBegin + static_cast<unsigned>(id),*asset,visual,opacity);
    return true;
}

void PrototypeWorld::DrawRafdoniaGeometry(size_t model, const RafdoniaAsset &asset,
                                          const BuildingPlacement &visual, float opacity)
{
    if (opacity >= .999f && asset.opaque && m_renderer.PrepareBuildingModel(model,asset.mesh) &&
        m_renderer.QueueBuildingMesh(model,visual,opacity)) return;
    const float c=std::cos(visual.angle),s=std::sin(visual.angle),scale=Scale();
    const float w=static_cast<float>(m_renderer.Width()),h=static_cast<float>(m_renderer.Height());
    for (const auto &face : asset.mesh.faces)
    {
        ProjectedFace result{};
        result.color = face.color;
        result.color.a *= opacity;
        for (size_t i=0; i<3; ++i)
        {
            const auto v = View(ApplyVisual(face.vertices[i],visual.position,visual.scale,c,s));
            result.points[i] = {w*.5f+v.x*scale,h*.5f+v.y*scale};
            result.depth[i] = -v.z/1200.f;
            result.sortDepth += v.z;
        }
        if (result.color.a < .999f)
            m_transparentFaces.push_back(result);
        else
            m_renderer.DepthTriangle(result.points[0],result.points[1],result.points[2],
                                     result.depth[0],result.depth[1],result.depth[2],result.color);
    }
}

bool PrototypeWorld::PlaceRafdoniaProp(Environment id, V base, V size, float angle, Color light)
{
    const auto *asset = m_buildingLibrary.EnvironmentVisual(id);
    if (!asset) return false;
    const auto scale = FitScale(*asset,size);
    const float c=std::cos(angle),s=std::sin(angle);
    const V center{(asset->minimum.x+asset->maximum.x)*.5f,asset->minimum.y,
                   (asset->minimum.z+asset->maximum.z)*.5f};
    const auto point = [&](V p) { return ApplyVisual({p.x-center.x,p.y-center.y,p.z-center.z},base,scale,c,s); };
    for (const auto &face : asset->mesh.faces)
    {
        const auto &p = face.vertices;
        Tri(point(p[0]),point(p[1]),point(p[2]),
            {face.color.r*light.r,face.color.g*light.g,face.color.b*light.b,face.color.a*light.a},false);
    }
    return true;
}

bool PrototypeWorld::PlaceLabyrinthProp(LabyrinthModels::Prop id, V base, V size, float angle, Color light)
{
    const auto *asset = m_buildingLibrary.LabyrinthVisual(id);
    if (!asset) return false;
    const auto scale = FitScale(*asset, size);
    const float c = std::cos(angle), s = std::sin(angle);
    const auto at = [&](V p) { return ApplyVisual(p, base, scale, c, s); };
    for (const auto &face : asset->mesh.faces)
    {
        Tri(at(face.vertices[0]), at(face.vertices[1]), at(face.vertices[2]),
            {face.color.r * light.r, face.color.g * light.g, face.color.b * light.b, face.color.a * light.a}, false);
    }
    return true;
}

bool PrototypeWorld::PlaceRemaining(RemainingModels::Asset id, V origin, V scale, float angle, Color light, float wave)
{
    const auto *asset = m_buildingLibrary.RemainingVisual(id);
    if (!asset) return false;
    const float c = std::cos(angle), s = std::sin(angle);
    const bool essence = id == RemainingModels::Asset::cave_essence_wisp;
    const bool crystal = id == RemainingModels::Asset::cave_crystal_cluster;
    const auto point = [&](V p) {
        if (essence && p.y > .84f)
            p.x += (p.y - .84f) * .30f * std::sin(wave - p.y * 6.f);
        if (crystal)
        {
            // Keep the rock socket at the authored height as the crystals grow above it.
            constexpr float socketTop = .26f;
            p.y = (std::min)(socketTop,p.y) / scale.y + (std::max)(0.f,p.y - socketTop);
        }
        return ApplyVisual(p,origin,scale,c,s);
    };
    for (size_t i = 0; i < asset->mesh.faces.size(); ++i)
    {
        const auto &face = asset->mesh.faces[i];
        const Color color = face.color;
        const bool glow = asset->materialSlots[i] != 0;
        const auto channel = [glow](float factor) { return glow ? (std::max)(.75f,factor) : factor; };
        Tri(point(face.vertices[0]),point(face.vertices[1]),point(face.vertices[2]),
            {color.r*channel(light.r),color.g*channel(light.g),color.b*channel(light.b),color.a*light.a},false);
    }
    return true;
}

bool PrototypeWorld::PlaceRemainingInstance(RemainingModels::Asset id, V origin, V scale, float angle)
{
    const size_t begin = m_faces.size();
    if (!PlaceRemaining(id,origin,scale,angle)) return false;
    BuildingPlacement placement{};
    placement.remainingAsset = id;
    placement.position = origin;
    placement.angle = angle;
    placement.scale = scale;
    m_buildingInstances.push_back({placement, begin, m_faces.size(), m_faces.size(), m_obstacles.size(),
                                   m_obstacles.size(), 0});
    return true;
}

bool PrototypeWorld::PlaceRemainingBoard(RemainingModels::Asset stand, RemainingModels::Asset face, V origin,
                                         V standScale, V faceOffset, V faceScale)
{
    if (!m_buildingLibrary.RemainingVisual(stand) || !m_buildingLibrary.RemainingVisual(face)) return false;
    PlaceRemaining(stand,origin,standScale);
    PlaceRemaining(face,{origin.x + faceOffset.x, origin.y + faceOffset.y, origin.z + faceOffset.z},faceScale);
    return true;
}

Color PrototypeWorld::RemainingSurfaceColor(RemainingModels::Asset id, Color color, int cell)
{
    for (const auto &surface : RemainingModels::Surfaces)
        if (surface.asset == id)
        {
            const auto &sample = surface.colors[Hash(cell) % std::size(surface.colors)];
            const float luminance = .21f * sample[0] + .72f * sample[1] + .07f * sample[2];
            const float tint = .76f + luminance * .62f;
            return {color.r * tint, color.g * tint, color.b * tint, color.a};
        }
    return color;
}
