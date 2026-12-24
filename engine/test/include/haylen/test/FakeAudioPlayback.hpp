// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `f7c6a374df84fdf40c577b6853f319af204430d23a86ce5a1f914db513e7d430`.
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
        return haylen::audio::PlaybackProvider::isLocked();
    }

    [[nodiscard]] std::string_view getFailure() noexcept override {
        calls.emplace_back("getFailure");
        if (answers.getFailure) {
            return answers.getFailure();
        }
        return haylen::audio::PlaybackProvider::getFailure();
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
