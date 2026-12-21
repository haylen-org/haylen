#include "runtime/android/AudioRoute.hpp"

#include <optional>
#include <string>
#include <utility>

namespace haylen::platform::android {

AudioRoute::AudioRoute(std::shared_ptr<Jni> value) : jni(std::move(value)) {
    const jclass audioRoute = jni->findClass("dev/haylen/HaylenAudioRoute");
    headphonesMethod = jni->findMethod(audioRoute, "headphones", "()Ljava/lang/String;");
}

std::uint32_t AudioRoute::getChannels() noexcept {
    return 0;
}

// The output of Android opens every channel of its route, so the mixer never asks it for channels.
void AudioRoute::request(std::uint32_t) {}

std::uint32_t AudioRoute::getChanges() noexcept {
    return 0;
}

AudioRouteClient::Headphones AudioRoute::getHeadphones() noexcept {
    const std::optional<std::string> answer = jni->callText(headphonesMethod);
    if (!answer) {
        return AudioRouteClient::Headphones::Unknown;
    }

    return core::EnumNames<AudioRouteClient::Headphones>::fromName(*answer).value_or(AudioRouteClient::Headphones::Unknown);
}

} // namespace haylen::platform::android
