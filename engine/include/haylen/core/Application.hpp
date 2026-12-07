#pragma once

#include <memory>

namespace haylen::core {

class Engine;
class PluginSet;
struct AppConfig;

// Entry point of an app. The runtime creates it before it reads `haylen.json`, lets it add the plugins of the engine, whose definitions name the sections of `haylen.json` that they read, lets it adjust the configuration, creates the window and starts it once the engine is ready.
class Application {
  public:
    virtual ~Application() = default;

    // Defined by the executable, not by the engine. The `haylen` player and generated Lua apps return the application of the Lua layer.
    [[nodiscard]] static std::unique_ptr<Application> create();

    // Adds the plugins of the process, which start once at the earliest point of the platform and outlive every engine of the process. Defined by the executable next to `create`.
    static void configureProcess(PluginSet& set);

    // Changes the plugin set of each engine before any plugin starts: adds the plugins of the app after the built-ins, removes built-ins and chooses the provider of a service that several plugins provide.
    virtual void configurePlugins(PluginSet& set);

    // Adjusts the configuration read from `haylen.json` and validates the sections that the plugins of the app read, whose errors fail the app with their reason before the engine starts.
    virtual void configure(AppConfig& config);
    virtual void start(Engine& engine) = 0;
    virtual void stop(Engine& engine);
};

} // namespace haylen::core
