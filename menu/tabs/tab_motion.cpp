#include "phot/overlay.hpp"
#include "phot/host.hpp"

#include <imgui.h>

namespace phot::menu_tabs {

void draw_motion(Host& host) {
    float multiplier = host.get_binding_value("motion.multiplier", 1.0f);
    if (ImGui::SliderFloat("motion.multiplier", &multiplier, 0.1f, 5.0f, "%.2fx")) {
        host.apply_binding("motion.multiplier", multiplier);
    }

    bool teleport_origin = host.is_binding_enabled("motion.teleport_origin");
    if (ImGui::Checkbox("teleport subject 0 to origin", &teleport_origin)) {
        host.set_binding_enabled("motion.teleport_origin", teleport_origin);
    }

    ImGui::Separator();
    const Snapshot& snap = host.get_snapshot();
    if (!snap.subjects.empty()) {
        const Subject& s0 = snap.subjects[0];
        ImGui::Text("Subject 0 position: (%.2f, %.2f, %.2f)", s0.x, s0.y, s0.z);
    } else {
        ImGui::TextUnformatted("No mock subjects available.");
    }
}

} // namespace phot::menu_tabs
