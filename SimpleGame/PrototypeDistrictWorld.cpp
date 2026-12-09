#include "stdafx.h"
#include "PrototypeWorld.h"
#include "DistrictLandmarks.generated.h"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <stdexcept>
#include <unordered_set>
#include <utility>

static_assert(CityDistricts::OuterWallHeight > MageTowerDimensions::Height);
static_assert(CityDistricts::DistrictWallHeight > MageTowerDimensions::Height);

void PrototypeWorld::SelectDistrictWorld(int district)
{
    if (CityDistricts::Exists(district))
        m_activeDistrict = district;
    m_districtWorld = true;
    m_cityDistricts = {};
    for (auto &cell : m_cityWallGrid) cell.clear();
    m_worldChunks.clear();
    m_loadedChunkOrder.clear();
    m_districtBridges.clear();
    m_faces.clear();
    m_obstacles.clear();
    m_landmarks.clear();
    m_roads.clear();
    m_fadeBuildings.clear();
    m_buildingInstances.clear();
    m_planLots.clear();
    m_houses = 0;
    ResetActors();

    DefineDistrictBoundaries();
    const bool roads = m_planRoads;
    m_planRoads = true;
    const auto planToWorld = [](V p) -> V { return {2*p.x,.08f*p.y,2*p.z}; };
    for (int number = CityDistricts::First; number <= CityDistricts::Last; ++number)
    {
        auto &outline = m_districts[number-1];
        auto &runtime = CityDistrict(number);
        const size_t faceBegin = m_faces.size(), lotBegin = m_planLots.size();
        runtime.groundFaceBegin = faceBegin;
        runtime.minimum = {1.e30f,0,1.e30f};
        runtime.maximum = {-1.e30f,0,-1.e30f};
        runtime.roadBegin = m_roads.size();
        AppendDistrictPlan(number,outline,true);
        runtime.roadEnd = m_roads.size();
        runtime.groundFaceEnd = m_faces.size();
        for (size_t i = faceBegin; i < m_faces.size(); ++i)
            for (V &p : m_faces[i].vertices)
            {
                p = planToWorld(p);
                runtime.minimum.x = (std::min)(runtime.minimum.x,p.x);
                runtime.minimum.z = (std::min)(runtime.minimum.z,p.z);
                runtime.maximum.x = (std::max)(runtime.maximum.x,p.x);
                runtime.maximum.z = (std::max)(runtime.maximum.z,p.z);
            }
        for (size_t i = runtime.roadBegin; i < runtime.roadEnd; ++i)
        {
            auto &road = m_roads[i];
            road.a = planToWorld(road.a);
            road.b = planToWorld(road.b);
            road.width *= 2;
            road.surfaceY *= .08f;
        }
        for (size_t i = lotBegin; i < m_planLots.size(); ++i)
        {
            auto &lot = m_planLots[i];
            lot.center = planToWorld(lot.center);
            for (V &p : lot.boundary) p = planToWorld(p);
            DistrictChunk chunk;
            chunk.district = number;
            chunk.lot = i-lotBegin;
            chunk.detailed = true;
            chunk.minimum = chunk.maximum = lot.boundary[0];
            for (V p : lot.boundary)
            {
                chunk.minimum.x = (std::min)(chunk.minimum.x,p.x);
                chunk.maximum.x = (std::max)(chunk.maximum.x,p.x);
                chunk.minimum.z = (std::min)(chunk.minimum.z,p.z);
                chunk.maximum.z = (std::max)(chunk.maximum.z,p.z);
            }
            chunk.minimum.y = 0;
            chunk.maximum.y = number == 7 && chunk.lot == 18 ? MageTowerDimensions::Height :
                number == 1 && chunk.lot == CityDistricts::PlazaLot ? 55.f : 25.f;
            m_worldChunks.push_back(chunk);
        }
        outline.center = {outline.center.x*8,0,outline.center.z*8};
        for (V &p : outline.boundary) p = {p.x*8,0,p.z*8};
    }
    for (V &p : m_boundary) p = {p.x*8,0,p.z*8};
    ConnectDistrictRoads();
    m_planRoads = roads;

    for (size_t i = 0; i < m_boundary.size(); i += 2)
        AddCityWall(m_boundary[i],m_boundary[(i+2)%m_boundary.size()],CityDistricts::OuterWallHeight);

    m_districtPlan = m_layoutStudy = m_lodgingStudy = m_streetStudy = false;
    m_marketStudy = m_scaleStudy = m_labels = true;
    ResetStudy();
}

int PrototypeWorld::CityWallCell(float coordinate)
{
    const float fromEdge = coordinate + CityDistricts::WorldRadius + CityWallCellSize;
    return (std::clamp)(static_cast<int>(std::floor(fromEdge/CityWallCellSize)),0,CityWallCells-1);
}

void PrototypeWorld::AddCityWall(V start, V end, float height)
{
    const float dx = end.x-start.x, dz = end.z-start.z;
    const float length = std::hypot(dx,dz);
    if (length < .01f) return;
    ActorScope wall(*this,"City wall segment");
    const V center{(start.x+end.x)*.5f,0,(start.z+end.z)*.5f};
    constexpr float depth = 4.f, crownDepth = 5.f;
    const float angle = std::atan2(dz,dx), width = length+.1f;
    const size_t begin = m_faces.size(), obstacle = m_obstacles.size();
    Box(center,width,crownDepth,height+.5f,{.30f,.32f,.33f,1},angle);
    RegisterFadeBuilding(begin);

    // The proxy defines bounds and an occlusion silhouette; the renderer shares the decorative mesh.
    BuildingPlacement placement{};
    placement.position = center;
    placement.angle = angle;
    placement.scale = {width/18.251194f,(height+.5f)/30.5f,1};
    placement.remainingAsset = RemainingModels::Asset::city_outer_wall;
    placement.useProxyFaces = true;
    m_buildingInstances.push_back({placement,begin,m_faces.size(),m_faces.size(),
        obstacle,obstacle,m_fadeBuildings.size()-1});

    Block(center,width,depth,height,angle);
    const float c = std::abs(dx)/length, s = std::abs(dz)/length;
    const float spanX = (c*width+s*depth)*.5f, spanZ = (s*width+c*depth)*.5f;
    for (int z = CityWallCell(center.z-spanZ); z <= CityWallCell(center.z+spanZ); ++z)
        for (int x = CityWallCell(center.x-spanX); x <= CityWallCell(center.x+spanX); ++x)
            m_cityWallGrid[z*CityWallCells+x].push_back(obstacle);
}

void PrototypeWorld::ConnectDistrictRoads()
{
    constexpr float Pi = 3.14159265359f;
    constexpr float gateHalf = CityDistricts::DistrictGateWidth*.5f;
    constexpr float approach = 18.f;
    const float innerRadius = 720.f * std::sqrt(.70f);
    constexpr float middleRadius = 1400.f, outerRadius = CityDistricts::WorldRadius;
    const auto point = [Pi](float radius, float degrees) -> V {
        const float angle = degrees*Pi/180.f;
        return {radius*std::cos(angle),0,radius*std::sin(angle)};
    };
    const auto closest = [&](int district,V seam) -> V {
        const auto &range = CityDistrict(district);
        float best = 1.e30f;
        V result = seam;
        for (size_t i = range.roadBegin; i < range.roadEnd; ++i)
        {
            const auto &r = m_roads[i];
            const float x = r.b.x-r.a.x, z = r.b.z-r.a.z;
            const float t = (std::clamp)(((seam.x-r.a.x)*x+(seam.z-r.a.z)*z)/(x*x+z*z),0.f,1.f);
            const V p = {r.a.x+x*t,0,r.a.z+z*t};
            const float cost = (p.x-seam.x)*(p.x-seam.x)+(p.z-seam.z)*(p.z-seam.z);
            if (cost < best) { best = cost; result = p; }
        }
        return result;
    };
    const auto connect = [&](int a,int b,V seam,V normal) {
        V left{seam.x+approach*normal.x,0,seam.z+approach*normal.z};
        V right{seam.x-approach*normal.x,0,seam.z-approach*normal.z};
        if (!Inside(m_districts[a-1].boundary,left.x,left.z)) std::swap(left,right);
        RoadStrip({closest(a,left),left,right,closest(b,right)},CityDistricts::DistrictRoadWidth,.023f,
                  {.43f,.44f,.41f,1},true,true);
    };
    const auto curvedBoundary = [&](int a,int b,float radius,int start,int end) {
        const float middle = (start+end)*.5f;
        const float halfAngle = std::asin(gateHalf/radius)*180.f/Pi;
        const auto wallArc = [&](float from,float to) {
            const int count = static_cast<int>(std::ceil((to-from)/2.f));
            V previous = point(radius,from);
            for (int i = 1; i <= count; ++i)
            {
                const V next = point(radius,from+(to-from)*static_cast<float>(i)/static_cast<float>(count));
                AddCityWall(previous,next,CityDistricts::DistrictWallHeight);
                previous = next;
            }
        };
        wallArc(static_cast<float>(start),middle-halfAngle);
        wallArc(middle+halfAngle,static_cast<float>(end));
        connect(a,b,point(radius,middle),point(1.f,middle));
    };
    const auto straightBoundary = [&](int a,int b,V start,V end) {
        const float length = std::hypot(end.x-start.x,end.z-start.z);
        const V along{(end.x-start.x)/length,0,(end.z-start.z)/length};
        const auto at = [&](float distance) -> V {
            return {start.x+along.x*distance,0,start.z+along.z*distance};
        };
        const auto wallLine = [&](float from,float to) {
            const int count = static_cast<int>(std::ceil((to-from)/50.f));
            V previous = at(from);
            for (int i = 1; i <= count; ++i)
            {
                const V next = at(from+(to-from)*static_cast<float>(i)/static_cast<float>(count));
                AddCityWall(previous,next,CityDistricts::DistrictWallHeight);
                previous = next;
            }
        };
        const float middle = length*.5f;
        wallLine(0,middle-gateHalf);
        wallLine(middle+gateHalf,length);
        connect(a,b,at(middle),{-along.z,0,along.x});
    };
    for (int i = 2; i <= 6; ++i)
    {
        const auto &d = CityDistricts::Plan(i);
        curvedBoundary(1,i,innerRadius,d.innerStart,d.innerEnd);
    }
    // Each pair shares an authored side or an interval along the middle ring.
    for (int i = 2; i <= CityDistricts::Last; ++i)
        for (int j = i+1; j <= CityDistricts::Last; ++j)
        {
            const auto &a = CityDistricts::Plan(i);
            const auto &b = CityDistricts::Plan(j);
            const bool outer = CityDistricts::IsOuter(i);
            if (outer == CityDistricts::IsOuter(j))
            {
                const auto same = [](int x,int y) { return (x-y)%360 == 0; };
                const auto join = [&](int inner,int outside) {
                    const V p = point(outer ? middleRadius : innerRadius,static_cast<float>(inner));
                    const V q = point(outer ? outerRadius : middleRadius,static_cast<float>(outside));
                    straightBoundary(i,j,p,q);
                };
                if (same(a.innerStart,b.innerEnd)) join(a.innerStart,a.outerStart);
                else if (same(a.innerEnd,b.innerStart)) join(a.innerEnd,a.outerEnd);
                continue;
            }
            for (int shift : {-360,0,360})
            {
                const int low = (std::max)(a.outerStart,b.innerStart+shift);
                const int high = (std::min)(a.outerEnd,b.innerEnd+shift);
                if (high > low) curvedBoundary(i,j,middleRadius,low,high);
            }
        }
}

void PrototypeWorld::UpdatePlayerDistrict()
{
    if (Inside(m_districts[m_activeDistrict-1].boundary,m_player.x,m_player.z)) return;
    const int index = DistrictAt(m_player.x,m_player.z);
    if (index < 0) return;
    m_activeDistrict = index+1;
    m_reviewCore = CityDistricts::FacilityTour.size() - 1;
    m_transportMenu = m_transportDestination = m_districtCarriagePage = -1;
    m_systemMessages.Push(std::wstring(CityDistricts::Plan(m_activeDistrict).name)+L"에 들어섰습니다.");
}


void PrototypeWorld::BuildDistrictLandmark(size_t lot)
{
    using namespace DistrictLandmarks;
    const bool first = lot == CityDistricts::PlazaLot;
    const bool palace = m_activeDistrict == 1 && first;
    const bool irrigation = m_activeDistrict == 6 && first;
    const auto range = [](const auto &pieces) { return std::make_pair(std::begin(pieces),std::end(pieces)); };
    const auto [begin,end] = palace ? range(Palace) : irrigation ? range(Irrigation) :
        m_activeDistrict == 1 ? range(Boulevard) : range(Resort);
    const V origin{0, .024f, palace ? -12.f : 0.f};
    const float size = palace ? 1.3f : 1.f;
    const auto at = [&](V point) -> V {
        return {origin.x + point.x*size, origin.y + point.y*size, origin.z + point.z*size};
    };

    for (auto it = begin; it != end; ++it)
    {
        const auto &piece = *it;
        using Environment = RafdoniaModels::Environment;
        const auto *asset = piece.asset == Asset::None ? m_buildingLibrary.EnvironmentVisual(piece.environment) :
            m_buildingLibrary.RemainingVisual(piece.asset);
        if (!asset) continue;
        V p = at(piece.position);
        const V scale{piece.scale.x*size,piece.scale.y*size,piece.scale.z*size};
        const auto key = piece.asset;
        if (key == Asset::gnome_canal_water_straight || key == Asset::gnome_canal_water_end ||
            key == Asset::kiarbis_pond_water_center || key == Asset::kiarbis_pond_water_shallows)
            p.y = (std::max)(p.y, .061f - asset->minimum.y * scale.y);
        if (key == Asset::None)
        {
            const auto a = asset->minimum, b = asset->maximum;
            const float x = (a.x+b.x)*.5f*scale.x, z = (a.z+b.z)*.5f*scale.z;
            const float c = std::cos(piece.angle), s = std::sin(piece.angle);
            PlaceRafdoniaProp(piece.environment,{p.x+x*c-z*s,p.y+a.y*scale.y,p.z+x*s+z*c},
                {(b.x-a.x)*scale.x,(b.y-a.y)*scale.y,(b.z-a.z)*scale.z},piece.angle);
        }
        else
            PlaceRemainingInstance(key,p,scale,piece.angle);

        const bool solid = key == Asset::carnon_palace_core || key == Asset::carnon_palace_wing_left ||
            key == Asset::carnon_palace_wing_right || key == Asset::carnon_palace_corner_tower ||
            key == Asset::carnon_checkpoint_gate_left || key == Asset::carnon_checkpoint_gate_right ||
            key == Asset::carnon_checkpoint_booth || key == Asset::carnon_checkpoint_fence ||
            key == Asset::carnon_plaza_fountain || key == Asset::gnome_windmill_tower ||
            key == Asset::gnome_watermill_house || key == Asset::gnome_barn || key == Asset::gnome_granary ||
            key == Asset::kiarbis_estate_front || key == Asset::kiarbis_estate_gate_left ||
            key == Asset::kiarbis_estate_gate_right || key == Asset::kiarbis_spring_basin ||
            key == Asset::kiarbis_arena_stable ||
            piece.environment == Environment::FarmHouse || piece.environment == Environment::NobleHouse ||
            piece.environment == Environment::Administration || piece.environment == Environment::Shop;
        if (!solid) continue;
        const auto a = asset->minimum, b = asset->maximum;
        const float x = (a.x+b.x)*.5f*scale.x, z = (a.z+b.z)*.5f*scale.z;
        const float c = std::cos(piece.angle), s = std::sin(piece.angle);
        Block({p.x+x*c-z*s,p.y+a.y*scale.y,p.z+x*s+z*c},
            (b.x-a.x)*scale.x,(b.z-a.z)*scale.z,(b.y-a.y)*scale.y,piece.angle);
    }

    if (palace)
    {
        // Keep the inner grounds closed even when the scene was started without the pack.
        const V guardLine = at({0,0,16.6f});
        Block(at({0,0,0}),42.f*size,33.2f*size,2.5f);
        for (float x : {-3.2f,3.2f})
        {
            const V post = at({x,0,18.7f});
            StationAttendant(post,0,false,RafdoniaModels::LegacyNpc::Guard);
            Block(post,.65f,.65f,1.8f);
        }
        AddLandmark({{guardLine.x,2.8f,guardLine.z}, L"카르논 왕궁 · 출입 제한"});
    }
    else if (irrigation)
    {
        for (const auto &span : std::array<std::array<float,2>,3>{{{-11.f,-10.3f},{-6.4f,2.2f},{3.8f,11.f}}})
            Block(at({0,0,(span[0]+span[1])*.5f}),2.f,span[1]-span[0],.65f);
        // The rail meshes contain both sides. Two thin blockers leave the deck open.
        for (float sign : {-1.f,1.f})
        {
            Block(at({0,.31f,3.f+sign*.79f}),3.05f,.12f,.92f);
            Block(at({0,.56f,-8.35f+sign*1.82f}),3.f,.14f,.93f);
        }
        m_districtBridges.push_back({at({0,0,3}),0,.66f,1.5f,1.5f,.31f});
        m_districtBridges.push_back({at({0,0,-8.35f}),0,1.7f,1.5f,2.1f,.56f});
        AddLandmark({at({-8,2,7}),L"노움트리 농경 마을"});
        AddLandmark({at({7,2,-4}),L"관개 수로와 방앗간"});
    }
    else if (m_activeDistrict == 6)
    {
        AddLandmark({at({0,2,-3.8f}),L"키아르비스 저택 · 출입 제한"});
        AddLandmark({at({-8,2,0}),L"키아르비스 정원과 온천"});
        AddLandmark({at({13,2,2}),L"승마장"});
        AddLandmark({at({0,2,10}),L"낚시터"});
    }
    else
        AddLandmark({at({0,2,12}),L"카르논 공공 대로"});
}

void PrototypeWorld::RoadStrip(const std::vector<V> &path, float width, float y, Color color, bool visible,
                               bool sidewalks)
{
    if (path.size() < 2 || width <= 0)
        return;

    std::vector<V> points;

    for (V p : path)
        if (points.empty() || std::hypot(p.x - points.back().x, p.z - points.back().z) > .001f)
            points.push_back(p);

    if (points.size() < 2)
        return;

    ActorScope actor(*this, "Road strip", false);
    const size_t firstRoad = m_roads.size();
    std::vector<V> normals, left, right;

    for (size_t i = 1; i < points.size(); ++i)
    {
        const V a = points[i - 1], b = points[i];
        const float length = std::hypot(b.x - a.x, b.z - a.z);
        normals.push_back({-(b.z - a.z) / length, 0, (b.x - a.x) / length});

        // Navigation and building clearance use precisely the rendered centerline.
        m_roads.push_back({a, b, width, actor.id, y, color, visible});
    }

    if (!visible)
        return;

    for (size_t i = 0; i < points.size(); ++i)
    {
        V offset = normals[i == points.size() - 1 ? i - 1 : i];
        float extent = width * .5f;

        if (i > 0 && i + 1 < points.size())
        {
            const V a = normals[i - 1], b = normals[i];
            const float nx = a.x + b.x, nz = a.z + b.z, length = std::hypot(nx, nz);

            if (length > .001f)
            {
                offset = {nx / length, 0, nz / length};

                // Bounded miter avoids spikes at acute turns. Both neighbouring
                // quads use exactly the same cross-section, so no cracks open.
                extent /= (std::max)(.5f, offset.x * b.x + offset.z * b.z);
            }
        }

        left.push_back({points[i].x + offset.x * extent, y, points[i].z + offset.z * extent});
        right.push_back({points[i].x - offset.x * extent, y, points[i].z - offset.z * extent});
    }

    for (size_t i = 1; i < points.size(); ++i)
        Quad(left[i - 1], right[i - 1], right[i], left[i],
             RemainingSurfaceColor(RemainingModels::Asset::city_road_repeat, color,
                                   static_cast<int>(points[i].x + points[i].z * 251)), false);

    if (sidewalks)
    {
        // Partition the existing reserved road width instead of widening into
        // building plots. Planning units become two metres in the city view.
        ActorScope pavement(*this, "Sidewalk", false);
        const float walkWidth = (std::min)(.9f, width * .15f), kerbWidth = .08f;
        const Color paving = {.53f, .53f, .48f, 1}, kerb = {.63f, .61f, .54f, 1};
        const auto inset = [&](V outer, V center, float distance) -> V {
            const float ratio = 1 - distance / (width * .5f);
            return {center.x + (outer.x - center.x) * ratio, y + .02f, center.z + (outer.z - center.z) * ratio};
        };

        for (size_t i = 1; i < points.size(); ++i)
            for (int side = 0; side < 2; ++side)
            {
                const auto &edge = side == 0 ? left : right;
                const V a = inset(edge[i - 1], points[i - 1], 0), b = inset(edge[i], points[i], 0);
                const V c = inset(edge[i], points[i], walkWidth), d = inset(edge[i - 1], points[i - 1], walkWidth);
                Quad(a, b, c, d, RemainingSurfaceColor(RemainingModels::Asset::city_sidewalk_repeat, paving,
                     static_cast<int>(a.x + a.z * 251)), false);
                const V e = inset(edge[i], points[i], walkWidth + kerbWidth);
                const V f = inset(edge[i - 1], points[i - 1], walkWidth + kerbWidth);
                Quad(d, c, e, f, kerb, false);
            }
    }

    RoadJunctions(firstRoad);
}

void PrototypeWorld::RoadJunctions(size_t firstRoad)
{
    // Only newly appended roads against existing roads: generation-time work,
    // including connections introduced by lazy-loaded parcels. Same-path joins
    // already share vertices in RoadStrip and need no additional geometry.
    const auto cross = [](V a, V b) { return a.x * b.z - a.z * b.x; };

    for (size_t i = firstRoad; i < m_roads.size(); ++i)
        for (size_t j = 0; j < firstRoad; ++j)
        {
            const auto &a = m_roads[i];
            const auto &b = m_roads[j];

            if (!a.visible || !b.visible || !a.actor || !b.actor || a.actor == b.actor)
                continue;

            constexpr float tolerance = .08f;

            if ((std::max)(a.a.x, a.b.x) + tolerance < (std::min)(b.a.x, b.b.x) ||
                (std::max)(b.a.x, b.b.x) + tolerance < (std::min)(a.a.x, a.b.x) ||
                (std::max)(a.a.z, a.b.z) + tolerance < (std::min)(b.a.z, b.b.z) ||
                (std::max)(b.a.z, b.b.z) + tolerance < (std::min)(a.a.z, a.b.z))
                continue;

            const V da = {a.b.x - a.a.x, 0, a.b.z - a.a.z}, db = {b.b.x - b.a.x, 0, b.b.z - b.a.z};
            const float la = std::hypot(da.x, da.z), lb = std::hypot(db.x, db.z);

            if (la < .001f || lb < .001f)
                continue;

            const float determinant = cross(da, db);

            if (std::abs(determinant) < .001f * la * lb)
                continue; // Parallel strips already overlap.
            const V delta = {b.a.x - a.a.x, 0, b.a.z - a.a.z};
            float ta = cross(delta, db) / determinant, tb = cross(delta, da) / determinant;

            if (ta < -tolerance / la || ta > 1 + tolerance / la || tb < -tolerance / lb || tb > 1 + tolerance / lb)
                continue;

            ta = (std::clamp)(ta, 0.f, 1.f);
            tb = (std::clamp)(tb, 0.f, 1.f);

            // A small convex patch connects the road mouths without extending
            // along an infinite edge intersection at very acute angles.
            // The intersection surface sits above the visual sidewalk bands,
            // opening them at every connected road mouth, including lazy roads.
            const float y = (std::max)(a.surfaceY, b.surfaceY) + .04f;
            std::vector<V> rim;
            const auto mouth = [&](const Road &road, V direction, float length, float t) {
                const V p = {road.a.x + direction.x * t, y, road.a.z + direction.z * t};
                const float ux = direction.x / length, uz = direction.z / length;
                const float half = road.width * .5f;
                const float reach = (std::min)(a.width, b.width) * .5f;

                for (float along : {-(std::min)(reach, t * length), (std::min)(reach, (1 - t) * length)})
                    for (float side : {-half, half})
                        rim.push_back({p.x + ux * along - uz * side, y, p.z + uz * along + ux * side});
            };
            mouth(a, da, la, ta);
            mouth(b, db, lb, tb);
            std::sort(rim.begin(), rim.end(), [](V p, V q) { return p.x == q.x ? p.z < q.z : p.x < q.x; });
            rim.erase(std::unique(rim.begin(), rim.end(), [](V p, V q) { return p.x == q.x && p.z == q.z; }),
                      rim.end());

            if (rim.size() < 3)
                continue;

            const auto turn = [&](V p, V q, V r) {
                return cross({q.x - p.x, 0, q.z - p.z}, {r.x - p.x, 0, r.z - p.z});
            };
            std::vector<V> hull;

            for (V p : rim)
            {
                while (hull.size() > 1 && turn(hull[hull.size() - 2], hull.back(), p) <= 0)
                    hull.pop_back();
                hull.push_back(p);
            }

            const size_t lower = hull.size();

            for (size_t k = rim.size() - 1; k > 0; --k)
            {
                const V p = rim[k - 1];

                while (hull.size() > lower && turn(hull[hull.size() - 2], hull.back(), p) <= 0)
                    hull.pop_back();
                hull.push_back(p);
            }

            hull.pop_back();
            ActorScope junction(*this, "Road junction", false);
            const Color color = a.width >= b.width ? a.color : b.color;

            for (size_t k = 1; k + 1 < hull.size(); ++k)
                Tri(hull[0], hull[k], hull[k + 1], RemainingSurfaceColor(
                    RemainingModels::Asset::city_crossing_paving, color, static_cast<int>(k)), false);
        }
}

void PrototypeWorld::DistrictLink(V a, V b, float width)
{
    RoadStrip({a, b}, width, .028f, {.43f, .44f, .41f, 1});
}

void PrototypeWorld::LoadDistrictChunk(size_t index)
{
    auto &chunk = m_worldChunks[index];

    if (chunk.loaded || !chunk.detailed)
        return;

    // The existing facility builders read the current district while generating
    // their art and staff. The player's district is restored before simulation.
    struct RestoreDistrict
    {
        int &district, previous;
        ~RestoreDistrict() { district = previous; }
    } restore{m_activeDistrict,m_activeDistrict};
    m_activeDistrict = chunk.district;
    auto &district = CityDistrict(chunk.district);
    CaptureActors();
    ActorScope blockActor(*this, "District parcel", true);
    chunk.actor = blockActor.id;
    chunk.generatedRoadBegin = m_roads.size();
    const auto &lot = m_planLots[index];
    DistrictCore core;
    const bool hasCore = DistrictCoreLayout(index, core, true);
    chunk.faceBegin = m_faces.size();
    chunk.obstacleBegin = m_obstacles.size();
    chunk.instanceBegin = m_buildingInstances.size();
    chunk.fadeBegin = m_fadeBuildings.size();
    chunk.lampBegin = m_marketLamps.size();
    chunk.labelBegin = m_landmarks.size();
    chunk.bridgeBegin = m_districtBridges.size();

    const auto finish = [&] {
        FillDistrictChunk(index);
        DressDistrictChunk(index);
        FillInteriorProps(index);
        chunk.faceEnd = m_faces.size();
        chunk.obstacleEnd = m_obstacles.size();
        chunk.instanceEnd = m_buildingInstances.size();
        chunk.fadeEnd = m_fadeBuildings.size();
        chunk.lampEnd = m_marketLamps.size();
        chunk.labelEnd = m_landmarks.size();
        chunk.bridgeEnd = m_districtBridges.size();
        chunk.roadEnd = m_roads.size();
        CaptureActors();
        chunk.loaded = true;
        m_loadedChunkOrder.push_back(index);
        BuildBlockNpcs(index);
    };
    if (!hasCore)
    {
        chunk.entryRoadBegin = chunk.entryRoadEnd = m_roads.size();
        finish();
        return;
    }

    const auto &q = lot.boundary;

    // Align the template with the average tangent of this parcel.
    const float angle = DistrictLayoutAngle(q);
    const float c = std::cos(angle), s = std::sin(angle), scale = DistrictCoreScale(index,core);
    const auto transform = [&](V p) -> V {
        const float x = p.x - core.origin.x + core.offset.x, z = p.z - core.origin.z + core.offset.z;
        return {lot.center.x + (x * c - z * s)*scale, p.y * scale, lot.center.z + (x * s + z * c)*scale};
    };
    const std::vector<V> parcel(q.begin(), q.end());

    for (float x : {-core.half.x - 2, core.half.x + 2})
        for (float z : {-core.half.z - 2, core.half.z + 2})
        {
            const V p = transform({core.origin.x + x, 0, core.origin.z + z});

            if (!Inside(parcel, p.x, p.z))
                throw std::runtime_error("District template exceeds its reserved parcel");
        }

    chunk.faceBegin = m_faces.size();
    const size_t obstacleBegin = m_obstacles.size(), instanceBegin = m_buildingInstances.size();
    const size_t fadeBegin = m_fadeBuildings.size(), lampBegin = m_marketLamps.size(), labelBegin = m_landmarks.size();
    const size_t authoredRoadBegin = m_roads.size();
    const size_t bridgeBegin = m_districtBridges.size();
    chunk.obstacleBegin = obstacleBegin;
    chunk.instanceBegin = instanceBegin;

    switch (chunk.lot)
    {
    case 2:
        BuildGuildBlock();
        break;

    case 3:
        BuildExchangeBlock();
        break;

    case 5:
        BuildServiceBlock();
        break;

    case 8:
        BuildBranchBlock();
        break;

    case 11:
        if (CityDistricts::HasPlaza(m_activeDistrict))
            BuildRavigionPlaza();
        else if (m_activeDistrict == 1 || m_activeDistrict == 6)
            BuildDistrictLandmark(chunk.lot);
        else
            BuildMarketBlock();
        break;

    case 15:
        BuildTempleBlock();
        break;

    case 16:
        BuildLodgingBlock();
        break;

    case 17:
        BuildStationBlock();
        break;

    case 18:
        if (m_activeDistrict == 1 || m_activeDistrict == 6)
            BuildDistrictLandmark(chunk.lot);
        else if (m_activeDistrict == 7)
            BuildMageTowerBlock();
        else
            BuildLogisticsBlock();
        break;

    case 19:
        BuildWorkshopBlock();
        break;
    }

    OrientDistrictFrontages(instanceBegin, labelBegin, angle);

    for (size_t i = authoredRoadBegin; i < m_roads.size(); ++i)
    {
        m_roads[i].a = transform(m_roads[i].a);
        m_roads[i].b = transform(m_roads[i].b);
        m_roads[i].width *= scale;
        m_roads[i].surfaceY *= scale;
    }

    // Transform every representation together, including CPU faces, collision,
    // GPU placement, facade attachments, lamps and labels.
    for (size_t i = chunk.faceBegin; i < m_faces.size(); ++i)
        for (V &p : m_faces[i].vertices)
            p = transform(p);

    for (size_t i = obstacleBegin; i < m_obstacles.size(); ++i)
    {
        auto &obstacle = m_obstacles[i];
        obstacle.base = transform(obstacle.base);
        obstacle.angle += angle;
        obstacle.width *= scale;
        obstacle.depth *= scale;
        obstacle.height *= scale;
    }

    for (size_t i = bridgeBegin; i < m_districtBridges.size(); ++i)
    {
        auto &bridge = m_districtBridges[i];
        bridge.center = transform(bridge.center);
        bridge.angle += angle;
        bridge.halfWidth *= scale;
        bridge.halfDeck *= scale;
        bridge.ramp *= scale;
        bridge.rise *= scale;
    }

    for (size_t i = instanceBegin; i < m_buildingInstances.size(); ++i)
    {
        auto &p = m_buildingInstances[i].placement;
        p.position = transform(p.position);
        p.angle += angle;
        p.scale = {p.scale.x * scale, p.scale.y * scale, p.scale.z * scale};
        p.parcel = static_cast<int>(chunk.lot);
    }

    for (size_t i = fadeBegin; i < m_fadeBuildings.size(); ++i)
    {
        auto &group = m_fadeBuildings[i];
        group.minimum = group.maximum = m_faces[group.begin].vertices[0];

        for (size_t f = group.begin; f < group.end; ++f)
            for (V p : m_faces[f].vertices)
            {
                group.minimum.x = (std::min)(group.minimum.x, p.x);
                group.maximum.x = (std::max)(group.maximum.x, p.x);
                group.minimum.y = (std::min)(group.minimum.y, p.y);
                group.maximum.y = (std::max)(group.maximum.y, p.y);
                group.minimum.z = (std::min)(group.minimum.z, p.z);
                group.maximum.z = (std::max)(group.maximum.z, p.z);
            }
    }

    for (size_t i = lampBegin; i < m_marketLamps.size(); ++i)
        m_marketLamps[i] = transform(m_marketLamps[i]);

    for (size_t i = labelBegin; i < m_landmarks.size(); ++i)
    {
        auto &label = m_landmarks[i];
        label.position = transform(label.position);

        if (std::wstring(label.name).find(L"시작 위치") != std::wstring::npos)
            label.name = L"물류 블록 진입로";
    }

    if (chunk.lot == 3)
    {
        district.exchange = transform(m_exchangeApproach);
        district.exchanger = m_exchangeActor;
    }
    if (CityDistricts::HasPlaza(m_activeDistrict) && chunk.lot == CityDistricts::PlazaLot)
    {
        district.portal = transform(m_portalApproach);
        district.arrival = transform({0, .04f, PlazaArrivalDepth});
    }

    // Extend the authored street axis to the boulevard. Nearest-point routing
    // used to diverge diagonally from the parallel infill street, leaving slivers.
    // Search only the common road graph, never a previously generated block's connector.
    chunk.entryRoadBegin = m_roads.size();

    for (const V exit : core.exits)
    {
        const V a = transform({core.origin.x + exit.x, 0, core.origin.z + exit.z});
        const float sign = (core.exitsAlongZ ? exit.z : exit.x) < 0 ? -1.f : 1.f;
        const V direction = core.exitsAlongZ ? V{-sign * s, 0, sign * c} : V{sign * c, 0, sign * s};
        V nearest{};
        float best = 1.e30f;

        for (size_t r = district.roadBegin; r < district.roadEnd; ++r)
        {
            const auto &road = m_roads[r];
            const float dx = road.b.x - road.a.x, dz = road.b.z - road.a.z;
            const float determinant = direction.x * dz - direction.z * dx;

            if (std::abs(determinant) < .00001f)
                continue;

            const float ox = road.a.x - a.x, oz = road.a.z - a.z;
            const float distance = (ox * dz - oz * dx) / determinant;
            const float along = (ox * direction.z - oz * direction.x) / determinant;

            if (distance < .01f || along < -.00001f || along > 1.00001f)
                continue;

            if (distance < best)
            {
                best = distance;
                nearest = {a.x + direction.x * distance, 0, a.z + direction.z * distance};
            }
        }

        if (best == 1.e30f)
        {
            if (m_activeDistrict == 5 || m_activeDistrict == 7)
                throw std::runtime_error("District entrance has no clear shared-road connection");
            continue; // Infill still connects to the shared roads on surrounding parcel edges.
        }
        RoadStrip({a, nearest}, core.exitWidth * scale, .028f, {.43f, .44f, .41f, 1});
    }

    chunk.entryRoadEnd = m_roads.size();
    finish();
}

void PrototypeWorld::UpdateDistrictChunks()
{
    if (!m_districtWorld)
        return;

    if (!m_sceneGraph.Find(m_actorParent))
        return;

    const float scale = (std::max)(.001f, Scale());
    const float heightProjection = std::abs(std::cos(m_pitch)) / (std::max)(.15f, std::sin(m_pitch));
    const float radius = (std::min)(500.f,
        std::hypot(m_renderer.Width() / scale, m_renderer.Height() / scale) / (2 * (std::max)(.5f, std::sin(m_pitch))) +
        40 + std::abs(m_cameraHeight) * heightProjection);
    const auto distance = [](const DistrictChunk &chunk, float x, float z) {
        const float dx = (std::max)({chunk.minimum.x - x, 0.f, x - chunk.maximum.x});
        const float dz = (std::max)({chunk.minimum.z - z, 0.f, z - chunk.maximum.z});
        return std::hypot(dx, dz);
    };
    size_t pending = m_worldChunks.size();
    float nearest = 1.e30f;

    for (size_t i = 0; i < m_worldChunks.size(); ++i)
    {
        auto &chunk = m_worldChunks[i];
        const bool wasActive = chunk.active;
        const float playerDistance = distance(chunk,m_player.x,m_player.z);
        const float cameraDistance = distance(chunk,m_cameraX,m_cameraZ);
        // A tall landmark may project into view while its ground footprint is off-screen.
        const float heightReach = (std::max)(0.f, chunk.maximum.y - 25) * heightProjection;
        chunk.active = chunk.detailed &&
                       (cameraDistance < radius + heightReach || playerDistance < 35);

        if (wasActive && !chunk.active && chunk.loaded)
            for (size_t f = chunk.fadeBegin; f < chunk.fadeEnd; ++f)
            {
                m_fadeBuildings[f].opacity = 1;
                m_fadeBuildings[f].hold = 0;
            }

        if (!chunk.loaded && (chunk.active || playerDistance < 95))
        {
            // Collision around the player must be ready before movement. Other visible
            // parcels are generated one per call, avoiding an all-city generation burst.
            if (playerDistance < 35)
                LoadDistrictChunk(i);
            else
            {
                // Prioritize nearby collision before camera-only detail.
                const float d = playerDistance < 95 ? playerDistance : cameraDistance + 95;

                if (d < nearest)
                {
                    nearest = d;
                    pending = i;
                }
            }
        }
    }

    if (pending < m_worldChunks.size())
        LoadDistrictChunk(pending);

    ReclaimDistrictChunks();
}

void PrototypeWorld::RememberCityNpc(const NpcState &npc)
{
    if (npc.identity && (npc.greetings || npc.playerNewsAfter ||
        std::any_of(npc.rumors.begin(),npc.rumors.end(),[](const auto &r) { return r.rumor != 0; })))
        m_cityNpcMemory[npc.identity] = {npc.rumors,npc.playerNewsAfter,npc.greetings};
}

namespace
{
// The scene stores contiguous ranges in append order. Remove a batch and remap
// offsets once so actor bindings and still-visible blocks keep their data.
struct DistrictRangeRemoval
{
    struct Range { size_t begin, end, removed; };
    std::vector<Range> ranges;

    void Add(size_t begin,size_t end)
    {
        if (begin == end) return;
        const auto previous = ranges.empty() ? 0 : ranges.back().removed;
        ranges.push_back({begin,end,previous+end-begin});
    }

    size_t Map(size_t offset) const
    {
        const auto next = std::upper_bound(ranges.begin(),ranges.end(),offset,
            [](size_t value,const auto &range) { return value < range.end; });
        return next == ranges.begin() ? offset : offset-std::prev(next)->removed;
    }

    template<class T> void Erase(std::vector<T> &items) const
    {
        if (ranges.empty()) return;
        auto write = items.begin()+ranges.front().begin;
        size_t start = ranges.front().end;
        for (size_t i = 1; i < ranges.size(); ++i)
        {
            write = std::move(items.begin()+start,items.begin()+ranges[i].begin,write);
            start = ranges[i].end;
        }
        write = std::move(items.begin()+start,items.end(),write);
        items.erase(write,items.end());
    }
};
}

void PrototypeWorld::ReclaimDistrictChunks()
{
    constexpr size_t trimAt = 36, retain = 29;
    if (m_loadedChunkOrder.size() <= trimAt) return;
    std::vector<size_t> candidates;
    for (size_t index : m_loadedChunkOrder)
    {
        const auto &chunk = m_worldChunks[index];
        if (!chunk.active && std::hypot(m_planLots[index].center.x-m_player.x,
                                       m_planLots[index].center.z-m_player.z) > 210.f)
            candidates.push_back(index);
    }
    if (candidates.empty()) return;
    std::stable_sort(candidates.begin(),candidates.end(),[&](size_t a,size_t b) {
        const auto distance = [&](size_t index) {
            const V p = m_planLots[index].center;
            return std::hypot(p.x-m_player.x,p.z-m_player.z);
        };
        return distance(a)>distance(b);
    });
    candidates.resize((std::min)(candidates.size(),m_loadedChunkOrder.size()-retain));
    const std::unordered_set<size_t> evicted(candidates.begin(),candidates.end());
    DistrictRangeRemoval faces, obstacles, instances, fades, roads, lamps, labels, bridges;
    std::vector<ActorId> roots;
    for (size_t index : m_loadedChunkOrder)
    {
        if (!evicted.count(index)) continue;
        auto &chunk = m_worldChunks[index];
        faces.Add(chunk.faceBegin,chunk.faceEnd);
        obstacles.Add(chunk.obstacleBegin,chunk.obstacleEnd);
        instances.Add(chunk.instanceBegin,chunk.instanceEnd);
        fades.Add(chunk.fadeBegin,chunk.fadeEnd);
        roads.Add(chunk.generatedRoadBegin,chunk.roadEnd);
        lamps.Add(chunk.lampBegin,chunk.lampEnd);
        labels.Add(chunk.labelBegin,chunk.labelEnd);
        bridges.Add(chunk.bridgeBegin,chunk.bridgeEnd);
        roots.push_back(chunk.actor);
        chunk.loaded = false;
        chunk.actor = 0;
        if (index < m_npcBlocks.size()) m_npcBlocks[index] = {};
    }
    faces.Erase(m_faces);
    obstacles.Erase(m_obstacles);
    instances.Erase(m_buildingInstances);
    fades.Erase(m_fadeBuildings);
    roads.Erase(m_roads);
    lamps.Erase(m_marketLamps);
    lamps.Erase(m_lampActors);
    labels.Erase(m_landmarks);
    bridges.Erase(m_districtBridges);
    const auto mapRange = [](const DistrictRangeRemoval &map,size_t &begin,size_t &end) {
        begin = map.Map(begin);
        end = map.Map(end);
    };
    m_loadedChunkOrder.erase(std::remove_if(m_loadedChunkOrder.begin(),m_loadedChunkOrder.end(),
        [&](size_t index) { return evicted.count(index) != 0; }),m_loadedChunkOrder.end());
    for (size_t index : m_loadedChunkOrder)
    {
        auto &c = m_worldChunks[index];
        mapRange(faces,c.faceBegin,c.faceEnd);
        mapRange(obstacles,c.obstacleBegin,c.obstacleEnd);
        mapRange(instances,c.instanceBegin,c.instanceEnd);
        mapRange(fades,c.fadeBegin,c.fadeEnd);
        mapRange(roads,c.generatedRoadBegin,c.roadEnd);
        mapRange(roads,c.entryRoadBegin,c.entryRoadEnd);
        mapRange(lamps,c.lampBegin,c.lampEnd);
        mapRange(labels,c.labelBegin,c.labelEnd);
        mapRange(bridges,c.bridgeBegin,c.bridgeEnd);
    }
    for (auto &instance : m_buildingInstances)
    {
        mapRange(faces,instance.faceBegin,instance.faceEnd);
        instance.meshFaceEnd = faces.Map(instance.meshFaceEnd);
        mapRange(obstacles,instance.obstacleBegin,instance.obstacleEnd);
        instance.fadeGroup = fades.Map(instance.fadeGroup);
    }
    for (auto &fade : m_fadeBuildings) mapRange(faces,fade.begin,fade.end);
    m_sceneGraph.Remove(roots);
    const auto missing = [&](ActorId id) { return id && !m_sceneGraph.Find(id); };
    m_npcs.erase(std::remove_if(m_npcs.begin(),m_npcs.end(),[&](const NpcState &npc) {
        if (!evicted.count(npc.block)) return false;
        RememberCityNpc(npc);
        return true;
    }),m_npcs.end());
    for (auto &npc : m_npcs)
        if (missing(npc.socialPartner)) NpcSimulation::EndChat(npc);
    if (missing(m_npcObserved)) m_npcObserved = 0;
    m_monitoredServices.erase(std::remove_if(m_monitoredServices.begin(),m_monitoredServices.end(),
        [&](const MonitoredService &service) { return evicted.count(service.profile.block) != 0; }),
        m_monitoredServices.end());
    for (auto &stops : m_cityTransportStops)
        for (auto &stop : stops)
            if (missing(stop.actor)) stop.actor = 0;
    for (auto it = m_groupActors.begin(); it != m_groupActors.end();)
        if (missing(*it)) it = m_groupActors.erase(it); else ++it;
    m_actorBindings.erase(std::remove_if(m_actorBindings.begin(),m_actorBindings.end(),
        [&](const ActorBinding &item) { return missing(item.actor); }),m_actorBindings.end());
    m_actorBindingIndex.clear();
    const auto remap = [](const DistrictRangeRemoval &map,std::vector<size_t> &indices) {
        for (auto &i : indices) i = map.Map(i);
    };
    for (size_t i = 0; i < m_actorBindings.size(); ++i)
    {
        auto &item = m_actorBindings[i];
        m_actorBindingIndex.emplace(item.actor,i);
        remap(faces,item.faceIndices);
        remap(obstacles,item.obstacleIndices);
        remap(instances,item.instanceIndices);
        remap(fades,item.fadeIndices);
        remap(lamps,item.lightIndices);
        remap(labels,item.labelIndices);
    }
    m_capturedFaces = m_faces.size();
    m_capturedObstacles = m_obstacles.size();
    m_capturedInstances = m_buildingInstances.size();
    m_capturedFades = m_fadeBuildings.size();
    m_capturedLights = m_marketLamps.size();
    m_capturedLabels = m_landmarks.size();
    m_houses = static_cast<int>(std::count_if(m_buildingInstances.begin(),m_buildingInstances.end(),[](const auto &i) {
        return i.placement.model.prop == InteriorProp::None && i.placement.remainingAsset == RemainingModels::Asset::None;
    }));
}

void PrototypeWorld::DistrictWorldFocus(int view)
{
    if (view == 2 || view == 3)
    {
        m_walkZoom = 10;
        m_yaw = .4f;
        m_pitch = view == 2 ? .7f : 1.05f;
        FollowPlayer();
        m_view = view;
    }
    else
    {
        if (!m_observing)
            m_walkZoom = m_zoom;
        m_observing = true;
        m_view = view;
        m_yaw = 0;
        m_pitch = 1.05f;
        const V center = m_districts[m_activeDistrict-1].center;
        m_cameraX = center.x;
        m_cameraZ = center.z - 90;
        m_cameraHeight = 0;
        m_zoom = .23f;
        if (m_activeDistrict == 7)
        {
            m_cameraX = center.x + 120;
            m_cameraZ = center.z - 20;
            m_zoom = .28f;
        }
        size_t lot = 21;

        if (view == 4)
            lot = 11;

        if (view == 5)
            lot = 19;

        if (view == 6)
            lot = 5;

        if (view == 7)
            lot = 2;

        if (view == 10)
            lot = 8;

        if (view == 11)
            lot = 17;

        if (view == 12)
            lot = 3;

        if (view == 13)
            lot = 16;

        if (view == 14)
            lot = 18;

        if (view == 15)
            lot = 15;

        if (lot < 21)
        {
            const V target = m_planLots[CityDistricts::Block(m_activeDistrict,lot)].center;
            m_cameraX = target.x;
            m_cameraZ = target.z;
            m_zoom = 2.4f;
            if (m_activeDistrict == 7 && lot == 18)
            {
                m_cameraHeight = MageTowerDimensions::Height * .45f;
                m_pitch = .8f;
                m_zoom = 1.6f; // U fits the spire and its plaza, not only the ground floor.
            }
        }
    }

    UpdateDistrictChunks();
}

void PrototypeWorld::DrawDistrictWorldHud()
{
    const float w = static_cast<float>(m_renderer.Width()), h = static_cast<float>(m_renderer.Height());
    const float u = (std::min)(w / 1280.f, h / 800.f);
    const Color ink = {.04f, .06f, .08f, .92f}, white = {.94f, .91f, .83f, 1}, muted = {.74f, .79f, .78f, 1};

    if (m_labels)
    {
        std::vector<Point> labels;

        for (size_t i = 0; i < m_planLots.size(); ++i)
        {
            const auto &lot = m_planLots[i];
            const Point p = Project(lot.center);

            if (p.x < 90 * u || p.x > w - 90 * u || p.y < 115 * u || p.y > h - 120 * u)
                continue;

            const std::wstring name = std::wstring(lot.name) + (m_worldChunks[i].loaded ? L"" : L" · 준비 중");
            m_renderer.Rect(p.x - 86 * u, p.y - 12 * u, 172 * u, 24 * u, ink);
            m_renderer.Text(p.x - 82 * u, p.y - 10 * u, name, white, 12 * u, 164 * u);
            labels.push_back(p);
        }

        // Dense districts need fewer labels: reject overlaps in screen space.
        if (m_zoom > 3.f)
            for (const auto &label : m_landmarks)
            {
                if (!ActorActive(label.actor))
                    continue;

                const Point p = Project(label.position);

                if (p.x < 90 * u || p.x > w - 90 * u || p.y < 145 * u || p.y > h - 130 * u)
                    continue;

                bool overlaps = false;

                for (Point used : labels)
                    if (std::abs(used.x - p.x) < 178 * u && std::abs(used.y - p.y) < 30 * u)
                    {
                        overlaps = true;
                        break;
                    }

                if (overlaps)
                    continue;

                labels.push_back(p);
                m_renderer.Rect(p.x - 86 * u, p.y - 12 * u, 172 * u, 24 * u, ink);
                m_renderer.Text(p.x - 82 * u, p.y - 10 * u, std::wstring(label.name), muted, 12 * u, 164 * u);
            }
    }

    if (!m_showHud)
        return;

    DrawNpcHud();
    size_t active = 0, branches = 0;

    for (const auto &chunk : m_worldChunks)
    {
        if (chunk.loaded && chunk.active)
            ++active;

        if (chunk.loaded && chunk.district == m_activeDistrict &&
            m_planLots[CityDistricts::Block(chunk.district,chunk.lot)].hasBranch)
            ++branches;
    }

    m_renderer.Rect(20 * u, 20 * u, w - 40 * u, 76 * u, ink);
    const float headerTextWidth = FieldToolsHudRect().x - 54.f * u;
    m_renderer.Text(36 * u, 29 * u,
                    std::wstring(CityDistricts::Plan(m_activeDistrict).name) + L" · " +
                        CityDistricts::Plan(m_activeDistrict).character + L" · G 시설 순회",
                    white, 23 * u, headerTextWidth);
    m_renderer.Text(36 * u, 63 * u,
                    L"주변 블록 활성 " + std::to_wstring(active) + L" · 로드 " +
                        std::to_wstring(m_loadedChunkOrder.size()) + L" / 건물 " + std::to_wstring(m_houses) +
                        L"동 / 지부 " + std::to_wstring(branches) + L"/20 / Actor " + std::to_wstring(ActorCount()),
                    muted, 13 * u, headerTextWidth);
    m_renderer.Rect(20 * u, h - 155 * u, w - 40 * u, 24 * u, ink);
    m_renderer.Text(
        36 * u, h - 151 * u,
        L"WASD 이동 · 마우스 조준 · Shift 달리기 · 좌클릭 주무기 · 우클릭 보조무기 · F 상호작용 · Tab 인벤토리 · G 시설 이동 · O 신전 · U 마탑/물류 · F9 GPU · F10 성능 · F12 상태 알림 예시",
        white, 12 * u, w - 72 * u);
}
