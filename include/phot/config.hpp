#pragma once

#include <filesystem>
#include <map>
#include <optional>
#include <string>

namespace phot {

struct OverlayConfig {
    bool enabled = true;
    std::string toggle_key = "VK_OEM_3";
    float font_scale = 1.0f;
};

struct Binding {
    bool enabled = false;
    float value = 0.0f;
    int key = 0;
};

struct TelemetryConfig {
    float max_distance = 250.0f;
};

struct Config {
    std::string schema = "phot/config/v1";
    int version = 1;
    OverlayConfig overlay;
    std::map<std::string, Binding> bindings;
    TelemetryConfig telemetry;
};

Config default_config();

std::optional<Config> load(const std::filesystem::path& path);
bool save(const std::filesystem::path& path, const Config& cfg);

} // namespace phot
