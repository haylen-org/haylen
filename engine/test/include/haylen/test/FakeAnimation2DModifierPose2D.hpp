// The command "haylen engine contract" generates this file from `engine/contract/animation2d.json`, and the digest of the rest of the file is `15eda9a8801e6d60acaa7b1dd77a628f5887b1940b73657cadc4085ca6d95996`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/animation/ModifierPose2DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.animation2d.ModifierPose2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAnimation2DModifierPose2D final : public haylen::animation2d::ModifierPose2DProvider {
  public:
    struct Answers {
        std::function<float()> getDeltaSeconds;
        std::function<haylen::animation2d::Skeleton2DClient::Transform()> getWorld;
        std::function<haylen::animation2d::Skeleton2DClient::Transform(std::uint64_t bone)> getLocal;
        std::function<void(std::uint64_t bone, const haylen::animation2d::Skeleton2DClient::Transform& transform)> setLocal;
        std::function<haylen::animation2d::Skeleton2DClient::Transform(std::uint64_t bone)> getModel;
        std::function<void(std::uint64_t bone, const haylen::animation2d::Skeleton2DClient::Transform& transform)> setModel;
        std::function<void(std::uint64_t bone, float radians)> rotateModel;
        std::function<haylen::animation2d::Skeleton2DClient::Transform()> getTarget;
        std::function<haylen::animation2d::Skeleton2DClient::Transform(const haylen::animation2d::Skeleton2DClient::Transform& transform)> toSkeleton;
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

    [[nodiscard]] haylen::animation2d::Skeleton2DClient::Transform getWorld() noexcept override {
        calls.emplace_back("getWorld");
        if (answers.getWorld) {
            return answers.getWorld();
        }
        return {};
    }

    [[nodiscard]] haylen::animation2d::Skeleton2DClient::Transform getLocal(std::uint64_t bone) override {
        calls.emplace_back("getLocal");
        if (answers.getLocal) {
            return answers.getLocal(bone);
        }
        return {};
    }

    void setLocal(std::uint64_t bone, const haylen::animation2d::Skeleton2DClient::Transform& transform) override {
        calls.emplace_back("setLocal");
        if (answers.setLocal) {
            answers.setLocal(bone, transform);
        }
    }

    [[nodiscard]] haylen::animation2d::Skeleton2DClient::Transform getModel(std::uint64_t bone) override {
        calls.emplace_back("getModel");
        if (answers.getModel) {
            return answers.getModel(bone);
        }
        return {};
    }

    void setModel(std::uint64_t bone, const haylen::animation2d::Skeleton2DClient::Transform& transform) override {
        calls.emplace_back("setModel");
        if (answers.setModel) {
            answers.setModel(bone, transform);
        }
    }

    void rotateModel(std::uint64_t bone, float radians) override {
        calls.emplace_back("rotateModel");
        if (answers.rotateModel) {
            answers.rotateModel(bone, radians);
        }
    }

    [[nodiscard]] haylen::animation2d::Skeleton2DClient::Transform getTarget() noexcept override {
        calls.emplace_back("getTarget");
        if (answers.getTarget) {
            return answers.getTarget();
        }
        return {};
    }

    [[nodiscard]] haylen::animation2d::Skeleton2DClient::Transform toSkeleton(const haylen::animation2d::Skeleton2DClient::Transform& transform) override {
        calls.emplace_back("toSkeleton");
        if (answers.toSkeleton) {
            return answers.toSkeleton(transform);
        }
        return {};
    }
};

} // namespace haylen::test
