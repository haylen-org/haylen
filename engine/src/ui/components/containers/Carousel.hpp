#pragma once

#include <imgui.h>

#include <cstddef>
#include <string_view>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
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

  protected:
    [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
    }

    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void arrangeContent(LayoutContext& layout, const math::Rect& bounds) override;
    void render(Context& context, const math::Rect& bounds) override;

  private:
    // How much of the way to the page a slide covers per transition duration of the theme.
    static constexpr float kSlideRate = 1.5F;
    static constexpr float kSwipeShare = 0.2F;
    static constexpr int kMaxPage = 1 << 20;
    static constexpr double kMaxInterval = 3600.0;

    [[nodiscard]] float getIndicatorHeight(Context& context) const;
    [[nodiscard]] math::Rect getPageArea(Context& context, const math::Rect& bounds) const;
    void drawPages(Context& context, const math::Rect& area);
    [[nodiscard]] int drawArrows(Context& context, const math::Rect& area, std::size_t count);
    [[nodiscard]] int drawIndicators(Context& context, const math::Rect& row, std::size_t count);
    void turn(Context& context, int target, std::size_t count);

    int page = 1;
    bool loop = false;
    bool indicators = true;
    bool arrows = true;
    float interval = 0.0F;
    float shown = 0.0F;
    float waited = 0.0F;
    float dragged = 0.0F;

    // The layers of the arrows and the pages, which keep their storage from frame to frame.
    ImDrawListSplitter layers;
};

} // namespace haylen::ui
