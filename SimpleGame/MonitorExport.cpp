#include "stdafx.h"
#include "MonitorExport.h"
#include <fstream>
#include <iostream>
#ifdef _WIN32
#include <windows.h>
#endif

std::string MonitorJson::Quote(std::string_view value)
{
    static const char hex[] = "0123456789abcdef";
    std::string out = "\"";
    for (unsigned char c : value)
        if (c == '"' || c == '\\') { out += '\\'; out += static_cast<char>(c); }
        else if (c < 32)
        {
            out += "\\u00";
            out += hex[c >> 4];
            out += hex[c & 15];
        }
        else out += static_cast<char>(c);
    return out + '"';
}

std::string MonitorJson::Quote(std::wstring_view value)
{
    std::string utf8;
    for (size_t i = 0; i < value.size(); ++i)
    {
        unsigned c = static_cast<unsigned>(value[i]);
        if (c >= 0xd800 && c <= 0xdbff && i + 1 < value.size() &&
            value[i + 1] >= 0xdc00 && value[i + 1] <= 0xdfff)
            c = 0x10000 + ((c - 0xd800) << 10) + (static_cast<unsigned>(value[++i]) - 0xdc00);
        else if ((c >= 0xd800 && c <= 0xdfff) || c > 0x10ffff) c = 0xfffd;
        if (c < 0x80) utf8 += static_cast<char>(c);
        else if (c < 0x800)
        {
            utf8 += static_cast<char>(0xc0 | (c >> 6));
            utf8 += static_cast<char>(0x80 | (c & 63));
        }
        else if (c < 0x10000)
        {
            utf8 += static_cast<char>(0xe0 | (c >> 12));
            utf8 += static_cast<char>(0x80 | ((c >> 6) & 63));
            utf8 += static_cast<char>(0x80 | (c & 63));
        }
        else
        {
            utf8 += static_cast<char>(0xf0 | (c >> 18));
            utf8 += static_cast<char>(0x80 | ((c >> 12) & 63));
            utf8 += static_cast<char>(0x80 | ((c >> 6) & 63));
            utf8 += static_cast<char>(0x80 | (c & 63));
        }
    }
    return Quote(utf8);
}

MonitorExport::MonitorExport()
{
#ifdef _WIN32
    wchar_t disabled[8] = {}, path[32768] = {};
    if (GetEnvironmentVariableW(L"DUNGEON_MONITOR", disabled, 8) && disabled[0] == L'0')
    {
        m_enabled = false;
        return;
    }
    const DWORD custom = GetEnvironmentVariableW(L"DUNGEON_MONITOR_DIR", path, 32768);
    if (custom && custom < 32768) m_directory = path;
    else
    {
        const DWORD length = GetModuleFileNameW(nullptr, path, 32768);
        if (!length || length >= 32768) { m_enabled = false; return; }
        m_directory = std::filesystem::path(path).parent_path() / L"MonitorData";
    }
#else
    m_directory = std::filesystem::current_path() / "MonitorData";
#endif
    try { m_worker = std::thread(&MonitorExport::Run, this); }
    catch (const std::exception &error)
    {
        m_enabled = false;
        std::cout << "[MONITOR] exporter unavailable: " << error.what() << '\n';
    }
}

MonitorExport::~MonitorExport()
{
    { std::lock_guard<std::mutex> lock(m_mutex); m_stop = true; }
    m_ready.notify_one();
    if (m_worker.joinable()) m_worker.join();
}

void MonitorExport::Publish(std::string json)
{
    if (!m_enabled) return;
    std::unique_lock<std::mutex> lock(m_mutex, std::try_to_lock);
    if (!lock.owns_lock()) return;
    m_pending = std::move(json); // At most one queued snapshot, bounded regardless of browser/disk speed.
    m_ready.notify_one();
}

void MonitorExport::Run()
{
    try
    {
        std::filesystem::create_directories(m_directory);
        std::cout << "[MONITOR] JSON: " << (m_directory / "state.json").u8string() << '\n';
        bool warned = false;
        for (;;)
        {
            std::string data;
            {
                std::unique_lock<std::mutex> lock(m_mutex);
                m_ready.wait(lock, [&] { return m_stop || !m_pending.empty(); });
                if (m_stop) break;
                data.swap(m_pending);
            }
            const auto temp = m_directory / "state.tmp", file = m_directory / "state.json";
            bool written = false;
            {
                std::ofstream out(temp, std::ios::binary | std::ios::trunc);
                out.write(data.data(), static_cast<std::streamsize>(data.size()));
                out.close();
                written = !out.fail();
            }
#ifdef _WIN32
            written = written && MoveFileExW(temp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
#else
            if (written) std::filesystem::rename(temp, file);
#endif
            if (!written && !warned) { std::cout << "[MONITOR] snapshot write failed; retrying next update\n"; warned = true; }
        }
    }
    catch (const std::exception &error)
    {
        m_enabled = false;
        std::cout << "[MONITOR] exporter disabled: " << error.what() << '\n';
    }
}
