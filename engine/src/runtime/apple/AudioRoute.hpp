#pragma once

#include <TargetConditionals.h>

#include <cstdint>

#include "haylen/platform/AudioRouteProvider.hpp"

#if TARGET_OS_OSX
#include <CoreAudio/CoreAudio.h>
#endif

namespace haylen::platform::apple {

// The route of the system audio output. The audio session of UIKit opens two channels on a route of more, such as a television with 5.1 speakers through HDMI or AirPlay, unless the app prefers more channels once its session is active, and it names the kind of each port that plays, such as headphones or Bluetooth. The output takes the preferred channels the next time it opens, and the session forgets them when the route changes, so the mixer prefers them again before it opens the output on the new route. A Mac opens every channel of its output itself, and Core Audio names how its default output connects and, for the output of the Mac itself, whether the headphones jack or the speakers play.
class AudioRoute final : public AudioRouteProvider {
  public:
    [[nodiscard]] std::uint32_t getChannels() noexcept override;
    void request(std::uint32_t channels) override;
    [[nodiscard]] AudioRouteClient::Headphones getHeadphones() noexcept override;

#if TARGET_OS_OSX
  private:
    // The data sources of the output of a Mac that its built-in headphones jack and speakers report.
    static constexpr UInt32 kHeadphonesSource = 'hdpn';
    static constexpr UInt32 kSpeakersSource = 'ispk';

    [[nodiscard]] static AudioRouteClient::Headphones getBuiltInHeadphones(AudioObjectID device) noexcept;
#endif
};

} // namespace haylen::platform::apple
