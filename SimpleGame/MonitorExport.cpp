#include "stdafx.h"
#include "MonitorExport.h"
#include <fstream>
#include <iostream>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#endif

namespace
{
#ifdef _WIN32
std::wstring MonitorEnvironment(const wchar_t *name)
{
    wchar_t value[32768] = {};
    const DWORD length = GetEnvironmentVariableW(name, value, 32768);
    return length && length < 32768 ? std::wstring(value, length) : std::wstring{};
}

std::wstring CommandArgument(std::wstring_view value)
{
    // Windows command-line escaping, including quoted paths with spaces and trailing backslashes.
    std::wstring result = L"\"";
    size_t slashes = 0;
    for (wchar_t c : value)
        if (c == L'\\') ++slashes;
        else
        {
            result.append(c == L'"' ? slashes * 2 + 1 : slashes, L'\\');
            slashes = 0;
            result += c;
        }
    result.append(slashes * 2, L'\\');
    return result + L'"';
}
#endif
}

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
#ifdef _WIN32
    if (m_dashboardProcess)
    {
        const HANDLE child = static_cast<HANDLE>(m_dashboardProcess);
        if (WaitForSingleObject(child, 0) == WAIT_TIMEOUT)
            TerminateProcess(child, 0); // Helper is read-only and belongs exclusively to this exporter.
        CloseHandle(child);
    }
#endif
}

void MonitorExport::StartDashboard()
{
#ifdef _WIN32
    if (MonitorEnvironment(L"DUNGEON_MONITOR_AUTOOPEN") == L"0") return;
    wchar_t module[32768] = {};
    const DWORD moduleLength = GetModuleFileNameW(nullptr, module, 32768);
    if (!moduleLength || moduleLength >= 32768) return;
    const auto executableDir = std::filesystem::path(module).parent_path();
    std::filesystem::path script = executableDir / L"NpcMonitor" / L"server.py";
    // Copied runtime assets work independently of the working directory or repository location.
    if (!std::filesystem::is_regular_file(script))
    {
        auto ancestor = executableDir;
        for (int i = 0; i < 6; ++i)
        {
            const auto candidate = ancestor / L"Tools" / L"NpcMonitor" / L"server.py";
            if (std::filesystem::is_regular_file(candidate)) { script = candidate; break; }
            if (ancestor == ancestor.parent_path()) break;
            ancestor = ancestor.parent_path();
        }
    }
    if (!std::filesystem::is_regular_file(script))
    {
        std::cout << "[MONITOR] dashboard assets missing: rebuild to copy NpcMonitor beside the EXE\n";
        return;
    }
    std::vector<std::filesystem::path> interpreters;
    const auto custom = MonitorEnvironment(L"DUNGEON_MONITOR_PYTHON");
    if (!custom.empty()) interpreters.emplace_back(custom);
    const auto profile = MonitorEnvironment(L"USERPROFILE"), local = MonitorEnvironment(L"LOCALAPPDATA");
    if (!profile.empty())
        interpreters.push_back(std::filesystem::path(profile) / L".cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe");
    if (!local.empty())
        for (const wchar_t *version : {L"Python314", L"Python313", L"Python312", L"Python311", L"Python310", L"Python39"})
            interpreters.push_back(std::filesystem::path(local) / L"Programs/Python" / version / L"python.exe");
    wchar_t onPath[32768] = {};
    const DWORD pathLength = SearchPathW(nullptr, L"python.exe", nullptr, 32768, onPath, nullptr);
    if (pathLength && pathLength < 32768 && std::wstring(onPath).find(L"WindowsApps") == std::wstring::npos)
        interpreters.emplace_back(onPath); // Do not launch a Windows Store installation alias.
    std::filesystem::path python;
    for (const auto &candidate : interpreters)
        if (std::filesystem::is_regular_file(candidate)) { python = candidate; break; }
    if (python.empty())
    {
        std::cout << "[MONITOR] Python not found; set DUNGEON_MONITOR_PYTHON to python.exe. No install was attempted.\n";
        return;
    }
    const auto directory = std::filesystem::absolute(m_directory);
    std::wstring command = CommandArgument(python.wstring()) + L" -X utf8 -u " + CommandArgument(script.wstring()) +
        L" --state " + CommandArgument((directory / L"state.json").wstring()) +
        L" --port 8790 --fallback-port --open-browser --owner-pid " + std::to_wstring(GetCurrentProcessId()) +
        L" --ready-file " + CommandArgument((directory / L"dashboard.json").wstring());
    SECURITY_ATTRIBUTES security = {sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    const HANDLE log = CreateFileW((directory / L"server.log").c_str(), GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE, &security, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    const HANDLE input = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
        &security, OPEN_EXISTING, 0, nullptr);
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESHOWWINDOW;
    startup.wShowWindow = SW_HIDE;
    if (log != INVALID_HANDLE_VALUE && input != INVALID_HANDLE_VALUE)
    {
        startup.dwFlags |= STARTF_USESTDHANDLES;
        startup.hStdOutput = startup.hStdError = log;
        startup.hStdInput = input;
    }
    PROCESS_INFORMATION process{};
    const BOOL launched = CreateProcessW(python.c_str(), command.data(), nullptr, nullptr,
        (startup.dwFlags & STARTF_USESTDHANDLES) != 0, CREATE_NO_WINDOW, nullptr,
        script.parent_path().c_str(), &startup, &process);
    const DWORD error = launched ? ERROR_SUCCESS : GetLastError();
    if (log != INVALID_HANDLE_VALUE) CloseHandle(log);
    if (input != INVALID_HANDLE_VALUE) CloseHandle(input);
    if (launched)
    {
        CloseHandle(process.hThread);
        m_dashboardProcess = process.hProcess;
        std::cout << "[MONITOR] hidden dashboard helper started; browser opens after HTTP readiness. Details: "
                  << (directory / L"server.log").u8string() << '\n';
    }
    else std::cout << "[MONITOR] dashboard helper launch failed, Win32=" << error << '\n';
#endif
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
        bool dashboardAttempted = false;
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
            if (written && !dashboardAttempted)
            {
                dashboardAttempted = true;
                try { StartDashboard(); }
                catch (const std::exception &error)
                {
                    std::cout << "[MONITOR] dashboard startup unavailable: " << error.what() << '\n';
                }
            }
        }
    }
    catch (const std::exception &error)
    {
        m_enabled = false;
        std::cout << "[MONITOR] exporter disabled: " << error.what() << '\n';
    }
}
