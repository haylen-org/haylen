#pragma once

#include <TargetConditionals.h>

#if !TARGET_OS_OSX
#include "haylen/platform/AudioSessionProvider.hpp"

namespace haylen::platform::apple {

// The audio session of UIKit, which the audio plugin sets whenever the requests of the app combine into another session, so the audio library of the engine never sets it. An inactive session plays along with other apps in the ambient category, since UIKit refuses to deactivate a session whose output runs, and the session stays active from the first state on, also while a restart closes the output.
class AudioSession final : public AudioSessionProvider {
  public:
    void apply(const AudioSessionClient::State& state) override;
};

} // namespace haylen::platform::apple
#endif
