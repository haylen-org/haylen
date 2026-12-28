#pragma once

#include <TargetConditionals.h>

#if !TARGET_OS_OSX
#include <optional>
#include <string>

#include "haylen/platform/AudioSessionProvider.hpp"

namespace haylen::platform::apple {

// The audio session of UIKit, which the audio plugin sets whenever the requests of the app combine into another session, so the audio library of the engine never sets it. An inactive session plays along with other apps in the ambient category, since UIKit refuses to deactivate a session whose output runs, and the session stays active from the first state on, also while a restart closes the output. The system deactivates it for an interruption, and activating it again takes the sound back, which the system refuses during a call.
class AudioSession final : public AudioSessionProvider {
  public:
    void apply(const AudioSessionClient::State& state) override;
    void endInterruption(HaylenCallback answer) override;

  private:
    // Sets the session to the state and activates it, and returns why the system refused, or nothing once it took it.
    [[nodiscard]] static std::optional<std::string> activate(const AudioSessionClient::State& state);

    AudioSessionClient::State applied{};
};

} // namespace haylen::platform::apple
#endif
