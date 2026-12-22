// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `2d87ca8820410a5a86beb43c1459a5a453e0ff483f0280402dad1c7ea1254d66`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/audio/OutputProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.audio.Output`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAudioOutput final : public haylen::audio::OutputProvider {
  public:
    struct Answers {
        std::function<haylen::audio::PlaybackClient(const haylen::audio::OutputClient::Request& request, haylen::audio::MixClient mix)> open;
        std::function<std::uint32_t()> getRouteChannels;
        std::function<std::uint32_t()> getRouteChanges;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::audio::PlaybackClient open(const haylen::audio::OutputClient::Request& request, haylen::audio::MixClient mix) override {
        calls.emplace_back("open");
        if (answers.open) {
            return answers.open(request, mix);
        }
        return {};
    }

    [[nodiscard]] std::uint32_t getRouteChannels() noexcept override {
        calls.emplace_back("getRouteChannels");
        if (answers.getRouteChannels) {
            return answers.getRouteChannels();
        }
        return {};
    }

    [[nodiscard]] std::uint32_t getRouteChanges() noexcept override {
        calls.emplace_back("getRouteChanges");
        if (answers.getRouteChanges) {
            return answers.getRouteChanges();
        }
        return {};
    }
};

} // namespace haylen::test
