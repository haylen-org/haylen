#include "ui/ScrollFade.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"

namespace haylen::ui {

// Each edge fades as strongly as the share of the length of the fade that the content continues past it.
std::optional<graphics2d::Renderer2D::Fade> ScrollFade::getEdges(Context& context, const math::Rect& box, bool horizontal, double before, double after) {
    const float length = std::min(context.getMetric(Theme::Metric::ScrollFade), (horizontal ? box.width : box.height) * 0.5F);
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

// The fade goes around the child windows of the content, so it lies where the transforms of every node around it move the area on the screen.
bool ScrollFade::begin(Context& context, const math::Rect& box, bool horizontal, double before, double after) {
    std::optional<graphics2d::Renderer2D::Fade> edges = getEdges(context, box, horizontal, before, after);
    if (!edges) {
        return false;
    }

    const Context::Reshape shape = context.getReshape();
    edges->length *= std::fabs(horizontal ? shape.scale.x : shape.scale.y);
    context.getBackend().pushFade({.area = shape.apply(box), .edges = *edges});
    return true;
}

void ScrollFade::end(Context& context) {
    context.getBackend().popFade();
}

} // namespace haylen::ui
