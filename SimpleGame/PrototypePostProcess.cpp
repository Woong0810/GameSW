#include "stdafx.h"
#include "PrototypeRenderer.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <Windows.h>

namespace
{
// Radiance RGBE scanlines, FORMAT=32-bit_rle_rgbe, canonical -Y/+X orientation.
// Streaming decoding avoids keeping a large HDR image in CPU/GPU memory.
bool ReadSkyColor(std::istream &file, Color &result)
{
    std::string line;
    auto readLine = [&]() {
        if (!std::getline(file, line))
            return false;

        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        return line.size() <= 8192;
    };

    if (!readLine() || (line != "#?RADIANCE" && line != "#?RGBE"))
        return false;

    bool format = false, separator = false;

    for (int n = 0; n < 256 && readLine(); ++n)
    {
        if (line.empty())
        {
            separator = true;
            break;
        }

        if (line.rfind("FORMAT=", 0) == 0)
        {
            if (line != "FORMAT=32-bit_rle_rgbe")
                return false;

            format = true;
        }
    }

    if (!format || !separator || !readLine())
        return false;

    std::istringstream resolution(line);
    std::string yAxis, xAxis, trailing;
    int width = 0, height = 0;

    if (!(resolution >> yAxis >> height >> xAxis >> width))
        return false;

    if (resolution >> trailing)
        return false;

    if (yAxis != "-Y" || xAxis != "+X" || width < 1 || height < 2 || width > 8192 || height > 4096 ||
        width != height * 2)
        return false;

    std::vector<std::array<unsigned char, 4>> row(width);
    double sums[3] = {}, totalWeight = 0;
    auto readBytes = [&](unsigned char *p, int count) {
        return static_cast<bool>(file.read(reinterpret_cast<char *>(p), count));
    };

    for (int y = 0; y < height; ++y)
    {
        unsigned char first[4];

        if (!readBytes(first, 4))
            return false;

        if (width >= 8 && first[0] == 2 && first[1] == 2 && !(first[2] & 128))
        {
            if (((int(first[2]) << 8) | first[3]) != width)
                return false;

            for (int channel = 0; channel < 4; ++channel)
            {
                int x = 0;

                while (x < width)
                {
                    const int code = file.get();

                    if (code <= 0)
                        return false;

                    const int count = code > 128 ? code - 128 : code;

                    if (count > width - x)
                        return false;

                    if (code > 128)
                    {
                        const int value = file.get();

                        if (value < 0)
                            return false;

                        for (int n = 0; n < count; ++n)
                            row[x++][channel] = static_cast<unsigned char>(value);
                    }
                    else
                    {
                        for (int n = 0; n < count; ++n)
                        {
                            const int value = file.get();

                            if (value < 0)
                                return false;

                            row[x++][channel] = static_cast<unsigned char>(value);
                        }
                    }
                }
            }
        }
        else
        {
            // Flat RGBE pixels are supported; legacy (1,1,1,count) RLE is rejected.
            std::copy(first, first + 4, row[0].begin());

            for (int x = 1; x < width; ++x)
                if (!readBytes(row[x].data(), 4))
                    return false;

            for (const auto &p : row)
                if (p[0] == 1 && p[1] == 1 && p[2] == 1)
                    return false;
        }

        if (y >= height / 2)
            continue;

        const double theta = (y + .5) * 3.141592653589793 / height;

        // Spherical area and diffuse cosine weighting for a surface facing upward.
        const double weight = std::sin(theta) * std::cos(theta);

        for (const auto &p : row)
        {
            const double scale = p[3] ? std::ldexp(1.0, int(p[3]) - 136) : 0.0;

            for (int c = 0; c < 3; ++c)
                sums[c] += (p[c] + .5) * scale * weight;
            totalWeight += weight;
        }
    }

    if (totalWeight <= 0)
        return false;

    const double luminance = (.2126 * sums[0] + .7152 * sums[1] + .0722 * sums[2]) / totalWeight;

    if (!std::isfinite(luminance) || luminance <= 1e-12)
        return false;

    // Normalize unknown photographic exposure, preserving the HDR sky's chromaticity.
    const double normalization = .72 / (luminance * totalWeight);
    result = {static_cast<float>(sums[0] * normalization), static_cast<float>(sums[1] * normalization),
              static_cast<float>(sums[2] * normalization), 1.f};
    return true;
}
}

void PrototypeRenderer::ReloadEnvironment()
{
    wchar_t module[32768] = {};
    const DWORD count = GetModuleFileNameW(nullptr, module, 32768);

    if (!count || count >= 32768)
    {
        std::cerr << "HDRI: executable directory unavailable; keeping current environment.\n";
        return;
    }

    const auto path = std::filesystem::path(module).parent_path() / L"Assets" / L"Environment" / L"environment.hdr";
    std::ifstream file(path, std::ios::binary);
    Color color;

    if (file && ReadSkyColor(file, color))
    {
        m_environment = color;
        m_environmentLoaded = true;
        std::cout << "HDRI loaded: normalized upper-hemisphere diffuse ambient (no PBR reflections).\n";
    }
    else
    {
        m_environment = {.62f, .72f, .82f, 1.f};
        m_environmentLoaded = false;
        std::cerr << "HDRI missing/unsupported: using default cool ambient. Expected executable's "
                     "Assets/Environment/environment.hdr, 2:1 RGBE -Y/+X, up to 8192x4096.\n";
    }
}

GLuint PrototypeRenderer::LoadPostProgram(const char *fragment)
{
    const GLuint vs = LoadShader("PostProcess.vs", GL_VERTEX_SHADER);
    const GLuint fs = LoadShader(fragment, GL_FRAGMENT_SHADER);

    if (!vs || !fs)
    {
        if (vs)
            glDeleteShader(vs);

        if (fs)
            glDeleteShader(fs);
        return 0;
    }

    GLuint program = glCreateProgram();

    if (program)
    {
        glAttachShader(program, vs);
        glAttachShader(program, fs);
        glLinkProgram(program);
        GLint ok = GL_FALSE;
        glGetProgramiv(program, GL_LINK_STATUS, &ok);

        if (!ok)
        {
            char log[4096] = {};
            glGetProgramInfoLog(program, sizeof(log), nullptr, log);
            std::cerr << fragment << " link: " << log << '\n';
            glDeleteProgram(program);
            program = 0;
        }
    }

    glDeleteShader(vs);
    glDeleteShader(fs);
    return program;
}

void PrototypeRenderer::InitPostProcessing()
{
    m_filter = LoadPostProgram("PostFilter.fs");
    m_composite = LoadPostProgram("PostComposite.fs");
    glGenVertexArrays(1, &m_fullscreenVao);
}

void PrototypeRenderer::ReleasePostTargets()
{
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteFramebuffers(static_cast<GLsizei>(m_targets.size()), m_targets.data());
    glDeleteTextures(static_cast<GLsizei>(m_images.size()), m_images.data());

    if (m_depthBuffer)
        glDeleteRenderbuffers(1, &m_depthBuffer);
    m_depthBuffer = 0;
    m_targets.fill(0);
    m_images.fill(0);
}

void PrototypeRenderer::ResizePostTargets()
{
    ReleasePostTargets();

    if (!m_filter || !m_composite || !m_fullscreenVao)
        return;

    GLint maxSize = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxSize);

    if (m_width > maxSize || m_height > maxSize)
    {
        std::cerr << "Post processing: window exceeds texture limit; direct rendering until next resize.\n";
        return;
    }

    m_halfWidth = (std::max)(1, (m_width + 1) / 2);
    m_halfHeight = (std::max)(1, (m_height + 1) / 2);
    glGenFramebuffers(static_cast<GLsizei>(m_targets.size()), m_targets.data());
    glGenTextures(static_cast<GLsizei>(m_images.size()), m_images.data());
    glGenRenderbuffers(1, &m_depthBuffer);
    glBindRenderbuffer(GL_RENDERBUFFER, m_depthBuffer);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, m_width, m_height);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    glActiveTexture(GL_TEXTURE0);

    for (size_t i = 0; i < m_targets.size(); ++i)
    {
        glBindTexture(GL_TEXTURE_2D, m_images[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, i == 0 ? m_width : m_halfWidth, i == 0 ? m_height : m_halfHeight, 0,
                     GL_RGBA, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindFramebuffer(GL_FRAMEBUFFER, m_targets[i]);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_images[i], 0);

        if (i == 0)
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, m_depthBuffer);
        glDrawBuffer(GL_COLOR_ATTACHMENT0);

        if (!m_targets[i] || !m_images[i] || glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        {
            std::cerr << "Post processing: incomplete HDR framebuffer; direct rendering until next resize.\n";
            ReleasePostTargets();
            return;
        }

        // Keep disabled blur/bloom inputs defined, even before their first enabled frame.
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT);
    }

    glBindTexture(GL_TEXTURE_2D, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void PrototypeRenderer::FilterImage(GLuint source, int destination, float dx, float dy, bool extract)
{
    glBindFramebuffer(GL_FRAMEBUFFER, m_targets[destination]);
    glViewport(0, 0, m_halfWidth, m_halfHeight);
    glUseProgram(m_filter);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, source);
    glUniform1i(glGetUniformLocation(m_filter, "u_Source"), 0);
    glUniform2f(glGetUniformLocation(m_filter, "u_Direction"), dx, dy);
    glUniform1i(glGetUniformLocation(m_filter, "u_Extract"), extract ? 1 : 0);
    glUniform1f(glGetUniformLocation(m_filter, "u_Threshold"), m_post.bloomThreshold);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    ++m_drawCalls;
}

void PrototypeRenderer::EndScene()
{
    Flush(true);
    glDisable(GL_DEPTH_TEST);

    if (!m_targets[0])
        return;

    glDisable(GL_BLEND);
    glBindVertexArray(m_fullscreenVao);

    if (m_post.enabled && m_post.edgeBlur)
    {
        FilterImage(m_images[0], 1, 0, 0, false);

        for (int i = 0; i < 3; ++i)
        {
            FilterImage(m_images[1], 2, 1, 0, false);
            FilterImage(m_images[2], 1, 0, 1, false);
        }
    }

    if (m_post.enabled && m_post.bloom)
    {
        FilterImage(m_images[0], 3, 0, 0, true);

        for (int i = 0; i < 5; ++i)
        {
            FilterImage(m_images[3], 4, 1, 0, false);
            FilterImage(m_images[4], 3, 0, 1, false);
        }
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, m_width, m_height);
    glUseProgram(m_composite);
    const GLuint inputs[] = {m_images[0], m_images[1], m_images[3]};
    const char *samplers[] = {"u_Scene", "u_Blur", "u_Bloom"};

    for (int i = 0; i < 3; ++i)
    {
        glActiveTexture(GL_TEXTURE0 + i);
        glBindTexture(GL_TEXTURE_2D, inputs[i]);
        glUniform1i(glGetUniformLocation(m_composite, samplers[i]), i);
    }

    glUniform1i(glGetUniformLocation(m_composite, "u_Enabled"), m_post.enabled ? 1 : 0);
    glUniform1f(glGetUniformLocation(m_composite, "u_BloomStrength"), m_post.bloom ? m_post.bloomStrength : 0.f);
    glUniform1f(glGetUniformLocation(m_composite, "u_VignetteStrength"),
                m_post.vignette ? m_post.vignetteStrength : 0.f);
    glUniform1f(glGetUniformLocation(m_composite, "u_EdgeBlurStrength"),
                m_post.edgeBlur ? m_post.edgeBlurStrength : 0.f);
    glUniform2f(glGetUniformLocation(m_composite, "u_EdgeRange"), m_post.edgeStart, m_post.edgeEnd);
    glUniform1f(glGetUniformLocation(m_composite, "u_Exposure"), m_post.exposure);
    glUniform1f(glGetUniformLocation(m_composite, "u_Time"), m_frameTime);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    ++m_drawCalls;
    glBindVertexArray(0);

    for (int i = 2; i >= 0; --i)
    {
        glActiveTexture(GL_TEXTURE0 + i);
        glBindTexture(GL_TEXTURE_2D, 0);
    }

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(m_program);
    glUniform1i(m_world, 0);
}

std::string PrototypeRenderer::PostStatus() const
{
    std::ostringstream text;
    text << "F3 FX " << (m_targets[0] ? (m_post.enabled ? "ON" : "OFF") : "UNAVAILABLE") << "  F4 BLOOM "
         << (m_post.bloom ? "ON" : "OFF") << "  F5 VIGNETTE " << (m_post.vignette ? "ON" : "OFF") << "  F6 BLUR "
         << (m_post.edgeBlur ? "ON" : "OFF") << "  F7 ENV "
         << (!m_post.environment ? "OFF" : (m_environmentLoaded ? "HDRI" : "DEFAULT")) << "  EXP " << std::fixed
         << std::setprecision(2) << m_post.exposure;
    return text.str();
}
