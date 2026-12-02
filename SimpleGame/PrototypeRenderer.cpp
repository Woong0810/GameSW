#include "stdafx.h"
#include "PrototypeRenderer.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <fstream>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <cctype>
#include <cstring>
#include <sstream>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

namespace
{
constexpr float Pi = 3.14159265f;

const char *Glyph(char c)
{
    // Five columns, seven rows. A small embedded font keeps the prototype portable.
    switch (c)
    {
    case 'A':
        return "01110100011000111111100011000110001";

    case 'B':
        return "11110100011000111110100011000111110";

    case 'C':
        return "01111100001000010000100001000001111";

    case 'D':
        return "11110100011000110001100011000111110";

    case 'E':
        return "11111100001000011110100001000011111";

    case 'F':
        return "11111100001000011110100001000010000";

    case 'G':
        return "01111100001000010111100011000101111";

    case 'H':
        return "10001100011000111111100011000110001";

    case 'I':
        return "11111001000010000100001000010011111";

    case 'J':
        return "00111000100001000010100101001001100";

    case 'K':
        return "10001100101010011000101001001010001";

    case 'L':
        return "10000100001000010000100001000011111";

    case 'M':
        return "10001110111010110101100011000110001";

    case 'N':
        return "10001110011010110011100011000110001";

    case 'O':
        return "01110100011000110001100011000101110";

    case 'P':
        return "11110100011000111110100001000010000";

    case 'Q':
        return "01110100011000110001101011001001101";

    case 'R':
        return "11110100011000111110101001001010001";

    case 'S':
        return "01111100001000001110000010000111110";

    case 'T':
        return "11111001000010000100001000010000100";

    case 'U':
        return "10001100011000110001100011000101110";

    case 'V':
        return "10001100011000110001100010101000100";

    case 'W':
        return "10001100011000110101101011101110001";

    case 'X':
        return "10001100010101000100010101000110001";

    case 'Y':
        return "10001100010101000100001000010000100";

    case 'Z':
        return "11111000010001000100010001000011111";

    case '0':
        return "01110100011001110101110011000101110";

    case '1':
        return "00100011000010000100001000010001110";

    case '2':
        return "01110100010000100010001000100011111";

    case '3':
        return "11110000010000101110000010000111110";

    case '4':
        return "00010001100101010010111110001000010";

    case '5':
        return "11111100001000011110000010000111110";

    case '6':
        return "01110100001000011110100011000101110";

    case '7':
        return "11111000010001000100010000100001000";

    case '8':
        return "01110100011000101110100011000101110";

    case '9':
        return "01110100011000101111000010000101110";

    case '-':
        return "00000000000000011111000000000000000";

    case '.':
        return "00000000000000000000000000011000110";

    case ':':
        return "00000001100011000000001100011000000";

    case '/':
        return "00001000100001000100010000100010000";

    case '[':
        return "01110010000100001000010000100001110";

    case ']':
        return "01110000100001000010000100001001110";

    case '+':
        return "00000001000010011111001000010000000";

    case ',':
        return "00000000000000000000001100010001000";

    default:
        return "00000000000000000000000000000000000";
    }
}
}

GLuint PrototypeRenderer::LoadShader(const char *name, GLenum type)
{
    // Resolve relative to the executable first; Visual Studio's working directory is irrelevant.
    wchar_t module[32768] = {};
    const DWORD count = GetModuleFileNameW(nullptr, module, 32768);

    if (count == 0 || count >= 32768)
        return 0;

    std::wstring root(module, count);
    root.resize(root.find_last_of(L"\\/") + 1);
    const std::string fileName(name);
    const std::wstring wideName(fileName.begin(), fileName.end());
    std::ifstream file(std::filesystem::path(root) / L"Shaders" / wideName, std::ios::binary);

    if (!file)
    {
        std::cerr << "Missing shader next to executable: Shaders/" << name
                  << ". Build the solution to copy resources.\n";
        return 0;
    }

    const std::string source((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    const char *text = source.c_str();
    GLuint shader = glCreateShader(type);

    if (!shader)
        return 0;

    glShaderSource(shader, 1, &text, nullptr);
    glCompileShader(shader);
    GLint ok = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);

    if (!ok)
    {
        char log[4096] = {};
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        std::cerr << name << ": " << log << '\n';
        glDeleteShader(shader);
        return 0;
    }

    return shader;
}

PrototypeRenderer::PrototypeRenderer(int width, int height) : m_width(width), m_height(height)
{
    const GLuint vs = LoadShader("Prototype.vs", GL_VERTEX_SHADER);
    const GLuint fs = LoadShader("Prototype.fs", GL_FRAGMENT_SHADER);

    if (!vs || !fs)
    {
        if (vs)
            glDeleteShader(vs);

        if (fs)
            glDeleteShader(fs);
        return;
    }

    m_program = glCreateProgram();

    if (m_program)
    {
        glAttachShader(m_program, vs);
        glAttachShader(m_program, fs);
        glLinkProgram(m_program);
        GLint ok = GL_FALSE;
        glGetProgramiv(m_program, GL_LINK_STATUS, &ok);

        if (!ok)
        {
            char log[4096] = {};
            glGetProgramInfoLog(m_program, sizeof(log), nullptr, log);
            std::cerr << "Prototype shader link: " << log << '\n';
            glDeleteProgram(m_program);
            m_program = 0;
        }
    }

    glDeleteShader(vs);
    glDeleteShader(fs);

    if (!m_program)
        return;

    m_view = glGetUniformLocation(m_program, "u_View");
    m_world = glGetUniformLocation(m_program, "u_World");
    m_time = glGetUniformLocation(m_program, "u_Time");
    m_atmosphere = glGetUniformLocation(m_program, "u_Atmosphere");
    m_lights = glGetUniformLocation(m_program, "u_Lights[0]");
    m_textured = glGetUniformLocation(m_program, "u_Textured");
    m_textMask = glGetUniformLocation(m_program, "u_TextMask");
    m_uiImage = glGetUniformLocation(m_program, "u_UiImage");
    m_hdrScene = glGetUniformLocation(m_program, "u_HDRScene");
    m_environmentColor = glGetUniformLocation(m_program, "u_EnvironmentColor");
    m_lightColors = glGetUniformLocation(m_program, "u_LightColors[0]");
    m_instanced = glGetUniformLocation(m_program, "u_Instanced");
    m_combatMonster = glGetUniformLocation(m_program, "u_CombatMonster");
    m_authoredPose = glGetUniformLocation(m_program, "u_AuthoredPose");
    m_poseRows = glGetUniformLocation(m_program, "u_PoseRows");
    m_authoredAlphaPass = glGetUniformLocation(m_program, "u_AuthoredAlphaPass");
    m_caveSurface = glGetUniformLocation(m_program, "u_CaveSurface");
    m_caveTiles = glGetUniformLocation(m_program, "u_CaveTiles");
    m_caveRepeats = glGetUniformLocation(m_program, "u_CaveRepeats[0]");
    glUseProgram(m_program);
    glUniform1i(m_poseRows, 1);
    glUniform1i(m_caveTiles, 2);
    m_buildingCamera = glGetUniformLocation(m_program, "u_BuildingCamera");
    m_buildingBasis = glGetUniformLocation(m_program, "u_BuildingBasis");
    m_buildingScale = glGetUniformLocation(m_program, "u_BuildingScale");
    m_buildingInstancingSupported =
        GLEW_VERSION_3_3 && m_instanced >= 0 && m_buildingCamera >= 0 && m_buildingBasis >= 0 && m_buildingScale >= 0;

    if (!m_buildingInstancingSupported)
        std::cerr << "Building instancing unavailable; using CPU projection. Check copied Prototype.vs.\n";
    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void *>(offsetof(Vertex, r)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void *>(offsetof(Vertex, u)));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void *>(offsetof(Vertex, depth)));
    glEnableVertexAttribArray(7);
    glVertexAttribPointer(7, 1, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void *>(offsetof(Vertex, surfaceMix)));
    glBindVertexArray(0);
    m_vertices.reserve(250000);
    InitPostProcessing();
    ReloadEnvironment();
    Resize(width, height);
}

PrototypeRenderer::~PrototypeRenderer()
{
    for (auto &model : m_buildingMeshes)
        ReleaseBuildingModel(model);
    for (const auto &batch : m_combatMonsterBatches)
    {
        if (batch.instances) glDeleteBuffers(1, &batch.instances);
        if (batch.vbo) glDeleteBuffers(1, &batch.vbo);
        if (batch.vao) glDeleteVertexArrays(1, &batch.vao);
    }
    for (const auto &mesh : m_combatMeshes)
    {
        if (mesh.poseImage) glDeleteTextures(1, &mesh.poseImage);
        if (mesh.poseBuffer) glDeleteBuffers(1, &mesh.poseBuffer);
    }
    ReleasePostTargets();
    if (m_playerTexture) glDeleteTextures(1, &m_playerTexture);
    if (m_playerVbo) glDeleteBuffers(1, &m_playerVbo);
    if (m_playerVao) glDeleteVertexArrays(1, &m_playerVao);

    if (m_equipmentTexture)
        glDeleteTextures(1, &m_equipmentTexture);

    if (m_equipmentVbo)
        glDeleteBuffers(1, &m_equipmentVbo);

    if (m_equipmentVao)
        glDeleteVertexArrays(1, &m_equipmentVao);

    for (auto &mesh : m_testEquipment)
    {
        if (mesh.vbo) glDeleteBuffers(1, &mesh.vbo);
        if (mesh.vao) glDeleteVertexArrays(1, &mesh.vao);
    }

    if (m_composite)
        glDeleteProgram(m_composite);

    if (m_filter)
        glDeleteProgram(m_filter);

    if (m_fullscreenVao)
        glDeleteVertexArrays(1, &m_fullscreenVao);

    for (const auto &entry : m_textCache)
        glDeleteTextures(1, &entry.second.texture);

    for (const auto &entry : m_uiImages)
        glDeleteTextures(1, &entry.second.texture);
    if (m_caveTileArray)
        glDeleteTextures(1, &m_caveTileArray);

    if (m_vbo)
        glDeleteBuffers(1, &m_vbo);

    if (m_vao)
        glDeleteVertexArrays(1, &m_vao);

    if (m_program)
        glDeleteProgram(m_program);
}

void PrototypeRenderer::Resize(int width, int height)
{
    m_width = (std::max)(1, width);
    m_height = (std::max)(1, height);
    ResizePostTargets();
    glViewport(0, 0, m_width, m_height);
}

void PrototypeRenderer::Begin(float time, bool atmosphere, const std::array<ScreenLight, 3> &lights, Color ambientScale)
{
    m_vertices.clear();
    m_caveFloorVertices.clear();
    m_triangleCount = 0;
    m_drawCalls = 0;
    m_instancedBuildings = 0;
    m_buildingDraws = 0;

    for (auto &model : m_buildingMeshes)
        model.pending.clear();
    m_frameTime = time;
    glBindFramebuffer(GL_FRAMEBUFFER, m_targets[0]);
    glViewport(0, 0, m_width, m_height);
    glDisable(GL_FRAMEBUFFER_SRGB); // Composite performs the display encoding explicitly.
    const bool hdr = m_targets[0] != 0;
    glClearColor(hdr ? .0019f : .025f, hdr ? .0028f : .036f, hdr ? .0035f : .045f, 1.f);
    glDepthMask(GL_TRUE);
    glClearDepth(1.0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(m_program);
    glUniform2f(m_view, static_cast<float>(m_width), static_cast<float>(m_height));
    glUniform1i(m_instanced, 0);
    glUniform1f(m_time, time);
    glUniform1i(m_atmosphere, atmosphere ? 1 : 0);
    glUniform1i(m_hdrScene, hdr ? 1 : 0);
    const Color env = m_post.environment ? m_environment : Color{.62f, .72f, .82f, 1.f};
    glUniform3f(m_environmentColor, env.r * m_post.environmentStrength * ambientScale.r,
                env.g * m_post.environmentStrength * ambientScale.g, env.b * m_post.environmentStrength * ambientScale.b);
    std::array<float, 12> packed = {};

    for (size_t i = 0; i < lights.size(); ++i)
    {
        packed[i * 4] = lights[i].x;
        packed[i * 4 + 1] = lights[i].y;
        packed[i * 4 + 2] = lights[i].radius;
        packed[i * 4 + 3] = lights[i].strength;
    }

    glUniform4fv(m_lights, 3, packed.data());
    std::array<float, 9> colors = {};

    for (size_t i = 0; i < lights.size(); ++i)
    {
        colors[i * 3] = lights[i].r;
        colors[i * 3 + 1] = lights[i].g;
        colors[i * 3 + 2] = lights[i].b;
    }

    glUniform3fv(m_lightColors, 3, colors.data());
}

void PrototypeRenderer::Flush(bool world, GLuint texture, bool rgbaImage)
{
    if (m_vertices.empty())
        return;

    glUseProgram(m_program);
    glUniform1i(m_instanced, 0);
    glUniform1i(m_world, world ? 1 : 0);
    glUniform1i(m_textured, texture ? 1 : 0);
    glUniform1i(m_textMask, 0);
    glUniform1i(m_uiImage, rgbaImage ? 1 : 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER, m_vertices.size() * sizeof(Vertex), m_vertices.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(m_vertices.size()));
    glUniform1i(m_uiImage, 0);
    ++m_drawCalls;
    glBindVertexArray(0);
    m_triangleCount += m_vertices.size() / 3;
    m_vertices.clear();
}

void PrototypeRenderer::Triangle(Point a, Point b, Point c, Color ca, Color cb, Color cc)
{
    m_vertices.push_back({a.x, a.y, ca.r, ca.g, ca.b, ca.a});
    m_vertices.push_back({b.x, b.y, cb.r, cb.g, cb.b, cb.a});
    m_vertices.push_back({c.x, c.y, cc.r, cc.g, cc.b, cc.a});
}

void PrototypeRenderer::SetDepthEnabled(bool enabled)
{
    Flush(true);

    if (enabled)
    {
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
    }
    else
        glDisable(GL_DEPTH_TEST);
}

void PrototypeRenderer::SetDepthWrite(bool enabled)
{
    // Submit the previous pass before changing depth writes for transparent geometry.
    Flush(true);
    glDepthMask(enabled ? GL_TRUE : GL_FALSE);
}

void PrototypeRenderer::SetColorWrite(bool enabled)
{
    Flush(true);
    const GLboolean write = static_cast<GLboolean>(enabled ? GL_TRUE : GL_FALSE);
    glColorMask(write, write, write, write);
}

void PrototypeRenderer::SetDepthEqual(bool enabled)
{
    Flush(true);
    glDepthFunc(enabled ? GL_EQUAL : GL_LEQUAL);
}

void PrototypeRenderer::DepthTriangle(Point a, Point b, Point c, float da, float db, float dc, Color color)
{
    DepthTriangle(a, b, c, da, db, dc, color, color, color);
}

void PrototypeRenderer::DepthTriangle(Point a, Point b, Point c, float da, float db, float dc,
                                      Color ca, Color cb, Color cc)
{
    m_vertices.push_back({a.x, a.y, ca.r, ca.g, ca.b, ca.a, 0, 0, da});
    m_vertices.push_back({b.x, b.y, cb.r, cb.g, cb.b, cb.a, 0, 0, db});
    m_vertices.push_back({c.x, c.y, cc.r, cc.g, cc.b, cc.a, 0, 0, dc});
}

bool PrototypeRenderer::PrepareLabyrinthFloor()
{
    if (m_caveTileAttempted) return m_caveTileArray != 0;
    m_caveTileAttempted = true;
    if (m_caveSurface < 0 || m_caveTiles < 0 || m_caveRepeats < 0) return false;
    constexpr auto &layers = LabyrinthModels::Textures;
    constexpr GLint count = static_cast<GLint>(std::size(layers));
    GLint limit = 0;
    glGetIntegerv(GL_MAX_ARRAY_TEXTURE_LAYERS, &limit);
    if (limit < count) return false;
    glGenTextures(1, &m_caveTileArray);
    if (!m_caveTileArray) return false;
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D_ARRAY, m_caveTileArray);
    glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA8, 512, 512, count, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_REPEAT);
    std::array<float, count * 2> repeats{};
    GLint width = 0;
    glGetTexLevelParameteriv(GL_TEXTURE_2D_ARRAY, 0, GL_TEXTURE_WIDTH, &width);
    bool complete = width == 512;
    for (GLint i = 0; i < count && complete; ++i)
    {
        const auto image = ReadRgbaImage(layers[i].path);
        complete = image.width == 512 && image.height == 512 && !image.pixels.empty();
        if (!complete) break;
        glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, i, 512, 512, 1, GL_RGBA, GL_UNSIGNED_BYTE, image.pixels.data());
        repeats[2*i] = layers[i].repeatX;
        repeats[2*i + 1] = layers[i].repeatZ;
    }
    if (complete)
    {
        glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
        glUseProgram(m_program);
        glUniform2fv(m_caveRepeats, count, repeats.data());
    }
    glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
    glActiveTexture(GL_TEXTURE0);
    if (!complete)
    {
        glDeleteTextures(1, &m_caveTileArray);
        m_caveTileArray = 0;
        std::cerr << "[LABYRINTH] Incomplete floor textures; using procedural colors.\n";
    }
    else
        std::cout << "[LABYRINTH] Loaded " << count << " floor texture layers.\n";
    return complete;
}

void PrototypeRenderer::QueueLabyrinthFloor(Point screen, float depth, Color light, Point world, float blend)
{
    m_caveFloorVertices.push_back({screen.x, screen.y, light.r, light.g, light.b, 1, world.x, world.y, depth, blend});
}

void PrototypeRenderer::DrawLabyrinthFloor(bool secondFloor)
{
    if (m_caveFloorVertices.empty() || !m_caveTileArray) return;
    Flush(true);
    glUseProgram(m_program);
    glUniform1i(m_caveSurface, secondFloor ? 2 : 1);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D_ARRAY, m_caveTileArray);
    m_vertices.swap(m_caveFloorVertices);
    Flush(true);
    m_vertices.swap(m_caveFloorVertices);
    glUniform1i(m_caveSurface, 0);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
    glActiveTexture(GL_TEXTURE0);
}

void PrototypeRenderer::Polygon(std::initializer_list<Point> points, Color color)
{
    if (points.size() < 3)
        return;

    auto first = points.begin();

    for (size_t i = 1; i + 1 < points.size(); ++i)
        Triangle(first[0], first[i], first[i + 1], color, color, color);
}

void PrototypeRenderer::Rect(float x, float y, float w, float h, Color color)
{
    Polygon({{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}}, color);
}

void PrototypeRenderer::Line(Point a, Point b, float width, Color color)
{
    const float dx = b.x - a.x, dy = b.y - a.y;
    const float len = std::sqrt(dx * dx + dy * dy);

    if (len < .001f)
        return;

    const float x = -dy / len * width * .5f, y = dx / len * width * .5f;
    Polygon({{a.x + x, a.y + y}, {b.x + x, b.y + y}, {b.x - x, b.y - y}, {a.x - x, a.y - y}}, color);
}

void PrototypeRenderer::Ellipse(Point center, float rx, float ry, Color color)
{
    for (int i = 0; i < 24; ++i)
    {
        float a = i * Pi / 12.f, b = (i + 1) * Pi / 12.f;
        Triangle(center, {center.x + std::cos(a) * rx, center.y + std::sin(a) * ry},
                 {center.x + std::cos(b) * rx, center.y + std::sin(b) * ry}, color, color, color);
    }
}

void PrototypeRenderer::Glow(Point center, float rx, float ry, Color color)
{
    Color edge = color;
    edge.a = 0;

    for (int i = 0; i < 32; ++i)
    {
        float a = i * Pi / 16.f, b = (i + 1) * Pi / 16.f;
        Triangle(center, {center.x + std::cos(a) * rx, center.y + std::sin(a) * ry},
                 {center.x + std::cos(b) * rx, center.y + std::sin(b) * ry}, color, edge, edge);
    }
}

void PrototypeRenderer::Text(float x, float y, const std::string &text, Color color, float scale)
{
    const float start = x;

    for (unsigned char c : text)
    {
        if (c == '\n')
        {
            x = start;
            y += 11 * scale;
            continue;
        }

        const char *glyph = Glyph(static_cast<char>(std::toupper(c)));

        for (int row = 0; row < 7; ++row)
            for (int col = 0; col < 5; ++col)
                if (glyph[row * 5 + col] == '1')
                    Rect(x + col * scale, y + row * scale, scale, scale, color);
        x += 6 * scale;
    }
}

PrototypeRenderer::TextTexture PrototypeRenderer::RasterizeText(const std::wstring &text)
{
    // Own GDI resources locally; nothing is captured from the desktop or screen.
    struct Surface
    {
        HDC dc = CreateCompatibleDC(nullptr);
        HFONT font = nullptr;
        HBITMAP bitmap = nullptr;
        HGDIOBJ oldFont = nullptr, oldBitmap = nullptr;

        ~Surface()
        {
            if (oldBitmap)
                SelectObject(dc, oldBitmap);

            if (oldFont)
                SelectObject(dc, oldFont);

            if (bitmap)
                DeleteObject(bitmap);

            if (font)
                DeleteObject(font);

            if (dc)
                DeleteDC(dc);
        }
    } surface;

    if (!surface.dc)
        return {};

    // Grayscale antialiasing avoids ClearType color fringes over transparent backgrounds.
    surface.font = CreateFontW(-28, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, HANGEUL_CHARSET, OUT_DEFAULT_PRECIS,
                               CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Malgun Gothic");

    if (!surface.font)
        return {};

    surface.oldFont = SelectObject(surface.dc, surface.font);

    if (!surface.oldFont || surface.oldFont == HGDI_ERROR)
    {
        surface.oldFont = nullptr;
        return {};
    }

    TEXTMETRICW metrics = {};

    if (!GetTextMetricsW(surface.dc, &metrics))
        return {};

    const int lineHeight = metrics.tmHeight + 6;
    std::vector<std::wstring> lines;
    std::wistringstream stream(text);
    std::wstring line;
    int width = 1;

    while (std::getline(stream, line))
    {
        if (!line.empty() && line.back() == L'\r')
            line.pop_back();
        SIZE size = {};

        if (!GetTextExtentPoint32W(surface.dc, line.c_str(), static_cast<int>(line.size()), &size))
            return {};

        width = (std::max)(width, static_cast<int>(size.cx));
        lines.push_back(line);
    }

    if (lines.empty())
        return {};

    width += 4;
    const int height = lineHeight * static_cast<int>(lines.size()) + 4;

    // This path is for short UI dialogue, not arbitrary unbounded documents.
    GLint maxTextureSize = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTextureSize);

    if (width > (std::min)(4096, maxTextureSize) || height > (std::min)(2048, maxTextureSize))
        return {};

    BITMAPINFO info = {};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height; // top-down: UV (0,0) is the first text row
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void *bits = nullptr;
    surface.bitmap = CreateDIBSection(surface.dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);

    if (!surface.bitmap || !bits)
        return {};

    surface.oldBitmap = SelectObject(surface.dc, surface.bitmap);

    if (!surface.oldBitmap || surface.oldBitmap == HGDI_ERROR)
    {
        surface.oldBitmap = nullptr;
        return {};
    }

    std::memset(bits, 0, static_cast<size_t>(width) * height * 4);
    SetBkMode(surface.dc, TRANSPARENT);
    SetTextColor(surface.dc, RGB(255, 255, 255));

    for (size_t i = 0; i < lines.size(); ++i)
        if (!TextOutW(surface.dc, 2, 2 + static_cast<int>(i) * lineHeight, lines[i].c_str(),
                      static_cast<int>(lines[i].size())))
            return {};

    GdiFlush(); // GDI must finish before the CPU reads the DIB's pixels.
    std::vector<unsigned char> coverage(static_cast<size_t>(width) * height);
    const auto *pixels = static_cast<const unsigned char *>(bits);

    for (size_t i = 0; i < coverage.size(); ++i)
        coverage[i] = pixels[i * 4];
    TextTexture result;
    result.width = width;
    result.height = height;
    glGenTextures(1, &result.texture);

    if (!result.texture)
        return {};

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, result.texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, width, height, 0, GL_RED, GL_UNSIGNED_BYTE, coverage.data());
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glBindTexture(GL_TEXTURE_2D, 0);
    return result;
}

void PrototypeRenderer::Text(float x, float y, const std::wstring &text, Color color, float pixelHeight, float maxWidth)
{
    if (text.empty() || pixelHeight <= 0)
        return;

    // Preserve the order of UI panels and labels across textured/untextured batches.
    Flush(false);
    auto found = m_textCache.find(text);

    if (found == m_textCache.end())
    {
        if (m_textCache.size() >= 128)
        {
            // Evict only the least recently used line; preserve the visible UI.
            const auto oldest =
                std::min_element(m_textCache.begin(), m_textCache.end(),
                                 [](const auto &a, const auto &b) { return a.second.lastUse < b.second.lastUse; });
            glDeleteTextures(1, &oldest->second.texture);
            m_textCache.erase(oldest);
        }

        const TextTexture texture = RasterizeText(text);

        if (!texture.texture)
        {
            std::cerr << "Unable to render Unicode dialogue with the system font.\n";
        }

        found = m_textCache.emplace(text, texture).first;
    }

    found->second.lastUse = ++m_textUseCounter;
    const auto &texture = found->second;

    if (!texture.texture)
    {
        Text(x, y, "FONT ERROR", color, 1.5f);
        return;
    }

    float scale = pixelHeight / 28.f;

    if (maxWidth > 0)
        scale = (std::min)(scale, maxWidth / texture.width);
    const float right = x + texture.width * scale, bottom = y + texture.height * scale;
    auto vertex = [color](float px, float py, float u, float v) {
        return Vertex{px, py, color.r, color.g, color.b, color.a, u, v};
    };
    m_vertices.push_back(vertex(x, y, 0, 0));
    m_vertices.push_back(vertex(right, y, 1, 0));
    m_vertices.push_back(vertex(right, bottom, 1, 1));
    m_vertices.push_back(vertex(x, y, 0, 0));
    m_vertices.push_back(vertex(right, bottom, 1, 1));
    m_vertices.push_back(vertex(x, bottom, 0, 1));
    Flush(false, texture.texture);
}
