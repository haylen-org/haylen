#pragma once

#include "haylen/graphics/Video.hpp"
#include "haylen/graphics/VideosClient.hpp"

namespace haylen::graphics {

// The options of `haylen.graphics.Videos` for C++ code that plays a video through the contract.
class VideoValues final {
  public:
    // How a video plays by the defaults of `Video::Options`, which the caller changes before it opens a video or hands it to `setPlayback`.
    [[nodiscard]] static VideosClient::Playback makePlayback();

    // The options of a video with the defaults of `Video::Options`.
    [[nodiscard]] static VideosClient::Options makeOptions();
};

} // namespace haylen::graphics
