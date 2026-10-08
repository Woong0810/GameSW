#pragma once

#include "Dependencies/glew.h"
#include "PlayerAnimation.h"
#include <array>
#include <cstdint>
#include <initializer_list>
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
inline constexpr size_t SharedModelCount = 22; // Six buildings, four props, 3 NPC roles x 4 shared poses.
struct BuildingPlacement;

struct BuildingCamera
{
    float x, y, z, yawCos, yawSin, pitchCos, pitchSin, scale;
};

struct ScreenLight
{
    float x, y, radius, strength;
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

    void Begin(float time, bool atmosphere, const std::array<ScreenLight, 3> &lights);
    void Flush(bool world, GLuint texture = 0);
    void SetDepthEnabled(bool enabled);
    void SetDepthWrite(bool enabled);
    void DepthTriangle(Point a, Point b, Point c, float da, float db, float dc, Color color);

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
    void DrawBuildingInstances(const BuildingCamera &camera);
    bool PreparePlayerModel();

    bool PreparePlayerSprite();

    bool PlayerSpriteEnabled() const
    {
        return m_playerSpriteEnabled && m_playerSpriteTexture != 0;
    }

    bool TogglePlayerSprite();
    void UpdatePlayerSprite(float dt, bool moving);
    void DrawPlayerSprite(const BuildingCamera &camera, float x, float y, float z, float height, Color tint);

    bool PreparePlayerEquipment();
    float PlayerLocomotionDistance(float runBlend) const;
    void DrawPlayerModel(const BuildingCamera &camera, float x, float y, float z,
                         float height, float yaw, Color tint, float phase = 0,
                         float walkBlend = 0, float runBlend = 0);
    void DrawPlayerEquipment(const BuildingCamera &camera, float x, float y, float z,
                             float actorScale, float yaw, Color tint, float phase,
                             float walkBlend, float runBlend);
    std::array<float, 3> PlayerEquipmentPoint(float x, float y, float z,
                                            float phase, float walkBlend, float runBlend) const;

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
    // v006 is a single-direction review sprite; keep the 3D assets for A/B testing.
    struct PlayerSpriteClip
    {
        int firstFrame = 0, frameCount = 0;
        float fps = 0;
    };

    GLuint m_playerSpriteTexture = 0;
    GLint m_sprite = -1;
    bool m_playerSpriteLoadAttempted = false, m_playerSpriteEnabled = true;
    bool m_playerSpriteMoving = false;
    float m_playerSpriteTime = 0;
    int m_playerSpriteCell = 96, m_playerSpriteRootX = 48, m_playerSpriteRootY = 90;
    int m_playerSpriteBodyPixels = 80, m_playerSpriteRows = 3;
    std::array<PlayerSpriteClip, 2> m_playerSpriteClips{}; // Idle, unified Move.

    GLuint m_playerVao = 0, m_playerVbo = 0, m_playerTexture = 0;
    GLsizei m_playerVertices = 0;
    bool m_playerLoadAttempted = false;
    bool m_playerSkinned = false;
    struct PlayerBone { int32_t parent; float x, y, z; };
    std::array<PlayerBone, PlayerAnimation::BoneCount> m_playerBones{};
    PlayerAnimation m_playerAnimation;
    PlayerAnimation m_playerRunAnimation;
    mutable bool m_playerPoseCached = false;
    mutable std::array<float, 3> m_playerPoseInputs{};
    mutable PlayerAnimation::Pose m_playerPoseCache{};
    PlayerAnimation::Pose PlayerPose(float phase, float walkBlend, float runBlend) const;

    GLuint m_equipmentVao = 0, m_equipmentVbo = 0, m_equipmentTexture = 0;
    GLsizei m_equipmentVertices = 0;
    bool m_equipmentLoadAttempted = false;

    uint32_t m_equipmentBone = 0;
    std::array<float, 3> m_equipmentGrip{};
    PlayerAnimation::Matrix m_equipmentRotation{};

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

    std::array<BuildingGpuMesh, SharedModelCount> m_buildingMeshes;
    bool m_buildingInstancingEnabled = true, m_buildingInstancingSupported = false;
    GLint m_instanced = -1, m_buildingCamera = -1, m_buildingBasis = -1, m_buildingScale = -1;
    size_t m_instancedBuildings = 0, m_buildingDraws = 0;

    struct Vertex
    {
        float x, y, r, g, b, a;
        float u = 0, v = 0, depth = 0;
    };

    struct TextTexture
    {
        GLuint texture = 0;
        int width = 0, height = 0;
        uint64_t lastUse = 0;
    };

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
    std::map<std::wstring, TextTexture> m_textCache;
    uint64_t m_textUseCounter = 0;
};
