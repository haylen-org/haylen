#pragma once

#include <cstddef>
#include <optional>
#include <span>

#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/FocusDirection.hpp"

namespace haylen::ui {

// Picks the rectangle a directional move lands on: candidates in the beam of the source win, then the nearest one along the direction, with the distance along the direction weighing more than the distance across it.
class FocusSearch final {
  public:
    [[nodiscard]] static std::optional<std::size_t> find(const math::Rect2D& source, std::span<const math::Rect2D> candidates, FocusDirection direction);

    // Moves the source just past the side of the bounds opposite to the direction, where a search that wraps around starts.
    [[nodiscard]] static math::Rect2D wrap(const math::Rect2D& source, const math::Rect2D& bounds, FocusDirection direction);

  private:
    static constexpr float kMajorAxisWeight = 13.0F;

    [[nodiscard]] static bool isHorizontal(FocusDirection direction) noexcept;
    [[nodiscard]] static bool isCandidate(const math::Rect2D& source, const math::Rect2D& target, FocusDirection direction) noexcept;
    [[nodiscard]] static bool beamsOverlap(const math::Rect2D& source, const math::Rect2D& target, FocusDirection direction) noexcept;
    [[nodiscard]] static bool isToDirectionOf(const math::Rect2D& source, const math::Rect2D& target, FocusDirection direction) noexcept;
    [[nodiscard]] static float getMajorAxisDistance(const math::Rect2D& source, const math::Rect2D& target, FocusDirection direction) noexcept;
    [[nodiscard]] static float getMajorAxisDistanceToFarEdge(const math::Rect2D& source, const math::Rect2D& target, FocusDirection direction) noexcept;
    [[nodiscard]] static float getMinorAxisDistance(const math::Rect2D& source, const math::Rect2D& target, FocusDirection direction) noexcept;
    [[nodiscard]] static bool beamBeats(const math::Rect2D& source, const math::Rect2D& first, const math::Rect2D& second, FocusDirection direction) noexcept;
    [[nodiscard]] static bool isBetter(const math::Rect2D& source, const math::Rect2D& first, const math::Rect2D& second, FocusDirection direction) noexcept;
};

} // namespace haylen::ui
