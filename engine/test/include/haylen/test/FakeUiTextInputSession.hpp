// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `23f9fed98536b70392995548ebc43fc86d926275d057e77fbb0742c9b28de15e`.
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
        std::function<void()> submit;
        std::function<void()> end;
        std::function<void()> undo;
        std::function<void()> redo;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void edit(std::string_view text, std::int32_t selectionStart, std::int32_t selectionEnd) override {
        calls.emplace_back("edit");
        if (answers.edit) {
            answers.edit(text, selectionStart, selectionEnd);
        }
    }

    void submit() override {
        calls.emplace_back("submit");
        if (answers.submit) {
            answers.submit();
        }
    }

    void end() override {
        calls.emplace_back("end");
        if (answers.end) {
            answers.end();
        }
    }

    void undo() override {
        calls.emplace_back("undo");
        if (answers.undo) {
            answers.undo();
        }
    }

    void redo() override {
        calls.emplace_back("redo");
        if (answers.redo) {
            answers.redo();
        }
    }
};

} // namespace haylen::test
