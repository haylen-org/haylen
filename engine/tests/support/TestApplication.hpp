#pragma once

#include <functional>
#include <utility>

#include "haylen/core/Application.hpp"
#include "haylen/core/PluginSet.hpp"

namespace haylen::test {

// Application whose start hook and plugins the test supplies.
class TestApplication final : public core::Application {
  public:
    explicit TestApplication(std::function<void(core::Engine&)> hook, std::function<void(core::PluginSet&)> configure = {}) : onStart(std::move(hook)), onPlugins(std::move(configure)) {}

    void configurePlugins(core::PluginSet& set) override {
        if (onPlugins) {
            onPlugins(set);
        }
    }

    void start(core::Engine& engine) override {
        if (onStart) {
            onStart(engine);
        }
    }

  private:
    std::function<void(core::Engine&)> onStart;
    std::function<void(core::PluginSet&)> onPlugins;
};

} // namespace haylen::test
