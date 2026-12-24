// The command "haylen engine contract" generates this file from `engine/contract/animation2d.json`, and the digest of the rest of the file is `afbd98cb0e56d32ec7a38dfdfb1d4373e886fc47517a9825bbc78993bd6f5463`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/animation/SkeletonModifier2DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.animation2d.SkeletonModifier2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAnimation2DSkeletonModifier2D final : public haylen::animation2d::SkeletonModifier2DProvider {
  public:
    struct Answers {
        std::function<std::uint64_t(const haylen::animation2d::SkeletonModifier2DClient::Options& options)> create;
        std::function<void(std::uint64_t modifier, haylen::animation2d::Skeleton2DClient skeleton)> bind;
        std::function<void(std::uint64_t modifier, haylen::animation2d::ModifierPose2DClient pose)> apply;
        std::function<bool(std::uint64_t modifier)> isMoving;
        std::function<void(std::uint64_t modifier)> reset;
        std::function<void(std::uint64_t modifier, HaylenSink values)> save;
        std::function<void(std::uint64_t modifier, std::span<const float> values)> restore;
        std::function<void(std::uint64_t modifier)> destroy;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::uint64_t create(const haylen::animation2d::SkeletonModifier2DClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(options);
        }
        return {};
    }

    void bind(std::uint64_t modifier, haylen::animation2d::Skeleton2DClient skeleton) override {
        calls.emplace_back("bind");
        if (answers.bind) {
            answers.bind(modifier, skeleton);
        }
    }

    void apply(std::uint64_t modifier, haylen::animation2d::ModifierPose2DClient pose) override {
        calls.emplace_back("apply");
        if (answers.apply) {
            answers.apply(modifier, pose);
        }
    }

    [[nodiscard]] bool isMoving(std::uint64_t modifier) noexcept override {
        calls.emplace_back("isMoving");
        if (answers.isMoving) {
            return answers.isMoving(modifier);
        }
        return {};
    }

    void reset(std::uint64_t modifier) override {
        calls.emplace_back("reset");
        if (answers.reset) {
            answers.reset(modifier);
        }
    }

    void save(std::uint64_t modifier, HaylenSink values) override {
        calls.emplace_back("save");
        if (answers.save) {
            answers.save(modifier, values);
        }
    }

    void restore(std::uint64_t modifier, std::span<const float> values) override {
        calls.emplace_back("restore");
        if (answers.restore) {
            answers.restore(modifier, values);
        }
    }

    void destroy(std::uint64_t modifier) noexcept override {
        calls.emplace_back("destroy");
        if (answers.destroy) {
            answers.destroy(modifier);
        }
    }
};

} // namespace haylen::test
