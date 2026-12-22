// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `118ca24cd49c65e7afbf43442e0b29bd098559d2d2dae2722d3786ceb170a7a9`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/AudioSessionProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.AudioSession`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformAudioSession final : public haylen::platform::AudioSessionProvider {
  public:
    struct Answers {
        std::function<void(const haylen::platform::AudioSessionClient::State& state)> apply;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void apply(const haylen::platform::AudioSessionClient::State& state) override {
        calls.emplace_back("apply");
        if (answers.apply) {
            answers.apply(state);
        }
    }
};

} // namespace haylen::test
