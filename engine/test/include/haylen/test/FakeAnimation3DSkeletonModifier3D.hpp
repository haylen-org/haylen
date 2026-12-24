// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `4be6f41c394177d3c137132157a4cc2418ae10436e07f7bc1285fc58f13a7b64`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/animation/SkeletonModifier3DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.animation3d.SkeletonModifier3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAnimation3DSkeletonModifier3D final : public haylen::animation3d::SkeletonModifier3DProvider {
  public:
    struct Answers {
        std::function<std::uint64_t(const haylen::animation3d::SkeletonModifier3DClient::Options& options)> create;
        std::function<void(std::uint64_t modifier, haylen::animation3d::Skeleton3DClient skeleton)> bind;
        std::function<void(std::uint64_t modifier, haylen::animation3d::ModifierPose3DClient pose)> apply;
        std::function<bool(std::uint64_t modifier)> isMoving;
        std::function<void(std::uint64_t modifier)> reset;
        std::function<void(std::uint64_t modifier, HaylenSink values)> save;
        std::function<void(std::uint64_t modifier, std::span<const float> values)> restore;
        std::function<void(std::uint64_t modifier, haylen::math::DVec3 offset)> shiftOrigin;
        std::function<void(std::uint64_t modifier)> destroy;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::uint64_t create(const haylen::animation3d::SkeletonModifier3DClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(options);
        }
        return {};
    }

    void bind(std::uint64_t modifier, haylen::animation3d::Skeleton3DClient skeleton) override {
        calls.emplace_back("bind");
        if (answers.bind) {
            answers.bind(modifier, skeleton);
            return;
        }
        haylen::animation3d::SkeletonModifier3DProvider::bind(modifier, skeleton);
    }

    void apply(std::uint64_t modifier, haylen::animation3d::ModifierPose3DClient pose) override {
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
        return haylen::animation3d::SkeletonModifier3DProvider::isMoving(modifier);
    }

    void reset(std::uint64_t modifier) override {
        calls.emplace_back("reset");
        if (answers.reset) {
            answers.reset(modifier);
            return;
        }
        haylen::animation3d::SkeletonModifier3DProvider::reset(modifier);
    }

    void save(std::uint64_t modifier, HaylenSink values) override {
        calls.emplace_back("save");
        if (answers.save) {
            answers.save(modifier, values);
            return;
        }
        haylen::animation3d::SkeletonModifier3DProvider::save(modifier, values);
    }

    void restore(std::uint64_t modifier, std::span<const float> values) override {
        calls.emplace_back("restore");
        if (answers.restore) {
            answers.restore(modifier, values);
            return;
        }
        haylen::animation3d::SkeletonModifier3DProvider::restore(modifier, values);
    }

    void shiftOrigin(std::uint64_t modifier, haylen::math::DVec3 offset) override {
        calls.emplace_back("shiftOrigin");
        if (answers.shiftOrigin) {
            answers.shiftOrigin(modifier, offset);
            return;
        }
        haylen::animation3d::SkeletonModifier3DProvider::shiftOrigin(modifier, offset);
    }

    void destroy(std::uint64_t modifier) noexcept override {
        calls.emplace_back("destroy");
        if (answers.destroy) {
            answers.destroy(modifier);
            return;
        }
        haylen::animation3d::SkeletonModifier3DProvider::destroy(modifier);
    }
};

} // namespace haylen::test
