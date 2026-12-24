// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `c531b0e5aaae340da00d97808fd21b8528cb943627f43a916c7d920d00053e56`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ui/PropertyEditorsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.ui.PropertyEditors`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiPropertyEditors final : public haylen::ui::PropertyEditorsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(const haylen::ui::PropertyEditorsClient::Match& match, const haylen::core::Variant& cell, haylen::ui::PropertyEditorClient editor, HaylenOwner owner)> add;
        std::function<void(HaylenHandle editor)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(const haylen::ui::PropertyEditorsClient::Match& match, const haylen::core::Variant& cell, haylen::ui::PropertyEditorClient editor, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(match, cell, editor, owner);
        }
        return {};
    }

    void remove(HaylenHandle editor) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(editor);
        }
    }
};

} // namespace haylen::test
