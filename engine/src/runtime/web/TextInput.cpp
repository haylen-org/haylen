#include "runtime/web/TextInput.hpp"

#include <emscripten/emscripten.h>

#include <string>

#include "haylen/core/JsonNumber.hpp"
#include "haylen/platform/Event.hpp"
#include "runtime/Player.hpp"

// clang-format off
EM_JS(void, haylen_js_text_edit, (const char* json), {
    Module.haylenRuntime.page.textFields.edit(JSON.parse(UTF8ToString(json)));
});

EM_JS(void, haylen_js_text_finish, (), {
    Module.haylenRuntime.page.textFields.finish();
});

EM_JS(void, haylen_js_text_fields, (const char* json, float tapSlop), {
    Module.haylenRuntime.page.textFields.setFields(JSON.parse(UTF8ToString(json)), tapSlop);
});

EM_JS(void, haylen_js_text_submit_form, (double form), {
    Module.haylenRuntime.page.textFields.submitForm(form);
});
// clang-format on

namespace haylen::platform::web {

void TextInput::edit(const Field& field) {
    haylen_js_text_edit(toJson(field).dump(-1, ' ', false, core::Json::error_handler_t::replace).c_str());
}

void TextInput::finish() {
    haylen_js_text_finish();
}

void TextInput::setVisibleFields(std::span<const Field> fields, float tapSlop) {
    core::Json list = core::Json::array();
    for (const Field& field : fields) {
        list.push_back(toJson(field));
    }

    haylen_js_text_fields(list.dump(-1, ' ', false, core::Json::error_handler_t::replace).c_str(), tapSlop);
}

void TextInput::submitForm(std::uint64_t form) {
    haylen_js_text_submit_form(static_cast<double>(form));
}

// The page reports edits and actions from its own event handlers, which may run inside a call of the engine, such as the blur of `finish`, so they wait for the next frame.
void TextInput::receiveEdit(double field, double revision, const char* text, int selectionStart, int selectionEnd, int compositionStart, int compositionEnd) {
    Player::postEvent({.type = Event::Type::TextEdited, .textEdit = {.field = static_cast<std::uint64_t>(field), .revision = static_cast<std::uint64_t>(revision), .text = text, .selectionStart = selectionStart, .selectionEnd = selectionEnd, .compositionStart = compositionStart, .compositionEnd = compositionEnd}});
}

void TextInput::receiveAction(double field, int action) {
    Player::postEvent({.type = Event::Type::TextAction, .textEdit = {.field = static_cast<std::uint64_t>(field)}, .textAction = static_cast<Action>(action)});
}

void TextInput::receiveAutofill(double field, const char* text) {
    Player::postEvent({.type = Event::Type::TextAutofilled, .textEdit = {.field = static_cast<std::uint64_t>(field), .text = text}});
}

void TextInput::receiveKeyboard(float x, float y, float width, float height) {
    Player::postEvent({.type = Event::Type::KeyboardChanged, .keyboardFrame = {x, y, width, height}});
}

core::Json TextInput::toJson(const Field& field) {
    const Options& options = field.options;
    return {
        {"id", field.id}, {"form", field.form}, {"revision", field.revision}, {"text", field.text}, {"selectionStart", field.selectionStart}, {"selectionEnd", field.selectionEnd}, {"selectionBackward", field.selectionBackward}, {"bounds", {core::JsonNumber::fromFloat(field.bounds.x), core::JsonNumber::fromFloat(field.bounds.y), core::JsonNumber::fromFloat(field.bounds.width), core::JsonNumber::fromFloat(field.bounds.height)}}, {"multiline", options.keyboard == Keyboard::Multiline}, {"password", options.keyboard == Keyboard::Password}, {"inputMode", getInputMode(options.keyboard)}, {"enterKeyHint", getEnterKeyHint(options.returnKey)}, {"autocapitalize", getCapitalization(options.capitalization)}, {"autocorrect", options.autocorrect}, {"autocomplete", getAutocomplete(options.contentType)}, {"maxLength", options.maxLength}, {"choosing", options.choosing}, {"rowMoves", options.rowMoves},
    };
}

std::string_view TextInput::getInputMode(Keyboard keyboard) noexcept {
    switch (keyboard) {
    case Keyboard::Number:
        return "numeric";
    case Keyboard::Decimal:
        return "decimal";
    case Keyboard::Phone:
        return "tel";
    case Keyboard::Email:
        return "email";
    case Keyboard::Url:
        return "url";
    case Keyboard::Search:
        return "search";
    default:
        return "text";
    }
}

// An empty hint leaves the label of the return key to the browser.
std::string_view TextInput::getEnterKeyHint(ReturnKey key) noexcept {
    switch (key) {
    case ReturnKey::Done:
        return "done";
    case ReturnKey::Go:
        return "go";
    case ReturnKey::Next:
        return "next";
    case ReturnKey::Search:
        return "search";
    case ReturnKey::Send:
        return "send";
    case ReturnKey::Default:
        return "";
    }

    return "";
}

std::string_view TextInput::getCapitalization(Capitalization capitalization) noexcept {
    switch (capitalization) {
    case Capitalization::Sentences:
        return "sentences";
    case Capitalization::Words:
        return "words";
    case Capitalization::Characters:
        return "characters";
    case Capitalization::None:
        return "off";
    }

    return "off";
}

// The tokens of the autofill of HTML, where `off` keeps the browser from offering what it remembers for a field of no content type.
std::string_view TextInput::getAutocomplete(ContentType type) noexcept {
    switch (type) {
    case ContentType::Username:
        return "username";
    case ContentType::Password:
        return "current-password";
    case ContentType::NewPassword:
        return "new-password";
    case ContentType::OneTimeCode:
        return "one-time-code";
    case ContentType::Email:
        return "email";
    case ContentType::Phone:
        return "tel";
    case ContentType::Name:
        return "name";
    case ContentType::GivenName:
        return "given-name";
    case ContentType::FamilyName:
        return "family-name";
    case ContentType::StreetAddress:
        return "street-address";
    case ContentType::PostalCode:
        return "postal-code";
    case ContentType::City:
        return "address-level2";
    case ContentType::Country:
        return "country-name";
    case ContentType::CreditCardNumber:
        return "cc-number";
    case ContentType::CreditCardExpiration:
        return "cc-exp";
    case ContentType::CreditCardSecurityCode:
        return "cc-csc";
    case ContentType::Url:
        return "url";
    case ContentType::None:
        return "off";
    }

    return "off";
}

} // namespace haylen::platform::web
