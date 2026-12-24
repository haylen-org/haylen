// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `3f926b1305cfe51311c35a171bad47ce309c9c62a1041c04f0fcc20c1b96e1c5`.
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
        std::function<std::string_view(std::string_view binding, std::uint32_t gamepad)> findGlyph;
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

    [[nodiscard]] std::string_view findGlyph(std::string_view binding, std::uint32_t gamepad) override {
        calls.emplace_back("findGlyph");
        if (answers.findGlyph) {
            return answers.findGlyph(binding, gamepad);
        }
        return {};
    }
};

} // namespace haylen::test
