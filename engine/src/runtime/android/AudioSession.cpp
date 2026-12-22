#include "runtime/android/AudioSession.hpp"

#include <utility>

#include "haylen/core/ContractError.hpp"

namespace haylen::platform::android {

AudioSession::AudioSession(std::shared_ptr<Jni> value) : jni(std::move(value)) {
    const jclass audioSession = jni->findClass("dev/haylen/HaylenAudioSession");
    applyMethod = jni->findMethod(audioSession, "apply", "(ZZZZ)V");
}

void AudioSession::apply(const AudioSessionClient::State& state) {
    const bool playback = state.category == AudioSessionClient::Category::Playback;
    const bool applied = jni->call(applyMethod, {{.z = Jni::toBoolean(state.active)}, {.z = Jni::toBoolean(state.mixWithOthers)}, {.z = Jni::toBoolean(playback)}, {.z = Jni::toBoolean(state.voice)}});
    if (!applied) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, "The audio session of the system did not take the session of the app. Logcat shows why.");
    }
}

} // namespace haylen::platform::android
