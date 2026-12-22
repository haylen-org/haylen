// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `91cb5a5c97fec64601b7255041ec15edeb4e025ffb4b4c3c177317ff5d0de09d`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/RigidCharacterMotion3DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.physics3d.RigidCharacterMotion3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics3DRigidCharacterMotion3D final : public haylen::physics3d::RigidCharacterMotion3DProvider {
  public:
    struct Answers {
        std::function<void()> findGround;
        std::function<haylen::math::Vec3()> getVelocity;
        std::function<void(haylen::math::Vec3 value)> setVelocity;
        std::function<haylen::physics3d::BodyTransform3D()> getTransform;
        std::function<void(const haylen::physics3d::BodyTransform3D& value)> setTransform;
        std::function<haylen::physics3d::CharacterMotion3DClient::Ground()> getGround;
        std::function<bool(haylen::physics3d::Shape3DClient shape)> setShape;
        std::function<void(const haylen::physics3d::RigidCharacterMotion3DClient::Options& options)> configure;
        std::function<HaylenHandle()> getBodyId;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void findGround() noexcept override {
        calls.emplace_back("findGround");
        if (answers.findGround) {
            answers.findGround();
        }
    }

    [[nodiscard]] haylen::math::Vec3 getVelocity() noexcept override {
        calls.emplace_back("getVelocity");
        if (answers.getVelocity) {
            return answers.getVelocity();
        }
        return {};
    }

    void setVelocity(haylen::math::Vec3 value) noexcept override {
        calls.emplace_back("setVelocity");
        if (answers.setVelocity) {
            answers.setVelocity(value);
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

    [[nodiscard]] bool setShape(haylen::physics3d::Shape3DClient shape) override {
        calls.emplace_back("setShape");
        if (answers.setShape) {
            return answers.setShape(shape);
        }
        return {};
    }

    void configure(const haylen::physics3d::RigidCharacterMotion3DClient::Options& options) override {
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
