// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `0c1f72bf23596b28b73bec37dfb71da1bab20ce3ae86ceb35f47cff334497aef`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/animation/TracksProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.animation.Tracks`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAnimationTracks final : public haylen::animation::TracksProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::animation::TrackClient track, HaylenOwner owner)> add;
        std::function<void(HaylenHandle track)> remove;
        std::function<haylen::animation::TrackClient(std::string_view name)> find;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(std::string_view name, haylen::animation::TrackClient track, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, track, owner);
        }
        return {};
    }

    void remove(HaylenHandle track) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(track);
        }
    }

    [[nodiscard]] haylen::animation::TrackClient find(std::string_view name) override {
        calls.emplace_back("find");
        if (answers.find) {
            return answers.find(name);
        }
        return {};
    }
};

} // namespace haylen::test
