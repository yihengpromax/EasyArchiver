#include "archiverprogress.h"

#include <mutex>

namespace {

std::mutex                       g_mutex;
EasyArcProgress::ProgressHandler g_progress;
EasyArcProgress::TotalHandler    g_total;
EasyArcProgress::FileHandler     g_file;
EasyArcProgress::Options         g_options;
bool                             g_active = false;

} // namespace

namespace EasyArcProgress {

void Begin(ProgressHandler handler)
{
    std::lock_guard<std::mutex> lock(g_mutex);
    g_progress = std::move(handler);
    g_active   = static_cast<bool>(g_progress);
}

void End()
{
    std::lock_guard<std::mutex> lock(g_mutex);
    g_progress = nullptr;
    g_total    = nullptr;
    g_file     = nullptr;
    g_active   = false;
}

bool Active()
{
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_active;
}

void SetTotalHandler(TotalHandler handler)
{
    std::lock_guard<std::mutex> lock(g_mutex);
    g_total = std::move(handler);
}

void SetFileHandler(FileHandler handler)
{
    std::lock_guard<std::mutex> lock(g_mutex);
    g_file = std::move(handler);
}

void SetOptions(const Options& options)
{
    std::lock_guard<std::mutex> lock(g_mutex);
    g_options = options;
}

Options CurrentOptions()
{
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_options;
}

bool Report(std::uint64_t processedBytes)
{
    ProgressHandler handler;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        if (!g_active || !g_progress)
            return true;
        handler = g_progress;   // 拷贝一份，避免回调期间持锁
    }
    return handler(processedBytes);
}

void NotifyTotal(std::uint64_t totalBytes)
{
    TotalHandler handler;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        handler = g_total;
    }
    if (handler)
        handler(totalBytes);
}

void NotifyFile(const std::string& utf8Name)
{
    FileHandler handler;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        handler = g_file;
    }
    if (handler)
        handler(utf8Name);
}

} // namespace EasyArcProgress
