#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "haylen/core/EnumNames.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::debug {

// Where a debug drawing draws, which knows no dimension: the canvas or view that is open, in its own coordinates, where a renderer of 2D reads `x` and `y` and a renderer of 3D reads every axis. The debug plugin hands it to every drawer of a drawing that is on, and each renderer implements it for what it draws into.
class DebugDraw {
  public:
    // The kind of the destination, which a drawer reads to draw only where it belongs, such as shapes of a world never on the screen.
    enum class Destination : std::uint8_t {
        World,
        Screen,
        Target,
    };

    DebugDraw() = default;
    virtual ~DebugDraw() = default;

    DebugDraw(const DebugDraw&) = delete;
    DebugDraw& operator=(const DebugDraw&) = delete;

    [[nodiscard]] virtual Destination getDestination() const = 0;

    // The length in the coordinates of the destination of one unit of what shows it, a design unit of the screen or a pixel of a target, so lines keep their thickness at any zoom.
    [[nodiscard]] virtual float getUnitSize() const = 0;

    virtual void drawLine(math::Vec3 from, math::Vec3 to, float thickness, math::Color color) = 0;

    // Draws the lines between the points in order, and back to the first when it is closed.
    virtual void drawPolyline(std::span<const math::Vec3> points, bool closed, float thickness, math::Color color) = 0;
    virtual void drawCircle(math::Vec3 center, float radius, math::Color color) = 0;
    virtual void drawRing(math::Vec3 center, float radius, float thickness, math::Color color) = 0;
};

} // namespace haylen::debug

namespace haylen::core {

template <> struct EnumNames<haylen::debug::DebugDraw::Destination> {
    using Value = haylen::debug::DebugDraw::Destination;

    static constexpr std::array<std::pair<std::string_view, Value>, 3> kNames{{{"world", Value::World}, {"screen", Value::Screen}, {"target", Value::Target}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
