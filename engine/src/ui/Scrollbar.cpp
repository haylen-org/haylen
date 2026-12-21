#include "haylen/ui/Scrollbar.hpp"

#include <algorithm>
#include <optional>

#include <imgui.h>
#include <imgui_internal.h>

#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

float Scrollbar::getGap(float metric, float pointsPerUnit) noexcept {
    return std::max(metric, kMinimumGap / pointsPerUnit);
}

float Scrollbar::getGap(const Context& context) {
    return getGap(context.getMetric(Theme::Metric::ScrollbarGap), context.getBackend().getPointsPerUnit());
}

float Scrollbar::getPixels(const Context& context, bool horizontal) {
    const math::Vec2 density = context.getBackend().getDensity();
    return horizontal ? density.y : density.x;
}

float Scrollbar::getBarReach(const Context& context, bool horizontal) {
    return LayoutContext::ceilTo(context.getMetric(Theme::Metric::ScrollbarSize) + context.getMetric(Theme::Metric::ScrollbarInset), getPixels(context, horizontal));
}

float Scrollbar::getLane(const Context& context, bool horizontal) {
    return LayoutContext::ceilTo(getGap(context), getPixels(context, horizontal)) + getBarReach(context, horizontal);
}

float Scrollbar::getReserve(const Context& context, float padding, bool horizontal) {
    return std::max(0.0F, getLane(context, horizontal) - padding);
}

math::Rect2D Scrollbar::getContentBox(const Context& context, const math::Rect2D& area, const math::Rect2D& box, bool horizontal) {
    const float lane = getLane(context, horizontal);
    if (horizontal) {
        return math::Rect2D::fromMinMax(box.getMin(), {box.getRight(), std::max(box.y, std::min(box.getBottom(), area.getBottom() - lane))});
    }

    if (context.isRightToLeft()) {
        return math::Rect2D::fromMinMax({std::min(box.getRight(), std::max(box.x, area.x + lane)), box.y}, box.getMax());
    }

    return math::Rect2D::fromMinMax(box.getMin(), {std::max(box.x, std::min(box.getRight(), area.getRight() - lane)), box.getBottom()});
}

std::optional<double> Scrollbar::interact(Context& context, const math::Rect2D& area, bool horizontal, bool reversed, double offset, double maximum, float viewLength, float radius) {
    // The bar runs along the end edge an inset away from it, and its ends keep the inset from the other edges and, where the area rounds its corners, from the curve of each corner.
    const float size = context.getMetric(Theme::Metric::ScrollbarSize);
    const float inset = context.getMetric(Theme::Metric::ScrollbarInset);
    const float lane = getLane(context, horizontal);
    const float reach = getBarReach(context, horizontal);
    const float end = std::max(inset, radius - size * 0.5F);
    const bool atLeft = !horizontal && context.isRightToLeft();
    math::Rect2D hit;
    if (horizontal) {
        track = {area.x + end, area.getBottom() - reach, std::max(0.0F, area.width - end * 2.0F), size};
        hit = {area.x, area.getBottom() - lane, area.width, lane};
    } else {
        track = {atLeft ? area.x + reach - size : area.getRight() - reach, area.y + end, size, std::max(0.0F, area.height - end * 2.0F)};
        hit = {atLeft ? area.x : area.getRight() - lane, area.y, lane, area.height};
    }

    const float trackLength = horizontal ? track.width : track.height;
    const double viewShare = static_cast<double>(trackLength) * viewLength / (maximum + viewLength);
    const auto length = static_cast<float>(std::clamp(viewShare, static_cast<double>(std::min(kMinThumb, trackLength)), static_cast<double>(trackLength)));
    const float travel = trackLength - length;
    const float progress = maximum > 0.0 ? static_cast<float>(std::clamp(offset / maximum, 0.0, 1.0)) : 0.0F;
    const float start = (reversed ? 1.0F - progress : progress) * travel;
    thumb = horizontal ? math::Rect2D{track.x + start, track.y, length, size} : math::Rect2D{track.x, track.y + start, size, length};

    const ItemStack::Id id = context.getId("##scrollbar");
    Component* node = context.getDrawingNode();
    if (!Widgets::isVisible(context, hit) || node == nullptr) {
        hovered = held = grabbing = false;
        return std::nullopt;
    }

    // The lane claims the pointer of a press, so its thumb follows the pointer wherever it moves.
    context.addPointerPart(hit, id, true);
    const PointerState& pointer = node->getPointerState();
    const std::optional<PointerState::Press>& press = pointer.getPress();
    const bool enabled = !context.isDisabled();
    held = enabled && press && press->part == id && press->isHeld();
    hovered = enabled && (pointer.getHoveredPart() == id || (held && press->over == id));
    if (!held) {
        grabbing = false;
        return std::nullopt;
    }

    const float along = horizontal ? press->position.x - track.x : press->position.y - track.y;

    // A press on the thumb grabs it where it was pressed, and a press elsewhere in the lane moves by one view toward the press.
    if (press->began) {
        grabbing = along >= start && along <= start + length;
        grab = along - start;

        if (!grabbing) {
            const bool backward = (along < start) != reversed;
            return std::clamp(offset + (backward ? -viewLength : viewLength), 0.0, maximum);
        }
    }

    if (!grabbing || travel <= 0.0F) {
        return std::nullopt;
    }

    const double ratio = std::clamp(static_cast<double>((along - grab) / travel), 0.0, 1.0);
    return (reversed ? 1.0 - ratio : ratio) * maximum;
}

Scrollbar::Look Scrollbar::getLook(math::Vec2 drawOffset, float alpha) const noexcept {
    return {.track = track.translated(math::Vec2{} - drawOffset), .thumb = thumb.translated(math::Vec2{} - drawOffset), .active = hovered || held, .alpha = alpha};
}

void Scrollbar::paintLook(Painter& painter, Context& context, const Look& look) {
    if (look.alpha <= 0.0F || look.thumb.isEmpty()) {
        return;
    }

    painter.pushOpacity(look.alpha);
    paintThumb(painter, context, look.track, look.thumb, look.active);
    painter.popOpacity();
}

// The thumb runs in a groove as wide as itself with the same round ends, painted by the image of the track surface or by the track color. A hovered or held thumb takes the hover surface, or the normal one when the theme has no hover image.
void Scrollbar::paintThumb(Painter& painter, Context& context, const math::Rect2D& groove, const math::Rect2D& handle, bool active) {
    const float radius = std::min(handle.width, handle.height) * 0.5F;
    if (const Theme::Image* image = context.getSurface(Theme::Surface::ScrollbarTrack)) {
        Surfaces::drawNineSlice(painter, context, *image, groove, context.getColor(Theme::Color::Track));
    } else if (const math::Color color = context.getColor(Theme::Color::ScrollbarTrack); color.a > 0.0F) {
        Surfaces::fill(painter, groove, color, radius);
    }

    const Theme::Surface surface = active && context.getSurface(Theme::Surface::ScrollbarHover) != nullptr ? Theme::Surface::ScrollbarHover : Theme::Surface::Scrollbar;
    Surfaces::draw(painter, context, surface, handle, context.getColor(active ? Theme::Color::ScrollbarHover : Theme::Color::Scrollbar), std::nullopt, radius);
}

} // namespace haylen::ui
