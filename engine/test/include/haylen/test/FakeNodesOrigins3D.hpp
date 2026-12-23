// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `2db4b93c762befabc8e1bb058c3f6feaabf206f94fd5586609de386d39cba6f5`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/nodes/Origins3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.nodes.Origins3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNodesOrigins3D final : public haylen::nodes::Origins3DProvider {
  public:
    struct Answers {
        std::function<haylen::math::DVec3(std::uint64_t tree)> getOrigin;
        std::function<void(std::uint64_t tree, haylen::math::DVec3 offset)> shift;
        std::function<void(std::uint64_t tree, std::uint64_t node, float distance, float step)> follow;
        std::function<void(std::uint64_t tree)> unfollow;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::math::DVec3 getOrigin(std::uint64_t tree) override {
        calls.emplace_back("getOrigin");
        if (answers.getOrigin) {
            return answers.getOrigin(tree);
        }
        return {};
    }

    void shift(std::uint64_t tree, haylen::math::DVec3 offset) override {
        calls.emplace_back("shift");
        if (answers.shift) {
            answers.shift(tree, offset);
        }
    }

    void follow(std::uint64_t tree, std::uint64_t node, float distance, float step) override {
        calls.emplace_back("follow");
        if (answers.follow) {
            answers.follow(tree, node, distance, step);
        }
    }

    void unfollow(std::uint64_t tree) override {
        calls.emplace_back("unfollow");
        if (answers.unfollow) {
            answers.unfollow(tree);
        }
    }
};

} // namespace haylen::test
