// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `64366bd7000adc19990a566aeb29a95a2091cbb85dbd6936dba841f58ab2f536`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/VideoDecoderProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.platform.VideoDecoder`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformVideoDecoder final : public haylen::platform::VideoDecoderProvider {
  public:
    struct Answers {
        std::function<haylen::platform::VideoDecoderClient::Info()> getInfo;
        std::function<haylen::platform::VideoDecoderClient::Frame()> readFrame;
        std::function<haylen::platform::VideoDecoderClient::Audio(double until)> readAudio;
        std::function<void(double seconds)> seek;
        std::function<void(double rate)> play;
        std::function<void()> pause;
        std::function<double()> getTime;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::platform::VideoDecoderClient::Info getInfo() noexcept override {
        calls.emplace_back("getInfo");
        if (answers.getInfo) {
            return answers.getInfo();
        }
        return {};
    }

    [[nodiscard]] haylen::platform::VideoDecoderClient::Frame readFrame() override {
        calls.emplace_back("readFrame");
        if (answers.readFrame) {
            return answers.readFrame();
        }
        return {};
    }

    [[nodiscard]] haylen::platform::VideoDecoderClient::Audio readAudio(double until) override {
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
        }
    }

    void pause() noexcept override {
        calls.emplace_back("pause");
        if (answers.pause) {
            answers.pause();
        }
    }

    [[nodiscard]] double getTime() noexcept override {
        calls.emplace_back("getTime");
        if (answers.getTime) {
            return answers.getTime();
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
