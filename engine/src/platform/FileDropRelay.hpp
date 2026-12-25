#pragma once

#include <mutex>
#include <string>
#include <vector>

#include "haylen/math/Vec2.hpp"

namespace haylen::platform {

// Carries the files that the person drops on the window from the platform to the engine, which publishes the files of each drop together as `filesDropped`. A drop belongs to the app that plays, so one that arrives while an app starts waits for it. Platforms report drops from any thread.
class FileDropRelay final {
  public:
    // The absolute paths of the files, with forward slashes, and where they fell in framebuffer pixels.
    struct Drop {
        std::vector<std::string> paths;
        math::Vec2 position{};
    };

    void receive(Drop drop);

    // Hands over the drops that arrived since the last call, in order, which the engine does on the frame thread.
    [[nodiscard]] std::vector<Drop> take();

  private:
    std::mutex mutex;
    std::vector<Drop> drops;
};

} // namespace haylen::platform
