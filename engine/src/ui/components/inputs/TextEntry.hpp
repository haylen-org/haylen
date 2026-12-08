#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/TextEditor.hpp"

namespace haylen::ui {

// The value, placeholder, length limit and keyboard options every text entry shares. The value the player types stays in the component, so a later patch of other properties keeps it.
class TextEntry : public Component {
  public:
    // The text that the person typed or cleared.
    struct Changed {
        static constexpr std::string_view kName = "change";

        std::string value;

        static void describe(core::TypeBuilder<Changed>& type) {
            type.name("TextEntryChanged").category(core::TypeDescriptor::Category::Event).field<&Changed::value>("value");
        }
    };

    // The text that the person sent with the return key.
    struct Submitted {
        static constexpr std::string_view kName = "submit";

        std::string value;

        static void describe(core::TypeBuilder<Submitted>& type) {
            type.name("TextEntrySubmitted").category(core::TypeDescriptor::Category::Event).field<&Submitted::value>("value");
        }
    };

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

  protected:
    [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
    }

    // Describes the properties every text entry shares, which the description of each text entry adds first.
    template <typename Kind> static void describeTextEntry(KindBuilder<Kind>& builder) {
        const Invalidation measured = Invalidation::kLayout | Invalidation::kAccessibility;
        const core::TypeDescriptor::Flags inspected{.inspect = true};
        builder.template property<&TextEntry::value>("value", {.invalidation = measured, .flags = inspected, .player = true});
        builder.template property<&TextEntry::placeholder>("placeholder", {.invalidation = measured});
        builder.template property<&TextEntry::maxLength>("maxLength", {.invalidation = Invalidation::kLayout, .minimum = 0, .maximum = kMaxLengthLimit, .flags = inspected});
        builder.template choice<platform::TextInput::kReturnKeys, &TextEntry::returnKey>("returnKey", {.invalidation = Invalidation::kNone, .flags = inspected});
        builder.template property<&TextEntry::autocorrect>("autocorrect", {.invalidation = Invalidation::kNone, .flags = inspected});
        builder.template choice<platform::TextInput::kCapitalizations, &TextEntry::capitalization>("autocapitalize", {.invalidation = Invalidation::kNone, .flags = inspected});
    }

    // The keyboard the entry types with, which also tells an entry of many lines and a password.
    [[nodiscard]] virtual platform::TextInput::Keyboard getKeyboard() const noexcept = 0;

    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;

    // Draws the editor with the keyboard of the entry, space kept free for icons on either side and the scroll of an entry of many lines.
    void drawEntry(Context& context, const math::Rect& bounds, float reserveStart = 0.0F, float reserveEnd = 0.0F, TextEditor::Scrolling* scrolling = nullptr);

    std::string value;

  private:
    static constexpr int kMaxLengthLimit = 1 << 20;

    // Prose keyboards capitalize by default, while addresses, numbers and passwords keep the text exactly as typed, and no keyboard corrects words unless the entry asks for it.
    [[nodiscard]] platform::TextInput::Options getInputOptions(platform::TextInput::Keyboard keyboard) const noexcept;

    TextValue placeholder;
    int maxLength = 0;
    platform::TextInput::ReturnKey returnKey = platform::TextInput::ReturnKey::Default;
    std::optional<platform::TextInput::Capitalization> capitalization;
    bool autocorrect = false;
};

} // namespace haylen::ui
