// The command "haylen engine contract" generates this file from `engine/contract/animation2d.json`, and the digest of the rest of the file is `6f4f24534c03576fdd70e4929382a89b6be508a2913592769d6aaa1e3a7f527a`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/animation/SpriteAnimators2DProvider.hpp"
#include "haylen/core/ContractCallback.hpp"

namespace haylen::test {

// A fake of the service `haylen.animation2d.SpriteAnimators2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAnimation2DSpriteAnimators2D final : public haylen::animation2d::SpriteAnimators2DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::animation2d::SpriteAnimators2DClient::Options& options)> create;
        std::function<void(HaylenHandle animator, std::string_view name, HaylenHandle atlas, std::string_view animation)> add;
        std::function<void(HaylenHandle animator, std::string_view name)> play;
        std::function<void(HaylenHandle animator, std::string_view name)> restart;
        std::function<void(HaylenHandle animator, std::string_view name)> queue;
        std::function<void(HaylenHandle animator)> clearQueue;
        std::function<void(HaylenHandle animator)> pause;
        std::function<void(HaylenHandle animator)> resume;
        std::function<void(HaylenHandle animator, double time)> setTime;
        std::function<void(HaylenHandle animator, float speed)> setSpeed;
        std::function<void(HaylenHandle animator, haylen::math::Vec2 pivot)> setPivot;
        std::function<void(HaylenHandle animator, float deltaSeconds)> update;
        std::function<void(HaylenHandle animator, std::uint32_t ticks)> step;
        std::function<haylen::animation2d::SpriteAnimators2DClient::State(HaylenHandle animator)> getState;
        std::function<void(HaylenHandle animator, std::uint64_t tree, std::uint64_t node)> show;
        std::function<haylen::animation2d::SpriteAnimators2DClient::Frame(HaylenHandle animator)> getFrame;
        std::function<HaylenHandle(HaylenHandle animator, HaylenOwner owner)> getTexture;
        std::function<void(HaylenHandle animator, std::uint64_t tree, std::uint64_t node, HaylenSink boxes)> getBoxes;
        std::function<void(HaylenHandle animator, std::uint64_t tree, std::uint64_t node, HaylenSink points)> getPoints;
        std::function<HaylenHandle(HaylenHandle animator, HaylenHandle graph, HaylenOwner owner)> makeStateGraphPlayer;
        std::function<void(HaylenHandle animator, haylen::animation2d::SpriteAnimators2DClient::Event event, HaylenCallback heard, HaylenOwner owner)> listen;
        std::function<HaylenInstance(HaylenHandle animator)> getInstance;
        std::function<HaylenHandle(HaylenInstance instance, HaylenOwner owner)> fromInstance;
        std::function<void(HaylenHandle animator)> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::animation2d::SpriteAnimators2DClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    void add(HaylenHandle animator, std::string_view name, HaylenHandle atlas, std::string_view animation) override {
        calls.emplace_back("add");
        if (answers.add) {
            answers.add(animator, name, atlas, animation);
        }
    }

    void play(HaylenHandle animator, std::string_view name) override {
        calls.emplace_back("play");
        if (answers.play) {
            answers.play(animator, name);
        }
    }

    void restart(HaylenHandle animator, std::string_view name) override {
        calls.emplace_back("restart");
        if (answers.restart) {
            answers.restart(animator, name);
        }
    }

    void queue(HaylenHandle animator, std::string_view name) override {
        calls.emplace_back("queue");
        if (answers.queue) {
            answers.queue(animator, name);
        }
    }

    void clearQueue(HaylenHandle animator) override {
        calls.emplace_back("clearQueue");
        if (answers.clearQueue) {
            answers.clearQueue(animator);
        }
    }

    void pause(HaylenHandle animator) override {
        calls.emplace_back("pause");
        if (answers.pause) {
            answers.pause(animator);
        }
    }

    void resume(HaylenHandle animator) override {
        calls.emplace_back("resume");
        if (answers.resume) {
            answers.resume(animator);
        }
    }

    void setTime(HaylenHandle animator, double time) override {
        calls.emplace_back("setTime");
        if (answers.setTime) {
            answers.setTime(animator, time);
        }
    }

    void setSpeed(HaylenHandle animator, float speed) override {
        calls.emplace_back("setSpeed");
        if (answers.setSpeed) {
            answers.setSpeed(animator, speed);
        }
    }

    void setPivot(HaylenHandle animator, haylen::math::Vec2 pivot) override {
        calls.emplace_back("setPivot");
        if (answers.setPivot) {
            answers.setPivot(animator, pivot);
        }
    }

    void update(HaylenHandle animator, float deltaSeconds) override {
        calls.emplace_back("update");
        if (answers.update) {
            answers.update(animator, deltaSeconds);
        }
    }

    void step(HaylenHandle animator, std::uint32_t ticks) override {
        calls.emplace_back("step");
        if (answers.step) {
            answers.step(animator, ticks);
        }
    }

    [[nodiscard]] haylen::animation2d::SpriteAnimators2DClient::State getState(HaylenHandle animator) override {
        calls.emplace_back("getState");
        if (answers.getState) {
            return answers.getState(animator);
        }
        return {};
    }

    void show(HaylenHandle animator, std::uint64_t tree, std::uint64_t node) override {
        calls.emplace_back("show");
        if (answers.show) {
            answers.show(animator, tree, node);
        }
    }

    [[nodiscard]] haylen::animation2d::SpriteAnimators2DClient::Frame getFrame(HaylenHandle animator) override {
        calls.emplace_back("getFrame");
        if (answers.getFrame) {
            return answers.getFrame(animator);
        }
        return {};
    }

    [[nodiscard]] HaylenHandle getTexture(HaylenHandle animator, HaylenOwner owner) override {
        calls.emplace_back("getTexture");
        if (answers.getTexture) {
            return answers.getTexture(animator, owner);
        }
        return {};
    }

    void getBoxes(HaylenHandle animator, std::uint64_t tree, std::uint64_t node, HaylenSink boxes) override {
        calls.emplace_back("getBoxes");
        if (answers.getBoxes) {
            answers.getBoxes(animator, tree, node, boxes);
        }
    }

    void getPoints(HaylenHandle animator, std::uint64_t tree, std::uint64_t node, HaylenSink points) override {
        calls.emplace_back("getPoints");
        if (answers.getPoints) {
            answers.getPoints(animator, tree, node, points);
        }
    }

    [[nodiscard]] HaylenHandle makeStateGraphPlayer(HaylenHandle animator, HaylenHandle graph, HaylenOwner owner) override {
        calls.emplace_back("makeStateGraphPlayer");
        if (answers.makeStateGraphPlayer) {
            return answers.makeStateGraphPlayer(animator, graph, owner);
        }
        return {};
    }

    void listen(HaylenHandle animator, haylen::animation2d::SpriteAnimators2DClient::Event event, HaylenCallback heard, HaylenOwner owner) override {
        calls.emplace_back("listen");
        if (answers.listen) {
            answers.listen(animator, event, heard, owner);
            return;
        }
        haylen::core::ContractCallback(heard).release();
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle animator) override {
        calls.emplace_back("getInstance");
        if (answers.getInstance) {
            return answers.getInstance(animator);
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

    void release(HaylenHandle animator) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(animator);
        }
    }
};

} // namespace haylen::test
