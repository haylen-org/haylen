#include "support/PhysicsQuery3DInputs.hpp"

#include <bit>
#include <cmath>
#include <cstring>
#include <stdexcept>

#include "haylen/3d/physics/RaycastHit3D.hpp"
#include "haylen/3d/physics/ShapeHit3D.hpp"

namespace haylen::test {

// The scene lives for the whole run of the program, so it is made once and never destroyed.
PhysicsQuery3DInputs::Scene& PhysicsQuery3DInputs::getScene() {
    static Scene* const scene = makeScene();
    return *scene;
}

std::shared_ptr<const physics3d::CollisionShape3D> PhysicsQuery3DInputs::make(Scene& scene, physics3d::CollisionShape3D::Geometry geometry) {
    return scene.backend->createShape({.geometry = std::move(geometry)});
}

PhysicsQuery3DInputs::Scene* PhysicsQuery3DInputs::makeScene() {
    auto* const scene = new Scene;
    scene->world = std::make_unique<physics3d::PhysicsWorld3D>(physics3d::WorldSettings3D{}, scene->backend);
    const std::shared_ptr<const physics3d::CollisionShape3D> box = make(*scene, physics3d::CollisionShape3D::Box{.size = {1.0F, 1.0F, 1.0F}});
    const std::vector<std::shared_ptr<const physics3d::CollisionShape3D>> statics{
        make(*scene, physics3d::CollisionShape3D::Box{.size = {40.0F, 1.0F, 40.0F}}), make(*scene, physics3d::CollisionShape3D::Mesh{.positions = {0.0F, 0.0F, 0.0F, 4.0F, 0.0F, 0.0F, 0.0F, 0.0F, 4.0F, 4.0F, 0.0F, 4.0F}, .indices = {0, 2, 1, 1, 2, 3}}), make(*scene, physics3d::CollisionShape3D::HeightField{.heights = {0.0F, 1.0F, 0.0F, 1.0F, 2.0F, 1.0F, 0.0F, 1.0F, 0.0F}, .sampleCount = 3}), make(*scene, physics3d::CollisionShape3D::Plane{.distance = -20.0F}), make(*scene, physics3d::CollisionShape3D::StaticCompound{.children = {{.shape = box, .position = {-1.0F, 0.0F, 0.0F}}, {.shape = box, .position = {1.0F, 0.0F, 0.0F}}}}), make(*scene, physics3d::CollisionShape3D::ConvexHull{.points = {{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}, {0.0F, 0.0F, 1.0F}}}), make(*scene, physics3d::CollisionShape3D::Capsule{}), make(*scene, physics3d::CollisionShape3D::Cylinder{}),
    };
    for (std::size_t index = 0; index < statics.size(); ++index) {
        const float place = static_cast<float>(index) * 5.0F - 20.0F;
        scene->world->addBody({.type = physics3d::Body3D::Type::Static, .shape = statics[index], .position = {place, 0.0F, place}});
    }

    scene->world->addBody({.shape = make(*scene, physics3d::CollisionShape3D::Sphere{}), .position = {0.0F, 3.0F, 0.0F}});
    scene->world->addBody({.type = physics3d::Body3D::Type::Static, .shape = box, .position = {0.0F, 6.0F, 0.0F}, .sensor = true});
    scene->probes = {
        make(*scene, physics3d::CollisionShape3D::Sphere{.radius = 0.3F}), box, make(*scene, physics3d::CollisionShape3D::Capsule{.height = 1.0F, .radius = 0.2F}), statics[4], statics[5], statics[3], make(*scene, physics3d::CollisionShape3D::Scaled{.shape = box, .scale = {2.0F, 0.5F, -1.0F}}),
    };
    return scene;
}

std::vector<float> PhysicsQuery3DInputs::readFloats(std::span<const std::uint8_t> body) {
    std::vector<float> values(body.size() / sizeof(float));
    if (!values.empty()) {
        std::memcpy(values.data(), body.data(), values.size() * sizeof(float));
    }

    return values;
}

// Missing floats read as zero, so short inputs make queries too. Directions and rotations that have a length become units, so most inputs reach the backend, and the others meet the checks of the world.
void PhysicsQuery3DInputs::runQuery(Scene& scene, std::uint8_t kind, std::span<const float> values) {
    const auto value = [values](std::size_t index) { return index < values.size() ? values[index] : 0.0F; };
    const math::Vec3 point{value(0), value(1), value(2)};
    const math::Vec3 vector{value(3), value(4), value(5)};
    const math::Vec3 direction = vector.isFinite() && !vector.isZero() ? vector.getNormalized() : vector;
    const math::Quat turn{value(7), value(8), value(9), value(10)};
    const float turnLength = turn.getLength();
    const math::Quat rotation = std::isfinite(turnLength) && turnLength > 0.0F ? turn.getNormalized() : turn;
    const physics3d::CollisionShape3D& probe = *scene.probes[(kind / 8) % scene.probes.size()];
    const physics3d::PhysicsQueryFilter3D filter{.mask = std::bit_cast<std::uint32_t>(value(11)), .sensors = (kind & 0x80U) != 0};
    physics3d::PhysicsWorld3D& world = *scene.world;
    std::vector<physics3d::RaycastHit3D> hits;
    std::vector<physics3d::ShapeHit3D> overlaps;
    std::vector<physics3d::Body3D> bodies;
    switch (kind % 8) {
    case 0:
        static_cast<void>(world.raycast({.origin = point, .direction = direction, .length = value(6)}, filter));
        return;
    case 1:
        static_cast<void>(world.raycastAny({.origin = point, .direction = vector, .length = value(6)}, filter));
        return;
    case 2:
        world.raycastAll({.origin = point, .direction = direction, .length = value(6)}, hits, filter);
        return;
    case 3:
        static_cast<void>(world.castShape(probe, {.position = point, .rotation = rotation}, vector, filter));
        return;
    case 4:
        world.castShapeAll(probe, {.position = point, .rotation = turn}, vector, hits, filter);
        return;
    case 5:
        world.collideShape(probe, {.position = point, .rotation = rotation}, overlaps, filter);
        return;
    case 6:
        world.querySphere({.center = point, .radius = value(6)}, bodies, filter);
        return;
    default:
        world.queryBox({.min = point, .max = vector}, bodies, filter);
        return;
    }
}

std::optional<std::string> PhysicsQuery3DInputs::run(std::span<const std::uint8_t> input) {
    if (input.empty()) {
        return std::nullopt;
    }

    const std::vector<float> values = readFloats(input.subspan(1));
    try {
        runQuery(getScene(), input.front(), values);
    } catch (const std::invalid_argument& error) {
        return error.what();
    }

    return std::nullopt;
}

} // namespace haylen::test
