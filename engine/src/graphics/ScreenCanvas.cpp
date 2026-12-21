#include "haylen/graphics/ScreenCanvas.hpp"

#include <algorithm>

namespace haylen::graphics {

void ScreenCanvas::drawProgress(const math::Rect2D& track, float fraction, math::Color trackColor, math::Color fillColor) {
    const float radius = track.height * 0.5F;
    drawPanel({.bounds = track, .radius = radius, .color = trackColor});
    if (!(fraction > 0.0F)) {
        return;
    }

    const float filled = std::max(track.width * std::min(fraction, 1.0F), track.height);
    drawPanel({.bounds = {track.x, track.y, filled, track.height}, .radius = radius, .color = fillColor});
}

} // namespace haylen::graphics
