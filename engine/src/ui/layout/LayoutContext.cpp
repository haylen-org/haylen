#include "haylen/ui/layout/LayoutContext.hpp"

#include <cmath>

#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"

namespace haylen::ui {

LayoutContext::LayoutContext(Context& ui, bool forcedPass) noexcept : context(ui), stats(ui.getLayoutStats()), density(ui.getBackend().getDensity()), revision(ui.getLayoutRevision()), forced(forcedPass) {}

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

math::Rect2D LayoutContext::roundEdges(const math::Rect2D& rect) const noexcept {
    const float left = roundX(rect.x);
    const float top = roundY(rect.y);
    const float right = roundX(rect.x + rect.width);
    const float bottom = roundY(rect.y + rect.height);
    return {left, top, right - left, bottom - top};
}

} // namespace haylen::ui
