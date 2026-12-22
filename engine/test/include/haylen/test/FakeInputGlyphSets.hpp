// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `c77676149fca37cca97a1a82c4086c93ee98eff38434ee4df7a47d768f5c9538`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/input/GlyphSetsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.input.GlyphSets`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeInputGlyphSets final : public haylen::input::GlyphSetsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::input::GlyphSetClient set, HaylenOwner owner)> add;
        std::function<void(HaylenHandle set)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(haylen::input::GlyphSetClient set, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(set, owner);
        }
        return {};
    }

    void remove(HaylenHandle set) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(set);
        }
    }
};

} // namespace haylen::test
