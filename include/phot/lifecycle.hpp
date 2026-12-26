#pragma once

#include "phot/plugin.hpp"

#include <vector>

namespace phot {

class Host;

// Topologically sorts manifests by dependencies.
// Plugins with missing dependencies or participating in/depending on cycles are logged and skipped.
std::vector<PluginManifest> resolve_load_order(const std::vector<PluginManifest>& manifests);

// Calls on_load(host) in dependency order.
void load_plugins(Host& host, std::vector<LoadedPlugin>& plugins);

// Calls on_update(dt) in dependency order for all active plugins.
void update_plugins(std::vector<LoadedPlugin>& plugins, float dt);

// Calls on_unload() in reverse dependency order for all active plugins.
void unload_plugins(std::vector<LoadedPlugin>& plugins);

} // namespace phot
