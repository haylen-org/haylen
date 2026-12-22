#pragma once

#include <memory>
#include <string_view>
#include <vector>

#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/platform/EmbeddedRuntime.hpp"

namespace haylen::platform {

// The apps that an app runs inside it, as `EmbeddedRuntime` describes. The plugin runs a frame of each embedded app that runs at the start of every frame of the app, in the stage `haylen.stage.preUpdate`, so the app draws the texture of each one in the same frame, asks for the frames that they need while one runs, sends them to the background with the app and destroys every one it made as it stops.
class EmbeddedRuntimesPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.platform.EmbeddedRuntimes";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    // Makes an embedded app, which starts with `EmbeddedRuntime::start` and lives while its caller keeps it. Throws as the constructor of `EmbeddedRuntime` does, and `std::logic_error` before the plugin started.
    [[nodiscard]] std::shared_ptr<EmbeddedRuntime> create(EmbeddedRuntime::Options options);

  private:
    void run(core::Engine& engine, const core::Plugin::StageContext& context);
    void setBackground(bool value);

    core::Engine* owner = nullptr;
    std::vector<std::weak_ptr<EmbeddedRuntime>> runtimes;
    std::vector<std::shared_ptr<EmbeddedRuntime>> running;
    core::ScopedConnection background;
    core::ScopedConnection active;
    bool inBackground = false;
};

} // namespace haylen::platform
