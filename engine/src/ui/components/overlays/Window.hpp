#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/InteractionState.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/components/containers/Linear.hpp"

namespace haylen::ui {

// A floating window with a title bar the pointer drags around, holding a column of children, such as an inventory or a map over the game. It keeps the focus inside while it has it, and cancel closes it when it is closable.
class Window final : public Linear {
  public:
    // The place in design units that the person dragged the window to, reported once the pointer lets go of the title bar.
    struct Moved {
        static constexpr std::string_view kName = "reposition";

        float x = 0.0F;
        float y = 0.0F;

        static void describe(core::TypeBuilder<Moved>& type) {
            type.name("UiWindowMoved").category(core::TypeDescriptor::Category::Event).field<&Moved::x>("x").field<&Moved::y>("y");
        }
    };

    // The close of the window by its close button or by cancel.
    struct Closed {
        static constexpr std::string_view kName = "close";

        static void describe(core::TypeBuilder<Closed>& type) {
            type.name("UiWindowClosed").category(core::TypeDescriptor::Category::Event);
        }
    };

    Window() : Linear(false) {}

    static void describe(KindBuilder<Window>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

  protected:
    [[nodiscard]] bool isFloating() const noexcept override {
        return true;
    }

    void completeProperties(const PropertyReader& reader) override;
    [[nodiscard]] math::Insets getPadding(Context& context) const override;
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void arrangeContent(LayoutContext& layout, const math::Rect2D&) override;
    void render(Context& context, const math::Rect2D&) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;
    [[nodiscard]] bool playsOwnPaint() const noexcept override {
        return true;
    }

  private:
    // A window floats above the interface, so its shadow is larger and darker than the shadow of a card.
    static constexpr float kShadowLift = 1.5F;

    [[nodiscard]] math::Vec2 getSize(LayoutContext& layout);

    // Places the window inside the safe area and returns the frame it draws in, and lays its children out in the content of a frame that draws moved by a translation.
    [[nodiscard]] math::Rect2D place(LayoutContext& layout);
    [[nodiscard]] static math::Rect2D getContent(Context& context, const math::Rect2D& frame);
    [[nodiscard]] math::Rect2D getCloseArea(Context& context, const math::Rect2D& bar) const;
    [[nodiscard]] math::Rect2D getGrip(Context& context, const math::Rect2D& bar) const;
    void drawTitle(Context& context, const math::Rect2D& bar);
    void paintTitle(Painter& painter, Context& context, const math::Rect2D& bar) const;
    void close(Context& context);

    TextValue title;
    bool open = true;
    bool closable = false;
    bool movable = true;
    std::optional<float> requestedX;
    std::optional<float> requestedY;

    // Where the window lies in UI units and in design units, the point that a drag moves it to while it lasts, and the point that puts it in the middle of the safe area it was centered in.
    math::Vec2 position;
    std::optional<math::Vec2> designPosition;
    std::optional<math::Vec2> dragged;
    math::Vec2 centered;
    std::optional<math::Rect2D> centeredIn;

    // The place of the window among the other windows, which grows each time it comes to the front, and whether it held the focus in the last frame.
    std::uint64_t rank = 0;
    bool focusedBefore = false;

    // The translation of the context when the window last drew, which moves its children from their layout to the screen.
    math::Vec2 drawnShift;

    // How far the window lies from the pointer that drags it by its title bar, so the window keeps its place under the pointer.
    math::Vec2 grabbed;

    // The state of the pointer over the close button when the window last drew, which its highlight paints.
    InteractionState closeState;

    // Whether a forced pass of the layout reached the window since it last laid its children out, which it does while it renders.
    bool forcedLayout = false;
};

} // namespace haylen::ui
