#pragma once

#include <memory>

#include "haylen/platform/AudioSessionProvider.hpp"
#include "runtime/android/Jni.hpp"

namespace haylen::platform::android {

class MainThread;
class Runtime;

// The audio session of Android, which `HaylenAudioSession` holds on the main thread through the audio focus and the mode of a call. Android has no session that records, since the microphone of a plugin opens its own input, so the session hands Java what decides the focus: whether it mixes, what it plays and the voice mode. The focus that another app took comes back only for an app that asks for it, on the main thread too, whose answer the frame thread hears.
class AudioSession final : public AudioSessionProvider {
  public:
    AudioSession(std::shared_ptr<Jni> value, std::shared_ptr<MainThread> thread, std::shared_ptr<Runtime> frames);

    void apply(const AudioSessionClient::State& state) override;
    void endInterruption(HaylenCallback answer) override;

  private:
    std::shared_ptr<Jni> jni;
    std::shared_ptr<MainThread> mainThread;
    std::shared_ptr<Runtime> runtime;
    Jni::Method applyMethod;
    Jni::Method endInterruptionMethod;
};

} // namespace haylen::platform::android
