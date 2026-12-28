#include "runtime/android/AudioSession.hpp"

#include <functional>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/platform/ContractAnswers.hpp"
#include "runtime/android/MainThread.hpp"
#include "runtime/android/Runtime.hpp"

namespace haylen::platform::android {

AudioSession::AudioSession(std::shared_ptr<Jni> value, std::shared_ptr<MainThread> thread, std::shared_ptr<Runtime> frames) : jni(std::move(value)), mainThread(std::move(thread)), runtime(std::move(frames)) {
    const jclass audioSession = jni->findClass("dev/haylen/HaylenAudioSession");
    applyMethod = jni->findMethod(audioSession, "apply", "(ZZZZ)V");
    endInterruptionMethod = jni->findMethod(audioSession, "endInterruption", "()Z");
}

void AudioSession::apply(const AudioSessionClient::State& state) {
    const bool playback = state.category == AudioSessionClient::Category::Playback;
    const bool applied = jni->call(applyMethod, {{.z = Jni::toBoolean(state.active)}, {.z = Jni::toBoolean(state.mixWithOthers)}, {.z = Jni::toBoolean(playback)}, {.z = Jni::toBoolean(state.voice)}});
    if (!applied) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, "The audio session of the system did not take the session of the app. Logcat shows why.");
    }
}

// The session applies on the main thread in the order of the calls, so the ask follows the last session of the app. The answer leaves the main thread whole, so the frame thread lets go of the callback.
void AudioSession::endInterruption(HaylenCallback answer) {
    // clang-format off
    mainThread->dispatch([this, reply = ContractAnswers::hold(answer)]() mutable {
        const bool granted = jni->callBoolean(endInterruptionMethod).value_or(false);
        static_cast<void>(runtime->runOnFrameThread([reply = std::move(reply), granted] {
            if (granted) {
                reply({.state = SystemAnswer::State::Granted});
                return;
            }

            reply({.state = SystemAnswer::State::Denied, .message = "Android did not give the audio focus to the app, such as while a call keeps the sound or while the app is in the background without playing there."});
        }));
    });
    // clang-format on
}

} // namespace haylen::platform::android
