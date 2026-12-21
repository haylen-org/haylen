#pragma once

#include <memory>
#include <string_view>
#include <vector>

#include "haylen/core/Lifetime.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/graphics/Video.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::ui {

// Opens the videos that views play through the video plugin and releases each one once the node that plays it ends or lets it go, and every one that is left once the UI stops.
class VideoLibrary final {
  public:
    explicit VideoLibrary(core::Engine& owner);
    ~VideoLibrary();

    VideoLibrary(const VideoLibrary&) = delete;
    VideoLibrary& operator=(const VideoLibrary&) = delete;

    // Opens the video of a path of the package `content/` folder, which loads in the background. Throws `std::runtime_error` when the app removed the video plugin, and the errors of `VideoPlugin::create`.
    [[nodiscard]] std::shared_ptr<graphics::Video> open(std::string_view path, const graphics::Video::Options& options, const core::Lifetime& lifetime);

    // Releases a video that its view lets go of before its node ends, such as when the view shows another file.
    void close(const graphics::Video& video);

  private:
    struct Entry {
        std::weak_ptr<graphics::Video> video;
        core::ScopedConnection ending;
    };

    void release(const std::weak_ptr<graphics::Video>& video);

    core::Engine& engine;
    std::vector<Entry> entries;
};

} // namespace haylen::ui
