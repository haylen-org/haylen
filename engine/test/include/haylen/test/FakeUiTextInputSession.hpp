// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `19e1c68981ddf8c9b00efa21304e0053ef04a3a20cccf44b4eb97e8616651936`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ui/TextInputSessionProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.ui.TextInputSession`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiTextInputSession final : public haylen::ui::TextInputSessionProvider {
  public:
    struct Answers {
        std::function<void(std::string_view text, std::int32_t selectionStart, std::int32_t selectionEnd)> edit;
        std::function<void(haylen::platform::EventQueueClient::TextAction action)> act;
        std::function<void()> end;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void edit(std::string_view text, std::int32_t selectionStart, std::int32_t selectionEnd) override {
        calls.emplace_back("edit");
        if (answers.edit) {
            answers.edit(text, selectionStart, selectionEnd);
        }
    }

    void act(haylen::platform::EventQueueClient::TextAction action) override {
        calls.emplace_back("act");
        if (answers.act) {
            answers.act(action);
        }
    }

    void end() override {
        calls.emplace_back("end");
        if (answers.end) {
            answers.end();
        }
    }
};

} // namespace haylen::test
