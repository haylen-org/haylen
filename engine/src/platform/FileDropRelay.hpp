#pragma once

#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#include "haylen/math/Vec2.hpp"

namespace haylen::platform {

// Carries the files that the person drags over the window and drops on it from the platform to the engine, which publishes where they are as `filesDragged` and the files of each drop together as `filesDropped`. A drop belongs to the app that plays, so one that arrives while an app starts waits for it. Platforms report drops from any thread.
class FileDropRelay final {
  public:
    // The absolute paths of the files, with forward slashes, and where they fell in framebuffer pixels.
    struct Drop {
        std::vector<std::string> paths;
        math::Vec2 position{};
    };

    // A move of the files over the window, their way out of it without a drop, or a drop.
    struct News {
        enum class Kind : std::uint8_t {
            Moved,
            Left,
            Dropped,
        };

        Kind kind = Kind::Moved;
        Drop drop;
    };

    // Takes news of the files, where the last of several moves in a row counts.
    void receive(News entry);

    // Hands over the news that arrived since the last call, in order, which the engine does on the frame thread.
    [[nodiscard]] std::vector<News> take();

  private:
    std::mutex mutex;
    std::vector<News> news;
};

} // namespace haylen::platform
