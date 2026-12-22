// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `76bd5e55db7f9211e9bfd1ec1e36f7ae95fdc025102246722eb998c450df3fae`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/audio/SessionProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.audio.Session`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAudioSession final : public haylen::audio::SessionProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(const haylen::audio::SessionClient::Request& request, HaylenOwner owner)> addRequest;
        std::function<void(HaylenHandle request)> removeRequest;
        std::function<haylen::platform::AudioSessionClient::State()> getState;
        std::function<haylen::audio::SessionClient::Yield()> getYield;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle addRequest(const haylen::audio::SessionClient::Request& request, HaylenOwner owner) override {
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
};

} // namespace haylen::test
