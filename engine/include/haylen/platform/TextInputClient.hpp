// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `d1f5dddffc754541fa1e50c6d803353cc198c6e3f9387e7e60cb762989e02d50`.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/math/Rect.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.TextInput`, which calls the table of its provider. The text input of the system, which edits the text field that the UI focuses, with the software keyboard and the input methods of the system, and hands back what the person types as the `textEdited` and `textAction` events of `haylen.platform.EventQueue`, the commands of its edit menu as `textCommand` and the values that it fills into the fields of a form as `textAutofilled`. Rectangles are in framebuffer pixels and text ranges count code points. The runtime of a platform provides it where the system has a text input of its own.
class TextInputClient final {
  public:
    // The keyboard that a field asks for.
    enum class Keyboard : std::uint32_t {
        Text,
        Multiline,
        Number,
        Decimal,
        Phone,
        Email,
        Url,
        Search,
        Password,
    };

    // What the return key of the keyboard reads.
    enum class ReturnKey : std::uint32_t {
        Default,
        Done,
        Go,
        Next,
        Search,
        Send,
    };

    // What the keyboard writes in capitals.
    enum class Capitalization : std::uint32_t {
        None,
        Sentences,
        Words,
        Characters,
    };

    // What a field holds, so the system offers to fill it and to keep what the person typed, such as the accounts and the addresses of its password and autofill services.
    enum class ContentType : std::uint32_t {
        None,
        Username,
        Password,
        NewPassword,
        OneTimeCode,
        Email,
        Phone,
        Name,
        GivenName,
        FamilyName,
        StreetAddress,
        PostalCode,
        City,
        Country,
        CreditCardNumber,
        CreditCardExpiration,
        CreditCardSecurityCode,
        Url,
    };

    // A command of the edit menu of the system.
    enum class EditCommand : std::uint32_t {
        Cut,
        Copy,
        Paste,
        SelectAll,
    };

    // A text field as the UI shows it. The revision grows whenever the UI itself changes the text or the selection, and the text input replaces its text only when the revision changes.
    struct Field {
        std::uint64_t id{};
        std::uint64_t revision{};
        std::string_view text{};
        std::int32_t selectionStart{};
        std::int32_t selectionEnd{};
        math::Rect bounds{};
        math::Rect caret{};
        TextInputClient::Keyboard keyboard{};
        TextInputClient::ReturnKey returnKey{};
        TextInputClient::Capitalization capitalization{};
        bool autocorrect{};
        std::int32_t maxLength{};
        TextInputClient::ContentType contentType{};
        std::uint64_t form{};
        std::int32_t windowStart{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformTextInputField toC(const Field& value) noexcept {
            HaylenPlatformTextInputField result{};
            result.header.type = HAYLEN_PLATFORM_TEXT_INPUT_FIELD_TYPE;
            result.header.next = value.next;
            result.id = value.id;
            result.revision = value.revision;
            result.text = core::ContractValues::toC(value.text);
            result.selectionStart = value.selectionStart;
            result.selectionEnd = value.selectionEnd;
            result.bounds = core::ContractValues::toC(value.bounds);
            result.caret = core::ContractValues::toC(value.caret);
            result.keyboard = static_cast<std::uint32_t>(value.keyboard);
            result.returnKey = static_cast<std::uint32_t>(value.returnKey);
            result.capitalization = static_cast<std::uint32_t>(value.capitalization);
            result.autocorrect = value.autocorrect;
            result.maxLength = value.maxLength;
            result.contentType = static_cast<std::uint32_t>(value.contentType);
            result.form = value.form;
            result.windowStart = value.windowStart;
            return result;
        }
        [[nodiscard]] static Field fromC(const HaylenPlatformTextInputField& value) noexcept {
            Field result;
            result.id = value.id;
            result.revision = value.revision;
            result.text = core::ContractValues::fromC(value.text);
            result.selectionStart = value.selectionStart;
            result.selectionEnd = value.selectionEnd;
            result.bounds = core::ContractValues::fromC(value.bounds);
            result.caret = core::ContractValues::fromC(value.caret);
            result.keyboard = static_cast<TextInputClient::Keyboard>(value.keyboard);
            result.returnKey = static_cast<TextInputClient::ReturnKey>(value.returnKey);
            result.capitalization = static_cast<TextInputClient::Capitalization>(value.capitalization);
            result.autocorrect = value.autocorrect;
            result.maxLength = value.maxLength;
            result.contentType = static_cast<TextInputClient::ContentType>(value.contentType);
            result.form = value.form;
            result.windowStart = value.windowStart;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.TextInput";
    static constexpr std::string_view kAbsent = "This platform has no text input of its own, so the app types through the key and character events of the window.";

    TextInputClient() = default;
    explicit TextInputClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformTextInputTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] bool isNative() const noexcept {
        if (table == nullptr) {
            return {};
        }
        return table->isNative(self);
    }

    void edit(const TextInputClient::Field& field) const {
        if (table == nullptr) {
            throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        const HaylenPlatformTextInputField fieldValue = TextInputClient::Field::toC(field);
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->edit(self, &fieldValue, failure.getError());
        failure.check(code, kName, "edit");
    }

    void finish() const noexcept {
        if (table == nullptr) {
            return;
        }
        table->finish(self);
    }

    void setVisibleFields(std::span<const HaylenPlatformTextInputField> fields, float tapSlop) const {
        if (table == nullptr) {
            throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->setVisibleFields(self, fields.data(), fields.size(), tapSlop, failure.getError());
        failure.check(code, kName, "setVisibleFields");
    }

    void submitForm(std::uint64_t form) const noexcept {
        if (table == nullptr) {
            return;
        }
        table->submitForm(self, form);
    }

    void showEditMenu(std::uint64_t field, math::Rect target, std::span<const uint32_t> commands) const {
        if (table == nullptr) {
            throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->showEditMenu(self, field, core::ContractValues::toC(target), commands.data(), commands.size(), failure.getError());
        failure.check(code, kName, "showEditMenu");
    }

    void hideEditMenu() const noexcept {
        if (table == nullptr) {
            return;
        }
        table->hideEditMenu(self);
    }

  private:
    const HaylenPlatformTextInputTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::TextInputClient::Keyboard> {
    using Value = haylen::platform::TextInputClient::Keyboard;

    static constexpr std::array<std::pair<std::string_view, Value>, 9> kNames{{{"text", Value::Text}, {"multiline", Value::Multiline}, {"number", Value::Number}, {"decimal", Value::Decimal}, {"phone", Value::Phone}, {"email", Value::Email}, {"url", Value::Url}, {"search", Value::Search}, {"password", Value::Password}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::platform::TextInputClient::ReturnKey> {
    using Value = haylen::platform::TextInputClient::ReturnKey;

    static constexpr std::array<std::pair<std::string_view, Value>, 6> kNames{{{"default", Value::Default}, {"done", Value::Done}, {"go", Value::Go}, {"next", Value::Next}, {"search", Value::Search}, {"send", Value::Send}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::platform::TextInputClient::Capitalization> {
    using Value = haylen::platform::TextInputClient::Capitalization;

    static constexpr std::array<std::pair<std::string_view, Value>, 4> kNames{{{"none", Value::None}, {"sentences", Value::Sentences}, {"words", Value::Words}, {"characters", Value::Characters}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::platform::TextInputClient::ContentType> {
    using Value = haylen::platform::TextInputClient::ContentType;

    static constexpr std::array<std::pair<std::string_view, Value>, 18> kNames{{{"none", Value::None}, {"username", Value::Username}, {"password", Value::Password}, {"newPassword", Value::NewPassword}, {"oneTimeCode", Value::OneTimeCode}, {"email", Value::Email}, {"phone", Value::Phone}, {"name", Value::Name}, {"givenName", Value::GivenName}, {"familyName", Value::FamilyName}, {"streetAddress", Value::StreetAddress}, {"postalCode", Value::PostalCode}, {"city", Value::City}, {"country", Value::Country}, {"creditCardNumber", Value::CreditCardNumber}, {"creditCardExpiration", Value::CreditCardExpiration}, {"creditCardSecurityCode", Value::CreditCardSecurityCode}, {"url", Value::Url}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::platform::TextInputClient::EditCommand> {
    using Value = haylen::platform::TextInputClient::EditCommand;

    static constexpr std::array<std::pair<std::string_view, Value>, 4> kNames{{{"cut", Value::Cut}, {"copy", Value::Copy}, {"paste", Value::Paste}, {"selectAll", Value::SelectAll}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
