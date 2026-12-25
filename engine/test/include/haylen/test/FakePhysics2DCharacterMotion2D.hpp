// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `476cf4f66063f1ba69057b86662339d976d5a0af7960b1d3e5727fbeab1f98cd`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/CharacterMotion2DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.physics2d.CharacterMotion2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics2DCharacterMotion2D final : public haylen::physics2d::CharacterMotion2DProvider {
  public:
    struct Answers {
        std::function<haylen::physics2d::CharacterMotion2DClient::State(haylen::math::Vec2 delta)> move;
        std::function<haylen::physics2d::CharacterMotion2DClient::State(haylen::math::Vec2 value)> setPosition;
        std::function<bool(HaylenHandle shape, haylen::physics2d::CharacterMotion2DClient::Fit fit)> setShape;
        std::function<haylen::math::Vec2(haylen::math::Vec2 velocity)> clip;
        std::function<void()> leaveGround;
        std::function<haylen::physics2d::CharacterMotion2DClient::Ground()> getGround;
        std::function<void(const haylen::physics2d::CharacterMotion2DClient::Options& options)> configure;
        std::function<void(HaylenSink bytes)> saveState;
        std::function<std::uint64_t(std::span<const std::byte> state)> restoreState;
        std::function<std::uint64_t(std::uint64_t hash)> hashState;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::physics2d::CharacterMotion2DClient::State move(haylen::math::Vec2 delta) noexcept override {
        calls.emplace_back("move");
        if (answers.move) {
            return answers.move(delta);
        }
        return {};
    }

    [[nodiscard]] haylen::physics2d::CharacterMotion2DClient::State setPosition(haylen::math::Vec2 value) noexcept override {
        calls.emplace_back("setPosition");
        if (answers.setPosition) {
            return answers.setPosition(value);
        }
        return {};
    }

    [[nodiscard]] bool setShape(HaylenHandle shape, haylen::physics2d::CharacterMotion2DClient::Fit fit) override {
        calls.emplace_back("setShape");
        if (answers.setShape) {
            return answers.setShape(shape, fit);
        }
        return {};
    }

    [[nodiscard]] haylen::math::Vec2 clip(haylen::math::Vec2 velocity) noexcept override {
        calls.emplace_back("clip");
        if (answers.clip) {
            return answers.clip(velocity);
        }
        return {};
    }

    void leaveGround() noexcept override {
        calls.emplace_back("leaveGround");
        if (answers.leaveGround) {
            answers.leaveGround();
        }
    }

    [[nodiscard]] haylen::physics2d::CharacterMotion2DClient::Ground getGround() noexcept override {
        calls.emplace_back("getGround");
        if (answers.getGround) {
            return answers.getGround();
        }
        return {};
    }

    void configure(const haylen::physics2d::CharacterMotion2DClient::Options& options) override {
        calls.emplace_back("configure");
        if (answers.configure) {
            answers.configure(options);
        }
    }

    void saveState(HaylenSink bytes) noexcept override {
        calls.emplace_back("saveState");
        if (answers.saveState) {
            answers.saveState(bytes);
        }
    }

    [[nodiscard]] std::uint64_t restoreState(std::span<const std::byte> state) override {
        calls.emplace_back("restoreState");
        if (answers.restoreState) {
            return answers.restoreState(state);
        }
        return {};
    }

    [[nodiscard]] std::uint64_t hashState(std::uint64_t hash) noexcept override {
        calls.emplace_back("hashState");
        if (answers.hashState) {
            return answers.hashState(hash);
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
