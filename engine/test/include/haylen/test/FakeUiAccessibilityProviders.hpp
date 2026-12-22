// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `bcd64ad6dde858577beccafd90a42e7d878fab5b4ff713b2c9d35bd0b8622af1`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ui/AccessibilityProvidersProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.ui.AccessibilityProviders`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiAccessibilityProviders final : public haylen::ui::AccessibilityProvidersProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view label, haylen::ui::AccessibilityProviderClient provider, HaylenOwner owner)> add;
        std::function<void(HaylenHandle provider)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view label, haylen::ui::AccessibilityProviderClient provider, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(label, provider, owner);
        }
        return {};
    }

    void remove(HaylenHandle provider) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(provider);
        }
    }
};

} // namespace haylen::test
