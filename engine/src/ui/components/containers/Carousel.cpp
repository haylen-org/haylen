#include "ui/components/containers/Carousel.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <ranges>
#include <utility>

#include <imgui_internal.h>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void Carousel::describe(KindBuilder<Carousel>& builder) {
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    builder.name("Carousel").parts({"page", "arrow", "indicator"}).event<Changed>();
    builder.property<&Carousel::page>("page", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility, .minimum = 1, .maximum = kMaxPage, .flags = inspected, .player = true});
    builder.property<&Carousel::loop>("loop", {.flags = inspected});
    builder.property<&Carousel::indicators>("indicators", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.property<&Carousel::arrows>("arrows", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.property<&Carousel::interval>("interval", {.minimum = 0.0, .maximum = kMaxInterval, .unit = "seconds", .flags = inspected});
}

float Carousel::getIndicatorHeight(Context& context) const {
    return indicators ? context.getMetric(Theme::Metric::PageIndicatorSize) * 3.0F : 0.0F;
}

// The pages lie above the row of the dots.
math::Rect Carousel::getPageArea(Context& context, const math::Rect& bounds) const {
    return {bounds.x, bounds.y, bounds.width, std::max(0.0F, bounds.height - getIndicatorHeight(context))};
}

// A carousel fills the width it gets, and an unbounded width, such as the one of a horizontal scroll, gets the width of its widest page.
math::Vec2 Carousel::measureContent(LayoutContext& layout, const Constraints& constraints) {
    const float availableWidth = constraints.getAvailableWidth();
    math::Vec2 size;
    for (Component* child : getLayoutChildren()) {
        size = math::Vec2::max(size, child->measure(layout, Constraints::forWidth(availableWidth)));
    }

    return {availableWidth < Constraints::kUnbounded ? availableWidth : size.x, size.y + getIndicatorHeight(layout.getContext())};
}

// Every page lies over the whole area of the pages, and the carousel slides the pages sideways only as it draws them.
void Carousel::arrangeContent(LayoutContext& layout, const math::Rect& bounds) {
    const math::Rect area = getPageArea(layout.getContext(), bounds);
    for (Component* child : getLayoutChildren()) {
        child->arrange(layout, area);
    }
}

void Carousel::render(Context& context, const math::Rect& bounds) {
    const auto count = static_cast<std::size_t>(std::ranges::distance(getLayoutChildren()));
    if (count == 0) {
        return;
    }

    page = std::clamp(page, 1, static_cast<int>(count));
    const math::Rect area = getPageArea(context, bounds);

    // The arrows come before the pages, so they win the pointer over the content under them, and they paint on a layer above the pages.
    ImDrawList& list = *ImGui::GetWindowDrawList();
    layers.Split(&list, 2);
    layers.SetCurrentChannel(&list, 1);
    int target = page;
    if (arrows) {
        target += drawArrows(context, area, count);
    }

    layers.SetCurrentChannel(&list, 0);

    const float goal = static_cast<float>(page - 1);
    const float duration = context.getMetric(Theme::Metric::TransitionDuration);
    shown += (goal - shown) * (duration > 0.0F ? std::min(1.0F, context.getDeltaSeconds() * kSlideRate / duration) : 1.0F);
    if (std::fabs(goal - shown) < 0.001F) {
        shown = goal;
    }

    if (shown != goal) {
        context.requestFrame();
    }

    drawPages(context, area);
    layers.Merge(&list);

    // A drag over the pages follows the finger, and a release past a fifth of the width turns the page.
    ImGuiButtonFlags swiping = ImGuiButtonFlags_None;
    if (indicators) {
        swiping |= ImGuiButtonFlags_NoNavFocus;
    }

    const Widgets::Interaction swipe = Widgets::interact(context, area, 0.0F, "##swipe", swiping);

    if (!indicators && takeFocusRequest()) {
        Widgets::focusItem(context);
    }

    if (swipe.isPressed()) {
        context.keepDrag(ImGui::GetItemID());
        dragged += ImGui::GetIO().MouseDelta.x;
        waited = 0.0F;
    } else if (dragged != 0.0F) {
        if (std::fabs(dragged) > area.width * kSwipeShare) {
            target = page + ((dragged < 0.0F) != context.isRightToLeft() ? 1 : -1);
        }

        shown -= (context.isRightToLeft() ? -dragged : dragged) / std::max(1.0F, area.width);
        dragged = 0.0F;
    }

    if (indicators) {
        if (const int picked = drawIndicators(context, {bounds.x, area.getBottom(), bounds.width, getIndicatorHeight(context)}, count); picked > 0) {
            target = picked;
        }
    }

    if (const std::optional<FocusDirection> direction = takeFocusDirection(context)) {
        target = page + Widgets::getStep(context, *direction);
    }

    // A carousel that turns by itself counts the time of the frames, which keep coming while it waits.
    if (interval > 0.0F && !swipe.isPressed() && target == page) {
        context.requestFrame();
        waited += context.getDeltaSeconds();
        if (waited >= interval) {
            const bool looped = std::exchange(loop, true);
            turn(context, page + 1, count);
            loop = looped;
            return;
        }
    }

    turn(context, target, count);
}

// Pages other than the current one draw while they slide in or out, and their controls stay out of navigation.
void Carousel::drawPages(Context& context, const math::Rect& area) {
    // The pages run from the right in a right-to-left UI, where a drag to the right moves forward.
    const float position = shown - (context.isRightToLeft() ? -dragged : dragged) / std::max(1.0F, area.width);
    const LayoutContext layout(context);
    context.pushClip(area);
    std::size_t index = 0;
    for (Component* shownPage : getLayoutChildren()) {
        const float offset = static_cast<float>(index) - position;
        ++index;

        if (std::fabs(offset) >= 1.0F) {
            continue;
        }

        // A page that slides out leaves navigation, and so does every page of a carousel whose controls are already left out, such as one in a leaving view.
        const bool current = static_cast<int>(index) == page;
        const bool outside = context.getFocus().areTargetsSuspended();
        context.getFocus().suspendTargets(outside || !current);
        // A page slides from the place the layout gave it by whole pixels of the screen.
        const math::Rect placed = context.mirror({area.x + offset * area.width, area.y, area.width, area.height}, area);
        context.pushTranslation({layout.roundX(placed.x - area.x), 0.0F});
        shownPage->draw(context);
        context.popTranslation();
        context.getFocus().suspendTargets(outside);
    }

    Context::popClip();
}

// The arrows are round buttons of the theme, raised and bordered like the other buttons, and lit and pressed the way they are.
int Carousel::drawArrows(Context& context, const math::Rect& area, std::size_t count) {
    const float radius = context.getMetric(Theme::Metric::ControlHeight) * 0.4F;
    const float margin = context.getMetric(Theme::Metric::ItemSpacing);
    int moved = 0;
    for (const int direction : {-1, 1}) {
        const int next = page + direction;
        if (!loop && (next < 1 || next > static_cast<int>(count))) {
            continue;
        }

        const float x = direction < 0 ? area.x + margin + radius : area.getRight() - margin - radius;
        const math::Rect button = context.mirror({x - radius, area.getCenter().y - radius, radius * 2.0F, radius * 2.0F}, area);
        ImGui::PushID(direction);
        const Widgets::Interaction state = Widgets::interact(context, button, radius, "##arrow", ImGuiButtonFlags_NoNavFocus);
        ImGui::PopID();
        const math::Color raised = context.getColor(Theme::Color::Raised);
        math::Color fill = raised;
        if (state.isPressed()) {
            fill = Widgets::mix(raised, context.getColor(Theme::Color::Pressed));
        } else if (state.isHovered()) {
            fill = Widgets::mix(raised, context.getColor(Theme::Color::Hover));
        }

        Surfaces::draw(context, Theme::Surface::Button, button, fill, context.getColor(Theme::Color::Border), radius);
        Widgets::arrow(context, button.getCenter(), radius * 0.7F, Widgets::mirror(context, direction < 0 ? ImGuiDir_Left : ImGuiDir_Right), context.getColor(Theme::Color::Text));

        if (state.clicked) {
            moved = direction;
        }
    }

    return moved;
}

int Carousel::drawIndicators(Context& context, const math::Rect& row, std::size_t count) {
    const float size = context.getMetric(Theme::Metric::PageIndicatorSize);
    const float width = size * (static_cast<float>(count) * 2.0F - 1.0F);
    const math::Rect dots{std::floor(row.getCenter().x - width * 0.5F), std::floor(row.getCenter().y - size * 0.5F), width, size};
    int picked = 0;
    for (std::size_t index = 0; index < count; ++index) {
        const math::Rect dot = context.mirror({dots.x + size * 2.0F * static_cast<float>(index), dots.y, size, size}, dots);
        ImGui::PushID(static_cast<int>(index));
        const Widgets::Interaction state = Widgets::interact(context, dot.expanded(size * 0.5F), size, "##dot", ImGuiButtonFlags_NoNavFocus);
        ImGui::PopID();
        const bool current = static_cast<int>(index) + 1 == page;
        const Theme::Color otherPage = state.isHovered() ? Theme::Color::TextMuted : Theme::Color::BorderStrong;
        Surfaces::fill(context, dot, context.getColor(current ? Theme::Color::Accent : otherPage), size * 0.5F);

        if (state.clicked) {
            picked = static_cast<int>(index) + 1;
        }
    }

    // The dots take the focus together, and left and right turn the pages from there.
    (void)Widgets::interact(context, dots.expanded(size), size, "##pages");

    if (takeFocusRequest()) {
        Widgets::focusItem(context);
    }

    return picked;
}

void Carousel::turn(Context& context, int target, std::size_t count) {
    const auto pages = static_cast<int>(count);
    const int next = loop ? ((target - 1) % pages + pages) % pages + 1 : std::clamp(target, 1, pages);
    if (next == page) {
        return;
    }

    page = next;
    waited = 0.0F;
    context.emit(*this, Changed{.page = page});
}

} // namespace haylen::ui
