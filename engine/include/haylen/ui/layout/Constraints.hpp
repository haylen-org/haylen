#pragma once

#include <array>
#include <cstdint>
#include <limits>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::ui {

// The room a parent offers a node along each axis: a minimum and a maximum, where the maximum binds the node exactly, at most or not at all. An axis without a maximum is a mode of its own, so no layout ever adds or compares an infinite length.
class Constraints final {
  public:
    // How the maximum of an axis binds the node: it takes exactly that length, at most that length, or the length its content asks for.
    enum class Mode : std::uint8_t {
        Exactly,
        AtMost,
        Unbounded,
    };

    // A length longer than any layout, which `getAvailableWidth` returns for an axis without a maximum, so code that keeps the smaller of a length and the room keeps the length.
    static constexpr float kUnbounded = std::numeric_limits<float>::max();

    constexpr Constraints() noexcept = default;

    // Any size, as a scroll offers the content along its axis.
    [[nodiscard]] static constexpr Constraints unbounded() noexcept {
        return Constraints();
    }

    // At most the width, or any width when it is `kUnbounded` or more, and any height, which is the room every container offers a child it measures.
    [[nodiscard]] static Constraints forWidth(float width) noexcept;

    // Exactly the width and any height, as a row asks a child that grows for its height at the width it grows to.
    [[nodiscard]] static Constraints forExactWidth(float width) noexcept;

    // Exactly the size, and at most the size, along both axes.
    [[nodiscard]] static Constraints exactly(math::Vec2 size) noexcept;
    [[nodiscard]] static Constraints atMost(math::Vec2 size) noexcept;

    // At most each side of a room, where a negative side leaves that side open, as the kinds of plugins give a room through the contract.
    [[nodiscard]] static Constraints fromRoom(math::Vec2 room) noexcept;

    [[nodiscard]] Mode getWidthMode() const noexcept {
        return width.mode;
    }
    [[nodiscard]] Mode getHeightMode() const noexcept {
        return height.mode;
    }
    [[nodiscard]] bool isWidthBounded() const noexcept {
        return width.mode != Mode::Unbounded;
    }
    [[nodiscard]] bool isHeightBounded() const noexcept {
        return height.mode != Mode::Unbounded;
    }
    [[nodiscard]] float getMinWidth() const noexcept {
        return width.minimum;
    }
    [[nodiscard]] float getMinHeight() const noexcept {
        return height.minimum;
    }

    // The maximum of an axis while it has one, and `kUnbounded` while it has none.
    [[nodiscard]] float getAvailableWidth() const noexcept {
        return isWidthBounded() ? width.maximum : kUnbounded;
    }
    [[nodiscard]] float getAvailableHeight() const noexcept {
        return isHeightBounded() ? height.maximum : kUnbounded;
    }

    // Returns the constraints of the content of a node whose margin, padding or border takes the lengths away, which keep their modes and never go below zero.
    [[nodiscard]] Constraints deflate(float horizontal, float vertical) const noexcept;

    // Returns the size kept between the minimums and the maximums that bind it.
    [[nodiscard]] math::Vec2 constrain(math::Vec2 size) const noexcept;

    friend bool operator==(const Constraints&, const Constraints&) = default;

  private:
    struct Axis {
        float minimum = 0.0F;
        float maximum = 0.0F;
        Mode mode = Mode::Unbounded;

        friend bool operator==(const Axis&, const Axis&) = default;
    };

    [[nodiscard]] static Axis deflateAxis(const Axis& axis, float length) noexcept;
    [[nodiscard]] static float constrainAxis(const Axis& axis, float length) noexcept;

    Axis width;
    Axis height;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::Constraints::Mode> : EnumTable<haylen::ui::Constraints::Mode> {
    static constexpr std::array<Entry, 3> kNames{{{"exactly", Value::Exactly}, {"atMost", Value::AtMost}, {"unbounded", Value::Unbounded}}};
};

} // namespace haylen::core
