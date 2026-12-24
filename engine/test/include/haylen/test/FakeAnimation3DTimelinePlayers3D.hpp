// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `db0202a95e20b0cbf5415f755b3e1445b1f00725cf0c7ecd37160c3d9deb9165`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/animation/TimelinePlayers3DProvider.hpp"
#include "haylen/core/ContractCallback.hpp"

namespace haylen::test {

// A fake of the service `haylen.animation3d.TimelinePlayers3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAnimation3DTimelinePlayers3D final : public haylen::animation3d::TimelinePlayers3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::animation3d::TimelinePlayers3DClient::Options& options)> create;
        std::function<void(HaylenHandle player)> play;
        std::function<void(HaylenHandle player)> pause;
        std::function<void(HaylenHandle player)> stop;
        std::function<void(HaylenHandle player, float time)> setTime;
        std::function<void(HaylenHandle player, float speed)> setSpeed;
        std::function<void(HaylenHandle player, haylen::animation::Loop loop)> setLoop;
        std::function<void(HaylenHandle player, float deltaSeconds)> update;
        std::function<haylen::animation3d::TimelinePlayers3DClient::State(HaylenHandle player)> getState;
        std::function<void(HaylenHandle player, haylen::animation3d::TimelinePlayers3DClient::Event event, HaylenCallback heard, HaylenOwner owner)> listen;
        std::function<HaylenInstance(HaylenHandle player)> getInstance;
        std::function<HaylenHandle(HaylenInstance instance, HaylenOwner owner)> fromInstance;
        std::function<void(HaylenHandle player)> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::animation3d::TimelinePlayers3DClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    void play(HaylenHandle player) override {
        calls.emplace_back("play");
        if (answers.play) {
            answers.play(player);
        }
    }

    void pause(HaylenHandle player) override {
        calls.emplace_back("pause");
        if (answers.pause) {
            answers.pause(player);
        }
    }

    void stop(HaylenHandle player) override {
        calls.emplace_back("stop");
        if (answers.stop) {
            answers.stop(player);
        }
    }

    void setTime(HaylenHandle player, float time) override {
        calls.emplace_back("setTime");
        if (answers.setTime) {
            answers.setTime(player, time);
        }
    }

    void setSpeed(HaylenHandle player, float speed) override {
        calls.emplace_back("setSpeed");
        if (answers.setSpeed) {
            answers.setSpeed(player, speed);
        }
    }

    void setLoop(HaylenHandle player, haylen::animation::Loop loop) override {
        calls.emplace_back("setLoop");
        if (answers.setLoop) {
            answers.setLoop(player, loop);
        }
    }

    void update(HaylenHandle player, float deltaSeconds) override {
        calls.emplace_back("update");
        if (answers.update) {
            answers.update(player, deltaSeconds);
        }
    }

    [[nodiscard]] haylen::animation3d::TimelinePlayers3DClient::State getState(HaylenHandle player) override {
        calls.emplace_back("getState");
        if (answers.getState) {
            return answers.getState(player);
        }
        return {};
    }

    void listen(HaylenHandle player, haylen::animation3d::TimelinePlayers3DClient::Event event, HaylenCallback heard, HaylenOwner owner) override {
        calls.emplace_back("listen");
        if (answers.listen) {
            answers.listen(player, event, heard, owner);
            return;
        }
        haylen::core::ContractCallback(heard).release();
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle player) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(player);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override {
        calls.emplace_back("fromInstance");
        if (answers.fromInstance) {
            return answers.fromInstance(instance, owner);
        }
        return {};
    }

    void release(HaylenHandle player) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(player);
        }
    }
};

} // namespace haylen::test
