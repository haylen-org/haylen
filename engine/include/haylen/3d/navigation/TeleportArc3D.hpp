#pragma once

#include <optional>
#include <span>
#include <vector>

#include "haylen/3d/navigation/NavMesh3D.hpp"
#include "haylen/3d/navigation/NavQueryFilter3D.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/RayHit3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::navigation3d {

// The arc of a teleport, which a person aims with a controller, a hand or the camera: the path of a point thrown along the aim that falls under gravity until it meets the world, and the landing where it met it. The landing is valid where the surface is level enough to stand on and, with a navigation mesh, where the mesh holds a point near it, which then becomes the landing, so the person lands only where an agent could walk. The arc casts each of its segments through a function that the app gives, such as a raycast of a world of physics or of a render world, and keeps its points in storage that the next trace reuses. Every method runs on the frame thread.
class TeleportArc3D final {
  public:
    // The speed of the throw in meters per second, the gravity that pulls it down in meters per second squared, the longest flight in seconds, the segments that the flight casts, the steepest surface in radians from level that the person stands on, and the farthest that the landing may lie from the nearest point of a navigation mesh in meters.
    struct Options {
        float speed = 8.0F;
        float gravity = math::Math::kStandardGravity;
        float maxSeconds = 2.0F;
        int segments = 32;
        float maxSlope = 0.7F;
        float meshDistance = 0.5F;

        // Throws `std::invalid_argument` with a sentence that names the option for a speed, a flight or a distance that is not above 0, a gravity below 0, fewer than one segment or more than `kMaxSegments`, and a slope outside 0 to a right angle.
        void check() const;
    };

    // The most segments of one arc.
    static constexpr int kMaxSegments = 256;

    // Where a segment of the arc meets the world, if it meets it.
    using Cast = core::FunctionRef<std::optional<math::RayHit3D>(const math::Ray3D& segment)>;

    TeleportArc3D() = default;

    // Throws what `Options::check` throws.
    explicit TeleportArc3D(const Options& value);

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // Throws what `Options::check` throws.
    void setOptions(const Options& value);

    // Throws the arc along the aim, casts its segments until one meets the world and tells whether the arc found a valid landing. A navigation mesh, when the app names one, moves the landing to its nearest point within `meshDistance` whose area the filter passes, every area without a filter, and refuses a landing without one.
    bool trace(const math::Ray3D& aim, Cast cast, const NavMesh3D* mesh = nullptr, const NavQueryFilter3D* filter = nullptr);

    // The points of the arc of the last trace, from the start of the aim to where it met the world or ended its flight.
    [[nodiscard]] std::span<const math::Vec3> getPoints() const noexcept {
        return points;
    }

    // Where the arc of the last trace met the world, if it met it.
    [[nodiscard]] const std::optional<math::RayHit3D>& getHit() const noexcept {
        return hit;
    }

    // The point that the person lands on, which the last trace found valid, or nothing.
    [[nodiscard]] const std::optional<math::Vec3>& getLanding() const noexcept {
        return landing;
    }

  private:
    [[nodiscard]] std::optional<math::Vec3> findLanding(const math::RayHit3D& met, const NavMesh3D* mesh, const NavQueryFilter3D* filter) const;

    Options options;
    std::vector<math::Vec3> points;
    std::optional<math::RayHit3D> hit;
    std::optional<math::Vec3> landing;
};

} // namespace haylen::navigation3d
