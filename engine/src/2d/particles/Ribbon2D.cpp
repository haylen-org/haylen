#include "haylen/2d/particles/Ribbon2D.hpp"

#include <algorithm>
#include <stdexcept>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/Stroke2D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::particles2d {

math::Color Ribbon2D::colorAt(std::span<const math::Color> colors, std::span<const float> times, float place) noexcept {
    if (colors.empty()) {
        return math::Color::white();
    }

    if (colors.size() == 1) {
        return colors.front();
    }

    const float progress = math::Math::saturate(place);
    if (times.empty()) {
        const float scaled = progress * static_cast<float>(colors.size() - 1);
        const auto index = std::min(static_cast<std::size_t>(scaled), colors.size() - 2);
        return math::Color::lerp(colors[index], colors[index + 1], scaled - static_cast<float>(index));
    }

    const auto after = std::ranges::upper_bound(times, progress);
    if (after == times.begin()) {
        return colors.front();
    }

    const auto index = static_cast<std::size_t>(after - times.begin()) - 1;
    if (index + 1 >= colors.size()) {
        return colors[index];
    }

    const float span = times[index + 1] - times[index];
    return span > 0.0F ? math::Color::lerp(colors[index], colors[index + 1], (progress - times[index]) / span) : colors[index + 1];
}

float Ribbon2D::widthAt(const Style& style, float place) {
    const bool curved = style.widthCurve != nullptr && !style.widthCurve->isLinear();
    return std::max(math::Math::lerp(style.widthStart, style.widthEnd, curved ? style.widthCurve->apply(place) : place), 0.0F);
}

void Ribbon2D::checkTimes(std::span<const float> times, std::size_t colors) {
    if (times.empty()) {
        return;
    }

    const bool inside = std::ranges::all_of(times, [](float value) { return value >= 0.0F && value <= 1.0F; });
    if (times.size() != colors || !inside || !std::ranges::is_sorted(times)) {
        throw std::invalid_argument("Particle color times need one time from 0 to 1 for each color, in growing order.");
    }
}

void Ribbon2D::draw(graphics2d::Renderer2D& renderer, std::span<const math::Vec2> points, std::span<const float> places, const Style& style, const graphics::Texture& texture, const graphics2d::DrawOrder2D& order) {
    if (points.size() < 2) {
        return;
    }

    const float headWidth = widthAt(style, places[0]);
    const bool crowded = points.size() > 2 && math::Vec2::distance(points[0], points[1]) < headWidth;
    line.clear();
    widths.clear();
    tints.clear();
    for (std::size_t index = 0; index < points.size(); ++index) {
        if (crowded && index == 1) {
            continue;
        }

        line.push_back(points[index]);
        widths.push_back(widthAt(style, places[index]));
        tints.push_back(colorAt(style.colors, style.colorTimes, places[index]) * style.tint);
    }

    renderer.drawStroke(line, {.widths = widths, .colors = tints, .join = graphics2d::Stroke2D::Join::Round, .cap = graphics2d::Stroke2D::Cap::Round, .texture = texture}, order);
}

} // namespace haylen::particles2d
