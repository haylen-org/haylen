#pragma once

#include <memory>
#include <optional>

#include "haylen/2d/graphics/PolygonShape2D.hpp"
#include "haylen/math/RoundedPolygon2D.hpp"

namespace haylen::ui {

// The rounded polygon that a box takes as its form in place of its rectangle and its corners, or a point on the way from one polygon to another. Every node that takes the value draws with the one shape it makes. A value of its own, `Polygon{}`, gives a box back its corners over a style that sets a polygon.
class Polygon final {
  public:
    using Description = math::RoundedPolygon2D::Description;

    Polygon() = default;

    // Throw `std::invalid_argument` for a polygon that `math::RoundedPolygon2D` refuses and for a progress that is not finite.
    explicit Polygon(Description polygon);
    Polygon(Description from, Description to, float way);

    [[nodiscard]] const Description& getStart() const noexcept {
        return start;
    }

    // The polygon at the end of the way, or nothing for one polygon alone.
    [[nodiscard]] const std::optional<Description>& getFinish() const noexcept {
        return finish;
    }

    [[nodiscard]] float getProgress() const noexcept {
        return progress;
    }

    // The shape that draws, or null for a box that keeps its corners.
    [[nodiscard]] const std::shared_ptr<const graphics2d::PolygonShape2D>& getShape() const noexcept {
        return shape;
    }

    friend bool operator==(const Polygon& first, const Polygon& second) {
        return (first.shape == nullptr) == (second.shape == nullptr) && first.start == second.start && first.finish == second.finish && first.progress == second.progress;
    }

  private:
    Description start;
    std::optional<Description> finish;
    float progress = 0.0F;
    std::shared_ptr<const graphics2d::PolygonShape2D> shape;
};

} // namespace haylen::ui
