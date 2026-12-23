#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// How the radius of a blur changes over the area it lies on, such as a header that melts into the page under it or a scene that stays sharp around its middle: a position from 0 to 1 at every point, along a line, out from a center or as an image holds it, and the radius that the stops give each position. Points are shares of the area, from (0, 0) at its top-left to (1, 1) at its bottom-right.
struct BlurMap2D {
    static constexpr std::size_t kMaxStops = 8;

    // The least distance between two stops, and the least squared length of a line, that the map divides by, so stops at one offset step from one radius to the other.
    static constexpr float kLeastSpan = 1.0e-6F;

    // Where the position comes from: the line from `from` to `to`, the distance from `center` that reaches 1 at `reach`, or the red channel of `image` stretched over the area, such as a picture or the texture of a render target that a material draws.
    enum class Kind : std::uint8_t {
        Linear,
        Radial,
        Map,
    };

    // What happens at the edges of the area: the blur passes them and mixes with what lies behind, or it stays within them, where it reads nothing that lies past them and leaves it sharp. A turned area keeps its blur within the upright box around it.
    enum class Edge : std::uint8_t {
        Unbounded,
        Bounded,
    };

    // The radius of the blur at a position, in the units of what takes the map.
    struct Stop {
        float offset = 0.0F;
        float radius = 0.0F;

        friend bool operator==(const Stop&, const Stop&) = default;
    };

    Kind kind = Kind::Linear;
    Edge edge = Edge::Unbounded;
    math::Vec2 from{0.0F, 0.0F};
    math::Vec2 to{0.0F, 1.0F};
    math::Vec2 center{0.5F, 0.5F};
    math::Vec2 reach{0.5F, 0.5F};

    // The stops by their offsets, of which the first `stopCount` count.
    std::array<Stop, kMaxStops> stops{};
    std::size_t stopCount = 0;
    graphics::Texture image{};

    // The area in the coordinates of the transforms pushed when what takes the map begins. Without one, a group lays its map over the box of the pixels it drew, a glass over its shape and a canvas over its whole view.
    std::optional<math::Rect2D> area{};

    // Replaces the stops. Throws `std::invalid_argument` for no stops or more than `kMaxStops`.
    void setStops(std::span<const Stop> values);

    // Throws `std::invalid_argument` for a map without stops, stops whose offsets leave 0 to 1 or go out of order, radii that are negative or not finite, a line without a length, a reach that is not above 0 or an area without a size.
    void check() const;

    // Returns the radius at a position, eased between the stops around it, and the radius of the first or the last stop past them.
    [[nodiscard]] float getRadius(float position) const noexcept;
    [[nodiscard]] float getLargestRadius() const noexcept;

    // Whether some position blurs, since a map whose every stop holds a radius of 0 draws what it lies on as it is.
    [[nodiscard]] bool blurs() const noexcept {
        return getLargestRadius() > 0.0F;
    }

    // Returns the position at a share of an area of the size, whose shape keeps the lines of equal blur straight across a linear map. A map of an image, whose positions only its texture holds, answers 0.
    [[nodiscard]] float getPosition(math::Vec2 share, math::Vec2 size) const noexcept;

    // Returns the three numbers that take a share of an area of the size to the position of a linear map, as `x * share.x + y * share.y + z`.
    [[nodiscard]] std::array<float, 3> getLine(math::Vec2 size) const noexcept;

    // Multiplies every radius.
    void scale(float factor) noexcept;

    friend bool operator==(const BlurMap2D&, const BlurMap2D&) = default;
};

} // namespace haylen::graphics2d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics2d::BlurMap2D::Kind> : EnumTable<haylen::graphics2d::BlurMap2D::Kind> {
    static constexpr std::array<Entry, 3> kNames{{{"linear", Value::Linear}, {"radial", Value::Radial}, {"map", Value::Map}}};
};

template <> struct EnumNames<haylen::graphics2d::BlurMap2D::Edge> : EnumTable<haylen::graphics2d::BlurMap2D::Edge> {
    static constexpr std::array<Entry, 2> kNames{{{"unbounded", Value::Unbounded}, {"bounded", Value::Bounded}}};
};

} // namespace haylen::core
