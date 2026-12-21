#include "runtime/android/AudioRoute.hpp"

#include <optional>
#include <utility>

namespace haylen::platform::android {

AudioRoute::AudioRoute(std::shared_ptr<Jni> value) : jni(std::move(value)) {
    const jclass audioRoute = jni->findClass("dev/haylen/HaylenAudioRoute");
    headphonesMethod = jni->findMethod(audioRoute, "hasHeadphones", "()Z");
}

std::uint32_t AudioRoute::getChannels() noexcept {
    return 0;
}

// The output of Android opens every channel of its route, so the mixer never asks it for channels.
void AudioRoute::request(std::uint32_t) {}

AudioRouteClient::Headphones AudioRoute::getHeadphones() noexcept {
    const std::optional<bool> headphones = jni->callBoolean(headphonesMethod);
    if (!headphones) {
        return AudioRouteClient::Headphones::Unknown;
    }

    return *headphones ? AudioRouteClient::Headphones::Connected : AudioRouteClient::Headphones::Disconnected;
}

} // namespace haylen::platform::android
