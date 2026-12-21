#pragma once

#include <cstdint>
#include <memory>

#include "haylen/platform/AudioRouteProvider.hpp"
#include "runtime/android/Jni.hpp"

namespace haylen::platform::android {

// The route of the audio output on Android, which opens every channel of its route itself and plays on the headphones or the headset that the person connected, through a wire, USB or Bluetooth, while any of them is connected, and a device of Bluetooth A2DP names no kind. The audio library hears every change of the route, so the route counts none.
class AudioRoute final : public AudioRouteProvider {
  public:
    explicit AudioRoute(std::shared_ptr<Jni> value);

    [[nodiscard]] std::uint32_t getChannels() noexcept override;
    void request(std::uint32_t channels) override;
    [[nodiscard]] std::uint32_t getChanges() noexcept override;
    [[nodiscard]] AudioRouteClient::Headphones getHeadphones() noexcept override;

  private:
    std::shared_ptr<Jni> jni;
    Jni::Method headphonesMethod;
};

} // namespace haylen::platform::android
