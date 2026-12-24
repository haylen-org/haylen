#include "haylen/3d/navigation/TeleportArc3D.hpp"

#include <cmath>
#include <cstddef>
#include <stdexcept>

#include "haylen/math/AngleLimit.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::navigation3d {

void TeleportArc3D::Options::check() const {
    if (!(speed > 0.0F) || !std::isfinite(speed)) {
        throw std::invalid_argument("The \"speed\" of the arc of a teleport is a speed in meters per second above 0.");
    }

    if (!(gravity >= 0.0F) || !std::isfinite(gravity)) {
        throw std::invalid_argument("The \"gravity\" of the arc of a teleport is an acceleration in meters per second squared of 0 or more.");
    }

    if (!(maxSeconds > 0.0F) || !std::isfinite(maxSeconds)) {
        throw std::invalid_argument("The \"maxSeconds\" of the arc of a teleport is a flight in seconds above 0.");
    }

    if (segments < 1 || segments > kMaxSegments) {
        throw std::invalid_argument("The \"segments\" of the arc of a teleport are from 1 to 256.");
    }

    if (!math::AngleLimit::quarterTurn().holds(maxSlope)) {
        throw std::invalid_argument("The \"maxSlope\" of the arc of a teleport is an angle in radians from 0 to a right angle.");
    }

    if (!(meshDistance > 0.0F) || !std::isfinite(meshDistance)) {
        throw std::invalid_argument("The \"meshDistance\" of the arc of a teleport is a distance in meters above 0.");
    }
}

TeleportArc3D::TeleportArc3D(const Options& value) : options(value) {
    options.check();
    options.maxSlope = math::AngleLimit::quarterTurn().toExact(options.maxSlope);
}

void TeleportArc3D::setOptions(const Options& value) {
    value.check();
    options = value;
    options.maxSlope = math::AngleLimit::quarterTurn().toExact(value.maxSlope);
}

// The point flies along the aim and falls under gravity, and each segment between two moments of its flight is cast until one meets the world, whose hit ends the arc.
bool TeleportArc3D::trace(const math::Ray3D& aim, Cast cast, const NavMesh3D* mesh, const NavQueryFilter3D* filter) {
    points.clear();
    points.reserve(static_cast<std::size_t>(options.segments) + 1);
    hit.reset();
    landing.reset();
    points.push_back(aim.origin);

    const math::Vec3 velocity = aim.direction * options.speed;
    const float step = options.maxSeconds / static_cast<float>(options.segments);
    for (int index = 1; index <= options.segments; ++index) {
        const float time = step * static_cast<float>(index);
        const math::Vec3 next = aim.origin + velocity * time + math::Vec3{0.0F, -0.5F * options.gravity * time * time, 0.0F};
        const std::optional<math::RayHit3D> met = cast(math::Ray3D::between(points.back(), next));
        if (met) {
            points.push_back(met->point);
            hit = met;
            landing = findLanding(*met, mesh, filter);
            return landing.has_value();
        }

        points.push_back(next);
    }

    return false;
}

// A surface steeper than the slope holds no one, and a navigation mesh takes the landing to its nearest point, which lies close enough only where an agent could stand there.
std::optional<math::Vec3> TeleportArc3D::findLanding(const math::RayHit3D& met, const NavMesh3D* mesh, const NavQueryFilter3D* filter) const {
    if (math::Vec3::dot(met.normal, math::Vec3::up()) < math::Math::cos(options.maxSlope)) {
        return std::nullopt;
    }

    if (mesh == nullptr) {
        return met.point;
    }

    const std::optional<NavMesh3D::Location> nearest = mesh->findNearest(met.point, {.filter = filter, .searchExtents = {options.meshDistance, options.meshDistance, options.meshDistance}});
    if (!nearest || math::Vec3::distance(nearest->position, met.point) > options.meshDistance) {
        return std::nullopt;
    }

    return nearest->position;
}

} // namespace haylen::navigation3d
