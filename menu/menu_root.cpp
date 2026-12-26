#include "phot/overlay.hpp"
#include "phot/host.hpp"

#include <imgui.h>

namespace phot::menu_root {

void draw(Host& host) {
    ImGui::SetNextWindowSize(ImVec2(520.0f, 380.0f), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("PHOT Overlay")) {
        ImGui::End();
        return;
    }

    const Snapshot& snap = host.get_snapshot();
    ImGui::Text("Tick: %llu | Authority: %s | Plugins: %zu",
                static_cast<unsigned long long>(snap.tick),
                snap.authority ? "host (mock)" : "none",
                host.loaded_plugin_count());
    ImGui::Separator();

    if (ImGui::BeginTabBar("PhotOverlayTabs")) {
        if (ImGui::BeginTabItem("State")) {
            menu_tabs::draw_state(host);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Motion")) {
            menu_tabs::draw_motion(host);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Telemetry")) {
            menu_tabs::draw_telemetry(host);
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    ImGui::End();
}

} // namespace phot::menu_root
