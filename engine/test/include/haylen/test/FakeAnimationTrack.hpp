// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `373eec9ec51a1a50fb863ba581040ca312a811579c7826af6b06fb8823a4e0ee`.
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
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void apply(const haylen::animation::TrackClient::Sample& sample) override {
        calls.emplace_back("apply");
        if (answers.apply) {
            answers.apply(sample);
        }
    }
};

} // namespace haylen::test
