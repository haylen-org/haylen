#include "haylen/text/Gradient.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "math/ColorCheck.hpp"

namespace haylen::text {

Gradient::Gradient(std::span<const Stop> gradientStops, float gradientAngle) {
    if (gradientStops.empty()) {
        throw std::invalid_argument("A gradient needs at least one color stop.");
    }

    if (gradientStops.size() > kMaxStops) {
        throw std::invalid_argument("A text gradient holds at most 4 color stops.");
    }

    const bool ordered = std::ranges::all_of(gradientStops, [](const Stop& stop) { return stop.offset >= 0.0F && stop.offset <= 1.0F; }) && std::ranges::is_sorted(gradientStops, {}, &Stop::offset);
    if (!ordered) {
        throw std::invalid_argument("The stops of a gradient need offsets from 0 to 1 in increasing order.");
    }

    for (const Stop& stop : gradientStops) {
        math::ColorCheck::check(stop.color, "color", "a stop of a gradient");
    }

    std::ranges::copy(gradientStops, stops.begin());
    count = gradientStops.size();
    setAngle(gradientAngle);
}

Gradient Gradient::fromColors(std::span<const math::Color> colors, float gradientAngle) {
    if (colors.size() > kMaxStops) {
        throw std::invalid_argument("A text gradient holds at most 4 color stops.");
    }

    std::array<Stop, kMaxStops> spread{};
    for (std::size_t index = 0; index < colors.size(); ++index) {
        spread[index] = {.offset = colors.size() > 1 ? static_cast<float>(index) / static_cast<float>(colors.size() - 1) : 0.0F, .color = colors[index]};
    }

    return Gradient(std::span(spread.data(), colors.size()), gradientAngle);
}

Gradient::Line Gradient::getLine(const math::Rect2D& area) const noexcept {
    const math::Vec2 direction{std::cos(angle), std::sin(angle)};
    const float extent = std::fabs(area.width * direction.x) + std::fabs(area.height * direction.y);
    const math::Vec2 slope = extent > 0.0F ? direction / extent : math::Vec2{};
    return {.slope = slope, .base = 0.5F - math::Vec2::dot(area.getCenter(), slope)};
}

void Gradient::setAngle(float value) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument("The angle of a text gradient must be a finite number of radians.");
    }

    angle = value;
}

} // namespace haylen::text
