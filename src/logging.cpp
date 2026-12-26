#include "phot/logging.hpp"

#include <cstdio>
#include <mutex>
#include <string>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace phot {

namespace {

std::mutex& log_mutex() {
    static std::mutex m;
    return m;
}

FILE* log_file_handle() {
    static struct FileHolder {
        FILE* fp = nullptr;
        FileHolder() {
#ifdef _WIN32
            wchar_t exe_path[MAX_PATH] = {};
            DWORD len = ::GetModuleFileNameW(nullptr, exe_path, MAX_PATH);
            std::wstring log_path;
            if (len > 0 && len < MAX_PATH) {
                std::wstring dir(exe_path, len);
                std::size_t sep = dir.find_last_of(L"\\/");
                if (sep != std::wstring::npos) {
                    dir.resize(sep + 1);
                } else {
                    dir.clear();
                }
                log_path = dir + L"phot.log";
            } else {
                log_path = L"phot.log";
            }
            FILE* opened = nullptr;
            if (_wfopen_s(&opened, log_path.c_str(), L"a") == 0 && opened != nullptr) {
                fp = opened;
                std::fwprintf(stdout, L"[INFO][logging] Opened log file: %ls\n", log_path.c_str());
                std::fflush(stdout);
            } else {
                fp = nullptr;
            }
#else
            const char* log_path = "./phot.log";
            FILE* opened = std::fopen(log_path, "a");
            if (opened != nullptr) {
                fp = opened;
                std::fprintf(stdout, "[INFO][logging] Opened log file: %s\n", log_path);
                std::fflush(stdout);
            } else {
                fp = nullptr;
            }
#endif
        }
        ~FileHolder() {
            if (fp != nullptr) {
                std::fflush(fp);
                std::fclose(fp);
                fp = nullptr;
            }
        }
    } holder;
    return holder.fp;
}

} // namespace

const char* level_to_string(Level level) noexcept {
    switch (level) {
        case Level::Trace: return "TRACE";
        case Level::Debug: return "DEBUG";
        case Level::Info:  return "INFO";
        case Level::Warn:  return "WARN";
        case Level::Error: return "ERROR";
    }
    return "INFO";
}

void log(Level level, std::string_view tag, std::string_view message) {
    std::string line;
    line.reserve(tag.size() + message.size() + 16);
    line.push_back('[');
    line.append(level_to_string(level));
    line.append("][");
    line.append(tag);
    line.append("] ");
    line.append(message);
    line.push_back('\n');

    std::lock_guard<std::mutex> lock(log_mutex());

    std::fwrite(line.data(), 1, line.size(), stdout);
    std::fflush(stdout);

    if (FILE* fp = log_file_handle()) {
        std::fwrite(line.data(), 1, line.size(), fp);
        std::fflush(fp);
    }
}

} // namespace phot
