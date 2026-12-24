// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `f217dad95b3a181cc447ed69013ecb60149f1d464e5aaa0f7cf7605fb4e032a4`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/VideoReaderProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.platform.VideoReader`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformVideoReader final : public haylen::platform::VideoReaderProvider {
  public:
    struct Answers {
        std::function<haylen::platform::VideoReaderClient::Info()> getInfo;
        std::function<haylen::platform::VideoReaderClient::Frame()> readFrame;
        std::function<haylen::platform::VideoReaderClient::Audio(double until)> readAudio;
        std::function<void(double seconds)> seek;
        std::function<void(double rate)> play;
        std::function<void()> pause;
        std::function<double()> getTime;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::platform::VideoReaderClient::Info getInfo() noexcept override {
        calls.emplace_back("getInfo");
        if (answers.getInfo) {
            return answers.getInfo();
        }
        return {};
    }

    [[nodiscard]] haylen::platform::VideoReaderClient::Frame readFrame() override {
        calls.emplace_back("readFrame");
        if (answers.readFrame) {
            return answers.readFrame();
        }
        return {};
    }

    [[nodiscard]] haylen::platform::VideoReaderClient::Audio readAudio(double until) override {
        calls.emplace_back("readAudio");
        if (answers.readAudio) {
            return answers.readAudio(until);
        }
        return {};
    }

    void seek(double seconds) override {
        calls.emplace_back("seek");
        if (answers.seek) {
            answers.seek(seconds);
        }
    }

    void play(double rate) noexcept override {
        calls.emplace_back("play");
        if (answers.play) {
            answers.play(rate);
            return;
        }
        haylen::platform::VideoReaderProvider::play(rate);
    }

    void pause() noexcept override {
        calls.emplace_back("pause");
        if (answers.pause) {
            answers.pause();
            return;
        }
        haylen::platform::VideoReaderProvider::pause();
    }

    [[nodiscard]] double getTime() noexcept override {
        calls.emplace_back("getTime");
        if (answers.getTime) {
            return answers.getTime();
        }
        return haylen::platform::VideoReaderProvider::getTime();
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
