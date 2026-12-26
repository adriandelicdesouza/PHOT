#include "phot/host.hpp"
#include "phot/lifecycle.hpp"
#include "phot/logging.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace phot {

Host::~Host() {
    if (initialized_) {
        shutdown();
    }
}

bool Host::init(const std::filesystem::path& config_path) {
    if (initialized_) {
        return true;
    }

    config_path_ = config_path;
    if (auto loaded = load(config_path_)) {
        config_ = std::move(*loaded);
    } else {
        PHOT_LOG_WARN("host", "Falling back to default config.");
        config_ = default_config();
    }

    seed_mock_snapshot();
    sim_time_ = 0.0f;
    initialized_ = true;

    PHOT_LOG_INFO("host", "PHOT Host initialized (mock authority=true)");
    return true;
}

void Host::seed_mock_snapshot() {
    snapshot_ = Snapshot{};
    snapshot_.tick = 0;
    snapshot_.authority = true;

    snapshot_.subjects = {
        Subject{0, 100.0f, 50.0f,  10.0f, 0.0f,  5.0f},
        Subject{1,  85.0f, 40.0f, -15.0f, 2.0f, 12.0f},
        Subject{2,  70.0f, 65.0f,   5.0f, 1.0f, -8.0f}
    };

    snapshot_.adversaries = {
        Adversary{101,   25.0f, 0.0f,   15.0f},
        Adversary{102,  -80.0f, 4.0f,   60.0f},
        Adversary{103,  140.0f, 2.0f, -110.0f},
        Adversary{104, -220.0f, 8.0f,  190.0f},
        Adversary{105,  310.0f, 5.0f,  260.0f}
    };

    snapshot_.objects = {
        Object{201,  12.0f, 1.0f,  12.0f},
        Object{202, -30.0f, 0.5f,  20.0f},
        Object{203,  45.0f, 2.0f, -35.0f},
        Object{204,   0.0f, 3.0f,  75.0f}
    };
}

void Host::load_all(const std::filesystem::path& plugins_dir) {
    if (!initialized_) {
        PHOT_LOG_WARN("host", "load_all called before init; initializing with defaults.");
        init();
    }

    auto discovered = discover_plugins(plugins_dir);
    auto ordered = resolve_load_order(discovered);

    plugins_.clear();
    plugins_.reserve(ordered.size());

    for (const auto& manifest : ordered) {
        if (auto loaded = load_plugin_binary(manifest)) {
            plugins_.push_back(std::move(*loaded));
        }
    }

    load_plugins(*this, plugins_);
    PHOT_LOG_INFO("host", "Active plugins loaded: " + std::to_string(loaded_plugin_count()));
}

void Host::tick(float dt) {
    if (!initialized_) {
        return;
    }

    const float safe_dt = std::clamp(dt, 0.0f, 0.25f);
    const float multiplier = std::clamp(get_binding_value("motion.multiplier", 1.0f), 0.1f, 5.0f);
    const bool lock_metric_a = is_binding_enabled("state.invariant");
    const bool teleport_origin = is_binding_enabled("motion.teleport_origin");

    snapshot_.tick += 1;
    sim_time_ += safe_dt * multiplier;

    // Mutate host-owned mock subjects with smooth sine waves.
    for (std::size_t i = 0; i < snapshot_.subjects.size(); ++i) {
        auto& s = snapshot_.subjects[i];
        const float phase = static_cast<float>(i) * 1.3f;

        if (i == 0 && teleport_origin) {
            s.x = 0.0f;
            s.y = 0.0f;
            s.z = 0.0f;
        } else {
            s.x = std::sin(sim_time_ + phase) * (15.0f + 5.0f * static_cast<float>(i)) * multiplier;
            s.y = std::cos(sim_time_ * 0.7f + phase) * 3.0f;
            s.z = std::cos(sim_time_ + phase) * (15.0f + 5.0f * static_cast<float>(i));
        }

        if (lock_metric_a) {
            s.metric_a = 100.0f;
        } else {
            s.metric_a = 75.0f + 25.0f * std::sin(sim_time_ * 0.8f + phase);
        }
        s.metric_b = 50.0f + 30.0f * std::cos(sim_time_ * 1.1f + phase);
    }

    // Mutate host-owned mock adversaries along gentle sine orbits.
    for (std::size_t i = 0; i < snapshot_.adversaries.size(); ++i) {
        auto& a = snapshot_.adversaries[i];
        const float base_radius = 35.0f + static_cast<float>(i) * 85.0f;
        const float phase = static_cast<float>(i) * 0.9f;
        a.x = std::cos(sim_time_ * 0.35f + phase) * base_radius;
        a.y = 2.0f + std::sin(sim_time_ * 0.5f + phase) * 4.0f;
        a.z = std::sin(sim_time_ * 0.35f + phase) * base_radius;
    }

    // Mutate host-owned mock objects.
    for (std::size_t i = 0; i < snapshot_.objects.size(); ++i) {
        auto& o = snapshot_.objects[i];
        const float phase = static_cast<float>(i) * 1.7f;
        o.y = 1.5f + std::sin(sim_time_ * 1.2f + phase) * 1.0f;
    }

    update_plugins(plugins_, safe_dt);
}

void Host::shutdown() {
    if (!initialized_) {
        return;
    }

    unload_plugins(plugins_);
    plugins_.clear();

    if (!save(config_path_, config_)) {
        PHOT_LOG_WARN("host", "Failed to save config during shutdown.");
    }

    initialized_ = false;
    PHOT_LOG_INFO("host", "PHOT Host shutdown complete.");
}

const Snapshot& Host::get_snapshot() const noexcept {
    return snapshot_;
}

Config& Host::get_config() noexcept {
    return config_;
}

const Config& Host::get_config() const noexcept {
    return config_;
}

void Host::apply_binding(const std::string& id, float value) {
    auto& binding = config_.bindings[id];
    binding.value = value;

    if (id == "state.invariant") {
        binding.enabled = (value != 0.0f);
        if (binding.enabled) {
            for (auto& s : snapshot_.subjects) {
                s.metric_a = 100.0f;
            }
        }
    } else if (id == "motion.multiplier") {
        binding.value = std::clamp(value, 0.1f, 5.0f);
        binding.enabled = true;
    } else if (id == "motion.teleport_origin") {
        binding.enabled = (value != 0.0f);
        if (binding.enabled && !snapshot_.subjects.empty()) {
            snapshot_.subjects[0].x = 0.0f;
            snapshot_.subjects[0].y = 0.0f;
            snapshot_.subjects[0].z = 0.0f;
        }
    } else if (id == "telemetry.draw_markers") {
        binding.enabled = (value != 0.0f);
    } else if (id == "telemetry.max_distance") {
        const float clamped = std::clamp(value, 10.0f, 500.0f);
        binding.value = clamped;
        config_.telemetry.max_distance = clamped;
    }
}

void Host::set_binding_enabled(const std::string& id, bool enabled) {
    auto& binding = config_.bindings[id];
    binding.enabled = enabled;
    if (id == "state.invariant" || id == "motion.teleport_origin" || id == "telemetry.draw_markers") {
        apply_binding(id, enabled ? 1.0f : 0.0f);
    }
}

bool Host::is_binding_enabled(const std::string& id) const {
    if (auto it = config_.bindings.find(id); it != config_.bindings.end()) {
        return it->second.enabled;
    }
    return false;
}

float Host::get_binding_value(const std::string& id, float fallback) const {
    if (auto it = config_.bindings.find(id); it != config_.bindings.end()) {
        return it->second.value;
    }
    return fallback;
}

std::size_t Host::loaded_plugin_count() const noexcept {
    std::size_t count = 0;
    for (const auto& p : plugins_) {
        if (p.loaded && p.instance) {
            ++count;
        }
    }
    return count;
}

} // namespace phot
