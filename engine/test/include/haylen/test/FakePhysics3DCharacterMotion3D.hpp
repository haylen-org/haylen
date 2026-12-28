// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `34b1bfbdc52c412477ba2883719882c63856c614f9a116690f22a02efabea239`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/CharacterMotion3DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.physics3d.CharacterMotion3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics3DCharacterMotion3D final : public haylen::physics3d::CharacterMotion3DProvider {
  public:
    struct Answers {
        std::function<haylen::math::Vec3(const haylen::physics3d::CharacterMotion3DClient::Move& motion)> move;
        std::function<void()> refreshGround;
        std::function<haylen::physics3d::BodyTransform3D()> getTransform;
        std::function<void(const haylen::physics3d::BodyTransform3D& value)> setTransform;
        std::function<haylen::physics3d::CharacterMotion3DClient::Ground()> getGround;
        std::function<bool(haylen::physics3d::Shape3DClient shape, haylen::physics3d::CharacterMotion3DClient::Fit fit)> setShape;
        std::function<void(const haylen::physics3d::CharacterMotion3DClient::Options& options)> configure;
        std::function<HaylenHandle()> getBodyId;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::math::Vec3 move(const haylen::physics3d::CharacterMotion3DClient::Move& motion) override {
        calls.emplace_back("move");
        if (answers.move) {
            return answers.move(motion);
        }
        return {};
    }

    void refreshGround() noexcept override {
        calls.emplace_back("refreshGround");
        if (answers.refreshGround) {
            answers.refreshGround();
        }
    }

    [[nodiscard]] haylen::physics3d::BodyTransform3D getTransform() noexcept override {
        calls.emplace_back("getTransform");
        if (answers.getTransform) {
            return answers.getTransform();
        }
        return {};
    }

    void setTransform(const haylen::physics3d::BodyTransform3D& value) override {
        calls.emplace_back("setTransform");
        if (answers.setTransform) {
            answers.setTransform(value);
        }
    }

    [[nodiscard]] haylen::physics3d::CharacterMotion3DClient::Ground getGround() noexcept override {
        calls.emplace_back("getGround");
        if (answers.getGround) {
            return answers.getGround();
        }
        return {};
    }

    [[nodiscard]] bool setShape(haylen::physics3d::Shape3DClient shape, haylen::physics3d::CharacterMotion3DClient::Fit fit) override {
        calls.emplace_back("setShape");
        if (answers.setShape) {
            return answers.setShape(shape, fit);
        }
        return {};
    }

    void configure(const haylen::physics3d::CharacterMotion3DClient::Options& options) override {
        calls.emplace_back("configure");
        if (answers.configure) {
            answers.configure(options);
        }
    }

    [[nodiscard]] HaylenHandle getBodyId() noexcept override {
        calls.emplace_back("getBodyId");
        if (answers.getBodyId) {
            return answers.getBodyId();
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
