// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `e3d56939f2a729e27365b072b81b04d6ce36009bae7eba1cd9c18ca77419cbba`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/audio/PlaybackProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.audio.Playback`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAudioPlayback final : public haylen::audio::PlaybackProvider {
  public:
    struct Answers {
        std::function<haylen::audio::PlaybackClient::Format()> getFormat;
        std::function<void()> start;
        std::function<void()> stop;
        std::function<bool()> isLocked;
        std::function<std::string_view()> getFailure;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::audio::PlaybackClient::Format getFormat() noexcept override {
        calls.emplace_back("getFormat");
        if (answers.getFormat) {
            return answers.getFormat();
        }
        return {};
    }

    void start() noexcept override {
        calls.emplace_back("start");
        if (answers.start) {
            answers.start();
        }
    }

    void stop() noexcept override {
        calls.emplace_back("stop");
        if (answers.stop) {
            answers.stop();
        }
    }

    [[nodiscard]] bool isLocked() noexcept override {
        calls.emplace_back("isLocked");
        if (answers.isLocked) {
            return answers.isLocked();
        }
        return {};
    }

    [[nodiscard]] std::string_view getFailure() noexcept override {
        calls.emplace_back("getFailure");
        if (answers.getFailure) {
            return answers.getFailure();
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
