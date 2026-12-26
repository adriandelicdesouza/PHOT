#include "phot/overlay.hpp"
#include "phot/host.hpp"

#include <imgui.h>

#include <cmath>

namespace phot::menu_tabs {

void draw_telemetry(Host& host) {
    bool draw_markers = host.is_binding_enabled("telemetry.draw_markers");
    if (ImGui::Checkbox("draw adversary markers", &draw_markers)) {
        host.set_binding_enabled("telemetry.draw_markers", draw_markers);
    }

    float max_distance = host.get_config().telemetry.max_distance;
    if (ImGui::SliderFloat("max_distance", &max_distance, 10.0f, 500.0f, "%.1f m")) {
        host.apply_binding("telemetry.max_distance", max_distance);
    }

    ImGui::Separator();
    ImGui::TextUnformatted("Mock Adversaries (distance from origin)");

    const Snapshot& snap = host.get_snapshot();
    int visible_count = 0;

    for (const auto& a : snap.adversaries) {
        const float dist = std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z);
        const bool in_range = (dist <= max_distance);
        if (in_range) {
            ++visible_count;
        }

        if (draw_markers && in_range) {
            ImGui::Text("[MARKER] Adversary #%d | dist=%.2f | pos=(%.1f, %.1f, %.1f)",
                        a.id, dist, a.x, a.y, a.z);
        } else {
            ImGui::TextDisabled("         Adversary #%d | dist=%.2f | pos=(%.1f, %.1f, %.1f) %s",
                                a.id, dist, a.x, a.y, a.z,
                                in_range ? "(markers off)" : "(out of range)");
        }
    }

    ImGui::Separator();
    ImGui::Text("In range: %d / %zu", visible_count, snap.adversaries.size());
}

} // namespace phot::menu_tabs
