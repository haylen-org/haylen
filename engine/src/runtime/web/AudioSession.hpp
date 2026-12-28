#pragma once

#include <memory>

#include "haylen/platform/AudioSessionProvider.hpp"

namespace haylen::platform::web {

class Page;

// The audio session of the page, which the audio plugin sets whenever the requests of the app combine into another session, as it does on iPhones. A browser offers it as `navigator.audioSession`, and a page without it plays along with other apps as its browser decides, so the runtime then provides no session. An inactive session plays as `ambient`, as on Apple platforms.
class AudioSession final : public AudioSessionProvider {
  public:
    explicit AudioSession(std::shared_ptr<Page> value);

    [[nodiscard]] static bool isAvailable();

    void apply(const AudioSessionClient::State& state) override;
    void endInterruption(HaylenCallback answer) override;

  private:
    [[nodiscard]] static const char* getType(const AudioSessionClient::State& state) noexcept;

    std::shared_ptr<Page> page;
};

} // namespace haylen::platform::web
