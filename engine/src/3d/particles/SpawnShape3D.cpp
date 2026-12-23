#include "3d/particles/SpawnShape3D.hpp"

#include <array>
#include <cmath>

#include "haylen/3d/particles/MeshShape3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::particles3d {

math::Vec3 SpawnShape3D::getOutward(math::Vec3 offset, math::Random& random) {
    const float length = offset.getLength();
    return length > 0.0F ? offset / length : random.onSphere();
}

// Each pair of faces takes its share of the area of the box, and a box without area leaves from its center.
SpawnShape3D::Point SpawnShape3D::pickOnBox(math::Vec3 half, math::Random& random) {
    const std::array<float, 3> areas{half.y * half.z, half.z * half.x, half.x * half.y};
    float along = random.nextFloat() * (areas[0] + areas[1] + areas[2]);
    const float side = random.chance(0.5F) ? 1.0F : -1.0F;
    math::Vec3 point = random.inBox({-half, half});
    if (along < areas[0]) {
        point.x = half.x * side;
        return {.offset = point, .outward = {side, 0.0F, 0.0F}};
    }

    along -= areas[0];
    if (along < areas[1]) {
        point.y = half.y * side;
        return {.offset = point, .outward = {0.0F, side, 0.0F}};
    }

    point.z = half.z * side;
    return {.offset = point, .outward = {0.0F, 0.0F, side}};
}

SpawnShape3D::Point SpawnShape3D::pickPoint(const EmitterConfig3D& config, math::Random& random) {
    using Shape = EmitterConfig3D::Shape;
    const math::Vec3 size = config.shapeSize;
    switch (config.shape) {
    case Shape::Point:
    case Shape::Cone:
        return {.offset = {}, .outward = random.onSphere()};
    case Shape::Sphere:
    case Shape::Hemisphere: {
        math::Vec3 offset = config.shapeSurface ? random.onSphere(size.x) : random.inSphere(size.x);
        if (config.shape == Shape::Hemisphere) {
            offset.y = std::fabs(offset.y);
        }

        return {.offset = offset, .outward = getOutward(offset, random)};
    }
    case Shape::Box: {
        if (config.shapeSurface) {
            return pickOnBox(size, random);
        }

        const math::Vec3 offset = random.inBox({-size, size});
        return {.offset = offset, .outward = getOutward(offset, random)};
    }
    case Shape::Ring: {
        // The square root spreads the particles evenly over the round section of the tube.
        const float turn = random.range(0.0F, math::Math::kTau);
        const math::Vec3 out{std::cos(turn), 0.0F, std::sin(turn)};
        const float around = random.range(0.0F, math::Math::kTau);
        const float inside = config.shapeThickness * 0.5F * std::sqrt(random.nextFloat());
        const math::Vec3 section = (out * std::cos(around) + math::Vec3::up() * std::sin(around)) * inside;
        return {.offset = out * size.x + section, .outward = out};
    }
    case Shape::Mesh:
    case Shape::MeshVolume:
    case Shape::MeshEdge: {
        const MeshShape3D& mesh = *config.shapeMesh;
        const MeshShape3D::Place place = config.shape == Shape::Mesh ? mesh.pickSurface(random) : config.shape == Shape::MeshVolume ? mesh.pickVolume(random) : mesh.pickEdge(random);
        return {.offset = place.position, .outward = place.normal};
    }
    }

    return {};
}

// The particles of a cone start on its base or along its length and leave along the line from its base through where they start, so the ones at its rim lean out by half the spread.
SpawnShape3D::Place SpawnShape3D::pickCone(const EmitterConfig3D& config, math::Random& random) {
    const float share = std::sqrt(random.nextFloat());
    const float turn = random.range(0.0F, math::Math::kTau);
    const math::Vec3 out{std::cos(turn), 0.0F, std::sin(turn)};
    const float lean = share * std::min(config.spread * 0.5F, math::Math::kPi);
    const math::Vec3 leaving = math::Vec3::up() * std::cos(lean) + out * std::sin(lean);
    const float along = random.nextFloat() * config.shapeSize.y;
    return {.offset = out * (share * config.shapeSize.x) + leaving * along, .direction = leaving};
}

math::Vec3 SpawnShape3D::spreadAround(math::Vec3 direction, float spread, math::Random& random) {
    return spread > 0.0F ? random.inCone(direction, std::min(spread * 0.5F, math::Math::kPi)) : direction.getNormalized();
}

SpawnShape3D::Place SpawnShape3D::pick(const EmitterConfig3D& config, math::Random& random) {
    using Mode = EmitterConfig3D::DirectionMode;
    const math::Quat turn = config.shapeRotation.getNormalized();
    if (config.shape == EmitterConfig3D::Shape::Cone) {
        const Place cone = pickCone(config, random);
        const math::Quat aim = turn * math::Quat::between(math::Vec3::up(), config.direction.getNormalized());
        const math::Vec3 direction = config.directionMode == Mode::Inward ? -cone.direction : cone.direction;
        return {.offset = aim.rotate(cone.offset), .direction = aim.rotate(direction)};
    }

    const Point point = pickPoint(config, random);
    const math::Vec3 offset = turn.rotate(point.offset);
    const math::Vec3 outward = turn.rotate(point.outward);
    math::Vec3 direction = config.direction;
    if (config.directionMode == Mode::Outward) {
        direction = outward;
    } else if (config.directionMode == Mode::Inward) {
        direction = -outward;
    } else if (config.directionMode == Mode::Tangent) {
        // A particle on the axis has no way around it, so it leaves toward any side.
        const math::Vec3 around = math::Vec3::cross(math::Vec3::up(), offset);
        direction = around.isZero() ? math::Vec3::cross(math::Vec3::up(), math::Vec3{1.0F, 0.0F, 0.0F}) : around;
    }

    return {.offset = offset, .direction = spreadAround(direction, config.spread, random)};
}

} // namespace haylen::particles3d
