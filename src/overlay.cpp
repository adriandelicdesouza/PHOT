#include "phot/overlay.hpp"

#include <algorithm>
#include <atomic>

namespace phot::overlay {

namespace {

std::atomic<Host*> g_host{nullptr};
std::atomic<bool> g_visible{true};
std::atomic<float> g_font_scale{1.0f};

} // namespace

void set_host(Host* host) noexcept {
    g_host.store(host, std::memory_order_release);
}

Host* get_host() noexcept {
    return g_host.load(std::memory_order_acquire);
}

void set_visible(bool visible) noexcept {
    g_visible.store(visible, std::memory_order_release);
}

bool is_visible() noexcept {
    return g_visible.load(std::memory_order_acquire);
}

void toggle_visible() noexcept {
    bool expected = g_visible.load(std::memory_order_relaxed);
    while (!g_visible.compare_exchange_weak(expected, !expected, std::memory_order_acq_rel)) {
    }
}

void set_font_scale(float scale) noexcept {
    const float clamped = std::clamp(scale, 0.5f, 3.0f);
    g_font_scale.store(clamped, std::memory_order_release);
}

float get_font_scale() noexcept {
    return g_font_scale.load(std::memory_order_acquire);
}

} // namespace phot::overlay
