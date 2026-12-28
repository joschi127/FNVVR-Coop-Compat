// New Vegas Co-op by Zyrcxies (https://github.com/Zyrcxies/NewVegasCoop). Reusing this code? See LICENSE: credit and the same license are required.
// Modified in FNVVR-Coop-Compat (https://github.com/joschi127/FNVVR-Coop-Compat): older logs kept in logs-archive/; a log
// another copy of the game writes is left alone with its previous one.

#include "log.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <windows.h>

namespace
{
    std::FILE* g_file = nullptr;
    std::mutex g_mutex, g_fileMutex;
    std::condition_variable g_wake;
    std::vector<std::string> g_pending;
    size_t g_dropped = 0;
    bool g_console = false;
    char g_path[MAX_PATH] = "";
    std::atomic<int> g_minLevel{static_cast<int>(LogLevel::Debug)};
    std::atomic<Log::LineHook> g_lineHook{nullptr};
    constexpr size_t kMaxPending = 20000;

    const char* LevelName(LogLevel level)
    {
        switch (level)
        {
        case LogLevel::Debug: return "DEBUG";
        case LogLevel::Info:  return "INFO ";
        case LogLevel::Warn:  return "WARN ";
        default:              return "ERROR";
        }
    }

    void WriteWaiting()
    {
        std::lock_guard file(g_fileMutex);
        std::vector<std::string> lines;
        size_t dropped = 0;
        {
            std::lock_guard lock(g_mutex);
            lines.swap(g_pending);
            dropped = g_dropped;
            g_dropped = 0;
        }
        if (!g_file || (lines.empty() && !dropped))
            return;
        for (const std::string& line : lines)
            std::fputs(line.c_str(), g_file);
        if (dropped)
            std::fprintf(g_file, "(%zu log lines dropped: the disk was too slow)\n", dropped);
        std::fflush(g_file);
    }

    // How many older logs stay in logs-archive/ per log name (NVCoop, NVCoop-2, ...).
    constexpr size_t kArchivedLogs = 10;

    // The log before the last one (<name>.previous.log) moves to logs-archive/<name>_<its last write time>.log,
    // so the log of a crash survives a few restarts; only the newest kArchivedLogs stay.
    void ArchivePrevious(const char* folder, const char* name, const char* previous)
    {
        WIN32_FILE_ATTRIBUTE_DATA data{};
        if (!GetFileAttributesExA(previous, GetFileExInfoStandard, &data))
            return;
        FILETIME local{};
        SYSTEMTIME time{};
        FileTimeToLocalFileTime(&data.ftLastWriteTime, &local);
        FileTimeToSystemTime(&local, &time);
        char archive[MAX_PATH], target[MAX_PATH], pattern[MAX_PATH];
        std::snprintf(archive, sizeof(archive), "%slogs-archive", folder);
        CreateDirectoryA(archive, nullptr);
        std::snprintf(target, sizeof(target), "%s\\%s_%04u%02u%02u-%02u%02u%02u.log", archive, name, time.wYear,
                      time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond);
        MoveFileExA(previous, target, MOVEFILE_REPLACE_EXISTING);

        // "NVCoop_*" does not match "NVCoop-2_*", so each copy of the game keeps its own ten
        std::vector<std::string> kept;
        std::snprintf(pattern, sizeof(pattern), "%s\\%s_*.log", archive, name);
        WIN32_FIND_DATAA found;
        HANDLE search = FindFirstFileA(pattern, &found);
        if (search != INVALID_HANDLE_VALUE)
        {
            do
                kept.emplace_back(found.cFileName);
            while (FindNextFileA(search, &found));
            FindClose(search);
        }
        std::sort(kept.begin(), kept.end());
        for (size_t i = 0; i + kArchivedLogs < kept.size(); ++i)
            DeleteFileA((std::string(archive) + "\\" + kept[i]).c_str());
    }

    // FNVVR-Coop-Compat: another copy of the game writes this log (it is open without sharing writes)
    bool WrittenElsewhere(const char* path)
    {
        HANDLE h = CreateFileA(path, GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h != INVALID_HANDLE_VALUE)
        {
            CloseHandle(h);
            return false;
        }
        return GetLastError() == ERROR_SHARING_VIOLATION;
    }

    void Writer()
    {
        for (;;)
        {
            {
                std::unique_lock lock(g_mutex);
                g_wake.wait_for(lock, std::chrono::milliseconds(200));
            }
            WriteWaiting();
        }
    }
}

void Log::Open(const char* folder)
{
    {
        std::lock_guard lock(g_mutex);
        for (int i = 1; !g_file && i <= 4; ++i)
        {
            char path[MAX_PATH], previous[MAX_PATH];
            const char* suffix = i == 1 ? "" : (i == 2 ? "-2" : (i == 3 ? "-3" : "-4"));
            std::snprintf(path, sizeof(path), "%sNVCoop%s.log", folder, suffix);
            std::snprintf(previous, sizeof(previous), "%sNVCoop%s.previous.log", folder, suffix);
            // FNVVR-Coop-Compat: a log another copy writes keeps its previous one (it was archived before the open failed)
            if (WrittenElsewhere(path))
                continue;
            if (GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES)
            {
                char name[32];
                std::snprintf(name, sizeof(name), "NVCoop%s", suffix);
                ArchivePrevious(folder, name, previous);
            }
            MoveFileExA(path, previous, MOVEFILE_REPLACE_EXISTING);
            g_file = _fsopen(path, "w", _SH_DENYWR);
            if (g_file)
                std::snprintf(g_path, sizeof(g_path), "%s", path);
        }
        if (!g_file)
            return;
    }
    try
    {
        std::thread(Writer).detach();
        std::atexit(Log::Flush);
    }
    catch (...)
    {
    }
}

void Log::EchoToConsole(bool on)
{
    g_console = on;
}

void Log::SetLevel(LogLevel level)
{
    g_minLevel = static_cast<int>(level);
}

void Log::SetLineHook(LineHook hook)
{
    g_lineHook = hook;
}

void Log::Flush()
{
    WriteWaiting();
}

const char* Log::FilePath()
{
    return g_path;
}

void Log::Write(LogLevel level, const char* fmt, ...)
{
    if (static_cast<int>(level) < g_minLevel)
        return;
    char message[1024];
    va_list args;
    va_start(args, fmt);
    vsnprintf(message, sizeof(message), fmt, args);
    va_end(args);

    SYSTEMTIME t;
    GetLocalTime(&t);
    char line[1100];
    std::snprintf(line, sizeof(line), "%02d:%02d:%02d.%03d %s %s\n", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds,
        LevelName(level), message);
    if (LineHook hook = g_lineHook)
        hook(message);

    {
        std::lock_guard lock(g_mutex);
        if (g_console)
        {
            std::printf("%02d:%02d:%02d %s %s\n", t.wHour, t.wMinute, t.wSecond, LevelName(level), message);
            std::fflush(stdout);
        }
        if (!g_file)
            return;
        if (g_pending.size() < kMaxPending)
            g_pending.emplace_back(line);
        else
            ++g_dropped;
    }
    if (level == LogLevel::Error)
        WriteWaiting();
}
