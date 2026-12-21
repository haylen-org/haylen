#pragma once

#include <TargetConditionals.h>

#if !TARGET_OS_OSX
#include <cstdint>

#include "haylen/platform/AudioRouteProvider.hpp"

namespace haylen::platform::apple {

// The speakers of the route of the audio session of UIKit, which opens two channels on a route of more, such as a television with 5.1 speakers through HDMI or AirPlay, unless the app prefers more channels once its session is active. The output takes the preferred channels the next time it opens, and the session forgets them when the route changes, so the mixer prefers them again before it opens the output on the new route.
class AudioRoute final : public AudioRouteProvider {
  public:
    [[nodiscard]] std::uint32_t getChannels() noexcept override;
    void request(std::uint32_t channels) override;
};

} // namespace haylen::platform::apple
#endif
