#include "ui/components/containers/Splitter.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <ranges>
#include <utility>

#include <imgui.h>

#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void Splitter::describe(KindBuilder<Splitter>& builder) {
    builder.name("Splitter").parts({"handle"}).event<Resized>();
    builder.property<&Splitter::ratio>("ratio", {.invalidation = Invalidation::kLayout, .minimum = kMinRatio, .maximum = kMaxRatio, .flags = {.animate = true, .inspect = true}, .player = true});
    builder.property<&Splitter::vertical>("vertical", {.invalidation = Invalidation::kLayout, .flags = {.inspect = true}});
}

// Side by side, the children measure at the shares of the width they draw at, which the splitter takes whole, or at their natural widths in an unbounded width such as the one of a horizontal scroll. Stacked, both take the whole width and their heights add up.
math::Vec2 Splitter::measureContent(LayoutContext& layout, const Constraints& constraints) {
    auto visible = getLayoutChildren();
    auto second = std::ranges::next(visible.begin(), 1, visible.end());
    const float availableWidth = constraints.getAvailableWidth();
    const float gutter = layout.getContext().getMetric(Theme::Metric::SplitterSize);
    const bool shared = !vertical && availableWidth < Constraints::kUnbounded;
    const float first = shared ? std::floor(std::max(0.0F, availableWidth - gutter) * ratio) : availableWidth;
    const float rest = shared ? std::max(0.0F, availableWidth - gutter - first) : availableWidth;
    const math::Vec2 before = visible.empty() ? math::Vec2{} : visible.front()->measure(layout, Constraints::forWidth(first));
    const math::Vec2 after = second != visible.end() ? (*second)->measure(layout, Constraints::forWidth(rest)) : math::Vec2{};

    if (vertical) {
        return {std::max(before.x, after.x), before.y + gutter + after.y};
    }

    return {shared ? availableWidth : before.x + gutter + after.x, std::max(before.y, after.y)};
}

float Splitter::getFirstLength(Context& context, const math::Rect& bounds) const {
    const float span = vertical ? bounds.height : bounds.width;
    return std::floor((span - context.getMetric(Theme::Metric::SplitterSize)) * ratio);
}

math::Rect Splitter::getDivider(Context& context, const math::Rect& bounds, float first) const {
    const float gutter = context.getMetric(Theme::Metric::SplitterSize);
    return vertical ? math::Rect{bounds.x, bounds.y + first, bounds.width, gutter} : context.mirror({bounds.x + first, bounds.y, gutter, bounds.height}, bounds);
}

// The first child takes its share before the handle and the second child the rest after it.
void Splitter::arrangeContent(LayoutContext& layout, const math::Rect& bounds) {
    Context& context = layout.getContext();
    const float gutter = context.getMetric(Theme::Metric::SplitterSize);
    const float first = getFirstLength(context, bounds);
    const math::Rect divider = getDivider(context, bounds, first);
    auto visible = getLayoutChildren();
    const auto second = std::ranges::next(visible.begin(), 1, visible.end());
    const math::Rect before = vertical ? math::Rect{bounds.x, bounds.y, bounds.width, first} : context.mirror({bounds.x, bounds.y, first, bounds.height}, bounds);
    const math::Rect after = vertical ? math::Rect::fromMinMax({bounds.x, divider.getBottom()}, bounds.getMax()) : context.mirror(math::Rect::fromMinMax({bounds.x + first + gutter, bounds.y}, bounds.getMax()), bounds);

    if (!visible.empty()) {
        visible.front()->arrange(layout, before);
    }

    if (second != visible.end()) {
        (*second)->arrange(layout, after);
    }
}

// The handle draws where the layout placed the children, and a move of the handle places them again in the next frame.
void Splitter::render(Context& context, const math::Rect& bounds) {
    const float span = vertical ? bounds.height : bounds.width;
    const float gutter = context.getMetric(Theme::Metric::SplitterSize);
    const math::Rect divider = getDivider(context, bounds, getFirstLength(context, bounds));
    const float previous = ratio;

    const Widgets::Interaction state = Widgets::drag(context, divider, 0.0F, "##handle");
    if (state.isHovered() || state.isPressed()) {
        ImGui::SetMouseCursor(vertical ? ImGuiMouseCursor_ResizeNS : ImGuiMouseCursor_ResizeEW);
    }

    const std::optional<PointerState::Press>& press = getPointerState().getPress();
    if (state.isPressed() && press) {
        const math::Vec2 mouse = press->position;
        const float offset = vertical ? mouse.y - bounds.y : (context.isRightToLeft() ? bounds.getRight() - mouse.x : mouse.x - bounds.x);
        ratio = std::clamp((offset - gutter * 0.5F) / std::max(1.0F, span - gutter), kMinRatio, kMaxRatio);
        dragging = true;
    } else if (std::exchange(dragging, false)) {
        context.emit(*this, Resized{.ratio = ratio});
    }

    if (const std::optional<FocusDirection> direction = takeFocusDirection(context)) {
        const bool backward = direction == FocusDirection::Up || (direction != FocusDirection::Down && Widgets::getStep(context, *direction) < 0);
        ratio = std::clamp(ratio + (backward ? -kFocusStep : kFocusStep), kMinRatio, kMaxRatio);
        context.emit(*this, Resized{.ratio = ratio});
    }

    if (ratio != previous) {
        invalidateLayout();
    }

    drawChildren(context);
}

// The line of the handle lights while the person drags it, so it paints as the highlight of the node.
void Splitter::paintHighlight(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect& bounds = paintContext.getContent();
    const math::Rect divider = getDivider(context, bounds, getFirstLength(context, bounds));
    const float thickness = context.getMetric(Theme::Metric::BorderWidth);
    const math::Vec2 start = divider.getCenter() - math::Vec2{thickness * 0.5F, thickness * 0.5F};
    const math::Color color = context.getColor(getInteraction().has(InteractionState::State::Pressed) ? Theme::Color::Accent : Theme::Color::BorderStrong);
    Widgets::line(painter, vertical ? math::Vec2{divider.x, start.y} : math::Vec2{start.x, divider.y}, vertical ? math::Vec2{divider.getRight(), start.y} : math::Vec2{start.x, divider.getBottom()}, thickness, color);
}

} // namespace haylen::ui
