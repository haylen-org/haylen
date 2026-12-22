// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `d15dd534227b49a1db40de4bf8005a70b1c938ecb7d5eb034c4c09511ad2c64c`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ui/NavigationEffectsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.ui.NavigationEffects`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiNavigationEffects final : public haylen::ui::NavigationEffectsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::ui::NavigationEffectClient effect, HaylenOwner owner)> add;
        std::function<void(HaylenHandle effect)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::ui::NavigationEffectClient effect, HaylenOwner owner) override {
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
