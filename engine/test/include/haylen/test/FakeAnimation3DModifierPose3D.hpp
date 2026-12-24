// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `30882e5fceab02f2968d09068a7a6a62de7a7a8136ca4668d69cf00368839859`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/animation/ModifierPose3DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.animation3d.ModifierPose3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAnimation3DModifierPose3D final : public haylen::animation3d::ModifierPose3DProvider {
  public:
    struct Answers {
        std::function<float()> getDeltaSeconds;
        std::function<haylen::animation3d::Skeleton3DClient::Transform()> getWorld;
        std::function<haylen::animation3d::Skeleton3DClient::Transform(std::uint64_t bone)> getLocal;
        std::function<void(std::uint64_t bone, const haylen::animation3d::Skeleton3DClient::Transform& transform)> setLocal;
        std::function<haylen::animation3d::Skeleton3DClient::Transform(std::uint64_t bone)> getModel;
        std::function<void(std::uint64_t bone, const haylen::animation3d::Skeleton3DClient::Transform& transform)> setModel;
        std::function<void(std::uint64_t bone, haylen::math::Quat rotation)> rotateModel;
        std::function<haylen::math::Vec3(std::uint64_t bone)> getBoneAxis;
        std::function<haylen::animation3d::Skeleton3DClient::Transform()> getTarget;
        std::function<haylen::animation3d::Skeleton3DClient::Transform(const haylen::animation3d::Skeleton3DClient::Transform& transform)> toSkeleton;
        std::function<haylen::animation3d::ModifierPose3DClient::GroundHit(const haylen::animation3d::ModifierPose3DClient::Ray& ray, std::span<const HaylenString> categories)> castGround;
        std::function<haylen::xr::TrackingClient::Hand(haylen::xr::SessionClient::Handedness handedness, HaylenSink joints)> readHand;
        std::function<void(HaylenSink joints)> readBody;
        std::function<haylen::animation3d::ModifierPose3DClient::TrackedFace()> readFace;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] float getDeltaSeconds() noexcept override {
        calls.emplace_back("getDeltaSeconds");
        if (answers.getDeltaSeconds) {
            return answers.getDeltaSeconds();
        }
        return {};
    }

    [[nodiscard]] haylen::animation3d::Skeleton3DClient::Transform getWorld() noexcept override {
        calls.emplace_back("getWorld");
        if (answers.getWorld) {
            return answers.getWorld();
        }
        return {};
    }

    [[nodiscard]] haylen::animation3d::Skeleton3DClient::Transform getLocal(std::uint64_t bone) override {
        calls.emplace_back("getLocal");
        if (answers.getLocal) {
            return answers.getLocal(bone);
        }
        return {};
    }

    void setLocal(std::uint64_t bone, const haylen::animation3d::Skeleton3DClient::Transform& transform) override {
        calls.emplace_back("setLocal");
        if (answers.setLocal) {
            answers.setLocal(bone, transform);
        }
    }

    [[nodiscard]] haylen::animation3d::Skeleton3DClient::Transform getModel(std::uint64_t bone) override {
        calls.emplace_back("getModel");
        if (answers.getModel) {
            return answers.getModel(bone);
        }
        return {};
    }

    void setModel(std::uint64_t bone, const haylen::animation3d::Skeleton3DClient::Transform& transform) override {
        calls.emplace_back("setModel");
        if (answers.setModel) {
            answers.setModel(bone, transform);
        }
    }

    void rotateModel(std::uint64_t bone, haylen::math::Quat rotation) override {
        calls.emplace_back("rotateModel");
        if (answers.rotateModel) {
            answers.rotateModel(bone, rotation);
        }
    }

    [[nodiscard]] haylen::math::Vec3 getBoneAxis(std::uint64_t bone) override {
        calls.emplace_back("getBoneAxis");
        if (answers.getBoneAxis) {
            return answers.getBoneAxis(bone);
        }
        return {};
    }

    [[nodiscard]] haylen::animation3d::Skeleton3DClient::Transform getTarget() noexcept override {
        calls.emplace_back("getTarget");
        if (answers.getTarget) {
            return answers.getTarget();
        }
        return {};
    }

    [[nodiscard]] haylen::animation3d::Skeleton3DClient::Transform toSkeleton(const haylen::animation3d::Skeleton3DClient::Transform& transform) override {
        calls.emplace_back("toSkeleton");
        if (answers.toSkeleton) {
            return answers.toSkeleton(transform);
        }
        return {};
    }

    [[nodiscard]] haylen::animation3d::ModifierPose3DClient::GroundHit castGround(const haylen::animation3d::ModifierPose3DClient::Ray& ray, std::span<const HaylenString> categories) override {
        calls.emplace_back("castGround");
        if (answers.castGround) {
            return answers.castGround(ray, categories);
        }
        return {};
    }

    [[nodiscard]] haylen::xr::TrackingClient::Hand readHand(haylen::xr::SessionClient::Handedness handedness, HaylenSink joints) override {
        calls.emplace_back("readHand");
        if (answers.readHand) {
            return answers.readHand(handedness, joints);
        }
        return {};
    }

    void readBody(HaylenSink joints) override {
        calls.emplace_back("readBody");
        if (answers.readBody) {
            answers.readBody(joints);
        }
    }

    [[nodiscard]] haylen::animation3d::ModifierPose3DClient::TrackedFace readFace() override {
        calls.emplace_back("readFace");
        if (answers.readFace) {
            return answers.readFace();
        }
        return {};
    }
};

} // namespace haylen::test
