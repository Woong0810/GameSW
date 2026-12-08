#pragma once

#include "Dependencies/glew.h"
#include "PlayerAnimation.h"
#include "PlayerAttack.h"
#include "PlayerStats.h"
#include "CombatModels.h"
#include "RafdoniaModels.generated.h"
#include "RemainingModels.generated.h"
#include <array>
#include <cstdint>
#include <initializer_list>
#include <iterator>
#include <map>
#include <string>
#include <vector>

struct Point
{
    float x, y;
};

struct Color
{
    float r, g, b, a;
};
struct BuildingMesh;
inline constexpr size_t SharedBuildingModelCount = 6;
inline constexpr size_t SharedTempleModelBegin = 10 + 8 * 2 * 4 * 3 * 4;
inline constexpr size_t SharedMageTowerModelBegin = SharedTempleModelBegin + 2;
inline constexpr size_t SharedModelCount = SharedMageTowerModelBegin + 2; // Preserve existing cached indices.
inline constexpr size_t RafdoniaEnvironmentBegin = SharedModelCount;
inline constexpr size_t RafdoniaNpcBegin = RafdoniaEnvironmentBegin + static_cast<size_t>(RafdoniaModels::Environment::Count);
inline constexpr size_t RemainingModelBegin = RafdoniaNpcBegin + std::size(RafdoniaModels::Recipes) * 16;
inline constexpr size_t DistrictNpcModelBegin = RemainingModelBegin + RemainingModels::Count;
inline constexpr size_t RenderModelCount = DistrictNpcModelBegin + 10 * 4;
struct BuildingPlacement;

struct BuildingCamera
{
    float x, y, z, yawCos, yawSin, pitchCos, pitchSin, scale;
};

struct ScreenLight
{
    float x = 0.f, y = 0.f, radius = 1.f, strength = 0.f;
    float r = 1.9f, g = 1.13f, b = .42f;
};

struct PostProcessSettings
{
    bool enabled = true, bloom = true, vignette = true, edgeBlur = true, environment = true;
    float exposure = 1.35f;
    float environmentStrength = 1.f; // Scene lighting; independent of the artistic FX toggle.
    float bloomThreshold = 0.8f, bloomStrength = 0.22f;
    float vignetteStrength = 0.48f, edgeBlurStrength = 0.85f;
    float edgeStart = 0.45f, edgeEnd = 1.15f;
};

// Screen-space batches with optional per-vertex depth for projected city geometry.
class PrototypeRenderer
{
public:
    PrototypeRenderer(int width, int height);
    ~PrototypeRenderer();
    PrototypeRenderer(const PrototypeRenderer &) = delete;
    PrototypeRenderer &operator=(const PrototypeRenderer &) = delete;

    bool Ready() const
    {
        return m_program && m_vao && m_vbo && m_composite && m_filter && m_targets[0] && m_depthBuffer;
    }

    void Resize(int width, int height);

    int Width() const
    {
        return m_width;
    }

    int Height() const
    {
        return m_height;
    }

    void Begin(float time, bool atmosphere, const std::array<ScreenLight, 3> &lights,
               Color ambientScale = {1, 1, 1, 1});
    void Flush(bool world, GLuint texture = 0, bool rgbaImage = false);
    void SetDepthEnabled(bool enabled);
    void SetDepthWrite(bool enabled);
    void SetColorWrite(bool enabled);
    void SetDepthEqual(bool enabled);
    void DepthTriangle(Point a, Point b, Point c, float da, float db, float dc, Color color);
    void DepthTriangle(Point a, Point b, Point c, float da, float db, float dc, Color ca, Color cb, Color cc);
    bool PrepareLabyrinthFloor();
    void QueueLabyrinthFloor(Point screen, float depth, Color light, Point world, float blend);
    void DrawLabyrinthFloor(bool secondFloor);

    // Resolve the complete world image before drawing any UI/text.
    void EndScene();

    PostProcessSettings &Post()
    {
        return m_post;
    }

    void ReloadEnvironment();
    std::string PostStatus() const;
    void Polygon(std::initializer_list<Point> points, Color color);
    void Rect(float x, float y, float w, float h, Color color);
    void Line(Point a, Point b, float width, Color color);
    void Ellipse(Point center, float rx, float ry, Color color);
    void Glow(Point center, float rx, float ry, Color color);
    void Text(float x, float y, const std::string &text, Color color, float scale = 2.f);

    // Unicode UI text, rasterized with a Windows Korean font and cached as an alpha texture.
    void Text(float x, float y, const std::wstring &text, Color color, float pixelHeight = 20.f, float maxWidth = 0.f);

    // Cached PNG, fitted inside the target without stretching. Path is relative to the executable.
    bool UiImage(const std::wstring &path, float x, float y, float width, float height,
                 Color tint = {1, 1, 1, 1}, float portion = 1.f, bool stretch = false);
    bool UiNineSlice(const std::wstring &path, float x, float y, float width, float height,
                     float border, float sourceBorder, Color tint = {1, 1, 1, 1});

    size_t TriangleCount() const
    {
        return m_triangleCount;
    }

    size_t DrawCallCount() const
    {
        return m_drawCalls;
    }

    bool PrepareBuildingModel(size_t modelId, const BuildingMesh &mesh);
    bool QueueBuildingInstance(const BuildingPlacement &placement, float opacity);
    bool QueueBuildingMesh(size_t modelId, const BuildingPlacement &placement, float opacity);
    void DrawBuildingInstances(const BuildingCamera &camera);
    const std::vector<CombatModels::Vertex> &CombatMesh(CombatModels::Id asset);
    bool QueueCombatMonster(CombatModels::Id asset, const CombatModels::Instance &instance);
    bool HasTransparentCombatMonsters() const;
    void DrawCombatMonsters(const BuildingCamera &camera, bool transparent = false);
    void ReportCombatModelDraw(CombatModels::Id asset, bool imported);
    bool PreparePlayerModel();
    bool PreparePlayerEquipment();
    bool PlayerAttackReady(PlayerStatus::EquipmentKind kind = PlayerStatus::EquipmentKind::Axe)
    {
        return (kind == PlayerStatus::EquipmentKind::Axe ? PreparePlayerEquipment() && m_equipmentBladeReady
                : PreparePlayerModel() && (kind == PlayerStatus::EquipmentKind::Mace || kind == PlayerStatus::EquipmentKind::Hammer ||
                                          kind == PlayerStatus::EquipmentKind::Shield || kind == PlayerStatus::EquipmentKind::Sword ||
                                          kind == PlayerStatus::EquipmentKind::Spear)) &&
               m_playerSkinned && m_playerAttackAnimation.Ready();
    }

    float PlayerLocomotionDistance(float runBlend) const;
    bool BowMotionReady() const { return m_playerSkinned && m_playerBowAnimation.Ready(); }
    std::array<float,3> PlayerBowGrip(float phase, float walkBlend, float runBlend, float elapsed, float movementAngle) const;
    void DrawPlayerModel(const BuildingCamera &camera, float x, float y, float z,
                         float height, float yaw, Color tint, float phase = 0,
                         float walkBlend = 0, float runBlend = 0, float attackElapsed = -1,
                         float hitRecoil = 0, float hitSide = 0, float hitForward = 0,
                         bool shieldEquipped = false, float shieldResponse = 0,
                         PlayerStatus::EquipmentKind attackKind = PlayerStatus::EquipmentKind::Axe,
                         float movementAngle = 0, float sleepBlend = 0);
    void DrawPlayerEquipment(const BuildingCamera &camera, float x, float y, float z,
                             float actorScale, float yaw, Color tint, float phase,
                             float walkBlend, float runBlend, float attackElapsed = -1,
                             float hitRecoil = 0, float hitSide = 0, float hitForward = 0,
                             PlayerStatus::EquipmentKind kind = PlayerStatus::EquipmentKind::Axe,
                             bool shieldEquipped = false, float shieldResponse = 0,
                             PlayerStatus::EquipmentKind attackKind = PlayerStatus::EquipmentKind::Axe,
                             float movementAngle = 0, float sleepBlend = 0,
                             ShieldDefense::Material shieldMaterial = ShieldDefense::Material::Iron);
    std::array<float, 3> PlayerEquipmentPoint(float x, float y, float z,
                                            float phase, float walkBlend, float runBlend, float attackElapsed = -1,
                                            float movementAngle = 0) const;
    PlayerAttack::Blade PlayerBlade(float elapsed, float x, float y, float z, float scale, float yaw,
                                   PlayerStatus::EquipmentKind kind = PlayerStatus::EquipmentKind::Axe,
                                   float phase = 0, float walkBlend = 0, float runBlend = 0, float movementAngle = 0) const;

    void ToggleBuildingInstancing()
    {
        m_buildingInstancingEnabled = !m_buildingInstancingEnabled;
    }

    const char *BuildingInstancingStatus() const;

    size_t InstancedBuildingCount() const
    {
        return m_instancedBuildings;
    }

    size_t BuildingDrawCount() const
    {
        return m_buildingDraws;
    }

private:
    GLuint m_playerVao = 0, m_playerVbo = 0, m_playerTexture = 0;
    GLsizei m_playerVertices = 0;
    bool m_playerLoadAttempted = false;
    bool m_playerSkinned = false;
    struct PlayerBone { int32_t parent; float x, y, z; };
    std::array<PlayerBone, PlayerAnimation::BoneCount> m_playerBones{};
    PlayerAnimation m_playerAnimation;
    PlayerAnimation m_playerRunAnimation;
    PlayerAnimation m_playerAttackAnimation;
    PlayerAnimation m_playerBowAnimation;
    mutable bool m_playerPoseCached = false;
    mutable std::array<float, 5> m_playerPoseInputs{};
    mutable PlayerAnimation::Pose m_playerPoseCache{};
    PlayerAnimation::Pose PlayerPose(float phase, float walkBlend, float runBlend, float attackElapsed,
                                    float movementAngle = 0) const;

    mutable bool m_playerCombatPoseCached = false;
    mutable std::array<float, 8> m_playerCombatPoseInputs{};
    mutable PlayerAnimation::Pose m_playerCombatPoseCache{};
    PlayerAnimation::Pose PlayerCombatPose(float phase, float walkBlend, float runBlend, float attackElapsed,
        bool shieldEquipped, float shieldResponse, PlayerStatus::EquipmentKind attackKind, float movementAngle = 0) const;

    GLuint m_equipmentVao = 0, m_equipmentVbo = 0, m_equipmentTexture = 0;
    GLsizei m_equipmentVertices = 0;
    bool m_equipmentLoadAttempted = false;

    uint32_t m_equipmentBone = 0;
    std::array<float, 3> m_equipmentGrip{};
    PlayerAnimation::Matrix m_equipmentRotation{};
    PlayerAttack::Blade m_equipmentBlade{};
    bool m_equipmentBladeReady = false;
    PlayerAnimation::Matrix EquipmentTransform(const PlayerAnimation::Pose &pose,
        PlayerStatus::EquipmentKind kind = PlayerStatus::EquipmentKind::Axe) const;

    struct TestEquipmentMesh { GLuint vao = 0, vbo = 0; GLsizei count = 0; bool hasBakedColor = false; };
    std::array<TestEquipmentMesh, CombatModels::Count - CombatModels::MonsterCount> m_testEquipment{};
    bool PrepareTestEquipment(size_t model);

    struct CombatMeshCache
    {
        bool attempted = false;
        unsigned reportedDraws = 0;
        std::vector<CombatModels::Vertex> vertices;
        GLuint poseImage = 0, poseBuffer = 0;
        unsigned poseSlots = 0;
    };
    struct CombatMonsterBatch
    {
        GLuint vao = 0, vbo = 0, instances = 0;
        size_t capacity = 0;
        bool failed = false;
        std::vector<CombatModels::Instance> pending;
    };
    std::array<CombatMeshCache, CombatModels::TotalCount> m_combatMeshes;
    std::array<CombatMonsterBatch, CombatModels::TotalCount> m_combatMonsterBatches;
    GLint m_authoredPose = -1, m_poseRows = -1, m_authoredAlphaPass = -1;
    GLint m_combatMonster = -1;

    struct BuildingVertex
    {
        float x, y, z, r, g, b, a;
    };

    struct BuildingGpuInstance
    {
        float x, y, z, sx, sy, sz, cosine, sine, opacity;
    };

    struct BuildingGpuMesh
    {
        GLuint vao = 0, vertices = 0, instances = 0;
        GLsizei vertexCount = 0;
        size_t capacity = 0;
        bool failed = false;
        std::vector<BuildingGpuInstance> pending;
    };

    void ReleaseBuildingModel(BuildingGpuMesh &model);
    bool ReserveBuildingInstances(BuildingGpuMesh &model, size_t count);

    std::array<BuildingGpuMesh, RenderModelCount> m_buildingMeshes;
    bool m_buildingInstancingEnabled = true, m_buildingInstancingSupported = false;
    GLint m_instanced = -1, m_buildingCamera = -1, m_buildingBasis = -1, m_buildingScale = -1;
    size_t m_instancedBuildings = 0, m_buildingDraws = 0;

    struct Vertex
    {
        float x, y, r, g, b, a;
        float u = 0, v = 0, depth = 0;
        float surfaceMix = 0;
    };

    struct TextTexture
    {
        GLuint texture = 0;
        int width = 0, height = 0;
        uint64_t lastUse = 0;
    };

    struct ImageTexture
    {
        GLuint texture = 0;
        int width = 0, height = 0;
    };

    struct RgbaImage
    {
        std::vector<unsigned char> pixels;
        int width = 0, height = 0;
    };
    static RgbaImage ReadRgbaImage(const std::wstring &path);
    ImageTexture LoadUiImage(const std::wstring &path);
    const ImageTexture &CachedUiImage(const std::wstring &path);

    TextTexture RasterizeText(const std::wstring &text);
    void Triangle(Point a, Point b, Point c, Color ca, Color cb, Color cc);
    GLuint LoadShader(const char *name, GLenum type);
    GLuint LoadPostProgram(const char *fragment);
    void InitPostProcessing();
    void ResizePostTargets();
    void ReleasePostTargets();
    void FilterImage(GLuint source, int destination, float dx, float dy, bool extract);
    int m_width, m_height;
    GLuint m_program = 0, m_vao = 0, m_vbo = 0;
    GLint m_view = -1, m_world = -1, m_time = -1, m_atmosphere = -1, m_lights = -1;
    GLint m_textured = -1, m_textMask = -1;
    GLint m_uiImage = -1;
    GLint m_caveSurface = -1, m_caveTiles = -1, m_caveRepeats = -1;
    GLuint m_caveTileArray = 0;
    bool m_caveTileAttempted = false;
    GLint m_hdrScene = -1, m_environmentColor = -1;
    GLint m_lightColors = -1;

    PostProcessSettings m_post;

    // Scene at full resolution; scene blur and bloom use separate half-resolution pairs.
    std::array<GLuint, 5> m_targets = {}, m_images = {};
    GLuint m_depthBuffer = 0;
    GLuint m_composite = 0, m_filter = 0, m_fullscreenVao = 0;
    int m_halfWidth = 1, m_halfHeight = 1;
    float m_frameTime = 0;

    Color m_environment = {.62f, .72f, .82f, 1.f};
    bool m_environmentLoaded = false;

    size_t m_triangleCount = 0;
    size_t m_drawCalls = 0; // Actual glDraw submissions, including UI and post-processing.

    std::vector<Vertex> m_vertices;
    std::vector<Vertex> m_caveFloorVertices;
    std::map<std::wstring, TextTexture> m_textCache;
    uint64_t m_textUseCounter = 0;

    std::map<std::wstring, ImageTexture> m_uiImages;
};
