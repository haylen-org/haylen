// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `0134a0824ebe3cf7062b2f398d927638ae025b0be93a3ccd186fb2b98966caab`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/platform/TextInputProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.platform.TextInput`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePlatformTextInput final : public haylen::platform::TextInputProvider {
  public:
    struct Answers {
        std::function<bool()> isNative;
        std::function<void(const haylen::platform::TextInputClient::Field& field)> edit;
        std::function<void()> finish;
        std::function<void(std::span<const HaylenPlatformTextInputField> fields, float tapSlop)> setVisibleFields;
        std::function<void(std::uint64_t form)> submitForm;
        std::function<void(std::uint64_t field, haylen::math::Rect2D target, std::span<const uint32_t> commands)> showEditMenu;
        std::function<void()> hideEditMenu;
        std::function<bool()> isOpenedAtEnd;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] bool isNative() noexcept override {
        calls.emplace_back("isNative");
        if (answers.isNative) {
            return answers.isNative();
        }
        return {};
    }

    void edit(const haylen::platform::TextInputClient::Field& field) override {
        calls.emplace_back("edit");
        if (answers.edit) {
            answers.edit(field);
        }
    }

    void finish() noexcept override {
        calls.emplace_back("finish");
        if (answers.finish) {
            answers.finish();
        }
    }

    void setVisibleFields(std::span<const HaylenPlatformTextInputField> fields, float tapSlop) override {
        calls.emplace_back("setVisibleFields");
        if (answers.setVisibleFields) {
            answers.setVisibleFields(fields, tapSlop);
        }
    }

    void submitForm(std::uint64_t form) noexcept override {
        calls.emplace_back("submitForm");
        if (answers.submitForm) {
            answers.submitForm(form);
        }
    }

    void showEditMenu(std::uint64_t field, haylen::math::Rect2D target, std::span<const uint32_t> commands) override {
        calls.emplace_back("showEditMenu");
        if (answers.showEditMenu) {
            answers.showEditMenu(field, target, commands);
        }
    }

    void hideEditMenu() noexcept override {
        calls.emplace_back("hideEditMenu");
        if (answers.hideEditMenu) {
            answers.hideEditMenu();
        }
    }

    [[nodiscard]] bool isOpenedAtEnd() noexcept override {
        calls.emplace_back("isOpenedAtEnd");
        if (answers.isOpenedAtEnd) {
            return answers.isOpenedAtEnd();
        }
        return haylen::platform::TextInputProvider::isOpenedAtEnd();
    }
};

} // namespace haylen::test
