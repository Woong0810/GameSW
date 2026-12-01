#include "stdafx.h"
#include "PrototypeRenderer.h"
#include "PrototypeBuildingLibrary.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <limits>

void PrototypeRenderer::ReleaseBuildingModel(BuildingGpuMesh &model)
{
    if (model.instances)
        glDeleteBuffers(1, &model.instances);

    if (model.vertices)
        glDeleteBuffers(1, &model.vertices);

    if (model.vao)
        glDeleteVertexArrays(1, &model.vao);
    model.instances = model.vertices = model.vao = 0;
    model.vertexCount = 0;
    model.capacity = 0;
    model.pending.clear();
}

bool PrototypeRenderer::ReserveBuildingInstances(BuildingGpuMesh &model, size_t count)
{
    if (count <= model.capacity)
        return true;

    const size_t limit = static_cast<size_t>((std::numeric_limits<GLint>::max)()) / sizeof(BuildingGpuInstance);

    if (count > limit)
        return false;

    const size_t capacity = (std::max)(count, (std::min)(limit, (std::max)(size_t{16}, model.capacity * 2)));

    // Allocate separately so failure cannot invalidate already queued instances.
    GLuint buffer = 0;
    glGenBuffers(1, &buffer);

    if (!buffer)
        return false;

    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    const GLsizeiptr bytes = static_cast<GLsizeiptr>(capacity * sizeof(BuildingGpuInstance));
    glBufferData(GL_ARRAY_BUFFER, bytes, nullptr, GL_STREAM_DRAW);
    GLint allocated = 0;
    glGetBufferParameteriv(GL_ARRAY_BUFFER, GL_BUFFER_SIZE, &allocated);

    if (allocated != bytes)
    {
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glDeleteBuffers(1, &buffer);
        return false;
    }

    glBindVertexArray(model.vao);
    const auto attribute = [](GLuint index, GLint components, size_t offset) {
        glEnableVertexAttribArray(index);
        glVertexAttribPointer(index, components, GL_FLOAT, GL_FALSE, sizeof(BuildingGpuInstance),
                              reinterpret_cast<void *>(offset));
        glVertexAttribDivisor(index, 1);
    };
    attribute(4, 3, offsetof(BuildingGpuInstance, x));
    attribute(5, 3, offsetof(BuildingGpuInstance, sx));
    attribute(6, 2, offsetof(BuildingGpuInstance, cosine));
    attribute(7, 1, offsetof(BuildingGpuInstance, opacity));
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    if (model.instances)
        glDeleteBuffers(1, &model.instances);
    model.instances = buffer;
    model.capacity = capacity;
    return true;
}

bool PrototypeRenderer::PrepareBuildingModel(size_t modelId, const BuildingMesh &mesh)
{
    if (!m_buildingInstancingSupported || modelId >= m_buildingMeshes.size() || mesh.faces.empty())
        return false;

    auto &model = m_buildingMeshes[modelId];

    if (model.failed)
        return false;

    if (model.vertexCount)
        return true; // Immutable catalog: upload only once per GL context.
    const auto fail = [&]() {
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        ReleaseBuildingModel(model);
        model.failed = true;
        std::cerr << "Building GPU model " << modelId << " unavailable; using CPU projection.\n";
        return false;
    };
    const size_t limit = static_cast<size_t>((std::numeric_limits<GLint>::max)()) / (3 * sizeof(BuildingVertex));

    if (mesh.faces.size() > limit)
        return fail();

    std::vector<BuildingVertex> vertices;
    vertices.reserve(mesh.faces.size() * 3);

    for (const auto &face : mesh.faces)
        for (const auto &p : face.vertices)
            vertices.push_back({p.x, p.y, p.z, face.color.r, face.color.g, face.color.b, face.color.a});
    glGenVertexArrays(1, &model.vao);
    glGenBuffers(1, &model.vertices);

    if (!model.vao || !model.vertices)
        return fail();

    glBindVertexArray(model.vao);
    glBindBuffer(GL_ARRAY_BUFFER, model.vertices);
    const GLsizeiptr bytes = static_cast<GLsizeiptr>(vertices.size() * sizeof(BuildingVertex));
    glBufferData(GL_ARRAY_BUFFER, bytes, vertices.data(), GL_STATIC_DRAW);
    GLint allocated = 0;
    glGetBufferParameteriv(GL_ARRAY_BUFFER, GL_BUFFER_SIZE, &allocated);

    if (allocated != bytes)
        return fail();

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(BuildingVertex), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(BuildingVertex),
                          reinterpret_cast<void *>(offsetof(BuildingVertex, r)));
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    if (!ReserveBuildingInstances(model, 16))
        return fail();

    model.vertexCount = static_cast<GLsizei>(vertices.size());
    return true;
}

bool PrototypeRenderer::QueueBuildingInstance(const BuildingPlacement &placement, float opacity)
{
    if (placement.remainingAsset != RemainingModels::Asset::None) return false;
    return QueueBuildingMesh(PrototypeBuildingLibrary::ModelIndex(placement.model), placement, opacity);
}

bool PrototypeRenderer::QueueBuildingMesh(size_t modelId, const BuildingPlacement &placement, float opacity)
{
    if (!m_buildingInstancingEnabled || !m_buildingInstancingSupported || opacity < .999f)
        return false;

    if (modelId >= m_buildingMeshes.size())
        return false;
    auto &model = m_buildingMeshes[modelId];

    if (model.failed || !model.vertexCount)
        return false;

    if (!ReserveBuildingInstances(model, model.pending.size() + 1))
    {
        model.failed = true;
        std::cerr << "Building instance buffer growth failed; using CPU for subsequent instances.\n";
        return false;
    }

    const auto &p = placement.position;
    const auto &s = placement.scale;
    model.pending.push_back(
        {p.x, p.y, p.z, s.x, s.y, s.z, std::cos(placement.angle), std::sin(placement.angle), opacity});
    return true;
}

void PrototypeRenderer::DrawBuildingInstances(const BuildingCamera &camera)
{
    bool any = false;

    for (const auto &model : m_buildingMeshes)
        any = any || !model.pending.empty();

    if (!any)
        return;

    Flush(true); // Terrain, player, opaque attachments and unique buildings first.
    glUseProgram(m_program);
    glUniform1i(m_world, 1);
    glUniform1i(m_textured, 0);
    glUniform1i(m_textMask, 0);
    glUniform1i(m_instanced, 1);
    glUniform3f(m_buildingCamera, camera.x, camera.y, camera.z);
    glUniform4f(m_buildingBasis, camera.yawCos, camera.yawSin, camera.pitchCos, camera.pitchSin);
    glUniform1f(m_buildingScale, camera.scale);

    // Same program/fragment shader, lighting uniforms, HDR target and depth state as the CPU path.
    for (auto &model : m_buildingMeshes)
    {
        if (model.pending.empty())
            continue;

        glBindVertexArray(model.vao);
        glBindBuffer(GL_ARRAY_BUFFER, model.instances);
        glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(model.pending.size() * sizeof(BuildingGpuInstance)),
                        model.pending.data());
        glDrawArraysInstanced(GL_TRIANGLES, 0, model.vertexCount, static_cast<GLsizei>(model.pending.size()));
        ++m_drawCalls;
        m_triangleCount += static_cast<size_t>(model.vertexCount / 3) * model.pending.size();
        m_instancedBuildings += model.pending.size();
        ++m_buildingDraws;
        model.pending.clear();
    }

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glUniform1i(m_instanced, 0); // Subsequent CPU transparency and UI use screen-space vertices.
}

const char *PrototypeRenderer::BuildingInstancingStatus() const
{
    if (!m_buildingInstancingEnabled)
        return "OFF";

    if (!m_buildingInstancingSupported)
        return "UNAVAILABLE";

    for (const auto &model : m_buildingMeshes)
        if (model.failed)
            return "PARTIAL";

    return "ON";
}
