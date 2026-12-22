#pragma once

#include <memory>

#include "haylen/platform/AudioSessionProvider.hpp"
#include "runtime/android/Jni.hpp"

namespace haylen::platform::android {

// The audio session of Android, which `HaylenAudioSession` holds on the main thread through the audio focus and the mode of a call. Android has no session that records, since the microphone of a plugin opens its own input, so the session hands Java what decides the focus: whether it mixes, what it plays and the voice mode.
class AudioSession final : public AudioSessionProvider {
  public:
    explicit AudioSession(std::shared_ptr<Jni> value);

    void apply(const AudioSessionClient::State& state) override;

  private:
    std::shared_ptr<Jni> jni;
    Jni::Method applyMethod;
};

} // namespace haylen::platform::android
