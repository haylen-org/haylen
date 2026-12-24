// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `f4fc972d3944740a5d41d32193e8c30865d6f334b1016a9e6ea580f4bb6dd7fb`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/audio/SoundProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.audio.Sound`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAudioSound final : public haylen::audio::SoundProvider {
  public:
    struct Answers {
        std::function<haylen::audio::SoundClient::Info()> getInfo;
        std::function<haylen::audio::SoundStreamClient()> open;
        std::function<haylen::audio::SoundClient()> share;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::audio::SoundClient::Info getInfo() noexcept override {
        calls.emplace_back("getInfo");
        if (answers.getInfo) {
            return answers.getInfo();
        }
        return {};
    }

    [[nodiscard]] haylen::audio::SoundStreamClient open() override {
        calls.emplace_back("open");
        if (answers.open) {
            return answers.open();
        }
        return {};
    }

    [[nodiscard]] haylen::audio::SoundClient share() override {
        calls.emplace_back("share");
        if (answers.share) {
            return answers.share();
        }
        return {};
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
