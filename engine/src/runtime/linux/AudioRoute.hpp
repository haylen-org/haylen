#pragma once

#include <atomic>
#include <cstdint>

#include "haylen/platform/AudioRouteProvider.hpp"

namespace haylen::platform::linux {

// The route of the audio output on Linux, whose sound server opens every channel of its output itself. The observer `AudioPorts` tells it the kind of the port that plays the default output of the sound server, such as the headphones jack, and the audio library hears the moves of the output to another device itself, so the route counts the moves between the ports of one device, such as headphones that the person plugs into the jack of the same sound card, and the answers about headphones that change.
class AudioRoute final : public AudioRouteProvider {
  public:
    [[nodiscard]] std::uint32_t getChannels() noexcept override;
    void request(std::uint32_t channels) override;
    [[nodiscard]] std::uint32_t getChanges() noexcept override;
    [[nodiscard]] AudioRouteClient::Headphones getHeadphones() noexcept override;

    // Takes the answer about headphones of the port that plays now, where `moved` tells that the port changed on the same device.
    void report(AudioRouteClient::Headphones value, bool moved) noexcept;

  private:
    std::atomic<std::uint32_t> changes = 0;
    std::atomic<AudioRouteClient::Headphones> headphones = AudioRouteClient::Headphones::Unknown;
};

} // namespace haylen::platform::linux
