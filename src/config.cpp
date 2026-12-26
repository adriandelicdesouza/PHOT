#include "phot/config.hpp"
#include "phot/logging.hpp"

#include <nlohmann/json.hpp>

#include <fstream>
#include <string>

namespace phot {

namespace {

constexpr const char* kConfigSchema = "phot/config/v1";
constexpr int kConfigVersion = 1;

} // namespace

Config default_config() {
    Config cfg;
    cfg.schema = kConfigSchema;
    cfg.version = kConfigVersion;
    cfg.overlay.enabled = true;
    cfg.overlay.toggle_key = "VK_OEM_3";
    cfg.overlay.font_scale = 1.0f;

    cfg.bindings["state.invariant"] = Binding{false, 0.0f, 0};
    cfg.bindings["motion.multiplier"] = Binding{true, 1.0f, 0};
    cfg.bindings["motion.teleport_origin"] = Binding{false, 0.0f, 0};
    cfg.bindings["telemetry.draw_markers"] = Binding{true, 1.0f, 0};

    cfg.telemetry.max_distance = 250.0f;
    return cfg;
}

std::optional<Config> load(const std::filesystem::path& path) {
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) {
        Config cfg = default_config();
        PHOT_LOG_INFO("config", "Config missing at " + path.string() + "; writing defaults.");
        if (!save(path, cfg)) {
            PHOT_LOG_WARN("config", "Failed to write default config to " + path.string());
        }
        return cfg;
    }

    std::ifstream in(path);
    if (!in.is_open()) {
        PHOT_LOG_ERROR("config", "Failed to open config file: " + path.string());
        return std::nullopt;
    }

    nlohmann::json j;
    try {
        in >> j;
    } catch (const nlohmann::json::exception& e) {
        PHOT_LOG_ERROR("config", std::string("JSON parse error: ") + e.what());
        return std::nullopt;
    }

    if (!j.is_object()) {
        PHOT_LOG_ERROR("config", "Config root must be a JSON object.");
        return std::nullopt;
    }

    const std::string schema = j.value("$schema", std::string{});
    const int version = j.value("version", 0);
    if (schema != kConfigSchema || version != kConfigVersion) {
        PHOT_LOG_ERROR("config", "Unsupported config schema/version: schema='" + schema +
                                     "', version=" + std::to_string(version));
        return std::nullopt;
    }

    Config cfg = default_config();
    cfg.schema = schema;
    cfg.version = version;

    try {
        if (j.contains("overlay") && j["overlay"].is_object()) {
            const auto& ov = j["overlay"];
            cfg.overlay.enabled = ov.value("enabled", cfg.overlay.enabled);
            cfg.overlay.toggle_key = ov.value("toggle_key", cfg.overlay.toggle_key);
            cfg.overlay.font_scale = ov.value("font_scale", cfg.overlay.font_scale);
        }

        if (j.contains("bindings") && j["bindings"].is_object()) {
            cfg.bindings.clear();
            for (const auto& [name, val] : j["bindings"].items()) {
                if (!val.is_object()) {
                    continue;
                }
                Binding b;
                b.enabled = val.value("enabled", false);
                b.value = val.value("value", 0.0f);
                b.key = val.value("key", 0);
                cfg.bindings[name] = b;
            }
        }

        if (j.contains("telemetry") && j["telemetry"].is_object()) {
            const auto& tel = j["telemetry"];
            cfg.telemetry.max_distance = tel.value("max_distance", cfg.telemetry.max_distance);
        }
    } catch (const nlohmann::json::exception& e) {
        PHOT_LOG_ERROR("config", std::string("Config field type mismatch: ") + e.what());
        return std::nullopt;
    }

    return cfg;
}

bool save(const std::filesystem::path& path, const Config& cfg) {
    nlohmann::json j;
    j["$schema"] = cfg.schema.empty() ? kConfigSchema : cfg.schema;
    j["version"] = cfg.version > 0 ? cfg.version : kConfigVersion;
    j["overlay"] = {
        {"enabled", cfg.overlay.enabled},
        {"toggle_key", cfg.overlay.toggle_key},
        {"font_scale", cfg.overlay.font_scale}
    };

    nlohmann::json bindings_json = nlohmann::json::object();
    for (const auto& [name, b] : cfg.bindings) {
        bindings_json[name] = {
            {"enabled", b.enabled},
            {"value", b.value},
            {"key", b.key}
        };
    }
    j["bindings"] = std::move(bindings_json);

    j["telemetry"] = {
        {"max_distance", cfg.telemetry.max_distance}
    };

    if (path.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
    }

    std::ofstream out(path, std::ios::trunc);
    if (!out.is_open()) {
        PHOT_LOG_ERROR("config", "Failed to open config for writing: " + path.string());
        return false;
    }

    out << j.dump(2) << '\n';
    out.flush();
    return out.good();
}

} // namespace phot
