// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `9fe334f539a70b72b2271b79498cadf999113b24efd6fe72b9ac5e1f308446c5`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/audio/SessionProvider.hpp"
#include "haylen/core/ContractCallback.hpp"

namespace haylen::test {

// A fake of the service `haylen.audio.Session`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAudioSession final : public haylen::audio::SessionProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(const haylen::audio::SessionClient::Request& request, HaylenOwner owner)> addRequest;
        std::function<void(HaylenHandle request)> removeRequest;
        std::function<haylen::platform::AudioSessionClient::State()> getState;
        std::function<haylen::audio::SessionClient::Yield()> getYield;
        std::function<void(HaylenCallback answer)> endInterruption;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle addRequest(const haylen::audio::SessionClient::Request& request, HaylenOwner owner) override {
        calls.emplace_back("addRequest");
        if (answers.addRequest) {
            return answers.addRequest(request, owner);
        }
        return {};
    }

    void removeRequest(HaylenHandle request) override {
        calls.emplace_back("removeRequest");
        if (answers.removeRequest) {
            answers.removeRequest(request);
        }
    }

    [[nodiscard]] haylen::platform::AudioSessionClient::State getState() noexcept override {
        calls.emplace_back("getState");
        if (answers.getState) {
            return answers.getState();
        }
        return {};
    }

    [[nodiscard]] haylen::audio::SessionClient::Yield getYield() noexcept override {
        calls.emplace_back("getYield");
        if (answers.getYield) {
            return answers.getYield();
        }
        return {};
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
