#pragma once

#include "Dependencies/glew.h"
#include <array>
#include <initializer_list>
#include <map>
#include <string>
#include <vector>

struct Point { float x, y; };
struct Color { float r, g, b, a; };
struct ScreenLight { float x, y, radius, strength; };

// Painter-ordered triangles in top-left-origin screen pixels. No external art needed.
class PrototypeRenderer
{
public:
    PrototypeRenderer(int width, int height);
    ~PrototypeRenderer();
    PrototypeRenderer(const PrototypeRenderer&) = delete;
    PrototypeRenderer& operator=(const PrototypeRenderer&) = delete;
    bool Ready() const { return m_program != 0 && m_vao != 0 && m_vbo != 0; }
    void Resize(int width, int height);
    int Width() const { return m_width; }
    int Height() const { return m_height; }
    void Begin(float time, bool atmosphere, const std::array<ScreenLight, 3>& lights);
    void Flush(bool world, GLuint texture = 0);
    void Polygon(std::initializer_list<Point> points, Color color);
    void Rect(float x, float y, float w, float h, Color color);
    void Line(Point a, Point b, float width, Color color);
    void Ellipse(Point center, float rx, float ry, Color color);
    void Glow(Point center, float rx, float ry, Color color);
    void Text(float x, float y, const std::string& text, Color color, float scale = 2.f);
    // Unicode UI text, rasterized with a Windows Korean font and cached as an alpha texture.
    void Text(float x, float y, const std::wstring& text, Color color,
              float pixelHeight = 20.f, float maxWidth = 0.f);
    size_t TriangleCount() const { return m_triangleCount; }
private:
    struct Vertex { float x, y, r, g, b, a; float u = 0, v = 0; };
    struct TextTexture { GLuint texture = 0; int width = 0, height = 0; };
    TextTexture RasterizeText(const std::wstring& text);
    void Triangle(Point a, Point b, Point c, Color ca, Color cb, Color cc);
    GLuint LoadShader(const char* name, GLenum type);
    int m_width, m_height;
    GLuint m_program = 0, m_vao = 0, m_vbo = 0;
    GLint m_view = -1, m_world = -1, m_time = -1, m_atmosphere = -1, m_lights = -1;
    GLint m_textured = -1, m_textMask = -1;
    size_t m_triangleCount = 0;
    std::vector<Vertex> m_vertices;
    std::map<std::wstring, TextTexture> m_textCache;
};
