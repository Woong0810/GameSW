#include "stdafx.h"
#include "PrototypeRenderer.h"
#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>

namespace
{
const LabyrinthModels::MonsterModel *AuthoredMonster(CombatModels::Id asset)
{
    return asset >= CombatModels::Count && asset < CombatModels::TotalCount ?
        &LabyrinthModels::Monsters[asset - CombatModels::Count] : nullptr;
}
}

const std::vector<CombatModels::Vertex> &PrototypeRenderer::CombatMesh(CombatModels::Id asset)
{
    auto &mesh = m_combatMeshes[asset];
    if (mesh.attempted)
        return mesh.vertices;
    mesh.attempted = true;
    const auto *authored = AuthoredMonster(asset);
    const auto *filename = authored ? authored->file : CombatModels::Files[asset];
    const auto invalid = [&]() -> const std::vector<CombatModels::Vertex> & {
        mesh.vertices.clear();
        std::wcerr << L"[COMBAT MODEL] " << filename << L" unavailable; using fallback geometry.\n";
        return mesh.vertices;
    };
    wchar_t module[32768]{};
    const DWORD length = GetModuleFileNameW(nullptr, module, static_cast<DWORD>(std::size(module)));
    if (length == 0 || length >= std::size(module))
        return invalid();
    const auto path = std::filesystem::path(module).parent_path() /
        (authored ? L"Assets/Labyrinth/v001" : L"Assets/Combat/v001") / filename;
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    const auto lengthOnDisk = file.tellg();
    file.seekg(0);
    char magic[4]{};
    uint32_t count = 0, slots = 0, frames = 0;
    file.read(magic, sizeof(magic));
    file.read(reinterpret_cast<char *>(&count), sizeof(count));
    if (authored)
    {
        file.read(reinterpret_cast<char *>(&slots), sizeof(slots));
        file.read(reinterpret_cast<char *>(&frames), sizeof(frames));
        const auto last = authored->alternate.count ? authored->alternate : authored->attack;
        if (!slots || slots > 64 || frames != last.first + last.count || frames * slots * 3 > 65536)
            return invalid();
    }
    const size_t poseFloats = static_cast<size_t>(slots) * frames * 12;
    if (!file || std::memcmp(magic, authored ? "LMV1" : "CMV1", sizeof(magic)) || !count || count % 3 || count > 60000 ||
        lengthOnDisk != static_cast<std::streamoff>((authored ? 16 : 8) + count * sizeof(CombatModels::Vertex) +
            poseFloats * sizeof(float)))
        return invalid();
    mesh.vertices.resize(count);
    file.read(reinterpret_cast<char *>(mesh.vertices.data()), static_cast<std::streamsize>(count * sizeof(CombatModels::Vertex)));
    if (!file)
        return invalid();
    const auto coordinate = [](float value) { return std::isfinite(value) && std::abs(value) <= 10.f; };
    for (const auto &vertex : mesh.vertices)
    {
        if (!std::all_of(vertex.position.begin(), vertex.position.end(), coordinate) ||
            !std::all_of(vertex.pivot.begin(), vertex.pivot.begin() + 3, coordinate) ||
            !std::all_of(vertex.parentPivot.begin(), vertex.parentPivot.end(), coordinate) ||
            !std::all_of(vertex.color.begin(), vertex.color.end(), [](float value) { return value >= 0 && value <= 1; }) ||
            (!authored && asset < CombatModels::PoisonArrowFx && vertex.color[3] != 1) || vertex.pivot[3] < 0 ||
            vertex.pivot[3] > static_cast<float>(authored ? slots - 1 : 6) || std::floor(vertex.pivot[3]) != vertex.pivot[3])
            return invalid();
    }
    if (authored)
    {
        std::vector<float> poses(poseFloats);
        file.read(reinterpret_cast<char *>(poses.data()), static_cast<std::streamsize>(poseFloats * sizeof(float)));
        if (!file || !std::all_of(poses.begin(), poses.end(), [](float n) { return std::abs(n) <= 16.f; }))
            return invalid();
        glGenBuffers(1, &mesh.poseBuffer);
        glGenTextures(1, &mesh.poseImage);
        if (!mesh.poseBuffer || !mesh.poseImage) return invalid();
        glBindBuffer(GL_TEXTURE_BUFFER, mesh.poseBuffer);
        const auto bytes = static_cast<GLsizeiptr>(poseFloats * sizeof(float));
        glBufferData(GL_TEXTURE_BUFFER, bytes, poses.data(), GL_STATIC_DRAW);
        GLint allocated = 0;
        glGetBufferParameteriv(GL_TEXTURE_BUFFER, GL_BUFFER_SIZE, &allocated);
        glBindTexture(GL_TEXTURE_BUFFER, mesh.poseImage);
        glTexBuffer(GL_TEXTURE_BUFFER, GL_RGBA32F, mesh.poseBuffer);
        glBindTexture(GL_TEXTURE_BUFFER, 0);
        glBindBuffer(GL_TEXTURE_BUFFER, 0);
        if (allocated != bytes) return invalid();
        mesh.poseSlots = slots;
    }
    return mesh.vertices;
}

void PrototypeRenderer::ReportCombatModelDraw(CombatModels::Id asset, bool imported)
{
    const unsigned flag = imported ? 1u : 2u;
    auto &reported = m_combatMeshes[asset].reportedDraws;
    if (reported & flag)
        return;
    reported |= flag;
    const auto *authored = AuthoredMonster(asset);
    std::cout << "[COMBAT MODEL] " << std::filesystem::path(authored ? authored->file : CombatModels::Files[asset]).string()
              << (imported ? " draw=v001" : " draw=procedural-fallback") << std::endl;
}

bool PrototypeRenderer::QueueCombatMonster(CombatModels::Id asset, const CombatModels::Instance &instance)
{
    const auto *authored = AuthoredMonster(asset);
    if (!m_buildingInstancingSupported || m_combatMonster < 0 ||
        (asset >= CombatModels::MonsterCount && (!authored || m_authoredPose < 0)))
        return false;
    auto &batch = m_combatMonsterBatches[asset];
    if (batch.failed)
        return false;
    using CombatModels::Vertex;
    using CombatModels::Instance;
    const auto &vertices = CombatMesh(asset);
    if (vertices.empty())
        return false;
    if (!batch.vao)
    {
        glGenVertexArrays(1, &batch.vao);
        glGenBuffers(1, &batch.vbo);
        glGenBuffers(1, &batch.instances);
        if (!batch.vao || !batch.vbo || !batch.instances)
        {
            batch.failed = true;
            return false;
        }
        glBindVertexArray(batch.vao);
        glBindBuffer(GL_ARRAY_BUFFER, batch.vbo);
        const auto bytes = static_cast<GLsizeiptr>(vertices.size() * sizeof(Vertex));
        glBufferData(GL_ARRAY_BUFFER, bytes, vertices.data(), GL_STATIC_DRAW);
        GLint allocated = 0;
        glGetBufferParameteriv(GL_ARRAY_BUFFER, GL_BUFFER_SIZE, &allocated);
        const auto attribute = [](GLuint index, GLint components, GLsizei stride, size_t offset, GLuint divisor) {
            glEnableVertexAttribArray(index);
            glVertexAttribPointer(index, components, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void *>(offset));
            glVertexAttribDivisor(index, divisor);
        };
        attribute(0, 3, sizeof(Vertex), offsetof(Vertex, position), 0);
        attribute(1, 4, sizeof(Vertex), offsetof(Vertex, color), 0);
        attribute(8, 4, sizeof(Vertex), offsetof(Vertex, pivot), 0);
        attribute(9, 3, sizeof(Vertex), offsetof(Vertex, parentPivot), 0);
        glBindBuffer(GL_ARRAY_BUFFER, batch.instances);
        attribute(4, 3, sizeof(Instance), offsetof(Instance, x), 1);
        attribute(5, 1, sizeof(Instance), offsetof(Instance, scale), 1);
        attribute(6, 2, sizeof(Instance), offsetof(Instance, cosine), 1);
        attribute(10, 4, sizeof(Instance), offsetof(Instance, body), 1);
        attribute(11, 4, sizeof(Instance), offsetof(Instance, arms), 1);
        attribute(12, 4, sizeof(Instance), offsetof(Instance, effects), 1);
        attribute(13, 3, sizeof(Instance), offsetof(Instance, hitAndWindup), 1);
        attribute(14, 4, sizeof(Instance), offsetof(Instance, poseFrames), 1);
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        if (allocated != bytes)
        {
            batch.failed = true;
            return false;
        }
    }
    if (batch.pending.size() == batch.capacity)
    {
        const size_t capacity = (std::max)(size_t{16}, batch.capacity * 2);
        glBindBuffer(GL_ARRAY_BUFFER, batch.instances);
        const auto bytes = static_cast<GLsizeiptr>(capacity * sizeof(Instance));
        glBufferData(GL_ARRAY_BUFFER, bytes, nullptr, GL_STREAM_DRAW);
        GLint allocated = 0;
        glGetBufferParameteriv(GL_ARRAY_BUFFER, GL_BUFFER_SIZE, &allocated);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        if (allocated != bytes)
        {
            batch.failed = true;
            return false;
        }
        batch.capacity = capacity;
    }
    auto &queued = batch.pending.emplace_back(instance);
    if (authored)
        queued.poseFrames[3] = 3.f * static_cast<float>(m_combatMeshes[asset].poseSlots);
    return true;
}

bool PrototypeRenderer::HasTransparentCombatMonsters() const
{
    for (size_t i = 0; i < std::size(LabyrinthModels::Monsters); ++i)
        if (LabyrinthModels::Monsters[i].transparent && !m_combatMonsterBatches[CombatModels::Count + i].pending.empty())
            return true;
    return false;
}

void PrototypeRenderer::DrawCombatMonsters(const BuildingCamera &camera, bool transparent)
{
    if (std::none_of(m_combatMonsterBatches.begin(), m_combatMonsterBatches.end(),
                     [](const CombatMonsterBatch &batch) { return !batch.pending.empty(); }))
        return;
    Flush(true);
    glUseProgram(m_program);
    glUniform1i(m_world, 1);
    glUniform1i(m_textured, 0);
    glUniform1i(m_instanced, 1);
    glUniform1i(m_combatMonster, 1);
    glUniform1i(m_authoredAlphaPass, transparent);
    glUniform3f(m_buildingCamera, camera.x, camera.y, camera.z);
    glUniform4f(m_buildingBasis, camera.yawCos, camera.yawSin, camera.pitchCos, camera.pitchSin);
    glUniform1f(m_buildingScale, camera.scale);
    for (size_t i = 0; i < m_combatMonsterBatches.size(); ++i)
    {
        auto &batch = m_combatMonsterBatches[i];
        if (batch.pending.empty()) continue;
        const auto *authored = AuthoredMonster(static_cast<CombatModels::Id>(i));
        if (transparent && (!authored || !authored->transparent)) continue;
        const auto &mesh = m_combatMeshes[i];
        glUniform1i(m_authoredPose, authored != nullptr);
        if (authored)
        {
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_BUFFER, mesh.poseImage);
        }
        if (transparent)
        {
            const auto depth = [&](const CombatModels::Instance &pose) {
                return (pose.x * camera.yawSin + pose.z * camera.yawCos) * camera.pitchCos +
                    pose.y * camera.pitchSin;
            };
            std::stable_sort(batch.pending.begin(), batch.pending.end(),
                [&](const auto &a, const auto &b) { return depth(a) < depth(b); });
        }
        glBindVertexArray(batch.vao);
        glBindBuffer(GL_ARRAY_BUFFER, batch.instances);
        glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(batch.pending.size() * sizeof(CombatModels::Instance)),
                        batch.pending.data());
        const auto vertices = mesh.vertices.size();
        glDrawArraysInstanced(GL_TRIANGLES, 0, static_cast<GLsizei>(vertices), static_cast<GLsizei>(batch.pending.size()));
        ReportCombatModelDraw(static_cast<CombatModels::Id>(i), true);
        ++m_drawCalls;
        m_triangleCount += vertices / 3 * batch.pending.size();
        if (transparent || !authored || !authored->transparent) batch.pending.clear();
    }
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glUniform1i(m_combatMonster, 0);
    glUniform1i(m_authoredPose, 0);
    glUniform1i(m_authoredAlphaPass, 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_BUFFER, 0);
    glActiveTexture(GL_TEXTURE0);
    glUniform1i(m_instanced, 0);
}
