// The command "haylen engine contract" generates this file from `engine/contract/animation2d.json`, and the digest of the rest of the file is `5a73a904de9a1a09a5fbf3582af1cd4b6ffb5599e4b8ab7fb3d6191d949e892b`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/animation/Skeleton2DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.animation2d.Skeleton2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAnimation2DSkeleton2D final : public haylen::animation2d::Skeleton2DProvider {
  public:
    struct Answers {
        std::function<std::uint64_t()> getBoneCount;
        std::function<haylen::animation2d::Skeleton2DClient::Bone(std::uint64_t bone)> getBone;
        std::function<std::uint64_t(std::string_view name)> findBone;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::uint64_t getBoneCount() noexcept override {
        calls.emplace_back("getBoneCount");
        if (answers.getBoneCount) {
            return answers.getBoneCount();
        }
        return {};
    }

    [[nodiscard]] haylen::animation2d::Skeleton2DClient::Bone getBone(std::uint64_t bone) override {
        calls.emplace_back("getBone");
        if (answers.getBone) {
            return answers.getBone(bone);
        }
        return {};
    }

    [[nodiscard]] std::uint64_t findBone(std::string_view name) override {
        calls.emplace_back("findBone");
        if (answers.findBone) {
            return answers.findBone(name);
        }
        return {};
    }
};

} // namespace haylen::test
