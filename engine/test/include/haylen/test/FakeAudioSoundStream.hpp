// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `dff7e058ed293160b9e1a933a2f216d5c6c7d2ac65b31e7d9214f924c2e79f12`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/audio/SoundStreamProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.audio.SoundStream`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAudioSoundStream final : public haylen::audio::SoundStreamProvider {
  public:
    struct Answers {
        std::function<haylen::audio::SoundStreamClient::Format()> getFormat;
        std::function<std::uint64_t(varn_dataview* target)> read;
        std::function<void(std::uint64_t frame)> seek;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::audio::SoundStreamClient::Format getFormat() noexcept override {
        calls.emplace_back("getFormat");
        if (answers.getFormat) {
            return answers.getFormat();
        }
        return {};
    }

    [[nodiscard]] std::uint64_t read(varn_dataview* target) override {
        calls.emplace_back("read");
        if (answers.read) {
            return answers.read(target);
        }
        return {};
    }

    void seek(std::uint64_t frame) override {
        calls.emplace_back("seek");
        if (answers.seek) {
            answers.seek(frame);
        }
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
