// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `c32e20daad716320601c39469df3ea71d2c716cb879f53ee886875dc36334763`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/text/EffectsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.text.Effects`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeTextEffects final : public haylen::text::EffectsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::text::EffectClient effect, HaylenOwner owner)> add;
        std::function<void(HaylenHandle effect)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(std::string_view name, haylen::text::EffectClient effect, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, effect, owner);
        }
        return {};
    }

    void remove(HaylenHandle effect) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(effect);
        }
    }
};

} // namespace haylen::test
