#include "phot/overlay.hpp"
#include "phot/host.hpp"

#include <imgui.h>

namespace phot::menu_tabs {

void draw_state(Host& host) {
    bool lock_metric_a = host.is_binding_enabled("state.invariant");
    if (ImGui::Checkbox("Lock metric_a", &lock_metric_a)) {
        host.set_binding_enabled("state.invariant", lock_metric_a);
    }

    float multiplier = host.get_binding_value("motion.multiplier", 1.0f);
    if (ImGui::SliderFloat("metric multiplier", &multiplier, 0.1f, 5.0f, "%.2fx")) {
        host.apply_binding("motion.multiplier", multiplier);
    }

    ImGui::Separator();
    ImGui::TextUnformatted("Mock Subjects");

    const Snapshot& snap = host.get_snapshot();
    if (ImGui::BeginTable("SubjectsTable", 5, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) {
        ImGui::TableSetupColumn("ID");
        ImGui::TableSetupColumn("metric_a");
        ImGui::TableSetupColumn("metric_b");
        ImGui::TableSetupColumn("pos (x, y, z)");
        ImGui::TableSetupColumn("Status");
        ImGui::TableHeadersRow();

        for (const auto& s : snap.subjects) {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::Text("%d", s.id);
            ImGui::TableSetColumnIndex(1);
            ImGui::Text("%.2f", s.metric_a);
            ImGui::TableSetColumnIndex(2);
            ImGui::Text("%.2f", s.metric_b);
            ImGui::TableSetColumnIndex(3);
            ImGui::Text("(%.1f, %.1f, %.1f)", s.x, s.y, s.z);
            ImGui::TableSetColumnIndex(4);
            ImGui::TextUnformatted(lock_metric_a ? "locked" : "live");
        }
        ImGui::EndTable();
    }
}

} // namespace phot::menu_tabs
