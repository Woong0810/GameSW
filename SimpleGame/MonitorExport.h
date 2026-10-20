#pragma once
#include <condition_variable>
#include <filesystem>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <atomic>

namespace MonitorJson
{
std::string Quote(std::string_view value);
std::string Quote(std::wstring_view value);
}

// Latest-only mailbox: render thread never performs disk I/O or waits for a consumer.
class MonitorExport
{
public:
    MonitorExport();
    ~MonitorExport();
    MonitorExport(const MonitorExport &) = delete;
    MonitorExport &operator=(const MonitorExport &) = delete;
    bool Enabled() const { return m_enabled; }
    void Publish(std::string json);
    const std::filesystem::path &Directory() const { return m_directory; }
private:
    void Run();
    void StartDashboard();
    std::filesystem::path m_directory;
    std::atomic<bool> m_enabled{true};
    std::mutex m_mutex;
    std::condition_variable m_ready;
    std::string m_pending;
    bool m_stop = false;
    std::thread m_worker;
    void *m_dashboardProcess = nullptr; // Owned hidden helper only; never an existing user's server.
};
