#include "stdafx.h"
#include "PrototypeRenderer.h"
#include <Windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <utility>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

PrototypeRenderer::RgbaImage PrototypeRenderer::ReadRgbaImage(const std::wstring &path)
{
    // Balance COM initialization after all WIC objects have been released.
    struct Apartment
    {
        HRESULT result = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

        ~Apartment()
        {
            if (SUCCEEDED(result))
                CoUninitialize();
        }
    } apartment;

    if (FAILED(apartment.result) && apartment.result != RPC_E_CHANGED_MODE)
        return {};

    wchar_t module[32768]{};
    const DWORD length = GetModuleFileNameW(nullptr, module, 32768);
    if (!length || length >= 32768)
        return {};
    const auto file = std::filesystem::path(module).parent_path() / path;

    using Microsoft::WRL::ComPtr;
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> converter;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                               IID_PPV_ARGS(factory.GetAddressOf()))) ||
        FAILED(factory->CreateDecoderFromFilename(file.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad,
                                                 decoder.GetAddressOf())) ||
        FAILED(decoder->GetFrame(0, frame.GetAddressOf())) ||
        FAILED(factory->CreateFormatConverter(converter.GetAddressOf())) ||
        FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr,
                                    0, WICBitmapPaletteTypeCustom)))
        return {};

    UINT width = 0, height = 0;
    GLint maxSize = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxSize);
    if (FAILED(converter->GetSize(&width, &height)) || !width || !height ||
        width > 4096 || height > 4096 || maxSize <= 0 ||
        width > static_cast<UINT>(maxSize) || height > static_cast<UINT>(maxSize))
        return {};

    std::vector<unsigned char> pixels(static_cast<size_t>(width) * height * 4);
    if (FAILED(converter->CopyPixels(nullptr, width * 4, static_cast<UINT>(pixels.size()), pixels.data())))
        return {};

    return {std::move(pixels), static_cast<int>(width), static_cast<int>(height)};
}

PrototypeRenderer::ImageTexture PrototypeRenderer::LoadUiImage(const std::wstring &path)
{
    const auto image = ReadRgbaImage(path);
    if (image.pixels.empty()) return {};
    ImageTexture result{0, image.width, image.height};
    glGenTextures(1, &result.texture);
    if (!result.texture)
        return {};

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, result.texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, result.width, result.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, image.pixels.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);
    return result;
}

const PrototypeRenderer::ImageTexture &PrototypeRenderer::CachedUiImage(const std::wstring &path)
{
    auto found = m_uiImages.find(path);
    if (found == m_uiImages.end())
    {
        const auto texture = LoadUiImage(path);
        if (!texture.texture)
            std::wcerr << L"Unable to load UI image: " << path << L'\n';
        // Negative caching is shared by fit, clipped fill and nine-slice rendering.
        found = m_uiImages.emplace(path, texture).first;
    }
    return found->second;
}

bool PrototypeRenderer::UiImage(const std::wstring &path, float x, float y, float width, float height,
                                 Color tint, float portion, bool stretch)
{
    if (width <= 0 || height <= 0 || path.empty() || !std::isfinite(portion))
        return false;
    portion = (std::clamp)(portion, 0.f, 1.f);
    if (portion == 0)
        return true;
    Flush(false);
    const auto &texture = CachedUiImage(path);
    if (!texture.texture)
        return false;
    const float scale = (std::min)(width / texture.width, height / texture.height);
    const float w = stretch ? width : texture.width * scale;
    const float h = stretch ? height : texture.height * scale;
    x += (width - w) * .5f;
    y += (height - h) * .5f;
    const auto vertex = [&](float px, float py, float u, float v) {
        return Vertex{px, py, tint.r, tint.g, tint.b, tint.a, u, v};
    };
    const float right = x + w * portion;
    m_vertices.push_back(vertex(x, y, 0, 0));
    m_vertices.push_back(vertex(right, y, portion, 0));
    m_vertices.push_back(vertex(right, y + h, portion, 1));
    m_vertices.push_back(vertex(x, y, 0, 0));
    m_vertices.push_back(vertex(right, y + h, portion, 1));
    m_vertices.push_back(vertex(x, y + h, 0, 1));
    Flush(false, texture.texture, true);
    return true;
}

bool PrototypeRenderer::UiNineSlice(const std::wstring &path, float x, float y, float width, float height,
                                     float border, float sourceBorder, Color tint)
{
    if (width <= 0 || height <= 0 || border < 0 || sourceBorder < 0 || path.empty())
        return false;
    Flush(false);
    const auto &texture = CachedUiImage(path);
    if (!texture.texture)
        return false;
    const float bx = (std::min)(border, width * .5f), by = (std::min)(border, height * .5f);
    const float su = (std::min)(.5f, sourceBorder / texture.width);
    const float sv = (std::min)(.5f, sourceBorder / texture.height);
    const float xs[] = {x, x + bx, x + width - bx, x + width};
    const float ys[] = {y, y + by, y + height - by, y + height};
    const float us[] = {0, su, 1 - su, 1}, vs[] = {0, sv, 1 - sv, 1};
    const auto vertex = [&](int column, int row) {
        return Vertex{xs[column], ys[row], tint.r, tint.g, tint.b, tint.a, us[column], vs[row]};
    };
    for (int row = 0; row < 3; ++row)
        for (int column = 0; column < 3; ++column)
        {
            if (xs[column+1] <= xs[column] || ys[row+1] <= ys[row])
                continue;
            m_vertices.push_back(vertex(column, row));
            m_vertices.push_back(vertex(column+1, row));
            m_vertices.push_back(vertex(column+1, row+1));
            m_vertices.push_back(vertex(column, row));
            m_vertices.push_back(vertex(column+1, row+1));
            m_vertices.push_back(vertex(column, row+1));
        }
    Flush(false, texture.texture, true);
    return true;
}
