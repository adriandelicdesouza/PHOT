#include "phot/lifecycle.hpp"
#include "phot/logging.hpp"

#include <algorithm>
#include <map>
#include <queue>
#include <set>
#include <string>
#include <unordered_map>

namespace phot {

std::vector<PluginManifest> resolve_load_order(const std::vector<PluginManifest>& manifests) {
    std::map<std::string, PluginManifest> valid;

    for (const auto& m : manifests) {
        if (m.id.empty()) {
            PHOT_LOG_ERROR("lifecycle", "Skipping plugin with empty id: " + m.manifest_path.string());
            continue;
        }
        if (valid.contains(m.id)) {
            PHOT_LOG_ERROR("lifecycle", "Duplicate plugin id '" + m.id + "'; skipping " + m.manifest_path.string());
            continue;
        }
        valid.emplace(m.id, m);
    }

    // Iteratively prune plugins with missing (or transitively missing) dependencies.
    bool changed = true;
    while (changed) {
        changed = false;
        std::vector<std::string> to_remove;
        for (const auto& [id, m] : valid) {
            for (const auto& dep : m.dependencies) {
                if (!valid.contains(dep)) {
                    PHOT_LOG_ERROR("lifecycle", "Skipping plugin '" + id + "': missing dependency '" + dep + "'");
                    to_remove.push_back(id);
                    break;
                }
            }
        }
        for (const auto& id : to_remove) {
            valid.erase(id);
            changed = true;
        }
    }

    // Kahn's topological sort with lexicographical tie-breaking for deterministic order.
    std::unordered_map<std::string, int> in_degree;
    std::unordered_map<std::string, std::vector<std::string>> dependents;

    for (const auto& [id, m] : valid) {
        in_degree[id] = 0;
    }

    for (const auto& [id, m] : valid) {
        std::set<std::string> unique_deps(m.dependencies.begin(), m.dependencies.end());
        for (const auto& dep : unique_deps) {
            dependents[dep].push_back(id);
            in_degree[id] += 1;
        }
    }

    std::priority_queue<std::string, std::vector<std::string>, std::greater<std::string>> ready;
    for (const auto& [id, deg] : in_degree) {
        if (deg == 0) {
            ready.push(id);
        }
    }

    std::vector<PluginManifest> ordered;
    ordered.reserve(valid.size());
    std::set<std::string> visited;

    while (!ready.empty()) {
        std::string current = ready.top();
        ready.pop();

        visited.insert(current);
        ordered.push_back(valid.at(current));

        if (auto it = dependents.find(current); it != dependents.end()) {
            for (const auto& dep_id : it->second) {
                int& deg = in_degree[dep_id];
                deg -= 1;
                if (deg == 0) {
                    ready.push(dep_id);
                }
            }
        }
    }

    if (ordered.size() != valid.size()) {
        for (const auto& [id, _] : valid) {
            if (!visited.contains(id)) {
                PHOT_LOG_ERROR("lifecycle", "Skipping plugin '" + id +
                                                "': dependency cycle detected (or depends on cycle)");
            }
        }
    }

    return ordered;
}

void load_plugins(Host& host, std::vector<LoadedPlugin>& plugins) {
    for (auto& entry : plugins) {
        if (!entry.instance) {
            continue;
        }
        const std::string id = entry.manifest.id;
        PHOT_LOG_INFO("lifecycle", "Loading plugin '" + id + "'");
        if (entry.instance->on_load(host)) {
            entry.loaded = true;
        } else {
            PHOT_LOG_ERROR("lifecycle", "Plugin '" + id + "' returned false from on_load; disabling.");
            entry.loaded = false;
        }
    }
}

void update_plugins(std::vector<LoadedPlugin>& plugins, float dt) {
    for (auto& entry : plugins) {
        if (entry.loaded && entry.instance) {
            entry.instance->on_update(dt);
        }
    }
}

void unload_plugins(std::vector<LoadedPlugin>& plugins) {
    for (auto it = plugins.rbegin(); it != plugins.rend(); ++it) {
        if (it->loaded && it->instance) {
            PHOT_LOG_INFO("lifecycle", "Unloading plugin '" + it->manifest.id + "'");
            it->instance->on_unload();
            it->loaded = false;
        }
    }
}

} // namespace phot
