#pragma once

#include <cstddef>
#include <optional>
#include <utility>

#include "haylen/graphics/GizmoView.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics {

// The geometry of dragging handles with a ray of the world, which the handles of `Gizmo` and the handles of plugins share. The ray comes from the eye through a point of the screen for the mouse, a finger and the keys, or from a controller or a hand. A drag along an axis follows the ray on the plane through the axis that faces the ray the most, a drag on a plane follows the ray on that plane, and a turn measures the angle of the ray around the center of its ring on the plane of the ring, or its travel along the ring where the ray sees the ring from its edge, so no angle loses the drag. An axis or a plane that the view sees from its end or its edge fades and leaves reach before its drag would run away. Distances to handles are in units of the destination, the world distance over the length of one unit of the destination where the handle lies, so a finger reaches as far around a handle near the eye as around one far away.
class GizmoDrag final {
  public:
    // The share of its length that an axis shows on the screen, and of its area that a plane shows, under which it starts to fade and at which it hides.
    static constexpr float kFadeShare = 0.4F;
    static constexpr float kHiddenShare = 0.2F;

    // How much a ray faces the plane of a ring, the cosine of the angle between the ray and the axis of the ring, under which a turn follows the travel along the ring instead of the angle around its center, and the distance in units of the destination from the center of a ring within which the angle holds still.
    static constexpr float kEdgeFacing = 0.25F;
    static constexpr float kStillReach = 4.0F;

    // The points along a ring at which its distance and its grab point are measured.
    static constexpr std::size_t kRingSamples = 64;

    // A turn around an axis that a ray drives, from where it starts, in radians, positive around the axis by the rule of the right hand, and through as many whole turns as the ray makes.
    class Turn final {
      public:
        // Starts the turn of a ring of the radius in meters around the axis through the center with a ray. A steered turn, by the keys and sticks, always follows the travel along the ring.
        void begin(const GizmoView& view, math::Vec3 middle, math::Vec3 ringAxis, float ringRadius, const math::Ray3D& ray, bool steered);

        // Follows the ray and returns the angle turned since the start.
        float follow(const math::Ray3D& ray) noexcept;

        // Whether the turn follows the travel along the ring, as it does where the ray sees the ring from its edge.
        [[nodiscard]] bool isAlongRing() const noexcept {
            return alongRing;
        }

      private:
        // The angle of a point of the plane of the ring around its center, or nothing within the still reach of the center.
        [[nodiscard]] std::optional<float> getAngle(math::Vec3 point) const noexcept;

        math::Vec3 center{};
        math::Vec3 axis{};
        math::Vec3 first{};
        math::Vec3 second{};
        math::Vec3 facing{};
        math::Vec3 grab{};
        math::Vec3 tangent{};
        float radius = 1.0F;
        float still = 0.0F;
        float last = 0.0F;
        float angle = 0.0F;
        bool alongRing = false;
    };

    // The normal of the plane through an axis that faces a direction the most, or nothing when the axis runs along the direction.
    [[nodiscard]] static std::optional<math::Vec3> getAxisPlane(math::Vec3 axis, math::Vec3 direction) noexcept;

    // Where a ray meets the plane of the normal through a point, or nothing where the ray runs along the plane or away from it.
    [[nodiscard]] static std::optional<math::Vec3> cast(const math::Ray3D& ray, math::Vec3 normal, math::Vec3 through) noexcept;

    // The meters along an axis through the origin that a drag travels from one ray to another, on the plane through the axis that faces the first ray, or nothing where the plane misses a ray.
    [[nodiscard]] static std::optional<float> getAxisTravel(math::Vec3 origin, math::Vec3 axis, const math::Ray3D& from, const math::Ray3D& to) noexcept;

    // The move on the plane of the normal through the origin that a drag travels from one ray to another, or nothing where the plane misses a ray.
    [[nodiscard]] static std::optional<math::Vec3> getPlaneTravel(math::Vec3 origin, math::Vec3 normal, const math::Ray3D& from, const math::Ray3D& to) noexcept;

    // How much an axis of the length in meters from the origin shows, from 0 to 1, by the share of its length that the view shows across the screen.
    [[nodiscard]] static float getAxisOpacity(const GizmoView& view, math::Vec3 origin, math::Vec3 axis, float length);

    // How much the plane of two axes through the origin shows, from 0 to 1, by the share of the area of a square of the length that the view shows.
    [[nodiscard]] static float getPlaneOpacity(const GizmoView& view, math::Vec3 origin, math::Vec3 first, math::Vec3 second, float length);

    // The distance in units of the destination from a ray to a segment, or nothing where the segment lies behind the eye.
    [[nodiscard]] static std::optional<float> getSegmentDistance(const GizmoView& view, const math::Ray3D& ray, math::Vec3 from, math::Vec3 to);

    // The distance in units of the destination from a ray to a point, or nothing where the point lies behind the eye.
    [[nodiscard]] static std::optional<float> getPointDistance(const GizmoView& view, const math::Ray3D& ray, math::Vec3 point);

    // The distance in units of the destination from a ray to the circle of the radius in meters around the axis through the center, or nothing where all of it lies behind the eye.
    [[nodiscard]] static std::optional<float> getRingDistance(const GizmoView& view, const math::Ray3D& ray, math::Vec3 center, math::Vec3 axis, float radius);

    // The point of the circle of the radius around the axis through the center that lies lowest on the screen, where the keys and the sticks grab a ring, so the sideways directions turn it.
    [[nodiscard]] static std::optional<math::Vec2> getRingGrabPoint(const GizmoView& view, math::Vec3 center, math::Vec3 axis, float radius);

    // The value rounded to the nearest multiple of the step, or the value itself for a step of 0.
    [[nodiscard]] static float snap(float value, float step) noexcept;

    // The two directions that run around an axis of length 1, at right angles to it and to each other, which turn from the first toward the second around the axis by the rule of the right hand.
    [[nodiscard]] static std::pair<math::Vec3, math::Vec3> getRingBasis(math::Vec3 axis) noexcept;

    // The point of a ray and the point of a segment that lie closest to each other.
    [[nodiscard]] static std::pair<math::Vec3, math::Vec3> getClosestPoints(const math::Ray3D& ray, math::Vec3 from, math::Vec3 to) noexcept;

  private:
    // The opacity of a share of a length or an area that the view shows.
    [[nodiscard]] static float fade(float share) noexcept;

    // The point of a circle at an angle from the first direction of its basis.
    [[nodiscard]] static math::Vec3 getRingPoint(math::Vec3 center, math::Vec3 first, math::Vec3 second, float radius, float turn) noexcept;
};

} // namespace haylen::graphics
