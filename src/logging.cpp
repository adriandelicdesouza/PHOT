#include "phot/logging.hpp"

#include <cstdio>
#include <mutex>
#include <string>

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
            fp = std::fopen("./phot.log", "a");
            if (fp) {
                std::setvbuf(fp, nullptr, _IOLBF, 0);
            }
        }
        ~FileHolder() {
            if (fp) {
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
