#pragma once

#include <string_view>

namespace phot {

enum class Level {
    Trace,
    Debug,
    Info,
    Warn,
    Error
};

const char* level_to_string(Level level) noexcept;

void log(Level level, std::string_view tag, std::string_view message);

} // namespace phot

#define PHOT_LOG_TRACE(tag, msg) ::phot::log(::phot::Level::Trace, (tag), (msg))
#define PHOT_LOG_DEBUG(tag, msg) ::phot::log(::phot::Level::Debug, (tag), (msg))
#define PHOT_LOG_INFO(tag, msg)  ::phot::log(::phot::Level::Info,  (tag), (msg))
#define PHOT_LOG_WARN(tag, msg)  ::phot::log(::phot::Level::Warn,  (tag), (msg))
#define PHOT_LOG_ERROR(tag, msg) ::phot::log(::phot::Level::Error, (tag), (msg))
