#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::tiled {
class Map2D;
}

namespace haylen::lighting2d {

// A shape that blocks the light of lights with shadows. Its points are local to its position, rotation and scale, and a closed occluder also joins its last point to the first. Every edge casts shadows unless the cull mode skips the edges a light sees wound clockwise or counterclockwise on screen, so a polygon wound clockwise with counterclockwise culling stays lit itself and only darkens what lies behind it. The winding is the one of the points before the scale, so an occluder that a negative scale mirrors skips the same edges. Lights cast shadows from occluders whose mask shares a bit with their shadow mask.
struct Occluder2D {
    enum class Cull : std::uint8_t {
        Disabled,
        Clockwise,
        CounterClockwise,
    };

    std::vector<math::Vec2> points{};
    bool closed = true;
    Cull cull = Cull::Disabled;
    std::uint32_t mask = 1;
    math::Vec2 position{};
    float rotation = 0.0F;
    math::Vec2 scale{1.0F, 1.0F};

    // Builds one occluder per object of the named object layer of a Tiled map, or of every object layer when the name is empty, in world coordinates: closed shapes closed and polylines open. Points and text have no outline and make no occluder.
    [[nodiscard]] static std::vector<Occluder2D> fromMap(const tiled::Map2D& map, std::string_view layer = {});

    // Throws `std::invalid_argument` when an open occluder has fewer than 2 points or a closed one fewer than 3, or when a point, the position, the rotation or the scale is not finite.
    void validate() const;

    // Returns the points in world coordinates, through the scale, the rotation and the position.
    [[nodiscard]] std::vector<math::Vec2> getWorldPoints() const;
    [[nodiscard]] math::Vec2 toWorld(math::Vec2 point) const noexcept;
};

} // namespace haylen::lighting2d

namespace haylen::core {

template <> struct EnumNames<haylen::lighting2d::Occluder2D::Cull> : EnumTable<haylen::lighting2d::Occluder2D::Cull> {
    static constexpr std::array<Entry, 3> kNames{{{"disabled", Value::Disabled}, {"clockwise", Value::Clockwise}, {"counterClockwise", Value::CounterClockwise}}};
};

} // namespace haylen::core
