#pragma once

#include <algorithm>
#include <array>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::ui {

// The radii of the four corners of a box, named by the start and end of its sides, which follow the direction of the node. A corner rounds by a horizontal and a vertical radius, an ellipse when they differ, in UI units or as a percentage of the side they run along, so `50%` makes a pill.
struct Corners {
    struct Corner {
        float x = 0.0F;
        float y = 0.0F;
        bool percent = false;

        [[nodiscard]] static constexpr Corner of(float radius) noexcept {
            return {.x = radius, .y = radius};
        }

        friend bool operator==(const Corner&, const Corner&) = default;
    };

    Corner topStart;
    Corner topEnd;
    Corner bottomEnd;
    Corner bottomStart;

    // A radius longer than the sides of every box, which rounds the shorter sides of a box into half circles.
    static constexpr float kPill = 9999.0F;

    [[nodiscard]] static constexpr Corners all(float radius) noexcept {
        return {.topStart = Corner::of(radius), .topEnd = Corner::of(radius), .bottomEnd = Corner::of(radius), .bottomStart = Corner::of(radius)};
    }

    // Returns the radii of the corners on the screen, from the top-left one clockwise, for a box of the size in a direction. Radii that together run longer than a side shrink alike until they fit, so `kPill` rounds the shorter sides of any box into half circles.
    [[nodiscard]] std::array<math::Vec2, 4> resolve(math::Vec2 size, bool rightToLeft) const noexcept {
        const std::array<Corner, 4> ordered = rightToLeft ? std::array<Corner, 4>{topEnd, topStart, bottomStart, bottomEnd} : std::array<Corner, 4>{topStart, topEnd, bottomEnd, bottomStart};
        std::array<math::Vec2, 4> radii{};
        for (std::size_t index = 0; index < ordered.size(); ++index) {
            const Corner& corner = ordered[index];
            const math::Vec2 radius = corner.percent ? math::Vec2{corner.x * size.x, corner.y * size.y} * 0.01F : math::Vec2{corner.x, corner.y};
            radii[index] = {std::max(radius.x, 0.0F), std::max(radius.y, 0.0F)};
        }

        const float scale = std::min({1.0F, getFit(size.x, radii[0].x + radii[1].x), getFit(size.x, radii[3].x + radii[2].x), getFit(size.y, radii[0].y + radii[3].y), getFit(size.y, radii[1].y + radii[2].y)});
        for (math::Vec2& radius : radii) {
            radius = radius * scale;
        }

        return radii;
    }

    static void describe(core::TypeBuilder<Corners>& type) {
        const core::TypeDescriptor::Flags animated{.animate = true, .inspect = true};
        type.name("Corners");
        type.nested<&Corners::topStart, &Corner::x>("topStartX", {.flags = animated});
        type.nested<&Corners::topStart, &Corner::y>("topStartY", {.flags = animated});
        type.nested<&Corners::topEnd, &Corner::x>("topEndX", {.flags = animated});
        type.nested<&Corners::topEnd, &Corner::y>("topEndY", {.flags = animated});
        type.nested<&Corners::bottomEnd, &Corner::x>("bottomEndX", {.flags = animated});
        type.nested<&Corners::bottomEnd, &Corner::y>("bottomEndY", {.flags = animated});
        type.nested<&Corners::bottomStart, &Corner::x>("bottomStartX", {.flags = animated});
        type.nested<&Corners::bottomStart, &Corner::y>("bottomStartY", {.flags = animated});
    }

    friend bool operator==(const Corners&, const Corners&) = default;

  private:
    [[nodiscard]] static float getFit(float side, float radii) noexcept {
        return radii > side ? side / radii : 1.0F;
    }
};

} // namespace haylen::ui
