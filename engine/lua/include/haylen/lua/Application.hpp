#pragma once

#include "haylen/core/Application.hpp"

namespace haylen::lua {

// Runs `source/main.lua` from the app package, after loading the autoloads that the `lua` section of `haylen.json` lists, or `source/background.lua` in an engine that a background task of the system started without a window, where the app has it. Apps written in Lua use it as their application, which adds the script plugin, which reads the `lua` section, and the development tools of Lua after the plugins of the engine.
class Application final : public haylen::core::Application {
  public:
    // Validates the `lua` section, so a wrong value fails the app with its reason before the engine starts.
    void configure(haylen::core::AppConfig& config) override;
    void configurePlugins(haylen::core::PluginSet& set) override;
    void prepareDevelopment(haylen::platform::DevelopmentSession& session) override;
    void start(haylen::core::Engine& engine) override;

    // Stops the autoloads, the last one first, while every other system still runs.
    void stop(haylen::core::Engine& engine) override;

  private:
    // Whether the person sees the app already as it starts, which came to the foreground while something held its start.
    [[nodiscard]] static bool isInForeground(const haylen::core::Engine& engine) noexcept;
};

} // namespace haylen::lua
