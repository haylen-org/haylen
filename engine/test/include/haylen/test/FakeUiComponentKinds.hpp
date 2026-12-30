// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `eb192d453dacedbb0e6e37d8cc526783e12ebf39c52615dbf4f762e5fae838ad`.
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
        std::function<void(HaylenInstance node, std::string_view event, const haylen::core::Variant& value)> emit;
        std::function<void(HaylenSink kinds)> listKinds;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(std::string_view kind, const haylen::ui::ComponentKindsClient::Description& description, haylen::ui::ComponentKindClient component, HaylenOwner owner) override {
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

    void emit(HaylenInstance node, std::string_view event, const haylen::core::Variant& value) override {
        calls.emplace_back("emit");
        if (answers.emit) {
            answers.emit(node, event, value);
            return;
        }
        haylen::ui::ComponentKindsProvider::emit(node, event, value);
    }

    void listKinds(HaylenSink kinds) override {
        calls.emplace_back("listKinds");
        if (answers.listKinds) {
            answers.listKinds(kinds);
            return;
        }
        haylen::ui::ComponentKindsProvider::listKinds(kinds);
    }
};

} // namespace haylen::test
