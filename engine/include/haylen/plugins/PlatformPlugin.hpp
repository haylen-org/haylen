#pragma once

#include <memory>
#include <vector>

#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/platform/VideoStream.hpp"

namespace haylen::plugins {

// Connects the replies and events of native code and the actions of screen readers to the app while it runs, and hands the external textures of the engine the video streams that the app draws.
class PlatformPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.platform.Platform";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    // Uploads the newest frame of the stream at the start of every frame from now on, until the app stops, which lets go of its texture and its listeners. A stream that the app draws already stays as it is.
    void watch(core::Engine& engine, const std::shared_ptr<platform::VideoStream>& stream);

  private:
    // A stream that the app draws and its entry among the external textures of the engine.
    struct Watched {
        std::shared_ptr<platform::VideoStream> stream;
        core::ScopedConnection entry;
    };

    std::vector<Watched> watched;
};

} // namespace haylen::plugins
