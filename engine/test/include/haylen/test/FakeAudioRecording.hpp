// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `ee9ccad2c4813edfc63b3d1097bf500f320c5df2262d6cf4f114bd54160faa6e`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/audio/RecordingProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.audio.Recording`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAudioRecording final : public haylen::audio::RecordingProvider {
  public:
    struct Answers {
        std::function<haylen::audio::RecordingClient::Format()> getFormat;
        std::function<void()> start;
        std::function<void()> stop;
        std::function<haylen::audio::RecordingClient::Failure()> getFailure;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::audio::RecordingClient::Format getFormat() noexcept override {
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

    [[nodiscard]] haylen::audio::RecordingClient::Failure getFailure() noexcept override {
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
