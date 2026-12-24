// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `25b3ad28cd8df0fb4229ee8cd5a9bc47abe50148d57513d2efb1f4a5c7fba392`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/graphics/VideosProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics.Videos`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphicsVideos final : public haylen::graphics::VideosProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view path, const haylen::graphics::VideosClient::Options& options, HaylenCallback listener, HaylenOwner owner)> open;
        std::function<void(HaylenHandle video)> play;
        std::function<void(HaylenHandle video)> pause;
        std::function<void(HaylenHandle video, double seconds)> seek;
        std::function<void(HaylenHandle video, double seconds)> follow;
        std::function<void(HaylenHandle video, const haylen::graphics::VideosClient::Playback& playback)> setPlayback;
        std::function<haylen::graphics::VideosClient::State(HaylenHandle video)> getState;
        std::function<HaylenHandle(HaylenHandle video, HaylenOwner owner)> getTexture;
        std::function<void(HaylenHandle video)> close;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle open(std::string_view path, const haylen::graphics::VideosClient::Options& options, HaylenCallback listener, HaylenOwner owner) override {
        calls.emplace_back("open");
        if (answers.open) {
            return answers.open(path, options, listener, owner);
        }
        haylen::core::ContractCallback(listener).release();
        return {};
    }

    void play(HaylenHandle video) override {
        calls.emplace_back("play");
        if (answers.play) {
            answers.play(video);
        }
    }

    void pause(HaylenHandle video) override {
        calls.emplace_back("pause");
        if (answers.pause) {
            answers.pause(video);
        }
    }

    void seek(HaylenHandle video, double seconds) override {
        calls.emplace_back("seek");
        if (answers.seek) {
            answers.seek(video, seconds);
        }
    }

    void follow(HaylenHandle video, double seconds) override {
        calls.emplace_back("follow");
        if (answers.follow) {
            answers.follow(video, seconds);
        }
    }

    void setPlayback(HaylenHandle video, const haylen::graphics::VideosClient::Playback& playback) override {
        calls.emplace_back("setPlayback");
        if (answers.setPlayback) {
            answers.setPlayback(video, playback);
        }
    }

    [[nodiscard]] haylen::graphics::VideosClient::State getState(HaylenHandle video) override {
        calls.emplace_back("getState");
        if (answers.getState) {
            return answers.getState(video);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle getTexture(HaylenHandle video, HaylenOwner owner) override {
        calls.emplace_back("getTexture");
        if (answers.getTexture) {
            return answers.getTexture(video, owner);
        }
        return {};
    }

    void close(HaylenHandle video) override {
        calls.emplace_back("close");
        if (answers.close) {
            answers.close(video);
        }
    }
};

} // namespace haylen::test
