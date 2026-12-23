#pragma once

#include <array>
#include <cstddef>
#include <optional>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// The surface of a panel of the world around its origin, which faces positive z with `y` up: a flat rectangle, or a section of a standing cylinder whose edges bend toward the viewer for a radius above 0 and away from them for one below 0. The width of the section runs along its arc, so a panel keeps the size of its picture as it bends. Its points are measured in meters from its top left corner, to the right and down, as a GUI measures its own.
class GuiPanelShape3D final {
  public:
    // The angle that a flat stretch of a curved panel spans at most, in radians.
    static constexpr float kSegmentAngle = 0.05F;

    // Throws `std::invalid_argument` for a size without area, numbers that are not finite and a radius whose section reaches past a whole turn.
    static void check(math::Vec2 size, float radius);

    GuiPanelShape3D(math::Vec2 panelSize, float curveRadius);

    [[nodiscard]] math::Vec2 getSize() const noexcept {
        return size;
    }

    // The point of the space of the panel at a place of it.
    [[nodiscard]] math::Vec3 getPoint(math::Vec2 place) const noexcept;
    [[nodiscard]] math::Vec3 getNormal(math::Vec2 place) const noexcept;

    // The place where a ray of the space of the panel, whose direction may have any length, meets the front of the panel, or nothing. An unbounded search goes on past the edges, along the plane or around the cylinder, for a pointer that dragged off the panel.
    [[nodiscard]] std::optional<math::Vec2> findPlace(const math::Ray3D& ray, bool unbounded) const noexcept;

    // The mesh of the panel, whose texture coordinates run from its top left corner.
    [[nodiscard]] MeshData3D makeMesh() const;

    // The pixels of a view in a meter of the panel where the view shows it largest, by the matrix that takes the space of the panel into the clip space of the view, or nothing for a panel that the view does not show. A panel that turns away counts as if it faced the view, so its text keeps the detail that the view shows across it.
    [[nodiscard]] std::optional<float> measure(const math::Mat4& clip, math::Vec2 pixels, float nearest) const noexcept;

  private:
    // A flat stretch of the panel clips against the nearest distance and the four sides of the view, each of which adds a corner at most.
    static constexpr std::size_t kSides = 5;
    static constexpr std::size_t kMaxCorners = 4 + kSides;

    struct Outline {
        std::array<math::Vec4, kMaxCorners> corners{};
        std::size_t count = 0;
    };

    [[nodiscard]] int getSegments() const noexcept;
    [[nodiscard]] static float getSide(math::Vec4 corner, std::size_t side, float nearest) noexcept;
    [[nodiscard]] static Outline clip(const Outline& outline, std::size_t side, float nearest) noexcept;

    math::Vec2 size;
    float radius;
};

} // namespace haylen::graphics3d
