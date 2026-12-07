#pragma once

#include <functional>
#include <utility>

#include "haylen/core/Application.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/lua/Application.hpp"

namespace haylen::test {

// The application of Lua apps with plugins that the test adds to the set of each engine after those of Lua, the way a C++ app keeps a Lua application.
class LuaApplication final : public core::Application {
  public:
    explicit LuaApplication(std::function<void(core::PluginSet&)> configure) : onPlugins(std::move(configure)) {}

    void configurePlugins(core::PluginSet& set) override {
        application.configurePlugins(set);
        onPlugins(set);
    }
    void configure(core::AppConfig& config) override {
        application.configure(config);
    }
    void start(core::Engine& engine) override {
        application.start(engine);
    }
    void stop(core::Engine& engine) override {
        application.stop(engine);
    }

  private:
    lua::Application application;
    std::function<void(core::PluginSet&)> onPlugins;
};

} // namespace haylen::test
