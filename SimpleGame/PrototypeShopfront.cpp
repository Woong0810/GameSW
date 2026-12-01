#include "stdafx.h"
#include "PrototypeWorld.h"
#include <cmath>

void PrototypeWorld::AddShopfrontDetails(const BuildingPlacement &placement, unsigned seed)
{
    if (placement.use != BuildingUse::Shop || placement.model.variant == 2)
        return;

    ActorScope frontage(*this, "Shopfront display");
    const float c = std::cos(placement.angle), s = std::sin(placement.angle);
    const auto at = [&](float u, float y, float v) -> V {
        // Same frontage coordinates as StreetMeshBuilder: u along the facade,
        // v away from the street. Preserve nonuniform placement proportions.
        const float x = placement.model.side * (v - 4) * placement.scale.x;
        const float z = u * placement.scale.z;
        return {placement.position.x + x * c - z * s, placement.position.y + y * placement.scale.y,
                placement.position.z + x * s + z * c};
    };
    const auto box = [&](float u, float y, float v, float width, float depth, float height, Color color) {
        Box(at(u, y, v), depth * placement.scale.x, width * placement.scale.z, height * placement.scale.y, color,
            placement.angle);
    };
    const Color wood = {.34f, .24f, .15f, 1}, edge = {.47f, .34f, .21f, 1};
    const Color cloth = seed % 2 ? Color{.37f, .25f, .22f, 1} : Color{.29f, .34f, .25f, 1};

    // Offset the selling area beside the door (u=0). All additions stay inside
    // the existing mesh envelope used by the infill clearance calculation.
    if (!m_buildingLibrary.EnvironmentVisual(RafdoniaModels::Environment::Shop))
    {
        Quad(at(1.95f, 2.8f, -1.05f), at(3.9f, 2.8f, -1.05f), at(3.9f, 3.1f, -.16f), at(1.95f, 3.1f, -.16f),
             cloth, false);
        Quad(at(1.95f, 2.63f, -1.05f), at(3.9f, 2.63f, -1.05f), at(3.9f, 2.8f, -1.05f), at(1.95f, 2.8f, -1.05f),
             cloth, false);
    }
    using Asset = RemainingModels::Asset;
    const float frontAngle = placement.angle + static_cast<float>(placement.model.side) * 1.5707963f;
    const V furnitureScale{placement.scale.z,placement.scale.y,placement.scale.x};
    const bool detailed = PlaceRemaining(Asset::shop_display_table,at(2.9f,0,-.64f),furnitureScale,frontAngle);
    if (!detailed)
    {
        box(2.9f, .68f, -.64f, 1.75f, .88f, .13f, edge);
        for (float u : {2.2f, 3.6f})
            box(u, 0, -.64f, .12f, .65f, .68f, wood);
    }
    Block(at(2.9f, 0, -.64f), .88f * placement.scale.x, 1.75f * placement.scale.z, 1.1f * placement.scale.y,
          placement.angle);

    constexpr Asset produce[] = {Asset::produce_bread,Asset::produce_herbs,Asset::produce_apples};
    const Color goods = seed % 3 == 0   ? Color{.54f, .41f, .24f, 1}
                        : seed % 3 == 1 ? Color{.34f, .40f, .25f, 1}
                                        : Color{.49f, .30f, .24f, 1};

    if (!detailed || !PlaceRemaining(produce[seed % std::size(produce)],at(2.9f,.81f,-.64f),
        {furnitureScale.x*1.65f,furnitureScale.y*.72f,furnitureScale.z*.48f},frontAngle))
        for (float u : {2.3f, 2.9f, 3.5f})
            box(u, .81f, -.64f, .42f, .5f, .23f, goods);
    if (!PlaceRemaining(Asset::shop_display_chest,at(-2.8f,0,-.6f),furnitureScale,frontAngle))
    {
        box(-2.8f, 0, -.6f, 1.05f, .7f, .63f, wood);
        box(-2.8f, .63f, -.6f, 1.1f, .73f, .08f, edge);
        for (float u : {-3.18f, -2.42f})
            box(u, .05f, -.965f, .07f, .02f, .53f, edge);
    }
    Block(at(-2.8f, 0, -.6f), .73f * placement.scale.x, 1.1f * placement.scale.z, .71f * placement.scale.y,
          placement.angle);

    // Shared GPU building geometry stays intact; the entire frontage fades
    // and transforms with its building through the existing attachment path.
    FinishBuildingAttachments();
}
