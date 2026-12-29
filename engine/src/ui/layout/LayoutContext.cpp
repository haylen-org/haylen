#include "haylen/ui/layout/LayoutContext.hpp"

#include <algorithm>
#include <cmath>

#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"

namespace haylen::ui {

LayoutContext::LayoutContext(Context& ui, Pass kind) noexcept : context(ui), stats(ui.getLayoutStats()), density(ui.getBackend().getDensity()), revision(ui.getLayoutRevision()), pass(kind) {}

// A grid without pixels, such as that of a headless frame before it has a screen, leaves the value as it is, as does a length too long for the grid. A value in the middle between two pixels rounds up wherever it lies, and a value within the slack under the middle counts as lying on it, so two edges a whole number of pixels apart always stay that number of pixels apart and a node keeps every pixel of the size it measured.
float LayoutContext::roundTo(float value, float pixels) noexcept {
    const float scaled = value * pixels;
    if (!(pixels > 0.0F) || !std::isfinite(scaled)) {
        return value;
    }

    return std::floor(scaled + 0.5F + kPixelSlack) / pixels;
}

float LayoutContext::ceilTo(float value, float pixels) noexcept {
    const float scaled = value * pixels;
    if (!(pixels > 0.0F) || !std::isfinite(scaled)) {
        return value;
    }

    return std::ceil(scaled) / pixels;
}

// A value within the slack under a whole pixel reaches it, and a length too long to hold a fraction of a pixel stays as it is.
float LayoutContext::floorTo(float value, float pixels) noexcept {
    const float scaled = value * pixels;
    if (!(pixels > 0.0F) || !(std::fabs(scaled) < kLongestFraction)) {
        return value;
    }

    return std::floor(scaled + kPixelSlack) / pixels;
}

// The sliver is twice the slack, so the place lies outside the slack under the middle and rounds down.
float LayoutContext::center(float start, float span, float size, float pixels) noexcept {
    const float place = start + (span - size) * 0.5F;
    const float scaled = place * pixels;
    if (span == size || !(pixels > 0.0F) || !(std::fabs(scaled) < kLongestFraction)) {
        return place;
    }

    const float past = scaled - std::floor(scaled);
    return std::fabs(past - 0.5F) <= kPixelSlack ? (scaled - kPixelSlack * 2.0F) / pixels : place;
}

float LayoutContext::alignTo(Alignment alignment, float start, float span, float size, float pixels) noexcept {
    return roundTo(alignment == Alignment::Center ? center(start, span, size, pixels) : Component::align(alignment, start, span, size), pixels);
}

float LayoutContext::alignX(Alignment alignment, float start, float span, float size) const noexcept {
    return alignment == Alignment::Center ? center(start, span, size, density.x) : context.alignHorizontally(alignment, start, span, size);
}

float LayoutContext::alignY(Alignment alignment, float start, float span, float size) const noexcept {
    return alignment == Alignment::Center ? center(start, span, size, density.y) : Component::align(alignment, start, span, size);
}

float LayoutContext::roundX(float value) const noexcept {
    return roundTo(value, density.x);
}

float LayoutContext::roundY(float value) const noexcept {
    return roundTo(value, density.y);
}

float LayoutContext::ceilX(float value) const noexcept {
    return ceilTo(value, density.x);
}

float LayoutContext::ceilY(float value) const noexcept {
    return ceilTo(value, density.y);
}

float LayoutContext::floorX(float value) const noexcept {
    return floorTo(value, density.x);
}

float LayoutContext::getDrawnWidth(float content, float padding) const noexcept {
    return std::max(0.0F, floorX(content + padding) - padding);
}

math::Rect2D LayoutContext::roundEdges(const math::Rect2D& rect) const noexcept {
    const float left = roundX(rect.x);
    const float top = roundY(rect.y);
    const float right = roundX(rect.x + rect.width);
    const float bottom = roundY(rect.y + rect.height);
    return {left, top, right - left, bottom - top};
}

} // namespace haylen::ui
