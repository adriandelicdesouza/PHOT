#pragma once

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <d3d11.h>
#endif

namespace phot {

class Host;

namespace menu_root {
void draw(Host& host);
} // namespace menu_root

namespace menu_tabs {
void draw_state(Host& host);
void draw_motion(Host& host);
void draw_telemetry(Host& host);
} // namespace menu_tabs

namespace overlay {

void set_host(Host* host) noexcept;
Host* get_host() noexcept;

void set_visible(bool visible) noexcept;
bool is_visible() noexcept;
void toggle_visible() noexcept;

void set_font_scale(float scale) noexcept;
float get_font_scale() noexcept;

#if defined(_WIN32)
bool init(HWND hwnd, ID3D11Device* device, ID3D11DeviceContext* context);
#endif
bool is_initialized() noexcept;
void render();
void shutdown();

} // namespace overlay

} // namespace phot
