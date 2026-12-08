#include "stdafx.h"
#include "PrototypeRenderer.h"
#include "PlayerAttack.h"
#include "BoxPlayerModel.h"
#include "PlayerHitReaction.h"
#include "PlayerSleep.h"
#include "PlayerShieldPose.h"
#include "PlayerLocomotion.h"
#include <Windows.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <cmath>
#include <cstring>
#include <algorithm>

bool PrototypeRenderer::PreparePlayerModel()
{
    if (m_playerLoadAttempted) return m_playerVertices != 0;
    m_playerLoadAttempted = true;
    wchar_t module[32768] = {};
    const DWORD length = GetModuleFileNameW(nullptr, module, 32768);
    if (!length || length >= 32768) return false;
    const auto path = std::filesystem::path(module).parent_path() / L"Assets/Characters";
    // The existing clip rig stays authoritative for pose sampling and equipment sockets.
    std::ifstream animation(path / L"player.walk", std::ios::binary);
    char magic[4] = {};
    uint32_t bones = 0, samples = 0;
    float duration = 0, distance = 0;
    animation.read(magic, 4);
    animation.read(reinterpret_cast<char *>(&bones), 4);
    animation.read(reinterpret_cast<char *>(&samples), 4);
    animation.read(reinterpret_cast<char *>(&duration), 4);
    animation.read(reinterpret_cast<char *>(&distance), 4);
    if (!animation || std::memcmp(magic, "PAN1", 4) || bones != m_playerBones.size())
    {
        std::cerr << "[PLAYER] Missing/invalid player.walk rig; using legacy box character.\n";
        return false;
    }

    for (size_t i = 0; i < bones; ++i)
    {
        auto &bone = m_playerBones[i];
        animation.read(reinterpret_cast<char *>(&bone.parent), 4);
        animation.read(reinterpret_cast<char *>(&bone.x), 4);
        animation.read(reinterpret_cast<char *>(&bone.y), 4);
        animation.read(reinterpret_cast<char *>(&bone.z), 4);
        if (!animation || bone.parent < -1 || bone.parent >= static_cast<int>(i) ||
            !std::isfinite(bone.x) || !std::isfinite(bone.y) || !std::isfinite(bone.z)) return false;
    }

    animation.clear();
    animation.seekg(0);
    if (!m_playerAnimation.Load(animation, m_playerBones))
    {
        std::cerr << "[PLAYER] Missing/invalid player.walk; using legacy box character.\n";
        return false;
    }

    m_playerSkinned = true;
    std::ifstream run(path / L"player.run", std::ios::binary);
    if (!m_playerRunAnimation.Load(run, m_playerBones))
        std::cerr << "[PLAYER] Missing/invalid player.run; reusing Walk.\n";

    std::ifstream attack(path / L"player.attack", std::ios::binary);
    if (!m_playerAttackAnimation.Load(attack, m_playerBones) ||
        std::abs(m_playerAttackAnimation.Duration() - PlayerAttack::Duration) > .00001f)
    {
        m_playerAttackAnimation = PlayerAnimation{};
        std::cerr << "[PLAYER] Missing/invalid player.attack; attacks disabled.\n";
    }
    std::ifstream bow(path.parent_path() / L"Combat/v001/player.bow",std::ios::binary);
    m_playerBowAnimation.Load(bow,m_playerBones);

    constexpr size_t stride = 17;
    std::vector<float> vertices;
    std::vector<unsigned char> pixels;
    uint32_t width = 0, height = 0;
    const auto loadBody = [&] {
        std::ifstream mesh(path / L"player.mesh", std::ios::binary | std::ios::ate);
        const auto bytes = mesh.tellg();
        mesh.seekg(0);
        char tag[4]{};
        uint32_t count = 0, meshBones = 0;
        mesh.read(tag, 4);
        mesh.read(reinterpret_cast<char *>(&count), 4);
        mesh.read(reinterpret_cast<char *>(&width), 4);
        mesh.read(reinterpret_cast<char *>(&height), 4);
        mesh.read(reinterpret_cast<char *>(&meshBones), 4);
        if (!mesh || std::memcmp(tag, "PLY2", 4) || meshBones != bones ||
            count == 0 || count % 3 != 0 || count > 150000 ||
            width == 0 || height == 0 || width > 4096 || height > 4096)
            return false;
        const size_t vertexBytes = static_cast<size_t>(count) * stride * sizeof(float);
        const size_t pixelBytes = static_cast<size_t>(width) * height * 4;
        if (bytes != static_cast<std::streamoff>(20 + meshBones * 16 + vertexBytes + pixelBytes))
            return false;
        for (const auto &bone : m_playerBones)
        {
            int32_t parent = -1;
            std::array<float, 3> pivot{};
            mesh.read(reinterpret_cast<char *>(&parent), 4);
            mesh.read(reinterpret_cast<char *>(pivot.data()), 12);
            if (!mesh || parent != bone.parent || pivot != std::array<float,3>{bone.x, bone.y, bone.z})
                return false;
        }
        vertices.resize(static_cast<size_t>(count) * stride);
        pixels.resize(pixelBytes);
        mesh.read(reinterpret_cast<char *>(vertices.data()), static_cast<std::streamsize>(vertexBytes));
        mesh.read(reinterpret_cast<char *>(pixels.data()), static_cast<std::streamsize>(pixelBytes));
        if (!mesh || !std::all_of(vertices.begin(), vertices.end(), [](float v) { return std::isfinite(v); }))
            return false;
        for (size_t first = 0; first < vertices.size(); first += stride)
        {
            float sum = 0;
            for (size_t i = 0; i < 4; ++i)
            {
                const float joint = vertices[first + 9 + i], weight = vertices[first + 13 + i];
                if (joint < 0 || joint >= static_cast<float>(bones) || joint != std::floor(joint) || weight < 0 || weight > 1)
                    return false;
                sum += weight;
            }
            if (std::abs(sum - 1) > .001f)
                return false;
        }
        return true;
    };
    const bool detailed = loadBody();
    if (!detailed)
    {
        vertices = BoxPlayerModel::Vertices();
        pixels = {255, 255, 255, 255};
        width = height = 1;
        std::cerr << "[PLAYER] Missing/invalid PLY2 body; using the existing skinned box body.\n";
    }

    glGenVertexArrays(1, &m_playerVao);
    glGenBuffers(1, &m_playerVbo);
    glBindVertexArray(m_playerVao);
    glBindBuffer(GL_ARRAY_BUFFER, m_playerVbo);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STATIC_DRAW);
    for (GLuint i = 0; i < 3; ++i) glEnableVertexAttribArray(i);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, static_cast<GLsizei>(stride*sizeof(float)), nullptr);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, static_cast<GLsizei>(stride*sizeof(float)), reinterpret_cast<void *>(3*sizeof(float)));
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, static_cast<GLsizei>(stride*sizeof(float)), reinterpret_cast<void *>(7*sizeof(float)));
    if (m_playerSkinned)
    {
        glEnableVertexAttribArray(8);
        glEnableVertexAttribArray(9);
        glVertexAttribPointer(8, 4, GL_FLOAT, GL_FALSE, static_cast<GLsizei>(stride*sizeof(float)), reinterpret_cast<void *>(9*sizeof(float)));
        glVertexAttribPointer(9, 4, GL_FLOAT, GL_FALSE, static_cast<GLsizei>(stride*sizeof(float)), reinterpret_cast<void *>(13*sizeof(float)));
    }
    glBindVertexArray(0);
    glGenTextures(1, &m_playerTexture);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_playerTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, static_cast<GLsizei>(width), static_cast<GLsizei>(height),
                 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, detailed ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    if (detailed) glGenerateMipmap(GL_TEXTURE_2D);
    m_playerVertices = static_cast<GLsizei>(vertices.size() / stride);
    std::cout << "[PLAYER] " << (detailed ? "Loaded PLY2 body: " : "Generated box body: ") << m_playerVertices/3
              << " triangles, one draw call, existing Walk/Run/Attack rig.\n";
    return true;
}

float PrototypeRenderer::PlayerLocomotionDistance(float runBlend) const
{
    const float blend = (std::clamp)(runBlend, 0.f, 1.f);
    const float walk = m_playerAnimation.Distance();
    return m_playerRunAnimation.Ready() ? walk*(1-blend)+m_playerRunAnimation.Distance()*blend : walk;
}

PlayerAnimation::Pose PrototypeRenderer::PlayerPose(float phase, float walkBlend, float runBlend, float attackElapsed,
                                                    float movementAngle) const
{
    const std::array<float, 5> inputs{phase, walkBlend, runBlend, attackElapsed, movementAngle};
    if (m_playerPoseCached && inputs == m_playerPoseInputs) return m_playerPoseCache;

    PlayerAnimation::Frame frame, upper;
    const bool attacking = attackElapsed >= 0 && m_playerAttackAnimation.Ready();
    if (attacking)
        frame = m_playerAttackAnimation.SampleOnce(attackElapsed);
    else
    {
        const auto walk = m_playerAnimation.Sample(phase);
        const auto run = m_playerRunAnimation.Ready() ? m_playerRunAnimation.Sample(phase) : walk;
        const auto moving = PlayerAnimation::Blend(walk, run, runBlend);
        frame = PlayerAnimation::Blend(PlayerAnimation::Rest(), moving, walkBlend);
        const float forwardRun = runBlend * (std::max)(0.f, std::cos(movementAngle));
        upper = PlayerAnimation::Blend(PlayerAnimation::Rest(), PlayerAnimation::Blend(walk, run, forwardRun), walkBlend);
    }

    m_playerPoseCache = PlayerAnimation::Matrices(frame);
    if (!attacking)
        m_playerPoseCache = PlayerLocomotion::Directional(m_playerPoseCache, PlayerAnimation::Matrices(upper),
            movementAngle * (std::clamp)(walkBlend, 0.f, 1.f), m_playerBones);
    m_playerPoseInputs = inputs;
    m_playerPoseCached = true;
    return m_playerPoseCache;
}

PlayerAnimation::Pose PrototypeRenderer::PlayerCombatPose(float phase, float walkBlend, float runBlend,
    float attackElapsed, bool shieldEquipped, float shieldResponse, PlayerStatus::EquipmentKind attackKind,
    float movementAngle) const
{
    const std::array<float, 8> inputs{phase, walkBlend, runBlend, attackElapsed,
        shieldEquipped ? 1.f : 0.f, shieldResponse, static_cast<float>(attackKind), movementAngle};
    if (m_playerCombatPoseCached && inputs == m_playerCombatPoseInputs)
        return m_playerCombatPoseCache;

    const bool attacking = attackElapsed >= 0;
    // The strike owns the upper body; locomotion owns the legs. Shield strikes
    // start from an upright rest upper body, never a running lean or arm swing.
    auto pose = attackKind == PlayerStatus::EquipmentKind::Bow && attacking && m_playerBowAnimation.Ready() ?
        PlayerAnimation::Matrices(m_playerBowAnimation.SampleOnce(attackElapsed)) :
        PlayerShieldPose::Apply(PlayerPose(attacking ? 0.f : phase, attacking ? 0.f : walkBlend,
        attacking ? 0.f : runBlend, PlayerShieldPose::BaseAttackElapsed(attackElapsed, attackKind),
        attacking ? 0.f : movementAngle), shieldEquipped, shieldResponse, attackElapsed, attackKind);
    if (attacking)
        pose = PlayerLocomotion::AttackLayer(pose, PlayerPose(phase, walkBlend, runBlend, -1.f, movementAngle),
                                            m_playerBones);
    m_playerCombatPoseCache = pose;
    m_playerCombatPoseInputs = inputs;
    m_playerCombatPoseCached = true;
    return pose;
}

std::array<float,3> PrototypeRenderer::PlayerBowGrip(float phase, float walkBlend, float runBlend,
    float elapsed, float movementAngle) const
{
    constexpr std::array<float,3> palm{.263f,.389f,.071f};
    if (!m_playerSkinned) return palm;
    const auto pose = PlayerCombatPose(phase,walkBlend,runBlend,elapsed,false,0,PlayerStatus::EquipmentKind::Bow,movementAngle);
    const auto &left = pose[6];
    return {left[0]*palm[0]+left[4]*palm[1]+left[8]*palm[2]+left[12],
            left[1]*palm[0]+left[5]*palm[1]+left[9]*palm[2]+left[13],
            left[2]*palm[0]+left[6]*palm[1]+left[10]*palm[2]+left[14]};
}

std::array<float, 3> PrototypeRenderer::PlayerEquipmentPoint(float x, float y, float z,
                                                            float phase, float walkBlend, float runBlend, float attackElapsed,
                                                            float movementAngle) const
{
    x = -x; // Legacy fallback axe geometry also belongs in the right (-X) hand.
    if (!m_playerSkinned || !m_playerVertices) return {x, y, z};
    const auto matrices = PlayerCombatPose(phase, walkBlend, runBlend, attackElapsed,
                                           false, 0, PlayerStatus::EquipmentKind::Axe, movementAngle);
    const auto &m = matrices[PlayerShieldPose::MainHandBone];
    return {m[0]*x+m[4]*y+m[8]*z+m[12], m[1]*x+m[5]*y+m[9]*z+m[13],
            m[2]*x+m[6]*y+m[10]*z+m[14]};
}

void PrototypeRenderer::DrawPlayerModel(const BuildingCamera &camera, float x, float y, float z,
                                        float height, float yaw, Color tint, float phase, float walkBlend, float runBlend,
                                        float attackElapsed, float hitRecoil, float hitSide, float hitForward,
                                        bool shieldEquipped, float shieldResponse, PlayerStatus::EquipmentKind attackKind,
                                        float movementAngle, float sleepBlend)
{
    if (!PreparePlayerModel()) return;
    Flush(true);
    glUseProgram(m_program);
    glUniform1i(m_world, 1);
    glUniform1i(m_textured, 0);
    glUniform1i(m_textMask, 0);
    glUniform1i(m_instanced, 1);
    const GLint skinned = glGetUniformLocation(m_program, "u_PlayerSkinned");
    glUniform1i(skinned, m_playerSkinned ? 1 : 0);
    if (m_playerSkinned)
    {
        const auto matrices = PlayerSleep::Pose(PlayerHitReaction::Pose(PlayerCombatPose(
                                                     phase, walkBlend, runBlend, attackElapsed,
                                                     shieldEquipped, shieldResponse, attackKind, movementAngle),
                                                     hitRecoil, hitSide, hitForward, attackElapsed >= 0), sleepBlend);
        glUniformMatrix4fv(glGetUniformLocation(m_program, "u_PlayerBones[0]"), static_cast<GLsizei>(matrices.size()), GL_FALSE, matrices[0].data());
    }
    const GLint colored = glGetUniformLocation(m_program, "u_ColorTexture");
    glUniform1i(colored, 1);
    glUniform4f(glGetUniformLocation(m_program, "u_ModelTint"), tint.r, tint.g, tint.b, tint.a);
    glUniform3f(m_buildingCamera, camera.x, camera.y, camera.z);
    glUniform4f(m_buildingBasis, camera.yawCos, camera.yawSin, camera.pitchCos, camera.pitchSin);
    glUniform1f(m_buildingScale, camera.scale);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_playerTexture);
    glBindVertexArray(m_playerVao);
    glVertexAttrib3f(4, x, y, z);
    glVertexAttrib3f(5, height, height, height);
    glVertexAttrib2f(6, std::cos(yaw), std::sin(yaw));
    glVertexAttrib1f(7, tint.a);
    glDrawArrays(GL_TRIANGLES, 0, m_playerVertices);
    ++m_drawCalls;
    m_triangleCount += m_playerVertices/3;
    glBindVertexArray(0);
    glUniform1i(colored, 0);
    glUniform1i(skinned, 0);
    glUniform1i(m_instanced, 0);
}
