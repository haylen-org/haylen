#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/InteractionState.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/ClampedScroll.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

// The card of a dialog with a title, a message, optional content and answer buttons, which line up in one row while they fit and otherwise stack across its width, on its themed surface or, with the property `glass`, on glass. A presentation of the dialog style shows it over the dimmed screen, which takes the modality, the backdrop, the fades and the back. The card is as wide as the theme `dialogWidth` within the room it has, as tall as its content within the safe area, and content taller than that scrolls and fades out along the edges where it continues. Its last button that destroys nothing takes the focus when the card first draws, so a press that confirms without reading never deletes, and the last button takes it only when every button destroys something.
class Dialog final : public Component {
  public:
    // The id of the answer button that the person pressed.
    struct Answered {
        static constexpr std::string_view kName = "answer";

        std::string button;

        static void describe(core::TypeBuilder<Answered>& type) {
            type.name("DialogAnswered").category(core::TypeDescriptor::Category::Event).field<&Answered::button>("button");
        }
    };

    static void describe(KindBuilder<Dialog>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;
    [[nodiscard]] std::size_t getChildLimit() const noexcept override {
        return kUnlimitedChildren;
    }

    // The card keeps the pointer from what lies under it, and a finger drags its body while the content is taller than the card.
    [[nodiscard]] PointerCoverage getPointerCoverage() const noexcept override {
        return PointerCoverage::Block;
    }
    [[nodiscard]] GestureInterest getGestureInterest(const PointerEvent& down) const override;
    [[nodiscard]] math::Insets getContentPadding(Context& context) const override;

  protected:
    [[nodiscard]] Alignment getDefaultAlignment() const noexcept override {
        return Alignment::Center;
    }
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;

  private:
    // An answer keeps where it lay from the corner of the card and the state of the pointer over it when the card last drew, which the paint of the card reads.
    struct Answer {
        std::string id;
        TextValue text{};
        Widgets::ButtonVariant variant = Widgets::ButtonVariant::Default;
        math::Rect2D place{};
        InteractionState state{};
    };

    void readButtons(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeButtons(std::string_view name) const;
    [[nodiscard]] static math::Insets getCardPadding(Context& context);

    // The width that the title and the message break their lines at.
    [[nodiscard]] float getTextWidth(Context& context, float width) const;
    [[nodiscard]] float getTitleHeight(Context& context, float width) const;
    [[nodiscard]] float getMessageHeight(Context& context, float width) const;
    [[nodiscard]] float getBodyHeight(LayoutContext& layout, float width);
    [[nodiscard]] float getContentHeight(LayoutContext& layout, float width);
    [[nodiscard]] bool isStacked(Context& context, float width) const;
    [[nodiscard]] float getRowWidth(Context& context) const;
    [[nodiscard]] std::size_t getFocusedButton() const;
    [[nodiscard]] static float getStackedButtonHeight(Context& context, const Answer& button, float width);
    [[nodiscard]] float getButtonsHeight(Context& context, float width) const;
    void drawContent(Context& context, const math::Rect2D& frame, const math::Insets& padding);
    void drawBody(Context& context, const math::Rect2D& body, const math::Rect2D& inner);

    bool glass = false;
    bool focused = false;

    // Whether the content was taller than the card when it was last arranged, so the body scrolls and fades along its edges.
    bool overflowing = false;

    // Where the body that scrolls lay when the card last drew.
    math::Rect2D bodyArea{};
    TextValue title;
    TextValue message;
    std::vector<Answer> buttons;
    ClampedScroll scroll;
};

} // namespace haylen::ui
