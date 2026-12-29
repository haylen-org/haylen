#pragma once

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
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/components/StepButtons.hpp"
#include "ui/editing/EditableText.hpp"

namespace haylen::ui {

// A number between a minimum and a maximum, changed with the minus and plus buttons or typed into the middle.
class NumberField final : public Component {
  public:
    // The number that the person stepped to or typed.
    struct Changed {
        static constexpr std::string_view kName = "change";

        double value = 0.0;

        static void describe(core::TypeBuilder<Changed>& type) {
            type.name("NumberFieldChanged").category(core::TypeDescriptor::Category::Event).field<&Changed::value>("value");
        }
    };

    static void describe(KindBuilder<NumberField>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

    // The field between the buttons hears the keys and the text while it edits.
    bool handleKey(InputContext& input, const KeyEvent& event) override;
    bool handleText(InputContext& input, const TextEvent& event) override;
    bool handleAction(InputContext& input, const ActionEvent& event) override;

    [[nodiscard]] bool answersAccept() const noexcept override {
        return true;
    }

  protected:
    [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
    }

    // A field that takes the place of one that edited goes on with its selection.
    void saveKeptState(NodeStateStore::State& state) const override {
        state.textSelection = field.getEditedSelection();
    }
    void restoreKeptState(const NodeStateStore::State& state) override {
        field.keepSelection(state.textSelection);
    }

    void completeProperties(const PropertyReader& reader) override;
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    [[nodiscard]] float measureLeastWidth(Context& context) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;

  private:
    // The editor keeps a larger share than plain text, since its padding takes room of it.
    static constexpr StepButtons::Options kButtons{.valueShare = 0.4F, .gap = 4.0F};

    // The arm of a sign as a share of the smaller side of its button, and its weight as a multiple of the stroke width of the theme.
    static constexpr float kSignArm = 0.16F;
    static constexpr float kSignWeight = 1.5F;

    // The room between the buttons of a field that the app gives no width, which a longer number widens.
    static constexpr float kValueWidth = 160.0F;

    static void paintSign(Painter& painter, Context& context, const math::Rect2D& button, bool plus);
    [[nodiscard]] std::optional<double> parseText() const;

    // The room of both buttons at their whole width, and the room that the editor between them takes to show the longest number of the range.
    [[nodiscard]] static float getButtonRoom(const Context& context);
    [[nodiscard]] float measureValue(Context& context);
    void recordSelection(Context& context);
    void recordCaret(Context& context);

    double value = 0.0;
    double minimum = 0.0;
    double maximum = 100.0;
    double step = 1.0;
    int decimals = 0;
    platform::TextInput::ReturnKey returnKey = platform::TextInput::ReturnKey::Default;
    std::string text = "0";
    EditableText field;
    InteractionState minusState;
    InteractionState plusState;
};

} // namespace haylen::ui
