// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `9f5a0746a763478ad040d05c8ab5697ba45058c72daa25f0cfa3d19c64600c27`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/audio/EffectProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.audio.Effect`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAudioEffect final : public haylen::audio::EffectProvider {
  public:
    struct Answers {
        std::function<void(const haylen::audio::EffectClient::Format& format)> prepare;
        std::function<std::span<const std::byte>(std::span<const std::byte> input, std::uint32_t frames)> process;
        std::function<float()> getTail;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void prepare(const haylen::audio::EffectClient::Format& format) override {
        calls.emplace_back("prepare");
        if (answers.prepare) {
            answers.prepare(format);
        }
    }

    [[nodiscard]] std::span<const std::byte> process(std::span<const std::byte> input, std::uint32_t frames) noexcept override {
        calls.emplace_back("process");
        if (answers.process) {
            return answers.process(input, frames);
        }
        return {};
    }

    [[nodiscard]] float getTail() noexcept override {
        calls.emplace_back("getTail");
        if (answers.getTail) {
            return answers.getTail();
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
