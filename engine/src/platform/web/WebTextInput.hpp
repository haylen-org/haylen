#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/core/Json.hpp"
#include "haylen/platform/TextInput.hpp"

namespace haylen::platform {

// Text input of the web runtime. A hidden textarea lies over the focused field next to the canvas and edits it, or an input for a password and for a single line with a content type, whose `autocomplete` the autofill of the browser reads. It brings the software keyboard of phones, the input methods of every browser and native paste, copy and undo. A page has no edit menu that a script opens, so the UI shows its own. The `HaylenForms` of the page keep the fields of each form in a hidden `<form>`, which the autofill of the browser and its password manager read. The `HaylenTextFields` of `platform/web/haylen-page.js` hold the fields of the page.
class WebTextInput final : public TextInput {
  public:
    // The text input of the process, which lives as long as it, since the system may still report edits while the process exits.
    [[nodiscard]] static TextInput& getShared();

    [[nodiscard]] bool isNative() const noexcept override {
        return true;
    }
    void edit(const Field& field) override;
    void finish() override;
    void setVisibleFields(std::span<const Field> fields, float tapSlop) override;
    void submitForm(std::uint64_t form) override;

    // Requests of the page, which reach the running app on its next frame.
    static void receiveEdit(double field, double revision, const char* text, int selectionStart, int selectionEnd, int compositionStart, int compositionEnd);
    static void receiveAction(double field, int action);
    static void receiveAutofill(double field, const char* text);
    static void receiveKeyboard(float x, float y, float width, float height);

  private:
    // Describes a field with the attributes of its element: `inputmode`, `enterkeyhint`, `autocapitalize`, `autocorrect`, `autocomplete` and `maxlength`, with the form that it belongs to.
    [[nodiscard]] static core::Json toJson(const Field& field);
    [[nodiscard]] static std::string_view getInputMode(Keyboard keyboard) noexcept;
    [[nodiscard]] static std::string_view getEnterKeyHint(ReturnKey key) noexcept;
    [[nodiscard]] static std::string_view getCapitalization(Capitalization capitalization) noexcept;
    [[nodiscard]] static std::string_view getAutocomplete(ContentType type) noexcept;
};

} // namespace haylen::platform
