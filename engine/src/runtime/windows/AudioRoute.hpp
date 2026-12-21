#pragma once

#include <windows.h>

#include <mmdeviceapi.h>

#include <cstdint>

#include "haylen/platform/AudioRouteProvider.hpp"

namespace haylen::platform::windows {

// The route of the audio output on Windows, which opens every channel of the default output itself and names the form factor of each output, such as headphones, a headset or speakers, as its driver describes it. The audio library hears every change of the default output, so the route counts none.
class AudioRoute final : public AudioRouteProvider {
  public:
    [[nodiscard]] std::uint32_t getChannels() noexcept override;
    void request(std::uint32_t channels) override;
    [[nodiscard]] std::uint32_t getChanges() noexcept override;
    [[nodiscard]] AudioRouteClient::Headphones getHeadphones() noexcept override;

  private:
    // The property of the form factor of an output, `PKEY_AudioEndpoint_FormFactor` of the audio endpoints.
    static constexpr PROPERTYKEY kFormFactor{{0x1da5d803, 0xd492, 0x4edd, {0x8c, 0x23, 0xe0, 0xc0, 0xff, 0xee, 0x7f, 0x0e}}, 0};

    [[nodiscard]] static AudioRouteClient::Headphones readHeadphones();
    [[nodiscard]] static AudioRouteClient::Headphones toHeadphones(UINT formFactor) noexcept;
};

} // namespace haylen::platform::windows
