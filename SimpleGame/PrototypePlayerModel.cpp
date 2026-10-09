#include "stdafx.h"
#include "PrototypeRenderer.h"
#include "PlayerAttack.h"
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
    const auto path = std::filesystem::path(module).parent_path() / L"Assets/Characters/player.mesh";
    std::ifstream file(path, std::ios::binary);
    char magic[4] = {};
    uint32_t count = 0, width = 0, height = 0;
    file.read(magic, 4);
    file.read(reinterpret_cast<char *>(&count), 4);
    file.read(reinterpret_cast<char *>(&width), 4);
    file.read(reinterpret_cast<char *>(&height), 4);
    m_playerSkinned = std::memcmp(magic, "PLY2", 4) == 0;
    if (!file || (!m_playerSkinned && std::memcmp(magic, "PLY1", 4)) || !count || count % 3 || count > 600000 ||
        !width || !height || width > 4096 || height > 4096)
    {
        std::cerr << "[PLAYER] Missing/invalid player.mesh; using legacy character.\n";
        return false;
    }

    if (m_playerSkinned)
    {
        uint32_t bones = 0;
        file.read(reinterpret_cast<char *>(&bones), 4);
        if (!file || bones != m_playerBones.size()) return false;
        for (size_t i = 0; i < bones; ++i)
        {
            auto &bone = m_playerBones[i];
            file.read(reinterpret_cast<char *>(&bone.parent), 4);
            file.read(reinterpret_cast<char *>(&bone.x), 4);
            file.read(reinterpret_cast<char *>(&bone.y), 4);
            file.read(reinterpret_cast<char *>(&bone.z), 4);
            if (!file || bone.parent < -1 || bone.parent >= static_cast<int>(i) ||
                !std::isfinite(bone.x) || !std::isfinite(bone.y) || !std::isfinite(bone.z)) return false;
        }
    }
    const size_t stride = m_playerSkinned ? 17 : 9;
    std::vector<float> vertices(static_cast<size_t>(count) * stride);
    std::vector<unsigned char> pixels(static_cast<size_t>(width) * height * 4);
    file.read(reinterpret_cast<char *>(vertices.data()), vertices.size() * sizeof(float));
    file.read(reinterpret_cast<char *>(pixels.data()), pixels.size());
    if (!file) return false;
    for (float value : vertices) if (!std::isfinite(value)) return false;
    if (m_playerSkinned)
        for (size_t i = 0; i < count; ++i)
        {
            float total = 0;
            for (int j = 0; j < 4; ++j)
            {
                const float joint = vertices[i*stride+9+j], weight = vertices[i*stride+13+j];
                if (joint < 0 || joint >= PlayerAnimation::BoneCount || joint != std::floor(joint) || weight < 0 || weight > 1) return false;
                total += weight;
            }
            if (std::abs(total-1.f) > .001f) return false;
        }

    if (m_playerSkinned)
    {
        std::ifstream animation(path.parent_path() / L"player.walk", std::ios::binary);
        if (!m_playerAnimation.Load(animation, m_playerBones))
            std::cerr << "[PLAYER] Missing/invalid player.walk; using bind pose.\n";
        std::ifstream run(path.parent_path() / L"player.run", std::ios::binary);
        if (!m_playerRunAnimation.Load(run, m_playerBones))
            std::cerr << "[PLAYER] Missing/invalid player.run; reusing Walk.\n";

        std::ifstream attack(path.parent_path() / L"player.attack", std::ios::binary);
        if (!m_playerAttackAnimation.Load(attack, m_playerBones) ||
            std::abs(m_playerAttackAnimation.Duration() - PlayerAttack::Duration) > .00001f)
        {
            m_playerAttackAnimation = PlayerAnimation{};
            std::cerr << "[PLAYER] Missing/invalid player.attack; attacks disabled.\n";
        }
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
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenerateMipmap(GL_TEXTURE_2D);
    m_playerVertices = static_cast<GLsizei>(count);
    std::cout << "[PLAYER] Loaded uv_rebuild_v012: " << count/3 << " triangles, one draw call, skinning="
              << (m_playerSkinned ? "ON" : "OFF") << '\n';
    return true;
}

float PrototypeRenderer::PlayerLocomotionDistance(float runBlend) const
{
    const float blend = (std::clamp)(runBlend, 0.f, 1.f);
    const float walk = m_playerAnimation.Distance();
    return m_playerRunAnimation.Ready() ? walk*(1-blend)+m_playerRunAnimation.Distance()*blend : walk;
}

PlayerAnimation::Pose PrototypeRenderer::PlayerPose(float phase, float walkBlend, float runBlend, float attackElapsed) const
{
    const std::array<float, 4> inputs{phase, walkBlend, runBlend, attackElapsed};
    if (m_playerPoseCached && inputs == m_playerPoseInputs) return m_playerPoseCache;

    PlayerAnimation::Frame frame;
    if (attackElapsed >= 0 && m_playerAttackAnimation.Ready())
        frame = m_playerAttackAnimation.SampleOnce(attackElapsed);
    else
    {
        const auto walk = m_playerAnimation.Sample(phase);
        const auto run = m_playerRunAnimation.Ready() ? m_playerRunAnimation.Sample(phase) : walk;
        const auto moving = PlayerAnimation::Blend(walk, run, runBlend);
        frame = PlayerAnimation::Blend(PlayerAnimation::Rest(), moving, walkBlend);
    }

    m_playerPoseCache = PlayerAnimation::Matrices(frame);
    m_playerPoseInputs = inputs;
    m_playerPoseCached = true;
    return m_playerPoseCache;
}

std::array<float, 3> PrototypeRenderer::PlayerEquipmentPoint(float x, float y, float z,
                                                            float phase, float walkBlend, float runBlend, float attackElapsed) const
{
    if (!m_playerSkinned || !m_playerVertices) return {x, y, z};
    const auto matrices = PlayerPose(phase, walkBlend, runBlend, attackElapsed);
    const auto &m = matrices[6]; // Existing axe is on the +X forearm.
    return {m[0]*x+m[4]*y+m[8]*z+m[12], m[1]*x+m[5]*y+m[9]*z+m[13],
            m[2]*x+m[6]*y+m[10]*z+m[14]};
}

void PrototypeRenderer::DrawPlayerModel(const BuildingCamera &camera, float x, float y, float z,
                                        float height, float yaw, Color tint, float phase, float walkBlend, float runBlend,
                                        float attackElapsed)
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
        const auto matrices = PlayerPose(phase, walkBlend, runBlend, attackElapsed);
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
    glVertexAttrib1f(7, 1.f);
    glDrawArrays(GL_TRIANGLES, 0, m_playerVertices);
    ++m_drawCalls;
    m_triangleCount += m_playerVertices/3;
    glBindVertexArray(0);
    glUniform1i(colored, 0);
    glUniform1i(skinned, 0);
    glUniform1i(m_instanced, 0);
}
