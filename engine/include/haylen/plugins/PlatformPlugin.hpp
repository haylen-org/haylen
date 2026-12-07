#pragma once

#include <memory>
#include <vector>

#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/platform/VideoStream.hpp"

namespace haylen::plugins {

// Connects the replies and events of native code and the actions of screen readers to the app while it runs, keeps the textures of the video streams that the app draws current at the start of every frame.
class PlatformPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.platform.PlatformPlugin";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;
    void beginFrame(core::Engine& engine, const core::Plugin::StageContext& context);

    // Whether a video stream received a frame that the next frame shows.
    [[nodiscard]] bool isAnimating() const override;

    // Uploads the newest frame of the stream at the start of every frame from now on, until the app stops, which lets go of its texture and its listeners.
    void watch(std::shared_ptr<platform::VideoStream> stream);

  private:
    std::vector<std::shared_ptr<platform::VideoStream>> videoStreams;

    // The streams that the frame updates, kept between frames so the snapshot never allocates again.
    std::vector<std::shared_ptr<platform::VideoStream>> updating;
};

} // namespace haylen::plugins
