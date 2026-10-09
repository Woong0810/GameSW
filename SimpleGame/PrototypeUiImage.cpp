#include "stdafx.h"
#include "PrototypeRenderer.h"
#include <Windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <filesystem>
#include <iostream>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

PrototypeRenderer::ImageTexture PrototypeRenderer::LoadUiImage(const std::wstring &path)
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

    ImageTexture result;
    result.width = static_cast<int>(width);
    result.height = static_cast<int>(height);
    glGenTextures(1, &result.texture);
    if (!result.texture)
        return {};

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, result.texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, result.width, result.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);
    return result;
}

bool PrototypeRenderer::UiImage(const std::wstring &path, float x, float y, float width, float height)
{
    if (width <= 0 || height <= 0)
        return false;

    Flush(false);
    auto found = m_uiImages.find(path);
    if (found == m_uiImages.end())
    {
        const auto texture = LoadUiImage(path);
        if (!texture.texture)
            std::wcerr << L"Unable to load UI image: " << path << L'\n';
        // Cache failure too: missing assets must not trigger disk IO every frame.
        found = m_uiImages.emplace(path, texture).first;
    }

    const auto &texture = found->second;
    if (!texture.texture)
        return false;

    const float scale = (std::min)(width / texture.width, height / texture.height);
    const float w = texture.width * scale, h = texture.height * scale;
    x += (width - w) * .5f;
    y += (height - h) * .5f;
    const auto vertex = [](float px, float py, float u, float v) {
        return Vertex{px, py, 1, 1, 1, 1, u, v};
    };
    m_vertices.push_back(vertex(x, y, 0, 0));
    m_vertices.push_back(vertex(x + w, y, 1, 0));
    m_vertices.push_back(vertex(x + w, y + h, 1, 1));
    m_vertices.push_back(vertex(x, y, 0, 0));
    m_vertices.push_back(vertex(x + w, y + h, 1, 1));
    m_vertices.push_back(vertex(x, y + h, 0, 1));
    Flush(false, texture.texture, true);
    return true;
}
