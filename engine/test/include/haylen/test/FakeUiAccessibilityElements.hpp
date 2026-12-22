// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `a545ae39c596239b2b62c0d416ab9b738244581ed1c745fc8846ccfb71812330`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ui/AccessibilityElementsProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.ui.AccessibilityElements`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiAccessibilityElements final : public haylen::ui::AccessibilityElementsProvider {
  public:
    struct Answers {
        std::function<void(const haylen::platform::AccessibilityClient::Element& element)> add;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void add(const haylen::platform::AccessibilityClient::Element& element) override {
        calls.emplace_back("add");
        if (answers.add) {
            answers.add(element);
        }
    }
};

} // namespace haylen::test
