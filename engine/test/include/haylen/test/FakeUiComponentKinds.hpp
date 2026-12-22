// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `a35b09217f979e2ca678a83fe05337aa7154585b5612391f2c6435c929326993`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ui/ComponentKindsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.ui.ComponentKinds`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiComponentKinds final : public haylen::ui::ComponentKindsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view kind, const haylen::ui::ComponentKindsClient::Description& description, haylen::ui::ComponentKindClient component, HaylenOwner owner)> add;
        std::function<void(HaylenHandle component)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view kind, const haylen::ui::ComponentKindsClient::Description& description, haylen::ui::ComponentKindClient component, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(kind, description, component, owner);
        }
        return {};
    }

    void remove(HaylenHandle component) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(component);
        }
    }
};

} // namespace haylen::test
