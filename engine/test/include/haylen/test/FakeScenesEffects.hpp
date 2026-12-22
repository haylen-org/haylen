// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `cd51e572b5ae6aa2a31e000e5d2a8031efabca92a9909daddc6d0295a54bef89`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/scenes/EffectsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.scenes.Effects`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeScenesEffects final : public haylen::scenes::EffectsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::scenes::EffectFactoryClient factory, HaylenOwner owner)> add;
        std::function<void(HaylenHandle factory)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::scenes::EffectFactoryClient factory, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, factory, owner);
        }
        return {};
    }

    void remove(HaylenHandle factory) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(factory);
        }
    }
};

} // namespace haylen::test
