// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `389e789065f76904c0038145510683a2fa1d410e6618ab3290cddc8afc17e8d8`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/input/PlaybacksProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.input.Playbacks`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeInputPlaybacks final : public haylen::input::PlaybacksProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenHandle recording, HaylenOwner owner, const haylen::input::PlaybacksClient::Options& options)> create;
        std::function<void(HaylenHandle playback)> release;
        std::function<haylen::input::PlaybacksClient::State(HaylenHandle playback)> getState;
        std::function<std::uint32_t(HaylenHandle playback, std::uint32_t player)> getMask;
        std::function<void(HaylenHandle playback)> advance;
        std::function<void(HaylenHandle playback, std::uint32_t step)> seek;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenHandle recording, HaylenOwner owner, const haylen::input::PlaybacksClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(recording, owner, options);
        }
        return {};
    }

    void release(HaylenHandle playback) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(playback);
        }
    }

    [[nodiscard]] haylen::input::PlaybacksClient::State getState(HaylenHandle playback) override {
        calls.emplace_back("getState");
        if (answers.getState) {
            return answers.getState(playback);
        }
        return {};
    }

    [[nodiscard]] std::uint32_t getMask(HaylenHandle playback, std::uint32_t player) override {
        calls.emplace_back("getMask");
        if (answers.getMask) {
            return answers.getMask(playback, player);
        }
        return {};
    }

    void advance(HaylenHandle playback) override {
        calls.emplace_back("advance");
        if (answers.advance) {
            answers.advance(playback);
        }
    }

    void seek(HaylenHandle playback, std::uint32_t step) override {
        calls.emplace_back("seek");
        if (answers.seek) {
            answers.seek(playback, step);
        }
    }
};

} // namespace haylen::test
