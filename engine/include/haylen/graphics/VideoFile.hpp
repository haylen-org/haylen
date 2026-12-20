#pragma once

#include <string>
#include <utility>

namespace haylen::graphics {

// A video file of the package that is on the device, which the asset `video` hands out. Every `Video` of the file holds it, so the file stays delivered and its changes reach the videos that play it.
class VideoFile final {
  public:
    explicit VideoFile(std::string file) : path(std::move(file)) {}

    [[nodiscard]] const std::string& getPath() const noexcept {
        return path;
    }

  private:
    std::string path;
};

} // namespace haylen::graphics
