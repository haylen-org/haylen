#include "ui/components/containers/Carousel.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <ranges>
#include <utility>

#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void Carousel::describe(KindBuilder<Carousel>& builder) {
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    builder.name("Carousel").parts({"page", "arrow", "indicator"}).event<Changed>();
    builder.property<&Carousel::page>("page", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility, .min = 1, .max = kMaxPage, .flags = inspected, .player = true});
    builder.property<&Carousel::loop>("loop", {.flags = inspected});
    builder.property<&Carousel::indicators>("indicators", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.property<&Carousel::arrows>("arrows", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.property<&Carousel::interval>("interval", {.min = 0.0, .max = kMaxInterval, .unit = "seconds", .flags = inspected});
}

float Carousel::getIndicatorHeight(Context& context) const {
    return indicators ? context.getMetric(Theme::Metric::PageIndicatorSize) * 3.0F : 0.0F;
}

// The pages lie above the row of the dots.
math::Rect2D Carousel::getPageArea(Context& context, const math::Rect2D& bounds) const {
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
void Carousel::arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) {
    const math::Rect2D area = getPageArea(layout.getContext(), bounds);
    for (Component* child : getLayoutChildren()) {
        child->arrange(layout, area);
    }

    pagesBox = layout.roundEdges(area);
}

GestureInterest Carousel::getGestureInterest(const PointerEvent&) const {
    return {.tap = true, .scrollsHorizontally = countPages() > 1};
}

void Carousel::render(Context& context, const math::Rect2D& bounds) {
    const std::size_t count = countPages();
    if (count == 0) {
        return;
    }

    if (const int kept = std::clamp(page, 1, static_cast<int>(count)); kept != page) {
        page = kept;
        invalidateHighlight();
    }

    followPage(count);
    const math::Rect2D area = getPageArea(context, bounds);

    // The swipe takes the area of the pages under their content, the arrows and the dots, which win the pointer over it. The pages follow the mouse that drags them, and a finger once it travelled past the slop along them, from there on, wherever it went down, and a flick or a release past a fifth of the width turns the page.
    const bool swipeNavigable = !indicators;

    const Widgets::Interaction swipe = Widgets::interact(context, area, 0.0F, "##swipe", swipeNavigable);

    if (!indicators && takeFocusRequest()) {
        Widgets::focusItem(context, swipe.id, swipe.bounds);
    }

    if (!indicators) {
        addPosition(context, swipe.id, area, count);
    }

    int target = page;
    const std::optional<PointerState::Press>& press = getPointerState().getPress();
    const bool scrolls = press && press->won == GestureArena::Gesture::ScrollHorizontal;
    const bool sliding = press && press->isHeld() && (press->part == swipe.id || scrolls);
    if (sliding) {
        const float grabbed = press->fingerLike ? 0.0F : press->position.x - press->start.x;
        dragged = scrolls ? press->getDragTravel().x : grabbed;
        waited = 0.0F;
    } else if (dragged != 0.0F) {
        const bool cancelled = press && press->cancelled;
        if (!cancelled) {
            target = page + getSwipedPages(context, area.width);
        }

        shown -= (context.isRightToLeft() ? -dragged : dragged) / std::max(1.0F, area.width);
        dragged = 0.0F;
    }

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

    // The arrows come after the pages, so they win the pointer over the content under them.
    if (arrows) {
        target += interactArrows(context, area, count);
    }

    if (indicators) {
        if (const int picked = interactIndicators(context, bounds, count); picked > 0) {
            target = picked;
        }
    }

    if (const std::optional<FocusDirection> direction = takeFocusDirection(context)) {
        target = page + Widgets::getStep(context, *direction);
    }

    // A carousel that turns by itself counts the time since the frame before, which an app that redraws on change skips until the turn, and counts nothing for the time it was off screen.
    if (interval > 0.0F && !sliding && target == page) {
        const double now = context.getTime();
        const bool counting = countedFrame != 0 && countedFrame + 1 == context.getFrame();
        waited += counting ? static_cast<float>(now - countedTime) : 0.0F;
        countedFrame = context.getFrame();
        countedTime = now;
        if (waited >= interval) {
            const bool looped = std::exchange(loop, true);
            turn(context, page + 1, count);
            loop = looped;
            return;
        }

        context.requestFrameAfter(interval - waited);
    }

    turn(context, target, count);
}

// A flick back the way the drag came leaves the page where it is, as the pagers of phones do.
int Carousel::getSwipedPages(Context& context, float width) const {
    const float points = context.getBackend().getPointsPerUnit();
    const std::optional<PointerState::Press>& press = getPointerState().getPress();
    const math::Vec2 velocity = press && press->flick ? *press->flick : context.getBackend().getPointer().getVelocity();
    const float speed = velocity.x * points;
    const bool flicked = std::fabs(speed) >= kFlickSpeed && std::fabs(dragged) * points > kFlickDistance;
    if (flicked && (speed < 0.0F) != (dragged < 0.0F)) {
        return 0;
    }

    if (!flicked && std::fabs(dragged) <= width * kSwipeShare) {
        return 0;
    }

    return (dragged < 0.0F) != context.isRightToLeft() ? 1 : -1;
}

void Carousel::followPage(std::size_t count) {
    if (std::exchange(followed, page) == page || !loop) {
        return;
    }

    const float around = static_cast<float>(count);
    const float way = static_cast<float>(page - 1) - shown;
    if (way <= around * -0.5F) {
        shown -= around;
    } else if (way > around * 0.5F) {
        shown += around;
    }
}

// Pages other than the current one draw while they slide in or out, and their controls stay out of navigation.
void Carousel::drawPages(Context& context, const math::Rect2D& area) {
    // The pages run from the right in a right-to-left UI, where a drag to the right moves forward.
    const float position = shown - (context.isRightToLeft() ? -dragged : dragged) / std::max(1.0F, area.width);
    const LayoutContext layout(context);
    const auto around = static_cast<float>(countPages());

    // The first page lies after the last one in a carousel that loops, and in one that turns by itself while nobody drags it.
    const bool ring = around > 1.0F && (loop || (interval > 0.0F && dragged == 0.0F));
    context.pushClip(pagesBox.translated(getBounds().getMin() - getLayoutBounds().getMin()));
    std::size_t index = 0;
    for (Component* shownPage : getLayoutChildren()) {
        const float along = static_cast<float>(index) - position;
        const float offset = ring ? along - around * std::round(along / around) : along;
        ++index;

        if (std::fabs(offset) >= 1.0F) {
            continue;
        }

        // A page that slides out leaves navigation, and so does every page of a carousel whose controls are already left out, such as one in a leaving view.
        const bool current = static_cast<int>(index) == page;
        const bool outside = context.getFocus().areTargetsSuspended();
        context.getFocus().suspendTargets(outside || !current);
        // A page slides from the place the layout gave it by whole pixels of the screen.
        const math::Rect2D placed = context.mirror({area.x + offset * area.width, area.y, area.width, area.height}, area);
        context.pushTranslation({layout.roundX(placed.x - area.x), 0.0F});
        shownPage->draw(context);
        context.popTranslation();
        context.getFocus().suspendTargets(outside);
    }

    context.popClip();
}

std::size_t Carousel::countPages() const {
    return static_cast<std::size_t>(std::ranges::distance(getLayoutChildren()));
}

bool Carousel::hasArrow(int direction, std::size_t count) const noexcept {
    const int next = page + direction;
    return loop || (next >= 1 && next <= static_cast<int>(count));
}

math::Rect2D Carousel::getArrow(Context& context, const math::Rect2D& area, int direction) const {
    const float radius = context.getMetric(Theme::Metric::ControlHeight) * 0.4F;
    const float margin = context.getMetric(Theme::Metric::ItemSpacing);
    const float x = direction < 0 ? area.x + margin + radius : area.getRight() - margin - radius;
    return context.mirror({x - radius, area.getCenter().y - radius, radius * 2.0F, radius * 2.0F}, area);
}

math::Rect2D Carousel::getDots(Context& context, const math::Rect2D& bounds, std::size_t count) const {
    const math::Rect2D row{bounds.x, getPageArea(context, bounds).getBottom(), bounds.width, getIndicatorHeight(context)};
    const float size = context.getMetric(Theme::Metric::PageIndicatorSize);
    const float width = size * (static_cast<float>(count) * 2.0F - 1.0F);
    const math::Vec2 density = context.getBackend().getDensity();
    return {LayoutContext::alignTo(Alignment::Center, row.x, row.width, width, density.x), LayoutContext::alignTo(Alignment::Center, row.y, row.height, size, density.y), width, size};
}

math::Rect2D Carousel::getDot(Context& context, const math::Rect2D& dots, std::size_t index) const {
    const float size = context.getMetric(Theme::Metric::PageIndicatorSize);
    return context.mirror({dots.x + size * 2.0F * static_cast<float>(index), dots.y, size, size}, dots);
}

int Carousel::interactArrows(Context& context, const math::Rect2D& area, std::size_t count) {
    const float radius = context.getMetric(Theme::Metric::ControlHeight) * 0.4F;
    int moved = 0;
    for (const int direction : {-1, 1}) {
        InteractionState& kept = arrowStates[direction < 0 ? 0U : 1U];
        kept.clear();
        if (!hasArrow(direction, count)) {
            continue;
        }

        context.pushId(direction);
        const Widgets::Interaction state = Widgets::interact(context, getArrow(context, area, direction), radius, "##arrow", false);
        context.popId();
        kept = state.state;

        if (state.clicked) {
            moved = direction;
        }
    }

    return moved;
}

int Carousel::interactIndicators(Context& context, const math::Rect2D& bounds, std::size_t count) {
    const float size = context.getMetric(Theme::Metric::PageIndicatorSize);
    const math::Rect2D dots = getDots(context, bounds, count);
    int picked = 0;
    hoveredDot = -1;

    // The dots take the focus together, and left and right turn the pages from there. Each dot lies above them and takes its own press.
    const Widgets::Interaction pages = Widgets::interact(context, dots.expanded(size), size, "##pages");

    if (takeFocusRequest()) {
        Widgets::focusItem(context, pages.id, pages.bounds);
    }

    addPosition(context, pages.id, pages.bounds, count);

    for (std::size_t index = 0; index < count; ++index) {
        context.pushId(static_cast<int>(index));
        const Widgets::Interaction state = Widgets::interact(context, getDot(context, dots, index).expanded(size * 0.5F), size, "##dot", false);
        context.popId();

        if (state.isHovered()) {
            hoveredDot = static_cast<int>(index);
        }

        if (state.clicked) {
            picked = static_cast<int>(index) + 1;
        }
    }

    return picked;
}

void Carousel::addPosition(Context& context, ItemStack::Id target, const math::Rect2D& area, std::size_t count) {
    if (!context.getAccessibility().isEnabled() || count < 2) {
        return;
    }

    if (page != describedPage || count != describedCount) {
        describedPage = page;
        describedCount = count;
        positionText.arguments = core::Variant::fromMap({{"page", core::Variant::fromInteger(page)}, {"count", core::Variant::fromInteger(static_cast<std::int64_t>(count))}});
        positionText.translation.revision = 0;
    }

    context.getAccessibility().addValuePart(context, target, area, platform::AccessibilityElement::Role::Slider, context.getText(EngineTexts::Id::Page), context.getText(positionText), platform::AccessibilityElement::Increment | platform::AccessibilityElement::Decrement);
}

void Carousel::paint(PaintContext&, Painter& painter) {
    painter.drawChildren();
    painter.drawLayer(PaintLayer::Highlight);
}

// The arrows are round buttons of the theme, raised and bordered like the other buttons, and lit and pressed the way they are.
void Carousel::paintHighlight(PaintContext& paintContext, Painter& painter) {
    const std::size_t count = countPages();
    if (count == 0) {
        return;
    }

    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    const math::Rect2D area = getPageArea(context, bounds);
    const float radius = context.getMetric(Theme::Metric::ControlHeight) * 0.4F;
    for (const int direction : {-1, 1}) {
        if (!arrows || !hasArrow(direction, count)) {
            continue;
        }

        const InteractionState& state = arrowStates[direction < 0 ? 0U : 1U];
        const math::Rect2D button = getArrow(context, area, direction);
        const math::Color raised = context.getColor(Theme::Color::Raised);
        math::Color fill = raised;
        if (state.has(InteractionState::State::Pressed)) {
            fill = Widgets::mix(raised, context.getColor(Theme::Color::Pressed));
        } else if (state.has(InteractionState::State::Hovered)) {
            fill = Widgets::mix(raised, context.getColor(Theme::Color::Hover));
        }

        Surfaces::draw(painter, context, Theme::Surface::Button, button, fill, context.getColor(Theme::Color::Border), radius);
        Widgets::arrow(painter, context, button.getCenter(), radius * 0.7F, Widgets::mirror(context, direction < 0 ? FocusDirection::Left : FocusDirection::Right), context.getColor(Theme::Color::Text));
    }

    if (!indicators) {
        return;
    }

    const float size = context.getMetric(Theme::Metric::PageIndicatorSize);
    const math::Rect2D dots = getDots(context, bounds, count);
    for (std::size_t index = 0; index < count; ++index) {
        const bool current = static_cast<int>(index) + 1 == page;
        const Theme::Color otherPage = static_cast<int>(index) == hoveredDot ? Theme::Color::TextMuted : Theme::Color::BorderStrong;
        Surfaces::fill(painter, getDot(context, dots, index), context.getColor(current ? Theme::Color::Accent : otherPage), size * 0.5F);
    }
}

void Carousel::turn(Context& context, int target, std::size_t count) {
    const auto pages = static_cast<int>(count);
    const int next = loop ? ((target - 1) % pages + pages) % pages + 1 : std::clamp(target, 1, pages);
    if (next == page) {
        return;
    }

    // A turn past an end goes on the same way, from before the first page or after the last one.
    if (target > page && next < page) {
        shown -= static_cast<float>(pages);
    } else if (target < page && next > page) {
        shown += static_cast<float>(pages);
    }

    page = next;
    followed = next;
    waited = 0.0F;
    invalidateHighlight();
    context.emit(*this, Changed{.page = page});
}

} // namespace haylen::ui
