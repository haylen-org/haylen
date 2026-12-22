// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `7bdf0d056bb4ba4411f772fafd73cd9eb61762874fa28281d49578b780e2045d`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/audio/TapProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.audio.Tap`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAudioTap final : public haylen::audio::TapProvider {
  public:
    struct Answers {
        std::function<std::uint64_t(varn_dataview* target)> read;
        std::function<std::uint64_t()> getDroppedFrames;
        std::function<haylen::audio::TapClient::Format()> getFormat;
        std::function<std::uint64_t()> getAvailableFrames;
        std::function<bool()> isOpen;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::uint64_t read(varn_dataview* target) noexcept override {
        calls.emplace_back("read");
        if (answers.read) {
            return answers.read(target);
        }
        return {};
    }

    [[nodiscard]] std::uint64_t getDroppedFrames() noexcept override {
        calls.emplace_back("getDroppedFrames");
        if (answers.getDroppedFrames) {
            return answers.getDroppedFrames();
        }
        return {};
    }

    [[nodiscard]] haylen::audio::TapClient::Format getFormat() noexcept override {
        calls.emplace_back("getFormat");
        if (answers.getFormat) {
            return answers.getFormat();
        }
        return {};
    }

    [[nodiscard]] std::uint64_t getAvailableFrames() noexcept override {
        calls.emplace_back("getAvailableFrames");
        if (answers.getAvailableFrames) {
            return answers.getAvailableFrames();
        }
        return {};
    }

    [[nodiscard]] bool isOpen() noexcept override {
        calls.emplace_back("isOpen");
        if (answers.isOpen) {
            return answers.isOpen();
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
