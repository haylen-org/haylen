// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `fc04403f9677bc25b880925312bb6ba34c73caa3aec54e33e3c72549a8a7210f`.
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

    HaylenHandle add(std::string_view label, haylen::ui::AccessibilityProviderClient provider, HaylenOwner owner) override {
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
