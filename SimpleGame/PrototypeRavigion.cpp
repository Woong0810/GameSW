#include "stdafx.h"
#include "PrototypeWorld.h"
#include "TownHospitality.h"
#include <cmath>

void PrototypeWorld::BuildRavigionPlaza()
{
    ActorScope plaza(*this, "District 7 dimension square", true);
    m_buildingBlock = BuildingBlock::Market;
    using Asset = RemainingModels::Asset;
    const Color paving = {.42f, .43f, .42f, 1}, border = {.58f, .57f, .51f, 1};
    const Color iron = {.18f, .21f, .22f, 1}, wood = {.31f, .23f, .16f, 1};

    // The portal area is a flat assembly ground: no fountain or impassable pedestal.
    PaveStudy(0, 0, 68, 84, .025f, paving);
    PaveStudy(0, 0, 12, 84, .03f, border);
    PaveStudy(0, 0, 68, 12, .032f, border);
    // Navigation lanes share the flat square; their surfaces are already paved.
    RoadStrip({{0, 0, -41}, {0, 0, 41}}, 12, .03f, border, false);
    RoadStrip({{-33, 0, 0}, {33, 0, 0}}, 12, .032f, border, false);
    if (!PlaceRemaining(Asset::city_portal_inlay,{0,.085f,0}))
    {
        Cylinder({0, .035f, 0}, 14, .015f, border, 48);
        Cylinder({0, .055f, 0}, 12.6f, .015f, {.27f, .31f, .33f, 1}, 48);
        Cylinder({0, .075f, 0}, 10.9f, .015f, paving, 48);
        for (int i = 0; i < 8; ++i)
        {
            const float a = i * .78539816339f;
            Box({std::cos(a) * 11.6f, .095f, std::sin(a) * 11.6f}, .7f, .7f, .02f, {.48f, .55f, .57f, 1}, a);
        }
    }
    PortalVisual({0, .1f, 0});
    m_portalApproach = {0, .04f, 0};
    AddLandmark({{0, 7, 0}, L"차원 포탈"});
    AddLandmark({{0, .2f, 22}, L"원정 집결로"});
    for (float x : {-7.f, 7.f})
    {
        ActorScope guard(*this, "Dimension square guard", true);
        StationAttendant({x, 0, 5}, 0);
        if (!m_buildingLibrary.RafdoniaNpc(0,false,static_cast<int>(RafdoniaModels::LegacyNpc::Guard),0,0).mesh)
        {
            Box({x, .8f, 5}, .8f, .6f, .6f, {.35f, .40f, .44f, 1});
            Box({x, 1.65f, 5}, .6f, .55f, .35f, {.44f, .47f, .49f, 1});
        }
        const auto &spear = m_renderer.CombatMesh(CombatModels::Spear);
        if (spear.empty())
        {
            Box({x + .7f, 0, 5}, .08f, .08f, 3, wood);
            Cylinder({x + .7f, 3, 5}, .15f, .45f, border, 4, 0);
        }
        else
        {
            const auto at = [x](const auto &v) -> V {
                return {x + .425f + v.position[0], .93f + v.position[1] * 1.55f, 5.045f + v.position[2]};
            };
            for (size_t i = 0; i < spear.size(); i += 3)
            {
                const auto &c = spear[i].color;
                Tri(at(spear[i]),at(spear[i+1]),at(spear[i+2]),{c[0],c[1],c[2],c[3]},false);
            }
        }
        Block({x, 0, 5}, 1.7f, .8f, 3.5f);
        AddLandmark({{x, 2.6f, 5}, L"차원광장 경비병"});
    }

    // All service facades open towards the assembly ground's camera-facing side.
    StreetBuilding({-22, 0, -27}, 1, 0, -1.57079632679f, {1, 1, 1}, BuildingUse::GuildBranch);
    GuildBranchSign({-22, 3.5f, -21.5f});
    FinishBuildingAttachments();
    AddLandmark({{-22, 4, -20}, L"차원광장 탐험가 길드 일반 지부"});
    StreetBuilding({22, 0, -27}, 1, 0, -1.57079632679f, {1, 1, 1}, BuildingUse::Shop);
    m_buildingInstances.back().placement.shop = ShopKind::Supplies;
    AddLandmark({{22, 4, -20}, L"원정 보급 잡화점"});

    for (float x : {-29.f, 29.f})
        for (float z : {-34.f, -17.f, 17.f, 34.f})
            MarketLamp({x, 0, z});

    for (float x : {-24.f, 24.f})
        for (float z : {-12.f, 12.f})
        {
            ActorScope bench(*this, "Expedition waiting bench");
            if (!PlaceRafdoniaProp(RafdoniaModels::Environment::Bench,{x,0,z},{4,1.15f,.8f}))
            {
                Box({x, .45f, z}, 4, .6f, .15f, wood);
                Box({x, .6f, z + .25f}, 4, .15f, .55f, wood);
            }
            Block({x, 0, z}, 4, .8f, 1.15f);
        }

    for (float x : {-22.f, 22.f})
    {
        ActorScope notice(*this, "Expedition notice board");
        const bool imported = PlaceRemainingBoard(Asset::notice_stand,
            x < 0 ? Asset::board_face_party : Asset::board_face_cave,{x,0,35},{1,1,1},{0,1.1f,.0972f});
        for (float side : {-1.4f, 1.4f})
        {
            if (!imported) Box({x + side, 0, 35}, .18f, .18f, 2.5f, iron);
            Block({x + side, 0, 35}, .25f, .25f, 2.5f);
        }
        if (!imported) Box({x, 1.1f, 35}, 3.2f, .18f, 1.3f, wood);
        Block({x, 0, 35}, 3.2f, .3f, 2.4f);
    }
    AddLandmark({{-22, 3, 35}, L"파티 모집 게시판"});
    AddLandmark({{22, 3, 35}, L"미궁 개방 안내 · 매월 1일 자정"});
}

void PrototypeWorld::TravelDistrict()
{
    // Scene switches retain the expedition wallet and clock; K still explicitly resets a scene.
    const auto inventory = m_inventory;
    const auto stats = m_playerStats;
    const auto policy = m_exchangePolicy;
    const auto messages = m_systemMessages;
    const double minutes = m_gameMinutes;
    const bool paused = m_npcPaused;
    const float speed = m_playerSpeedMultiplier;
    SelectDistrictWorld(m_activeDistrict == 7 ? 5 : 7);
    m_inventory = inventory;
    m_playerStats = stats;
    m_exchangePolicy = policy;
    m_systemMessages = messages;
    m_gameMinutes = minutes;
    m_npcPaused = paused;
    m_playerSpeedMultiplier = speed;
    m_player = {m_districtGate.x, .04f, m_districtGate.z};
    m_reviewCore = 10; // Both districts now have ten facilities; next G visits the receiving district's square.
    m_stride = 0;
    m_moving = false;
    DistrictWorldFocus(2);
    SyncPlayerActor();
    SyncActors();
    m_systemMessages.Push(m_activeDistrict == 7 ? L"7구역 라비기온에 도착했습니다. G로 차원광장과 시설을 확인하세요."
                                                : L"5구역 컴멜비에 도착했습니다.");
}

bool PrototypeWorld::InteractDistrict()
{
    if (!m_districtWorld || m_observing || m_dialogueNpc || m_transportMenu >= 0 || m_inventoryOpen)
        return false;

    if (std::hypot(m_player.x - m_districtGate.x, m_player.z - m_districtGate.z) < 8.f)
    {
        TravelDistrict();
        return true;
    }
    if (NearDimensionPortal())
    {
        if (TownHospitality::EntranceOpen(m_gameMinutes))
            EnterCrystalCave();
        else
            m_systemMessages.Push(L"[미궁] 다음 개방은 " +
                TownHospitality::DateTime(TownHospitality::NextOpening(m_gameMinutes)) + L"입니다.");
        return true;
    }
    return false;
}

bool PrototypeWorld::NearDimensionPortal() const
{
    if (!m_districtWorld || m_activeDistrict != 7 || m_observing || m_dialogueNpc || m_transportMenu >= 0 ||
        m_inventoryOpen || !ActorActive(m_playerActor) || m_worldChunks.size() <= 11 || !m_worldChunks[11].loaded ||
        !m_worldChunks[11].active)
        return false;

    // The center is transformed together with the visible portal in LoadDistrictChunk.
    // Accept approach from either side, including standing in the portal itself.
    return std::hypot(m_player.x - m_portalApproach.x, m_player.z - m_portalApproach.z) <= 8.f &&
           std::abs(m_player.y - m_portalApproach.y) < 2.f;
}
