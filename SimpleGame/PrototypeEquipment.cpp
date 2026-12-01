#include "stdafx.h"
#include "PrototypeRenderer.h"
#include "CharacterDimensions.h"
#include "PlayerHitReaction.h"
#include "PlayerSleep.h"
#include "PlayerShieldPose.h"
#include "PrototypeGearModel.h"
#include <Windows.h>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>

bool PrototypeRenderer::PreparePlayerEquipment()
{
    if (!PreparePlayerModel())
        return false;

    if (m_equipmentLoadAttempted)
        return m_equipmentVertices != 0;

    m_equipmentLoadAttempted = true;
    const auto invalid = []() {
        std::cerr << "[EQUIPMENT] Missing/invalid axe.mesh; using legacy axe.\n";
        return false;
    };

    wchar_t module[32768] = {};
    const DWORD length = GetModuleFileNameW(nullptr, module, 32768);

    if (!length || length >= 32768)
        return invalid();

    const auto path = std::filesystem::path(module).parent_path() / L"Assets/Equipment/axe.mesh";
    std::ifstream file(path, std::ios::binary);
    char magic[4] = {};
    uint32_t count = 0, width = 0, height = 0, bone = 0;
    int32_t parent = -1;
    std::array<float, 10> socket{};
    file.read(magic, 4);
    file.read(reinterpret_cast<char *>(&count), 4);
    file.read(reinterpret_cast<char *>(&width), 4);
    file.read(reinterpret_cast<char *>(&height), 4);
    file.read(reinterpret_cast<char *>(&bone), 4);
    file.read(reinterpret_cast<char *>(&parent), 4);
    file.read(reinterpret_cast<char *>(socket.data()), sizeof(socket));

    if (!file || std::memcmp(magic, "EQP1", 4) || !count || count % 3 || count > 120000 ||
        !width || !height || width > 2048 || height > 2048 || bone >= m_playerBones.size() ||
        bone != PlayerShieldPose::OffHandBone) // Legacy EQP1 authored on +X forearm.L.
        return invalid();

    for (float value : socket)
        if (!std::isfinite(value))
            return invalid();

    const auto &expectedBone = m_playerBones[bone];

    if (!m_playerSkinned || parent != expectedBone.parent ||
        std::abs(socket[0] - expectedBone.x) > .00001f ||
        std::abs(socket[1] - expectedBone.y) > .00001f ||
        std::abs(socket[2] - expectedBone.z) > .00001f)
        return invalid();

    float norm = 0;

    for (size_t i = 6; i < socket.size(); ++i)
        norm += socket[i] * socket[i];

    if (std::abs(norm - 1.f) > .001f)
        return invalid();

    const size_t vertexBytes = static_cast<size_t>(count) * 9 * sizeof(float);
    const size_t pixelBytes = static_cast<size_t>(width) * height * 4;
    file.seekg(0, std::ios::end);

    if (!file || file.tellg() != static_cast<std::streamoff>(64 + vertexBytes + pixelBytes))
        return invalid();

    file.seekg(64, std::ios::beg);
    std::vector<float> vertices(static_cast<size_t>(count) * 9);
    std::vector<unsigned char> pixels(pixelBytes);
    file.read(reinterpret_cast<char *>(vertices.data()), static_cast<std::streamsize>(vertexBytes));
    file.read(reinterpret_cast<char *>(pixels.data()), static_cast<std::streamsize>(pixelBytes));

    if (!file)
        return invalid();

    for (float value : vertices)
        if (!std::isfinite(value))
            return invalid();

    m_equipmentBone = PlayerShieldPose::MainHandBone;
    m_equipmentGrip = {-socket[3], socket[4], socket[5]};
    auto rotation = PlayerAnimation::Rest();

    for (size_t i = 0; i < 4; ++i)
        rotation[0][i + 3] = socket[i + 6];

    m_equipmentRotation = PlayerAnimation::Matrices(rotation)[0];

    std::ifstream markers(path.parent_path() / L"axe.blade");
    std::string markerMagic;
    size_t markerCount = 0;
    markers >> markerMagic >> markerCount;
    m_equipmentBladeReady = markerMagic == "ABL1" && markerCount == PlayerAttack::EdgePoints;
    for (auto &point : m_equipmentBlade)
    {
        markers >> point.x >> point.y >> point.z;
        m_equipmentBladeReady = m_equipmentBladeReady && markers &&
            std::isfinite(point.x) && std::isfinite(point.y) && std::isfinite(point.z) &&
            std::abs(point.x) < 10 && std::abs(point.y) < 10 && std::abs(point.z) < 10;
        float closest = 1e10f;
        for (size_t i = 0; i < vertices.size(); i += 9)
        {
            const float dx = point.x - vertices[i], dy = point.y - vertices[i + 1], dz = point.z - vertices[i + 2];
            closest = (std::min)(closest, dx * dx + dy * dy + dz * dz);
        }
        m_equipmentBladeReady = m_equipmentBladeReady && closest < .02f * .02f;
    }
    for (size_t i = 1; i < m_equipmentBlade.size(); ++i)
    {
        const auto edge = m_equipmentBlade[i] - m_equipmentBlade[i - 1];
        m_equipmentBladeReady = m_equipmentBladeReady && PlayerAttack::Dot(edge, edge) > .0001f;
    }
    if (!m_equipmentBladeReady)
        std::cerr << "[EQUIPMENT] Missing/invalid axe.blade; swept attacks disabled.\n";

    glGenVertexArrays(1, &m_equipmentVao);
    glGenBuffers(1, &m_equipmentVbo);
    glBindVertexArray(m_equipmentVao);
    glBindBuffer(GL_ARRAY_BUFFER, m_equipmentVbo);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertexBytes), vertices.data(), GL_STATIC_DRAW);

    for (GLuint i = 0; i < 3; ++i)
        glEnableVertexAttribArray(i);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 9 * sizeof(float), nullptr);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 9 * sizeof(float), reinterpret_cast<void *>(3 * sizeof(float)));
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 9 * sizeof(float), reinterpret_cast<void *>(7 * sizeof(float)));
    glBindVertexArray(0);
    glGenTextures(1, &m_equipmentTexture);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_equipmentTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenerateMipmap(GL_TEXTURE_2D);
    m_equipmentVertices = static_cast<GLsizei>(count);
    std::cout << "[EQUIPMENT] Loaded axe v002: " << count / 3
              << " triangles, one draw call, rigid forearm attachment (metre-scale asset).\n";
    return true;
}

PlayerAnimation::Matrix PrototypeRenderer::EquipmentTransform(const PlayerAnimation::Pose &pose,
                                                              PlayerStatus::EquipmentKind kind) const
{
    const bool axe = kind == PlayerStatus::EquipmentKind::Axe;
    const bool shield = kind == PlayerStatus::EquipmentKind::Shield;
    const auto &bone = pose[axe ? m_equipmentBone : shield ? PlayerShieldPose::OffHandBone : PlayerShieldPose::MainHandBone];
    const std::array<float, 3> grip = axe ? m_equipmentGrip :
        std::array<float, 3>{shield ? .277f : -.277f, .353f, .025f};
    const auto rotation = axe ? m_equipmentRotation : shield ? PlayerAnimation::Matrices(PlayerAnimation::Rest())[0]
                                                            : PrototypeGearModel::ToolRotation();
    PlayerAnimation::Matrix transform{};

    // Keep the asset's metre dimensions. Character height affects the hand
    // location only; the Actor's scale subsequently scales the whole character.
    for (size_t column = 0; column < 3; ++column)
        for (size_t row = 0; row < 3; ++row)
            for (size_t k = 0; k < 3; ++k)
                transform[column * 4 + row] += bone[k * 4 + row] * rotation[column * 4 + k];

    for (size_t row = 0; row < 3; ++row)
    {
        float position = bone[12 + row];

        for (size_t k = 0; k < 3; ++k)
            position += bone[k * 4 + row] * grip[k];

        transform[12 + row] = position * CharacterDimensions::PlayerHeight;
    }

    transform[15] = 1;
    return transform;
}

PlayerAttack::Blade PrototypeRenderer::PlayerBlade(float elapsed, float x, float y, float z,
                                                   float scale, float yaw, PlayerStatus::EquipmentKind kind,
                                                   float phase, float walkBlend, float runBlend, float movementAngle) const
{
    const bool shield = kind == PlayerStatus::EquipmentKind::Shield;
    const auto pose = PlayerCombatPose(phase, walkBlend, runBlend, elapsed, shield, 0, kind, movementAngle);
    const auto transform = EquipmentTransform(pose, kind);
    PlayerAttack::Blade blade{};
    const float c = std::cos(yaw), s = std::sin(yaw);
    for (size_t i = 0; i < blade.size(); ++i)
    {
        const float t = static_cast<float>(i) / (blade.size() - 1);
        const float width = shield ? .40f : kind == PlayerStatus::EquipmentKind::Hammer ? .27f : .19f;
        const float edgeY = kind == PlayerStatus::EquipmentKind::Hammer ? .51f + .28f * t : .55f + .20f * t;
        const float swordY = .15f + 1.03f * t;
        const float swordX = swordY < 1.02f ? .085f : swordY < 1.12f ? .055f : .025f;
        // Axe and blunt tools strike on local +X. Shield uses its upper/front
        // rim, not a strip through the centre of the plate or weapon head.
        const PlayerAttack::Vec p = kind == PlayerStatus::EquipmentKind::Axe ? m_equipmentBlade[i] :
            shield ? PlayerAttack::Vec{-width + 2 * width * t, .50f, .28f} :
            kind == PlayerStatus::EquipmentKind::Sword ? PlayerAttack::Vec{swordX, swordY, 0} :
            kind == PlayerStatus::EquipmentKind::Spear ? PlayerAttack::Vec{-.025f + .05f * t, 1.65f, 0} :
            PlayerAttack::Vec{width, edgeY, 0};
        const float lx = (transform[0] * p.x + transform[4] * p.y + transform[8] * p.z + transform[12]) * scale;
        const float ly = (transform[1] * p.x + transform[5] * p.y + transform[9] * p.z + transform[13]) * scale;
        const float lz = (transform[2] * p.x + transform[6] * p.y + transform[10] * p.z + transform[14]) * scale;
        // Same actor transform as Prototype.vs, including the equipment child.
        blade[i] = {x + lx * c - lz * s, y + ly, z + lx * s + lz * c};
    }
    return blade;
}

void PrototypeRenderer::DrawPlayerEquipment(const BuildingCamera &camera, float x, float y, float z,
                                             float actorScale, float yaw, Color tint, float phase,
                                             float walkBlend, float runBlend, float attackElapsed,
                                             float hitRecoil, float hitSide, float hitForward,
                                             PlayerStatus::EquipmentKind kind, bool shieldEquipped, float shieldResponse,
                                             PlayerStatus::EquipmentKind attackKind, float movementAngle, float sleepBlend,
                                             ShieldDefense::Material shieldMaterial)
{
    if (kind == PlayerStatus::EquipmentKind::None)
        return;
    const bool axe = kind == PlayerStatus::EquipmentKind::Axe;
    const size_t model = kind == PlayerStatus::EquipmentKind::Shield && shieldMaterial == ShieldDefense::Material::Steel
        ? CombatModels::SteelShield - CombatModels::MonsterCount : PrototypeGearModel::ModelIndex(kind);
    if (axe ? !PreparePlayerEquipment() : !PrepareTestEquipment(model))
        return;

    const auto transform = EquipmentTransform(PlayerSleep::Pose(PlayerHitReaction::Pose(
        PlayerCombatPose(phase, walkBlend, runBlend, attackElapsed,
                         shieldEquipped, shieldResponse, attackKind, movementAngle),
        hitRecoil, hitSide, hitForward, attackElapsed >= 0), sleepBlend), kind);
    Flush(true);
    glUseProgram(m_program);
    glUniform1i(m_world, 1);
    glUniform1i(m_textured, 0);
    glUniform1i(m_textMask, 0);
    glUniform1i(m_instanced, 1);
    glUniform1i(glGetUniformLocation(m_program, "u_PlayerSkinned"), 0);
    const GLint rigid = glGetUniformLocation(m_program, "u_RigidEquipment");
    const GLint colored = glGetUniformLocation(m_program, "u_ColorTexture");
    glUniform1i(rigid, 1);
    glUniform1i(colored, axe || !m_testEquipment[model].hasBakedColor);
    glUniformMatrix4fv(glGetUniformLocation(m_program, "u_EquipmentTransform"), 1, GL_FALSE, transform.data());
    glUniform4f(glGetUniformLocation(m_program, "u_ModelTint"), tint.r, tint.g, tint.b, tint.a);
    glUniform3f(m_buildingCamera, camera.x, camera.y, camera.z);
    glUniform4f(m_buildingBasis, camera.yawCos, camera.yawSin, camera.pitchCos, camera.pitchSin);
    glUniform1f(m_buildingScale, camera.scale);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, axe ? m_equipmentTexture : m_playerTexture);
    glBindVertexArray(axe ? m_equipmentVao : m_testEquipment[model].vao);
    glVertexAttrib3f(4, x, y, z);
    glVertexAttrib3f(5, actorScale, actorScale, actorScale);
    glVertexAttrib2f(6, std::cos(yaw), std::sin(yaw));
    glVertexAttrib1f(7, tint.a);
    const GLsizei count = axe ? m_equipmentVertices : m_testEquipment[model].count;
    glDrawArrays(GL_TRIANGLES, 0, count);
    if (!axe) ReportCombatModelDraw(static_cast<CombatModels::Id>(CombatModels::MonsterCount + model),
                                   m_testEquipment[model].hasBakedColor);
    ++m_drawCalls;
    m_triangleCount += count / 3;
    glBindVertexArray(0);
    glUniform1i(rigid, 0);
    glUniform1i(colored, 0);
    glUniform1i(m_instanced, 0);
}

bool PrototypeRenderer::PrepareTestEquipment(size_t model)
{
    if (!PreparePlayerModel() || model >= m_testEquipment.size())
        return false;
    auto &mesh = m_testEquipment[model];
    if (mesh.count)
        return true;
    const auto &baked = CombatMesh(static_cast<CombatModels::Id>(CombatModels::MonsterCount + model));
    glGenVertexArrays(1, &mesh.vao);
    glGenBuffers(1, &mesh.vbo);
    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
    if (!baked.empty())
    {
        const auto bytes = static_cast<GLsizeiptr>(baked.size() * sizeof(CombatModels::Vertex));
        glBufferData(GL_ARRAY_BUFFER, bytes, baked.data(), GL_STATIC_DRAW);
        GLint allocated = 0;
        glGetBufferParameteriv(GL_ARRAY_BUFFER, GL_BUFFER_SIZE, &allocated);
        if (allocated == bytes)
        {
            const GLsizei stride = sizeof(CombatModels::Vertex);
            glEnableVertexAttribArray(0);
            glEnableVertexAttribArray(1);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, nullptr);
            glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, stride,
                                  reinterpret_cast<void *>(offsetof(CombatModels::Vertex, color)));
            glBindVertexArray(0);
            mesh.count = static_cast<GLsizei>(baked.size());
            mesh.hasBakedColor = true;
            return true;
        }
    }
    const auto vertices = PrototypeGearModel::Vertices(model);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(float)), vertices.data(), GL_STATIC_DRAW);
    for (GLuint i = 0; i < 3; ++i)
        glEnableVertexAttribArray(i);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 9 * sizeof(float), nullptr);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 9 * sizeof(float), reinterpret_cast<void *>(3 * sizeof(float)));
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 9 * sizeof(float), reinterpret_cast<void *>(7 * sizeof(float)));
    glBindVertexArray(0);
    mesh.count = static_cast<GLsizei>(vertices.size() / 9);
    return true;
}
