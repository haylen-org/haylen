#pragma once

#include <memory>
#include <string>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/graphics/Video.hpp"
#include "haylen/platform/VideoDecodersClient.hpp"

namespace haylen::plugins {

// Plays the videos of the app with the decoder of the platform that `haylen.platform.VideoDecoders` provides, keeping each one current at the start of every frame until it is released or the app stops.
class VideoPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.video.Video";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;
    void beginFrame(core::Engine& engine, const core::Plugin::StageContext& context);

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    // Creates a video of a file of the package, by its path relative to `content`, which opens at once when the file is on the device and once the content manager brought it otherwise. Throws `std::invalid_argument` for invalid options and for an asset that does not exist.
    [[nodiscard]] std::shared_ptr<graphics::Video> create(core::Engine& engine, const std::string& path, const graphics::Video::Options& options);

    // Closes the video and stops keeping it current.
    void release(graphics::Video& video);

    [[nodiscard]] std::size_t getVideoCount() const noexcept {
        return videos.size();
    }

  private:
    // Whether a video loads or plays in a frame that its process mode runs, so its picture changes.
    [[nodiscard]] bool isMoving() const;

    // The object of the decoders of the platform, which is empty on a platform without them.
    HaylenObject decodersObject{};
    platform::VideoDecodersClient decoders;
    std::vector<std::shared_ptr<graphics::Video>> videos;

    // The videos the frame updates, kept between frames so they allocate nothing, and whether one of them loaded or played in the last frame.
    std::vector<std::shared_ptr<graphics::Video>> updating;
    bool animating = false;
};

} // namespace haylen::plugins
