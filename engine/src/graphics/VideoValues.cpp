#include "haylen/graphics/VideoValues.hpp"

namespace haylen::graphics {

VideosClient::Playback VideoValues::makePlayback() {
    const Video::Options defaults;
    return {.volume = defaults.volume, .speed = defaults.speed, .muted = defaults.muted, .loop = defaults.loop};
}

VideosClient::Options VideoValues::makeOptions() {
    const Video::Options defaults;
    return {.playback = makePlayback(), .autoplay = defaults.autoplay, .processMode = defaults.processMode};
}

} // namespace haylen::graphics
