// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `1141515370ec87cdd193b82133b146a5eae5200e22ee72ef2119c11f7b450cb5`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/animation/Skeleton3DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.animation3d.Skeleton3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAnimation3DSkeleton3D final : public haylen::animation3d::Skeleton3DProvider {
  public:
    struct Answers {
        std::function<std::uint64_t()> getBoneCount;
        std::function<haylen::animation3d::Skeleton3DClient::Bone(std::uint64_t bone)> getBone;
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

    [[nodiscard]] haylen::animation3d::Skeleton3DClient::Bone getBone(std::uint64_t bone) override {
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
