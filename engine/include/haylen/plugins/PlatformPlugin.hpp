#pragma once

#include <memory>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/platform/VideoStream.hpp"

namespace haylen::platform {
class Window;
}

namespace haylen::plugins {

// Connects the replies and events of native code and the actions of screen readers to the app while it runs, keeps the textures of the video streams that the app draws current at the start of every frame. The fullscreen of the window is the section `window` of the settings of the storage, under `window.fullscreen`.
class PlatformPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.platform.Platform";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;
    void beginFrame(core::Engine& engine, const core::Plugin::StageContext& context);

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    // Uploads the newest frame of the stream at the start of every frame from now on, until the app stops, which lets go of its texture and its listeners.
    void watch(std::shared_ptr<platform::VideoStream> stream);

  private:
    [[nodiscard]] static core::Json captureWindow(const platform::Window& window, core::Json stored);
    static void applyWindow(platform::Window& window, const core::Json& stored);

    // Whether a video stream received a frame that the next frame shows.
    [[nodiscard]] bool isMoving() const;

    std::vector<std::shared_ptr<platform::VideoStream>> videoStreams;

    // The streams that the frame updates, kept between frames so the snapshot never allocates again.
    std::vector<std::shared_ptr<platform::VideoStream>> updating;
};

} // namespace haylen::plugins
