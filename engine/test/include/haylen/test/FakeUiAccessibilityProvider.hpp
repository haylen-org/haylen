// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `5aca01f4a4a603164f0a53ba951bfe5278e6ab4dd2370653f75e65854c47a015`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ui/AccessibilityProviderProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.ui.AccessibilityProvider`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiAccessibilityProvider final : public haylen::ui::AccessibilityProviderProvider {
  public:
    struct Answers {
        std::function<void(haylen::ui::AccessibilityElementsClient elements)> describe;
        std::function<bool(std::uint64_t element, haylen::platform::AccessibilityClient::Action action)> perform;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void describe(haylen::ui::AccessibilityElementsClient elements) override {
        calls.emplace_back("describe");
        if (answers.describe) {
            answers.describe(elements);
        }
    }

    [[nodiscard]] bool perform(std::uint64_t element, haylen::platform::AccessibilityClient::Action action) override {
        calls.emplace_back("perform");
        if (answers.perform) {
            return answers.perform(element, action);
        }
        return {};
    }
};

} // namespace haylen::test
