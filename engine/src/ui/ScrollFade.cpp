#include "ui/ScrollFade.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

#include "haylen/ui/Context.hpp"

namespace haylen::ui {

ScrollFade::Rows::Rows(const math::Rect2D& area, bool sideways) noexcept : box(area), horizontal(sideways), start(sideways ? area.getLeft() : area.getTop()), end(sideways ? area.getRight() : area.getBottom()) {}

void ScrollFade::Rows::add(const math::Rect2D& row) noexcept {
    const float from = horizontal ? row.getLeft() : row.getTop();
    const float to = horizontal ? row.getRight() : row.getBottom();
    if (to <= from) {
        return;
    }

    if (from >= start) {
        first = std::min(first, from);
    } else {
        passed = std::max(passed, to);
    }

    if (to <= end) {
        last = std::max(last, to);
    } else {
        next = std::min(next, from);
    }
}

// While the gap comes in, the edge stays at the row before it, and while the next row comes in, the edge moves back by as much as that row shows. Rows side by side leave no gap where one of them crosses the edge.
float ScrollFade::Rows::getShift(float gap, float inside, float length) noexcept {
    if (!std::isfinite(gap) || gap <= 0.0F) {
        return 0.0F;
    }

    const float shift = inside <= gap ? inside : gap * 2.0F - inside;
    return std::clamp(shift, 0.0F, length);
}

math::Rect2D ScrollFade::Rows::getFadedArea(Context& context) const {
    const float length = context.getMetric(Theme::Metric::ScrollFade);
    const float before = getShift(first - passed, first - start, length);
    const float after = getShift(next - last, end - last, length);
    const math::Insets moved = horizontal ? math::Insets{.left = before, .right = after} : math::Insets{.top = before, .bottom = after};
    return box.inset(moved);
}

// The fade of an edge that falls into a gap starts at the row before the gap, so that row is clear of the fade only once the next row came in by half of the fade, and at once where the gaps are short.
float ScrollFade::Rows::getRoom(Context& context) const {
    const float length = getLength(context, box, horizontal);
    float room = length;
    for (const float gap : {first - passed, next - last}) {
        if (std::isfinite(gap)) {
            room = std::max(room, gap + length * 0.5F);
        }
    }

    return std::min(room, length * 2.0F);
}

float ScrollFade::getLength(Context& context, const math::Rect2D& box, bool horizontal) {
    return std::min(context.getMetric(Theme::Metric::ScrollFade), (horizontal ? box.width : box.height) * 0.5F);
}

// Each edge fades as strongly as the share of the length of the fade that the content continues past it.
std::optional<graphics2d::Renderer2D::Fade> ScrollFade::getEdges(Context& context, const math::Rect2D& box, bool horizontal, double before, double after) {
    const float length = getLength(context, box, horizontal);
    if (length <= 0.0F) {
        return std::nullopt;
    }

    const float leading = std::clamp(static_cast<float>(before) / length, 0.0F, 1.0F);
    const float trailing = std::clamp(static_cast<float>(after) / length, 0.0F, 1.0F);
    if (leading <= 0.0F && trailing <= 0.0F) {
        return std::nullopt;
    }

    graphics2d::Renderer2D::Fade edges{.length = length};
    (horizontal ? edges.left : edges.top) = leading;
    (horizontal ? edges.right : edges.bottom) = trailing;
    return edges;
}

// The fade lies where the transforms of every node around the area move it on the screen.
std::optional<Backend::Fade> ScrollFade::place(Context& context, const math::Rect2D& box, bool horizontal, double before, double after) {
    std::optional<graphics2d::Renderer2D::Fade> edges = getEdges(context, box, horizontal, before, after);
    if (!edges) {
        return std::nullopt;
    }

    const Context::Reshape shape = context.getReshape();
    edges->length *= std::fabs(horizontal ? shape.scale.x : shape.scale.y);
    return Backend::Fade{.area = shape.apply(box), .edges = *edges};
}

bool ScrollFade::begin(Context& context, const math::Rect2D& box, bool horizontal, double before, double after) {
    const std::optional<Backend::Fade> fade = place(context, box, horizontal, before, after);
    if (fade) {
        context.getBackend().pushFade(*fade);
    }

    return fade.has_value();
}

void ScrollFade::end(Context& context) {
    context.getBackend().popFade();
}

bool ScrollFade::isSame(const std::optional<graphics2d::Renderer2D::Fade>& first, const std::optional<graphics2d::Renderer2D::Fade>& second) noexcept {
    if (!first || !second) {
        return first.has_value() == second.has_value();
    }

    return first->length == second->length && first->left == second->left && first->top == second->top && first->right == second->right && first->bottom == second->bottom;
}

} // namespace haylen::ui
