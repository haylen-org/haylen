#pragma once

#include <cstdint>

#include "haylen/graphics/BlendMode.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics2d {

// How the color of a shape fades where the shape covers a pixel only in part, such as along an edge or on a line thinner than a pixel, which every builder of triangles takes from here. A blend that takes straight colors weighs them by their alpha, so only the alpha fades and the edge keeps the color it fades from. The blend `Premultiplied` adds the colors as they are, so every channel fades with the alpha, and a color without alpha adds nothing.
class EdgeColor2D final {
  public:
    // Fades straight colors.
    constexpr EdgeColor2D() noexcept = default;

    explicit constexpr EdgeColor2D(graphics::BlendMode::Type blend) noexcept : premultiplied(blend == graphics::BlendMode::Type::Premultiplied) {}

    [[nodiscard]] constexpr bool isPremultiplied() const noexcept {
        return premultiplied;
    }

    // Returns the color where the shape covers the share of the pixel, from 0 to 1.
    [[nodiscard]] constexpr math::Color fade(const math::Color& color, float share) const noexcept {
        const math::Color light = premultiplied ? color * share : color;
        return light.withAlpha(color.a * share);
    }

    // Returns a packed color where the edge ends and the shape covers nothing.
    [[nodiscard]] constexpr std::uint32_t clear(std::uint32_t color) const noexcept {
        return premultiplied ? 0U : color & 0x00FFFFFFU;
    }

    // Returns the color of a line that covers a share of the pixel over a fill that covers all of it, such as a border thinner than its fade.
    [[nodiscard]] constexpr math::Color cover(const math::Color& fill, const math::Color& line, float share) const noexcept {
        const float alpha = fill.a * (1.0F - share) + line.a * share;
        const float straightWeight = alpha > 0.0F ? line.a * share / alpha : 0.0F;
        return math::Color::lerp(fill, line, premultiplied ? share : straightWeight).withAlpha(alpha);
    }

  private:
    bool premultiplied = false;
};

} // namespace haylen::graphics2d
