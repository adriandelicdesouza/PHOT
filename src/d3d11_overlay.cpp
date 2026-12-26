#include "phot/overlay.hpp"
#include "phot/host.hpp"
#include "phot/logging.hpp"

#include <imgui.h>

#if defined(_WIN32)
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>
#endif

namespace phot::overlay {

namespace {
bool g_initialized = false;
} // namespace

bool is_initialized() noexcept {
    return g_initialized;
}

#if defined(_WIN32)
bool init(HWND hwnd, ID3D11Device* device, ID3D11DeviceContext* context) {
    if (g_initialized) {
        return true;
    }
    if (!hwnd || !device || !context) {
        PHOT_LOG_ERROR("overlay", "overlay::init called with null HWND, device, or context.");
        return false;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr;
    io.FontGlobalScale = get_font_scale();

    ImGui::StyleColorsDark();

    if (!ImGui_ImplWin32_Init(hwnd)) {
        PHOT_LOG_ERROR("overlay", "ImGui_ImplWin32_Init failed.");
        ImGui::DestroyContext();
        return false;
    }

    if (!ImGui_ImplDX11_Init(device, context)) {
        PHOT_LOG_ERROR("overlay", "ImGui_ImplDX11_Init failed.");
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        return false;
    }

    g_initialized = true;
    PHOT_LOG_INFO("overlay", "D3D11 ImGui overlay initialized.");
    return true;
}
#endif

void render() {
    if (!g_initialized || !is_visible()) {
        return;
    }

#if defined(_WIN32)
    ImGuiIO& io = ImGui::GetIO();
    io.FontGlobalScale = get_font_scale();

    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    if (Host* host = get_host()) {
        menu_root::draw(*host);
    }

    ImGui::Render();
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
#endif
}

void shutdown() {
    if (!g_initialized) {
        return;
    }

#if defined(_WIN32)
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
#endif

    g_initialized = false;
    PHOT_LOG_INFO("overlay", "D3D11 ImGui overlay shut down.");
}

} // namespace phot::overlay
