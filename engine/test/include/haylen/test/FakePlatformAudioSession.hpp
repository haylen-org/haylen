// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `350a4330834acd06ed31161657c277458998a692801b2e4cfbb2e691dd9a8072`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/platform/AudioSessionProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.AudioSession`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformAudioSession final : public haylen::platform::AudioSessionProvider {
  public:
    struct Answers {
        std::function<void(const haylen::platform::AudioSessionClient::State& state)> apply;
        std::function<void(HaylenCallback answer)> endInterruption;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void apply(const haylen::platform::AudioSessionClient::State& state) override {
        calls.emplace_back("apply");
        if (answers.apply) {
            answers.apply(state);
        }
    }

    void endInterruption(HaylenCallback answer) override {
        calls.emplace_back("endInterruption");
        if (answers.endInterruption) {
            answers.endInterruption(answer);
            return;
        }
        haylen::core::ContractCallback(answer).release();
    }
};

} // namespace haylen::test
