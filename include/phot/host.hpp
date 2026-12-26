#pragma once

#include "phot/config.hpp"
#include "phot/plugin.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace phot {

struct Subject {
    int id = 0;
    float metric_a = 100.0f;
    float metric_b = 50.0f;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct Adversary {
    int id = 0;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct Object {
    int id = 0;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct Snapshot {
    uint64_t tick = 0;
    std::vector<Subject> subjects;
    std::vector<Adversary> adversaries;
    std::vector<Object> objects;
    bool authority = true;
};

class Host {
public:
    Host() = default;
    ~Host();

    Host(const Host&) = delete;
    Host& operator=(const Host&) = delete;

    bool init(const std::filesystem::path& config_path = "phot.json");
    void load_all(const std::filesystem::path& plugins_dir = "plugins");
    void tick(float dt);
    void shutdown();

    const Snapshot& get_snapshot() const noexcept;
    Config& get_config() noexcept;
    const Config& get_config() const noexcept;

    // Mutates only this Host's own Config bindings and mock Snapshot fields.
    void apply_binding(const std::string& id, float value);
    void set_binding_enabled(const std::string& id, bool enabled);
    bool is_binding_enabled(const std::string& id) const;
    float get_binding_value(const std::string& id, float fallback = 0.0f) const;

    std::size_t loaded_plugin_count() const noexcept;

private:
    void seed_mock_snapshot();

    std::filesystem::path config_path_{"phot.json"};
    Config config_{};
    std::vector<LoadedPlugin> plugins_{};
    Snapshot snapshot_{};
    float sim_time_ = 0.0f;
    bool initialized_ = false;
};

} // namespace phot
