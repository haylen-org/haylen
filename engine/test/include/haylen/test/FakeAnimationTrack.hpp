// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `12d37b0a99d7f1f33f7ab2df5c5b1dc980174a013d7f6fd472a740de3b22946b`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/animation/TrackProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.animation.Track`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAnimationTrack final : public haylen::animation::TrackProvider {
  public:
    struct Answers {
        std::function<void(const haylen::animation::TrackClient::Sample& sample)> apply;
        std::function<haylen::math::Vec4(std::uint64_t tree, std::uint64_t node, std::string_view target)> getRest;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void apply(const haylen::animation::TrackClient::Sample& sample) override {
        calls.emplace_back("apply");
        if (answers.apply) {
            answers.apply(sample);
        }
    }

    [[nodiscard]] haylen::math::Vec4 getRest(std::uint64_t tree, std::uint64_t node, std::string_view target) override {
        calls.emplace_back("getRest");
        if (answers.getRest) {
            return answers.getRest(tree, node, target);
        }
        return {};
    }
};

} // namespace haylen::test
