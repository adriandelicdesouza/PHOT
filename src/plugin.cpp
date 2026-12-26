#include "phot/plugin.hpp"
#include "phot/logging.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <fstream>
#include <string>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace phot {

namespace {

std::filesystem::path resolve_plugin_binary(const std::filesystem::path& plugin_dir) {
    const std::string dir_name = plugin_dir.filename().string();
    std::error_code ec;

    // 1. ./plugins/<dir>/<dir>.dll
    const auto direct = plugin_dir / (dir_name + ".dll");
    if (std::filesystem::is_regular_file(direct, ec)) {
        return direct;
    }

    // 2. First *.dll inside ./plugins/<dir>/
    if (std::filesystem::is_directory(plugin_dir, ec)) {
        for (const auto& entry : std::filesystem::directory_iterator(plugin_dir, ec)) {
            if (entry.is_regular_file(ec) && entry.path().extension() == ".dll") {
                return entry.path();
            }
        }
    }

    // 3. ./plugins/<dir>.dll (CMake RUNTIME_OUTPUT_DIRECTORY = ${CMAKE_BINARY_DIR}/plugins)
    const auto sibling = plugin_dir.parent_path() / (dir_name + ".dll");
    if (std::filesystem::is_regular_file(sibling, ec)) {
        return sibling;
    }

    return sibling;
}

} // namespace

LoadedPlugin::LoadedPlugin(LoadedPlugin&& other) noexcept
    : manifest(std::move(other.manifest)),
      instance(std::move(other.instance)),
      module_handle(other.module_handle),
      loaded(other.loaded) {
    other.module_handle = nullptr;
    other.loaded = false;
}

LoadedPlugin& LoadedPlugin::operator=(LoadedPlugin&& other) noexcept {
    if (this != &other) {
        release();
        manifest = std::move(other.manifest);
        instance = std::move(other.instance);
        module_handle = other.module_handle;
        loaded = other.loaded;
        other.module_handle = nullptr;
        other.loaded = false;
    }
    return *this;
}

LoadedPlugin::~LoadedPlugin() {
    release();
}

void LoadedPlugin::release() noexcept {
    // Destroy the plugin instance BEFORE unloading the DLL so its destructor code remains mapped.
    instance.reset();
    loaded = false;

#if defined(_WIN32)
    if (module_handle) {
        FreeLibrary(static_cast<HMODULE>(module_handle));
        module_handle = nullptr;
    }
#else
    module_handle = nullptr;
#endif
}

std::optional<PluginManifest> parse_manifest(const std::filesystem::path& manifest_path) {
    std::ifstream in(manifest_path);
    if (!in.is_open()) {
        PHOT_LOG_ERROR("plugin", "Failed to open manifest: " + manifest_path.string());
        return std::nullopt;
    }

    nlohmann::json j;
    try {
        in >> j;
    } catch (const nlohmann::json::exception& e) {
        PHOT_LOG_ERROR("plugin", "Invalid JSON in manifest " + manifest_path.string() + ": " + e.what());
        return std::nullopt;
    }

    if (!j.is_object()) {
        PHOT_LOG_ERROR("plugin", "Manifest root must be an object: " + manifest_path.string());
        return std::nullopt;
    }

    if (!j.contains("id") || !j["id"].is_string() ||
        !j.contains("name") || !j["name"].is_string() ||
        !j.contains("version") || !j["version"].is_string() ||
        !j.contains("api_version") || !j["api_version"].is_number_integer()) {
        PHOT_LOG_ERROR("plugin", "Manifest missing required fields: " + manifest_path.string());
        return std::nullopt;
    }

    PluginManifest m;
    m.schema = j.value("$schema", std::string{});
    m.id = j["id"].get<std::string>();
    m.name = j["name"].get<std::string>();
    m.version = j["version"].get<std::string>();
    m.api_version = j["api_version"].get<int>();
    m.manifest_path = manifest_path;
    m.plugin_dir = manifest_path.parent_path();

    if (m.api_version != kPluginApiVersion) {
        PHOT_LOG_ERROR("plugin", "Rejecting plugin '" + m.id + "': unsupported api_version " +
                                     std::to_string(m.api_version) + " (expected " +
                                     std::to_string(kPluginApiVersion) + ")");
        return std::nullopt;
    }

    if (j.contains("dependencies")) {
        if (!j["dependencies"].is_array()) {
            PHOT_LOG_ERROR("plugin", "Manifest 'dependencies' must be an array: " + manifest_path.string());
            return std::nullopt;
        }
        for (const auto& dep : j["dependencies"]) {
            if (!dep.is_string()) {
                PHOT_LOG_ERROR("plugin", "Manifest dependency entry must be a string: " + manifest_path.string());
                return std::nullopt;
            }
            m.dependencies.push_back(dep.get<std::string>());
        }
    }

    m.binary_path = resolve_plugin_binary(m.plugin_dir);
    return m;
}

std::vector<PluginManifest> discover_plugins(const std::filesystem::path& plugins_dir) {
    std::vector<PluginManifest> manifests;
    std::error_code ec;

    if (!std::filesystem::exists(plugins_dir, ec) || !std::filesystem::is_directory(plugins_dir, ec)) {
        PHOT_LOG_WARN("plugin", "Plugins directory not found: " + plugins_dir.string());
        return manifests;
    }

    for (const auto& entry : std::filesystem::directory_iterator(plugins_dir, ec)) {
        if (!entry.is_directory(ec)) {
            continue;
        }
        const auto manifest_path = entry.path() / "manifest.json";
        if (!std::filesystem::is_regular_file(manifest_path, ec)) {
            continue;
        }
        if (auto parsed = parse_manifest(manifest_path)) {
            PHOT_LOG_INFO("plugin", "Discovered plugin '" + parsed->id + "' v" + parsed->version);
            manifests.push_back(std::move(*parsed));
        }
    }

    std::sort(manifests.begin(), manifests.end(),
              [](const PluginManifest& a, const PluginManifest& b) { return a.id < b.id; });
    return manifests;
}

std::optional<LoadedPlugin> load_plugin_binary(const PluginManifest& manifest) {
#if defined(_WIN32)
    const std::string dll_path = manifest.binary_path.string();
    HMODULE mod = LoadLibraryA(dll_path.c_str());
    if (!mod) {
        PHOT_LOG_ERROR("plugin", "LoadLibraryA failed for '" + manifest.id + "' at " + dll_path +
                                     " (error " + std::to_string(GetLastError()) + ")");
        return std::nullopt;
    }

    auto create_fn = reinterpret_cast<PluginCreateFn>(GetProcAddress(mod, "phot_plugin_create"));
    auto destroy_fn = reinterpret_cast<PluginDestroyFn>(GetProcAddress(mod, "phot_plugin_destroy"));

    if (!create_fn || !destroy_fn) {
        PHOT_LOG_ERROR("plugin", "Plugin '" + manifest.id +
                                     "' missing required exports phot_plugin_create/phot_plugin_destroy");
        FreeLibrary(mod);
        return std::nullopt;
    }

    Plugin* raw = create_fn();
    if (!raw) {
        PHOT_LOG_ERROR("plugin", "phot_plugin_create returned null for '" + manifest.id + "'");
        FreeLibrary(mod);
        return std::nullopt;
    }

    LoadedPlugin result;
    result.manifest = manifest;
    result.module_handle = static_cast<void*>(mod);
    result.instance = PluginPtr(raw, PluginDeleter{destroy_fn});
    result.loaded = false;
    return result;
#else
    PHOT_LOG_WARN("plugin", "Dynamic DLL loading via LoadLibraryA is only available on Windows; skipping '" +
                                manifest.id + "'");
    return std::nullopt;
#endif
}

} // namespace phot
