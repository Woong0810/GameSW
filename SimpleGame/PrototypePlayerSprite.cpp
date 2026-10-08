#include "stdafx.h"
#include "PrototypeRenderer.h"
#include <Windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

namespace
{
using Microsoft::WRL::ComPtr;

struct ComScope
{
    HRESULT result = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    ~ComScope()
    {
        if (SUCCEEDED(result))
            CoUninitialize();
    }
};

bool ReadSpritePng(const std::filesystem::path &path, int width, int height,
                   std::vector<unsigned char> &pixels)
{
    ComScope com;
    if (FAILED(com.result) && com.result != RPC_E_CHANGED_MODE)
        return false;

    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> converter;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(factory.GetAddressOf()))) ||
        FAILED(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                                                  WICDecodeMetadataCacheOnLoad, decoder.GetAddressOf())) ||
        FAILED(decoder->GetFrame(0, frame.GetAddressOf())))
        return false;

    UINT actualWidth = 0, actualHeight = 0;
    if (FAILED(frame->GetSize(&actualWidth, &actualHeight)) || actualWidth != static_cast<UINT>(width) ||
        actualHeight != static_cast<UINT>(height) ||
        FAILED(factory->CreateFormatConverter(converter.GetAddressOf())) ||
        FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone,
                                     nullptr, 0, WICBitmapPaletteTypeCustom)))
        return false;

    pixels.resize(static_cast<size_t>(width) * height * 4);
    return SUCCEEDED(converter->CopyPixels(nullptr, static_cast<UINT>(width * 4),
                                           static_cast<UINT>(pixels.size()), pixels.data()));
}
}

bool PrototypeRenderer::PreparePlayerSprite()
{
    if (m_playerSpriteLoadAttempted)
        return m_playerSpriteTexture != 0;
    m_playerSpriteLoadAttempted = true;

    const auto fail = [] {
        std::cerr << "[PLAYER SPRITE] Invalid/missing v006 assets or shader; falling back to 3D.\n";
        return false;
    };
    if (m_sprite < 0)
        return fail();

    wchar_t module[32768] = {};
    const DWORD length = GetModuleFileNameW(nullptr, module, 32768);
    if (!length || length >= 32768)
        return fail();
    const auto root = std::filesystem::path(module).parent_path() / L"Assets/Characters/Sprites/v006";
    std::ifstream manifest(root / L"player.sprite");
    std::string magic;
    int cell = 0, rootX = 0, rootY = 0, bodyPixels = 0;
    manifest >> magic >> cell >> rootX >> rootY >> bodyPixels;
    if (!manifest || magic != "SPRITE1" || cell != 96 || rootX != 48 || rootY != 90 || bodyPixels != 80)
        return fail();

    // The manifest retains measured frame rectangles/root points from the preview.
    // Sample once at load time; no PNG decoding, resampling or allocation per frame.
    constexpr int columns = 4, totalFrames = 12;
    const int atlasWidth = cell * columns, atlasHeight = cell * 3;
    std::vector<unsigned char> atlas(static_cast<size_t>(atlasWidth) * atlasHeight * 4, 0);
    std::array<PlayerSpriteClip, 2> clips{};
    int firstFrame = 0;

    for (size_t clipIndex = 0; clipIndex < clips.size(); ++clipIndex)
    {
        std::string name;
        int width = 0, height = 0, cutoff = 0, count = 0;
        float scale = 0, fps = 0;
        manifest >> name >> width >> height >> scale >> cutoff >> fps >> count;
        if (!manifest || name != (clipIndex == 0 ? "idle_atlas.png" : "move_atlas.png") ||
            width <= 0 || height <= 0 || width > 4096 || height > 4096 || !std::isfinite(scale) ||
            scale <= 0 || scale > 1 || !std::isfinite(fps) || fps <= 0 || fps > 60 ||
            cutoff < 0 || cutoff > 254 || count != (clipIndex == 0 ? 4 : 8))
            return fail();

        std::vector<unsigned char> source;
        if (!ReadSpritePng(root / name, width, height, source))
            return fail();
        clips[clipIndex] = {firstFrame, count, fps};

        for (int frame = 0; frame < count; ++frame)
        {
            int x = 0, y = 0, w = 0, h = 0, anchorX = 0, anchorY = 0;
            manifest >> x >> y >> w >> h >> anchorX >> anchorY;
            if (!manifest || x < 0 || y < 0 || w <= 0 || h <= 0 || w > width || h > height ||
                x > width - w || y > height - h || anchorX < 0 || anchorX >= w || anchorY < 0 || anchorY >= h)
                return fail();

            const int destinationX = static_cast<int>(std::lround(rootX - anchorX * scale));
            const int destinationY = static_cast<int>(std::lround(rootY - anchorY * scale));
            const int drawWidth = static_cast<int>(std::lround(w * scale));
            const int drawHeight = static_cast<int>(std::lround(h * scale));
            if (drawWidth <= 0 || drawHeight <= 0 || drawWidth > cell || drawHeight > cell)
                return fail();

            const int tile = firstFrame + frame;
            for (int dy = 0; dy < cell; ++dy)
                for (int dx = 0; dx < cell; ++dx)
                {
                    const int localX = dx - destinationX, localY = dy - destinationY;
                    if (localX < 0 || localY < 0 || localX >= drawWidth || localY >= drawHeight)
                        continue;
                    const int sx = x + (std::min)(w - 1, static_cast<int>((localX + .5f) * w / drawWidth));
                    const int sy = y + (std::min)(h - 1, static_cast<int>((localY + .5f) * h / drawHeight));
                    const size_t sourceOffset = (static_cast<size_t>(sy) * width + sx) * 4;
                    const size_t offset = (static_cast<size_t>((tile / columns) * cell + dy) * atlasWidth +
                                           (tile % columns) * cell + dx) * 4;
                    if (source[sourceOffset + 3] <= cutoff)
                        continue;
                    std::copy_n(source.data() + sourceOffset, 3, atlas.data() + offset);
                    atlas[offset + 3] = 255;
                }
        }
        firstFrame += count;
    }
    if (firstFrame != totalFrames)
        return fail();

    glGenTextures(1, &m_playerSpriteTexture);
    if (!m_playerSpriteTexture)
        return fail();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_playerSpriteTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, atlasWidth, atlasHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, atlas.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    GLint uploadedWidth = 0;
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &uploadedWidth);
    if (uploadedWidth != atlasWidth)
    {
        glDeleteTextures(1, &m_playerSpriteTexture);
        m_playerSpriteTexture = 0;
        return fail();
    }
    m_playerSpriteClips = clips;
    m_playerSpriteCell = cell;
    m_playerSpriteRootX = rootX;
    m_playerSpriteRootY = rootY;
    m_playerSpriteBodyPixels = bodyPixels;
    m_playerSpriteRows = 3;
    std::cout << "[PLAYER SPRITE] v006 loaded: idle=4 move=8, cached 384x288 RGBA, one quad/draw.\n";
    return true;
}

bool PrototypeRenderer::TogglePlayerSprite()
{
    if (!PreparePlayerSprite())
        return false;
    m_playerSpriteEnabled = !m_playerSpriteEnabled;
    m_playerSpriteTime = 0;
    return true;
}

void PrototypeRenderer::UpdatePlayerSprite(float dt, bool moving)
{
    if (!m_playerSpriteTexture)
        return;
    if (moving != m_playerSpriteMoving)
    {
        m_playerSpriteMoving = moving;
        m_playerSpriteTime = 0;
    }
    else
    {
        const auto &clip = m_playerSpriteClips[moving ? 1 : 0];
        m_playerSpriteTime = std::fmod(m_playerSpriteTime + (std::max)(0.f, dt), clip.frameCount / clip.fps);
    }
}

void PrototypeRenderer::DrawPlayerSprite(const BuildingCamera &camera, float x, float y, float z,
                                         float height, Color tint)
{
    if (!PlayerSpriteEnabled())
        return;
    Flush(true);
    const auto &clip = m_playerSpriteClips[m_playerSpriteMoving ? 1 : 0];
    const int tile = clip.firstFrame + static_cast<int>(m_playerSpriteTime * clip.fps) % clip.frameCount;
    const float dx = x - camera.x, dy = y - camera.y, dz = z - camera.z;
    const float right = dx * camera.yawCos - dz * camera.yawSin;
    const float forward = dx * camera.yawSin + dz * camera.yawCos;
    const float footX = m_width * .5f + right * camera.scale;
    const float footY = m_height * .5f + (forward * camera.pitchSin - dy * camera.pitchCos) * camera.scale;
    const float pixelWorld = height / m_playerSpriteBodyPixels;
    const float pixelScreen = pixelWorld * camera.scale * camera.pitchCos;
    const float left = footX - m_playerSpriteRootX * pixelScreen;
    const float top = footY - m_playerSpriteRootY * pixelScreen;
    const float extent = m_playerSpriteCell * pixelScreen;
    if (left + extent < 0 || top + extent < 0 || left > m_width || top > m_height)
        return;

    // Camera-facing cutout in the world depth buffer, not a UI overlay. Above-foot
    // depth follows the camera basis so terrain does not clip the body into pieces.
    const float footDepth = -(forward * camera.pitchCos + dy * camera.pitchSin) / 1200.f;
    const float topDepth = footDepth - m_playerSpriteRootY * pixelWorld * camera.pitchSin / 1200.f;
    const float bottomDepth = footDepth + (m_playerSpriteCell - m_playerSpriteRootY) * pixelWorld *
                                         camera.pitchSin / 1200.f;
    const float u0 = (tile % 4) / 4.f, u1 = (tile % 4 + 1) / 4.f;
    const float v0 = (tile / 4) / static_cast<float>(m_playerSpriteRows);
    const float v1 = (tile / 4 + 1) / static_cast<float>(m_playerSpriteRows);
    const auto vertex = [tint](float px, float py, float u, float v, float depth) {
        return Vertex{px, py, tint.r, tint.g, tint.b, tint.a, u, v, depth};
    };
    m_vertices = {vertex(left, top, u0, v0, topDepth), vertex(left + extent, top, u1, v0, topDepth),
                  vertex(left + extent, top + extent, u1, v1, bottomDepth), vertex(left, top, u0, v0, topDepth),
                  vertex(left + extent, top + extent, u1, v1, bottomDepth),
                  vertex(left, top + extent, u0, v1, bottomDepth)};

    glUseProgram(m_program);
    glUniform1i(m_instanced, 0);
    glUniform1i(m_world, 1);
    glUniform1i(m_textured, 0); // Text mask uses RED; sprite uses RGBA instead.
    glUniform1i(m_sprite, 1);
    glUniform1i(m_textMask, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_playerSpriteTexture);
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER, m_vertices.size() * sizeof(Vertex), m_vertices.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    ++m_drawCalls;
    m_triangleCount += 2;
    m_vertices.clear();
    glBindVertexArray(0);
    glUniform1i(m_sprite, 0);
}
