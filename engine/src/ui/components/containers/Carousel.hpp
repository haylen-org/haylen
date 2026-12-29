#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/EngineTexts.hpp"
#include "haylen/ui/InteractionState.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

// Pages shown one at a time that slide sideways, one child per page, such as a tutorial or a level picker. A swipe or drag, the arrows and the page dots change the page, and so do left and right on the dots while they have the focus.
class Carousel final : public Component {
  public:
    // The page that the carousel turned to, counted from 1.
    struct Changed {
        static constexpr std::string_view kName = "change";

        int page = 1;

        static void describe(core::TypeBuilder<Changed>& type) {
            type.name("CarouselChanged").category(core::TypeDescriptor::Category::Event).field<&Changed::page>("page");
        }
    };

    static void describe(KindBuilder<Carousel>& builder);

    [[nodiscard]] std::size_t getChildLimit() const noexcept override {
        return kUnlimitedChildren;
    }
    [[nodiscard]] bool usesFocusDirection(FocusDirection direction) const noexcept override {
        return direction == FocusDirection::Left || direction == FocusDirection::Right;
    }

    // A finger that travels along the pages turns them, also from the content of a page, while a carousel of one page lets the finger go on to the areas around it.
    [[nodiscard]] GestureInterest getGestureInterest(const PointerEvent& down) const override;

  protected:
    [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
    }

    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) override;
    void render(Context& context, const math::Rect2D& bounds) override;

    // The arrows and the page dots paint over the pages as the highlight of the node, so a page that slides records nothing and a hovered arrow records no page.
    void paint(PaintContext& paintContext, Painter& painter) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;

  private:
    // How much of the way to the page a slide covers per transition duration of the theme.
    static constexpr float kSlideRate = 1.5F;
    static constexpr float kSwipeShare = 0.2F;

    // A flick turns the page from this speed on, in points of the screen per second, once it travelled this far, in points, whatever share of the width that is.
    static constexpr float kFlickSpeed = 400.0F;
    static constexpr float kFlickDistance = 25.0F;
    static constexpr int kMaxPage = 1 << 20;
    static constexpr double kMaxInterval = 3600.0;

    [[nodiscard]] float getIndicatorHeight(Context& context) const;
    [[nodiscard]] math::Rect2D getPageArea(Context& context, const math::Rect2D& bounds) const;
    [[nodiscard]] std::size_t countPages() const;
    [[nodiscard]] bool hasArrow(int direction, std::size_t count) const noexcept;
    [[nodiscard]] math::Rect2D getArrow(Context& context, const math::Rect2D& area, int direction) const;
    [[nodiscard]] math::Rect2D getDots(Context& context, const math::Rect2D& bounds, std::size_t count) const;
    [[nodiscard]] math::Rect2D getDot(Context& context, const math::Rect2D& dots, std::size_t index) const;
    void drawPages(Context& context, const math::Rect2D& area);

    // The pages that a drag which just ended turns by, forward when positive: the way of a flick, or of a drag past a share of the width.
    [[nodiscard]] int getSwipedPages(Context& context, float width) const;

    // A page that the app sets on a carousel that loops slides in the shorter way around, so the first page follows the last one.
    void followPage(std::size_t count);
    [[nodiscard]] int interactArrows(Context& context, const math::Rect2D& area, std::size_t count);
    [[nodiscard]] int interactIndicators(Context& context, const math::Rect2D& bounds, std::size_t count);
    void turn(Context& context, int target, std::size_t count);

    // Reads the focus target of the carousel to screen readers as a slider over its pages, which tells the page that shows and how many there are and turns the pages.
    void addPosition(Context& context, ItemStack::Id target, const math::Rect2D& area, std::size_t count);

    int page = 1;
    bool loop = false;
    bool indicators = true;
    bool arrows = true;
    float interval = 0.0F;

    // The place of the pages counted from 0 at the first one, which runs past the ends while a carousel that loops goes around, how far a drag moved them, and the page of the frame before.
    float shown = 0.0F;
    float dragged = 0.0F;
    int followed = 1;

    // The box that the layout gave the pages, on the pixels where they lie, which clips them.
    math::Rect2D pagesBox;

    // How long the carousel waited for its next turn by itself, and the frame and the time of the UI that it last counted.
    float waited = 0.0F;
    std::uint64_t countedFrame = 0;
    double countedTime = 0.0;

    // The states of the back and forward arrows and the dot under the pointer, which the highlight paints.
    std::array<InteractionState, 2> arrowStates{};
    int hoveredDot = -1;

    // The position that screen readers read, which keeps its translation until the page or the count of pages changes.
    TextValue positionText = EngineTexts::toValue(EngineTexts::Id::PagePosition);
    int describedPage = 0;
    std::size_t describedCount = 0;
};

} // namespace haylen::ui
