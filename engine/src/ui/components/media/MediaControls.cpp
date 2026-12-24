#include "ui/components/media/MediaControls.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <iterator>

#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/paint/Painter.hpp"

namespace haylen::ui {

Component::CommonProperties MediaControls::makeDefaults() {
    Component::CommonProperties defaults;
    defaults.direction = Component::Direction::LeftToRight;
    return defaults;
}

void MediaControls::paintPlayButton(Painter& painter, const math::Rect2D& button, bool playing, math::Color fill, math::Color icon) {
    painter.drawShape({.kind = graphics2d::Shape2D::Kind::Ellipse, .bounds = button, .color = fill});
    const math::Vec2 center = button.getCenter();
    const float side = button.width;
    if (playing) {
        const float barWidth = side * 0.12F;
        const float barHeight = side * 0.4F;
        painter.drawShape({.bounds = {center.x - barWidth * 1.5F, center.y - barHeight * 0.5F, barWidth, barHeight}, .color = icon});
        painter.drawShape({.bounds = {center.x + barWidth * 0.5F, center.y - barHeight * 0.5F, barWidth, barHeight}, .color = icon});
        return;
    }

    const std::array<math::Vec2, 3> triangle{math::Vec2{center.x - side * 0.14F, center.y - side * 0.2F}, math::Vec2{center.x + side * 0.2F, center.y}, math::Vec2{center.x - side * 0.14F, center.y + side * 0.2F}};
    painter.drawPolygon(triangle, icon);
}

void MediaControls::appendClock(std::string& value, double seconds) {
    const auto whole = static_cast<long long>(std::floor(std::max(0.0, seconds)));
    std::format_to(std::back_inserter(value), "{}:{:02}", whole / 60, whole % 60);
}

void MediaControls::appendProgress(std::string& value, double position, double duration) {
    appendClock(value, position);
    value += " / ";
    appendClock(value, duration);
}

double MediaControls::toShare(const Context& context, const math::Rect2D& track, float x) noexcept {
    const float across = track.width > 0.0F ? std::clamp((x - track.x) / track.width, 0.0F, 1.0F) : 0.0F;
    return context.isRightToLeft() ? 1.0 - static_cast<double>(across) : static_cast<double>(across);
}

float MediaControls::toPoint(const Context& context, const math::Rect2D& track, double share) noexcept {
    const float across = track.width * static_cast<float>(share);
    return context.isRightToLeft() ? track.getRight() - across : track.x + across;
}

} // namespace haylen::ui
