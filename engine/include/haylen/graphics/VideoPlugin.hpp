#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/assets/Handle.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/graphics/Video.hpp"
#include "haylen/graphics/VideoFile.hpp"

namespace haylen::graphics {

class VideoDecodersService;
class VideosService;

// Plays the videos of the app with the decoders of `haylen.graphics.VideoDecoders`, which it provides with the decoders that plugins add and the decoders of the platform of `haylen.platform.SystemVideoDecoders`, keeping each one current at the start of every frame until it is released or the app stops. The files come from the asset `video`, so they follow the delivery of the content, and a file that changes opens its videos again at the time they show. Plugins of any language play videos through `haylen.graphics.Videos`, which it provides too.
class VideoPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.video.Video";

    VideoPlugin();
    ~VideoPlugin() override;

    VideoPlugin(const VideoPlugin&) = delete;
    VideoPlugin& operator=(const VideoPlugin&) = delete;

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;
    void beginFrame(core::Engine& engine, const core::Plugin::StageContext& context);

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    // Creates a video of a file that the asset `video` loaded, which opens at once. Throws `std::invalid_argument` for invalid options.
    [[nodiscard]] std::shared_ptr<Video> create(core::Engine& engine, std::shared_ptr<VideoFile> file, const Video::Options& options);

    // Creates a video that loads the asset `video` of the path in the background, so a file that is not on the device downloads first, and opens once it loaded or fails with the reason it did not. Throws `std::invalid_argument` for invalid options and an `assets::LoadError` for a path that no asset can load.
    [[nodiscard]] std::shared_ptr<Video> create(core::Engine& engine, std::string_view path, const Video::Options& options);

    // Closes the video and stops keeping it current.
    void release(Video& video);

    [[nodiscard]] std::size_t getVideoCount() const noexcept {
        return videos.size();
    }

  private:
    // A video whose file loads in the background, which gives the load up once the video is released.
    struct Loading {
        std::weak_ptr<Video> video;
        assets::Handle<std::shared_ptr<VideoFile>> file;
        core::ScopedConnection done;
    };

    // Whether the video of a load took its file or its failure, or went away.
    [[nodiscard]] static bool isSettled(const Loading& entry);

    // Opens the reader of a file of the package, or of the bytes of a file from memory, through the decoders on a worker.
    [[nodiscard]] Video::Opener makeOpener(core::Engine& engine, const VideoFile& file) const;

    // Whether a video loads, waits for the picture of its time or plays in a frame that its process mode runs, so its picture changes.
    [[nodiscard]] bool isMoving() const;

    void reopen(core::Engine& engine, const std::string& path);

    HaylenObject externalTexturesObject{};
    HaylenObject mixerObject{};

    // The object of the decoders of the platform, which is empty on a platform without them.
    HaylenObject systemDecodersObject{};

    // The decoders that every video opens its file through, which the openers of the videos keep while they run on the workers.
    std::shared_ptr<VideoDecodersService> decoders;
    std::vector<std::shared_ptr<Video>> videos;
    std::unique_ptr<VideosService> service;
    std::vector<Loading> loading;
    core::ScopedConnection reloads;

    // The videos the frame updates, kept between frames so they allocate nothing, and whether one of them moved in the last frame.
    std::vector<std::shared_ptr<Video>> updating;
    bool animating = false;
};

} // namespace haylen::graphics
