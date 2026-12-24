// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `f36778d9e9180cc88312bcaa3624c8f2a083fcb2534795d3f0ce6aefc34d893b`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/ui/PropertyEditorProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.ui.PropertyEditor`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeUiPropertyEditor final : public haylen::ui::PropertyEditorProvider {
  public:
    struct Answers {
        std::function<bool(const haylen::ui::PropertyEditorClient::Field& field, const haylen::core::Variant& value)> accepts;
        std::function<haylen::core::Variant(const haylen::ui::PropertyEditorClient::Field& field, const haylen::core::Variant& value)> show;
        std::function<haylen::core::Variant(const haylen::ui::PropertyEditorClient::Field& field, const haylen::core::Variant& current, std::string_view changed, const haylen::core::Variant& value)> read;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] bool accepts(const haylen::ui::PropertyEditorClient::Field& field, const haylen::core::Variant& value) override {
        calls.emplace_back("accepts");
        if (answers.accepts) {
            return answers.accepts(field, value);
        }
        return {};
    }

    [[nodiscard]] const haylen::core::Variant& show(const haylen::ui::PropertyEditorClient::Field& field, const haylen::core::Variant& value) override {
        calls.emplace_back("show");
        showResult = answers.show ? answers.show(field, value) : haylen::core::Variant();
        return showResult;
    }

    [[nodiscard]] const haylen::core::Variant& read(const haylen::ui::PropertyEditorClient::Field& field, const haylen::core::Variant& current, std::string_view changed, const haylen::core::Variant& value) override {
        calls.emplace_back("read");
        readResult = answers.read ? answers.read(field, current, changed, value) : haylen::core::Variant();
        return readResult;
    }

  private:
    haylen::core::Variant showResult;
    haylen::core::Variant readResult;
};

} // namespace haylen::test
