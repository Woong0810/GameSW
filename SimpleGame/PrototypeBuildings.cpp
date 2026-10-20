#include "stdafx.h"
#include "PrototypeWorld.h"
#include <cmath>
#include <stdexcept>
#include <unordered_set>

void PrototypeWorld::StreetBuilding(V center, int side, int variant, float angle, V stretch, BuildingUse use)
{
    PlaceBuilding({{side, variant},
                   center,
                   angle,
                   stretch,
                   m_districtWorld ? m_activeDistrict
                   : m_marketStudy ? 5
                                   : 0,
                   m_buildingBlock,
                   use});
}

void PrototypeWorld::SetBuildingServicePlaza(V center, float width, float depth)
{
    // Call immediately after the owning StreetBuilding, before actor capture/district transforms.
    if (m_buildingInstances.empty() || !(width > 0 && depth > 0))
        throw std::invalid_argument("Service plaza requires an owning building and positive dimensions");
    auto &p = m_buildingInstances.back().placement;
    const float c = std::cos(p.angle), s = std::sin(p.angle);
    const std::array<V, 4> corners = {{{center.x - width / 2, center.y, center.z - depth / 2},
                                      {center.x + width / 2, center.y, center.z - depth / 2},
                                      {center.x + width / 2, center.y, center.z + depth / 2},
                                      {center.x - width / 2, center.y, center.z + depth / 2}}};
    for (size_t i = 0; i < corners.size(); ++i)
    {
        const float dx = corners[i].x - p.position.x, dz = corners[i].z - p.position.z;
        p.servicePlaza[i] = {(dx * c + dz * s) / p.scale.x, 0, (-dx * s + dz * c) / p.scale.z};
    }
    p.hasServicePlaza = true;
}

void PrototypeWorld::PlaceBuilding(const BuildingPlacement &placement)
{
    ActorScope actor(*this, placement.model.prop == InteriorProp::None ? "Building" : "Interior prop cluster");
    const V scale = placement.scale;

    if (!(scale.x > 0 && scale.y > 0 && scale.z > 0) || !std::isfinite(scale.x) || !std::isfinite(scale.y) ||
        !std::isfinite(scale.z) || !std::isfinite(placement.angle) || !std::isfinite(placement.position.x) ||
        !std::isfinite(placement.position.y) || !std::isfinite(placement.position.z))
        throw std::invalid_argument("Invalid building placement transform");
    const BuildingMesh &mesh = m_buildingLibrary.Get(placement.model);
    m_renderer.PrepareBuildingModel(PrototypeBuildingLibrary::ModelIndex(placement.model), mesh);
    const float cosine = std::cos(placement.angle), sine = std::sin(placement.angle);
    const auto transform = [&](V p) -> V {
        const float x = p.x * scale.x, z = p.z * scale.z;
        return {placement.position.x + x * cosine - z * sine, placement.position.y + p.y * scale.y,
                placement.position.z + x * sine + z * cosine};
    };
    const size_t faceBegin = m_faces.size(), obstacleBegin = m_obstacles.size();

    // Keep CPU faces for exact occlusion tests, sorted transparency and F9-key A/B.
    // Fully opaque model faces use the shared GPU mesh during normal rendering.
    for (const auto &source : mesh.faces)
    {
        Face face = source;
        face.actor = actor.id;

        for (V &p : face.vertices)
            p = transform(p);
        m_faces.push_back(face);
    }

    for (const auto &source : mesh.obstacles)
    {
        Obstacle obstacle = source;
        obstacle.actor = actor.id;
        obstacle.base = transform(obstacle.base);
        obstacle.width *= scale.x;
        obstacle.depth *= scale.z;
        obstacle.height *= scale.y;
        obstacle.angle += placement.angle;
        m_obstacles.push_back(obstacle);
    }

    RegisterFadeBuilding(faceBegin);
    m_buildingInstances.push_back({placement, faceBegin, m_faces.size(), m_faces.size(), obstacleBegin,
                                   m_obstacles.size(), m_fadeBuildings.size() - 1});

    if (placement.model.prop == InteriorProp::None)
        ++m_houses;
}

void PrototypeWorld::FinishBuildingAttachments()
{
    // Call immediately after appending a placed building's signs/porch geometry.
    // Record the complete instance and refresh the one fade group it owns.
    if (m_buildingInstances.empty() || m_fadeBuildings.empty() ||
        m_buildingInstances.back().fadeGroup != m_fadeBuildings.size() - 1)
        throw std::logic_error("Building attachments must follow their owning building");
    auto &instance = m_buildingInstances.back();
    const ActorId owner = m_faces[instance.faceBegin].actor;

    // Direct Tri calls can belong to the enclosing block rather than a prop.
    // Transfer those faces to an attachment; never reparent the block below
    // its own building (which would create a hierarchy cycle).
    std::unordered_set<ActorId> ancestors;

    for (const Actor *parent = m_sceneGraph.Find(owner); parent; parent = m_sceneGraph.Find(parent->Parent()))
        ancestors.insert(parent->Id());
    ActorId sharedAttachment = 0;

    for (size_t i = instance.meshFaceEnd; i < m_faces.size(); ++i)
    {
        auto &face = m_faces[i];
        const ActorId child = face.actor;

        if (child == owner)
            continue;

        if (!child || ancestors.count(child))
        {
            if (!sharedAttachment)
                sharedAttachment = m_sceneGraph.Create("Building attachment", owner);
            face.actor = sharedAttachment;
        }
        else
            m_sceneGraph.Reparent(child, owner);
    }

    m_fadeBuildings.pop_back();
    RegisterFadeBuilding(instance.faceBegin);
    instance.faceEnd = m_faces.size();
    instance.obstacleEnd = m_obstacles.size();
}
