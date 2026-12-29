#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/NodeStateStore.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "text/CharacterSet.hpp"
#include "ui/editing/EditableText.hpp"
#include "ui/editing/SelectionNotice.hpp"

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

    // The characters that the person typed or pasted and that the field does not take, which left the text.
    struct Refused {
        static constexpr std::string_view kName = "refuse";

        std::string text;

        static void describe(core::TypeBuilder<Refused>& type) {
            type.name("TextEntryRefused").category(core::TypeDescriptor::Category::Event).field<&Refused::text>("text");
        }
    };

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;
    [[nodiscard]] GestureInterest getGestureInterest(const PointerEvent& down) const override;

    // The field hears the keys and the text while it edits.
    bool handleKey(InputContext& input, const KeyEvent& event) override;
    bool handleText(InputContext& input, const TextEvent& event) override;
    bool handleAction(InputContext& input, const ActionEvent& event) override;

    [[nodiscard]] bool answersAccept() const noexcept override {
        return true;
    }

  protected:
    // A field that takes the place of one that edited goes on with its selection.
    void saveKeptState(NodeStateStore::State& state) const override {
        state.textSelection = field.getEditedSelection();
    }
    void restoreKeptState(const NodeStateStore::State& state) override {
        field.keepSelection(state.textSelection);
    }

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
        builder.template custom<&TextEntry::readAllowed, &TextEntry::writeAllowed>("allowedCharacters", {.invalidation = Invalidation::kNone, .flags = inspected});
        builder.template choice<&TextEntry::returnKey>("returnKey", {.invalidation = Invalidation::kNone, .flags = inspected});
        builder.template property<&TextEntry::autocorrect>("autocorrect", {.invalidation = Invalidation::kNone, .flags = inspected});
        builder.template choice<&TextEntry::capitalization>("autocapitalize", {.invalidation = Invalidation::kNone, .flags = inspected});
        builder.template choice<&TextEntry::contentType>("contentType", {.invalidation = Invalidation::kNone, .flags = inspected});
        builder.template event<Refused>();
    }

    // The keyboard the entry types with, which also tells an entry of many lines and a password.
    [[nodiscard]] virtual platform::TextInput::Keyboard getKeyboard() const noexcept = 0;

    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;

    // Runs the field with the keyboard of the entry, space kept free for icons on either side and the scroll of an entry of many lines, and records the layers of its selection and caret again once they change.
    void drawEntry(Context& context, float reserveStart = 0.0F, float reserveEnd = 0.0F, EditableText::Scrolling* scrolling = nullptr);

    // The field and its text paint with the node, its selection and caret in their layers, and the highlight of a kind, such as a scroll bar or a clear button, over the field.
    void paint(PaintContext& paintContext, Painter& painter) override;

    std::string value;
    EditableText field;

  private:
    static constexpr int kMaxLengthLimit = 1 << 20;

    void readAllowed(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeAllowed(std::string_view name) const;

    void recordSelection(Context& context);
    void recordCaret(Context& context);

    // Prose keyboards capitalize by default, while addresses, numbers and passwords keep the text exactly as typed, and no keyboard corrects words unless the entry asks for it.
    [[nodiscard]] platform::TextInput::Options getInputOptions(platform::TextInput::Keyboard keyboard) const noexcept;

    SelectionNotice selection;
    TextValue placeholder;
    int maxLength = 0;
    std::shared_ptr<const text::CharacterSet> allowed;
    platform::TextInput::ReturnKey returnKey = platform::TextInput::ReturnKey::Default;
    std::optional<platform::TextInput::Capitalization> capitalization;
    bool autocorrect = false;
    platform::TextInput::ContentType contentType = platform::TextInput::ContentType::None;
};

} // namespace haylen::ui
