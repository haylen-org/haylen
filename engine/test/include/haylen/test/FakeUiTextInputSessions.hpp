// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `2281cc938d7585b00ed3f44afc19fbbee4f8eae6d3724d96d7964add9c9ceb32`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ui/TextInputSessionsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.ui.TextInputSessions`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiTextInputSessions final : public haylen::ui::TextInputSessionsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(const haylen::platform::TextInputClient::Field& field, haylen::ui::TextInputSessionClient session, HaylenOwner owner)> add;
        std::function<void(HaylenHandle session, const haylen::platform::TextInputClient::Field& field)> update;
        std::function<void(HaylenHandle session)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(const haylen::platform::TextInputClient::Field& field, haylen::ui::TextInputSessionClient session, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(field, session, owner);
        }
        return {};
    }

    void update(HaylenHandle session, const haylen::platform::TextInputClient::Field& field) override {
        calls.emplace_back("update");
        if (answers.update) {
            answers.update(session, field);
        }
    }

    void remove(HaylenHandle session) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(session);
        }
    }
};

} // namespace haylen::test
