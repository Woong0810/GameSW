#pragma once
#include "PrototypeRenderer.h"
#include "PrototypeBuildingLibrary.h"
#include <array>
#include <cstdint>
#include <vector>

// Rafdonia-only architectural blockout. All geometry is generated locally.
class PrototypeWorld
{
public:
    explicit PrototypeWorld(PrototypeRenderer& renderer);
    void Update(float dt, float horizontal, float vertical, bool fast);
    void Render();
    size_t StaticTriangleCount() const { return m_faces.size(); }
    size_t BuildingModelCount() const { return m_buildingLibrary.CachedModelCount(); }
    size_t BuildingPlacementCount() const { return m_buildingInstances.size(); }
    void Zoom(int direction);
    void Rotate(int direction);
    void Focus(int view);
    void TogglePitch();
    void FollowPlayer();
    void ToggleObservation();
    void ResetStudy();
    void SelectStudy(bool layout);
    void SelectMarketStudy();
    void SelectDistrictPlan();
    void SelectLodgingStudy();
    void SelectDistrictWorld();
    void NextDistrictFacility();
    void ToggleLayoutRoads();
    void ToggleGrid() { m_labels = !m_labels; }
    void ToggleAtmosphere() { m_atmosphere = !m_atmosphere; }
    void ToggleHud() { m_showHud = !m_showHud; }
private:
    using V=BuildingVector;
    using Face=BuildingFace;
    struct Landmark { V position; const wchar_t* name; };
    using Obstacle=BuildingObstacle;
    struct District { const wchar_t* name; V center; std::vector<V> boundary; Color ground; };
    struct Road { V a,b; float width; };
    struct FadeBuilding { size_t begin,end; V minimum,maximum; float opacity=1.f, hold=0.f; };
    struct ProjectedFace { std::array<Point,3> points; std::array<float,3> depth; Color color; float sortDepth; };
    static std::uint32_t Hash(int value);
    static Color Tint(Color color, float amount);
    void Tri(V a,V b,V c,Color color,bool shade=true);
    void Quad(V a,V b,V c,V d,Color color,bool shade=true);
    void Box(V base,float width,float depth,float height,Color color,float angle=0);
    void Cylinder(V base,float radius,float height,Color color,int segments=32,float topRadius=-1);
    void House(V base,float width,float depth,float height,Color roof,float angle,float condition=1.f);
    void Tower(V base,float width,float height);
    void Tree(V base,float height);
    void Arch(V base,float span,float height,float depth,float angle=0);
    void Fountain(V base,float radius);
    void BuildCity();
    void BuildScaleStudy();
    void BuildStreetStudy();
    void BuildMarketStudy();
    void BuildMarketBlock();
    void BuildWorkshopBlock();
    void BuildServiceBlock();
    void BuildGuildBlock();
    void BuildExchangeBlock();
    void BuildBranchBlock();
    void BuildStationBlock();
    void BuildLogisticsBlock();
    void BuildLodgingBlock();
    void GuildBranchSign(V base,float angle=0);
    bool m_lodgingStudy=false;
    void StationCarriage(V base,bool noble,float angle);
    void StationAttendant(V base,float angle,bool seated=false);
    void PaveStudy(float x,float z,float width,float depth,float y,Color color);
    void MarketLamp(V base);
    std::vector<V> m_marketLamps;
    void BuildLayoutStudy();
    void DefineDistrictBoundaries();
    void BuildDistrictPlan();
    void DistrictPlanFocus(int view);
    void DrawDistrictPlanHud();
    struct PlanLot
    {
        const wchar_t* name;
        V center;
        std::array<V,4> boundary;
        Color color;
        bool anchor,hasBranch;
    };
    std::vector<PlanLot> m_planLots;
    struct DistrictChunk
    {
        size_t lot=0,faceBegin=0,faceEnd=0;
        size_t obstacleBegin=0,obstacleEnd=0,instanceBegin=0,instanceEnd=0;
        size_t fadeBegin=0,fadeEnd=0;
        size_t entryRoadBegin=0,entryRoadEnd=0;
        V minimum{},maximum{};
        bool detailed=false,loaded=false,active=false;
    };
    std::vector<DistrictChunk> m_worldChunks;
    std::vector<size_t> m_loadedChunkOrder;
    size_t m_mainRoadCount=0;
    bool m_districtWorld=false;
    struct DistrictCore
    {
        V origin{},offset{},half{},review{};
        std::array<V,2> exits{};
        float exitWidth=12;
        bool hasBranch=false, exitsAlongZ=false;
    };
    static bool DistrictCoreLayout(size_t lot,DistrictCore& core);
    void VisitDistrictCore(size_t lot);
    size_t m_reviewCore=0;
    void LoadDistrictChunk(size_t index);
    void FillDistrictChunk(size_t index);
    void UpdateDistrictChunks();
    void DistrictWorldFocus(int view);
    void DrawDistrictWorldHud();
    void DistrictLink(V a,V b,float width);
    bool m_districtPlan=false,m_planRoads=true;
    void LayoutFocus(int view);
    void DrawLayoutHud();
    void StreetBuilding(V center,int side,int variant,float angle=0,V stretch={1,1,1},
                        BuildingUse use=BuildingUse::Unassigned);
    void PlaceBuilding(const BuildingPlacement& placement);
    void FinishBuildingAttachments();
    PrototypeBuildingLibrary m_buildingLibrary;
    std::vector<BuildingInstance> m_buildingInstances;
    BuildingBlock m_buildingBlock=BuildingBlock::StreetSample;
    void StudyFocus(int view);
    void DrawStudyHud();
    void DrawStudyMeasures();
    bool BuildingOccludesPlayer(const FadeBuilding& building) const;
    void RegisterFadeBuilding(size_t begin);
    void BuildingViewBounds(const FadeBuilding& building,V& minimum,V& maximum) const;
    void UpdateBuildingFade(float dt);
    std::vector<FadeBuilding> m_fadeBuildings;
    std::vector<ProjectedFace> m_transparentFaces;
    static constexpr float OccludedBuildingOpacity=.18f;
    static constexpr float StudyRoadWidth=12.f;
    static constexpr float StudyPlayerHeight=2.f;
    static constexpr float StudyWalkSpeed=2.6f;
    static constexpr float StudyRunSpeed=5.2f;
    bool m_scaleStudy=true;
    bool m_streetStudy=false;
    bool m_marketStudy=false;
    bool m_layoutStudy=false;
    bool m_layoutRoads=false;
    void BuildNoumtree();
    void CityWall(V a,V b,float height);
    void Roadway(V a,V b,float width);
    bool NearRoad(V point,float clearance) const;
    static bool Inside(const std::vector<V>& polygon,float x,float z);
    int DistrictAt(float x,float z) const;
    void Block(V base,float width,float depth,float height,float angle=0);
    bool Ground(float x,float z,float& height) const;
    bool CanStand(V position) const;
    void MovePlayer(float dx,float dz);
    void BuildPlayer();
    float Scale() const;
    V View(V point) const;
    void RefreshViewBasis();
    float m_yawCos=1,m_yawSin=0,m_pitchCos=1,m_pitchSin=0;
    Point Project(V point) const;
    void DrawBackdrop();
    void DrawHud();
    PrototypeRenderer& m_renderer;
    std::vector<Face> m_faces;
    std::vector<Landmark> m_landmarks;
    std::vector<Obstacle> m_obstacles;
    std::vector<V> m_boundary;
    std::vector<District> m_districts;
    std::vector<Road> m_roads;
    V m_player={0,.4f,240};
    float m_facing=3.14159265f, m_stride=0, m_walkZoom=6.f;
    bool m_observing=false, m_moving=false;
    float m_time=0, m_zoom=1, m_yaw=.12f, m_pitch=.65f;
    float m_cameraX=0, m_cameraZ=5, m_cameraHeight=12;
    bool m_labels=false, m_atmosphere=true, m_showHud=true;
    int m_view=1, m_houses=0;
};
