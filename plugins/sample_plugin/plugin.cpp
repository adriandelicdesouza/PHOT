#include "phot/host.hpp"
#include "phot/logging.hpp"
#include "phot/plugin.hpp"

#include <cstdint>
#include <string>

namespace {

class SamplePlugin final : public phot::Plugin {
public:
    const char* id() const override { return "sample.plugin"; }
    const char* name() const override { return "Sample Plugin"; }
    const char* version() const override { return "0.1.0"; }

    bool on_load(phot::Host& host) override {
        host_ = &host;
        frame_count_ = 0;
        tick_counter_ = 0;
        PHOT_LOG_INFO("sample.plugin", "sample plugin loaded");
        return true;
    }

    void on_update(float /*dt*/) override {
        ++frame_count_;
        if (frame_count_ % 60 == 0) {
            ++tick_counter_;
            PHOT_LOG_INFO("sample.plugin", "tick " + std::to_string(tick_counter_));
        }
    }

    void on_unload() override {
        PHOT_LOG_INFO("sample.plugin", "sample plugin unloaded");
        host_ = nullptr;
    }

private:
    phot::Host* host_ = nullptr;
    std::uint64_t frame_count_ = 0;
    std::uint64_t tick_counter_ = 0;
};

} // namespace

extern "C" {

PHOT_PLUGIN_EXPORT phot::Plugin* phot_plugin_create() {
    return new SamplePlugin();
}

PHOT_PLUGIN_EXPORT void phot_plugin_destroy(phot::Plugin* plugin) {
    delete plugin;
}

} // extern "C"
