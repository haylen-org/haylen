#pragma once

#include <optional>

#include "haylen/math/Insets.hpp"

namespace haylen::ui {

// The sides of a margin, a padding or an inset, whose horizontal sides are physical, left and right, or logical, start and end, which follow the direction of the node and swap in a right to left interface. A side that is not set is zero in a margin or a padding and free in an inset.
class DirectionalInsets final {
  public:
    // The physical sides that a direction gives, where a side that is not set stays empty.
    struct Sides {
        std::optional<float> left;
        std::optional<float> top;
        std::optional<float> right;
        std::optional<float> bottom;
    };

    DirectionalInsets() = default;

    // Sets every side, physical.
    [[nodiscard]] static DirectionalInsets uniform(float value) noexcept;
    [[nodiscard]] static DirectionalInsets physical(const math::Insets& insets) noexcept;

    // Sets the sides given, where the first and second sides are left and right, or start and end when `logicalSides` is true.
    [[nodiscard]] static DirectionalInsets fromSides(const std::optional<float>& topSide, const std::optional<float>& bottomSide, const std::optional<float>& firstSide, const std::optional<float>& secondSide, bool logicalSides) noexcept;

    [[nodiscard]] bool isLogical() const noexcept {
        return logical;
    }
    [[nodiscard]] const std::optional<float>& getTop() const noexcept {
        return top;
    }
    [[nodiscard]] const std::optional<float>& getBottom() const noexcept {
        return bottom;
    }

    // The left or start side, and the right or end side, as `isLogical` tells.
    [[nodiscard]] const std::optional<float>& getFirst() const noexcept {
        return first;
    }
    [[nodiscard]] const std::optional<float>& getSecond() const noexcept {
        return second;
    }

    // Returns the physical sides in a direction, where a side that is not set is zero.
    [[nodiscard]] math::Insets resolve(bool rightToLeft) const noexcept;
    [[nodiscard]] Sides resolveSides(bool rightToLeft) const noexcept;

    // The sum of the sides of an axis, which no direction changes.
    [[nodiscard]] float getHorizontal() const noexcept {
        return first.value_or(0.0F) + second.value_or(0.0F);
    }
    [[nodiscard]] float getVertical() const noexcept {
        return top.value_or(0.0F) + bottom.value_or(0.0F);
    }

    friend bool operator==(const DirectionalInsets&, const DirectionalInsets&) = default;

  private:
    std::optional<float> top;
    std::optional<float> bottom;
    std::optional<float> first;
    std::optional<float> second;
    bool logical = false;
};

} // namespace haylen::ui
