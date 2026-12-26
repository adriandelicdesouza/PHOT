#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#if defined(_WIN32)
#define PHOT_PLUGIN_EXPORT __declspec(dllexport)
#else
#define PHOT_PLUGIN_EXPORT __attribute__((visibility("default")))
#endif

namespace phot {

class Host;

constexpr int kPluginApiVersion = 1;

struct Plugin {
    virtual ~Plugin() = default;
    virtual const char* id() const = 0;
    virtual const char* name() const = 0;
    virtual const char* version() const = 0;
    virtual bool on_load(Host&) = 0;
    virtual void on_update(float dt) = 0;
    virtual void on_unload() = 0;
};

using PluginCreateFn = Plugin* (*)();
using PluginDestroyFn = void (*)(Plugin*);

struct PluginManifest {
    std::string schema;
    std::string id;
    std::string name;
    std::string version;
    int api_version = 0;
    std::vector<std::string> dependencies;
    std::filesystem::path manifest_path;
    std::filesystem::path plugin_dir;
    std::filesystem::path binary_path;
};

struct PluginDeleter {
    PluginDestroyFn destroy_fn = nullptr;

    void operator()(Plugin* p) const noexcept {
        if (!p) {
            return;
        }
        if (destroy_fn) {
            destroy_fn(p);
        } else {
            delete p;
        }
    }
};

using PluginPtr = std::unique_ptr<Plugin, PluginDeleter>;

struct LoadedPlugin {
    PluginManifest manifest;
    PluginPtr instance{nullptr, PluginDeleter{nullptr}};
    void* module_handle = nullptr;
    bool loaded = false;

    LoadedPlugin() = default;
    LoadedPlugin(const LoadedPlugin&) = delete;
    LoadedPlugin& operator=(const LoadedPlugin&) = delete;

    LoadedPlugin(LoadedPlugin&& other) noexcept;
    LoadedPlugin& operator=(LoadedPlugin&& other) noexcept;
    ~LoadedPlugin();

    void release() noexcept;
};

std::optional<PluginManifest> parse_manifest(const std::filesystem::path& manifest_path);
std::vector<PluginManifest> discover_plugins(const std::filesystem::path& plugins_dir);
std::optional<LoadedPlugin> load_plugin_binary(const PluginManifest& manifest);

} // namespace phot
