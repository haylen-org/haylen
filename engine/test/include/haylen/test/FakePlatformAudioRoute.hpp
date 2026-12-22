// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `c7ae33c3b02ce597ce7cff2226256d245e2174898b36ab2f5c010959e17c1767`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/AudioRouteProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.AudioRoute`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformAudioRoute final : public haylen::platform::AudioRouteProvider {
  public:
    struct Answers {
        std::function<std::uint32_t()> getChannels;
        std::function<void(std::uint32_t channels)> request;
        std::function<std::uint32_t()> getChanges;
        std::function<haylen::platform::AudioRouteClient::Headphones()> getHeadphones;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::uint32_t getChannels() noexcept override {
        calls.emplace_back("getChannels");
        if (answers.getChannels) {
            return answers.getChannels();
        }
        return {};
    }

    void request(std::uint32_t channels) override {
        calls.emplace_back("request");
        if (answers.request) {
            answers.request(channels);
        }
    }

    [[nodiscard]] std::uint32_t getChanges() noexcept override {
        calls.emplace_back("getChanges");
        if (answers.getChanges) {
            return answers.getChanges();
        }
        return {};
    }

    [[nodiscard]] haylen::platform::AudioRouteClient::Headphones getHeadphones() noexcept override {
        calls.emplace_back("getHeadphones");
        if (answers.getHeadphones) {
            return answers.getHeadphones();
        }
        return {};
    }
};

} // namespace haylen::test
