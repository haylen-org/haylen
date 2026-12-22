// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `491e85e30664ac5fa379eacc029762b7ec6da93bd18aae9871f5b130694abc5b`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ui/MessageStylesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.ui.MessageStyles`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiMessageStyles final : public haylen::ui::MessageStylesProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::ui::MessageStyleClient style, HaylenOwner owner)> add;
        std::function<void(HaylenHandle style)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::ui::MessageStyleClient style, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, style, owner);
        }
        return {};
    }

    void remove(HaylenHandle style) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(style);
        }
    }
};

} // namespace haylen::test
