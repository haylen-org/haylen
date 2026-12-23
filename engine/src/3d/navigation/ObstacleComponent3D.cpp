#include "3d/navigation/ObstacleComponent3D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/3d/navigation/NavMesh3D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::navigation3d {

void ObstacleComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    type.name("ObstacleComponent3D");
    type.defaults();
    type.field<&Settings::shape>("shape", {.flags = saved});
    type.field<&Settings::radius>("radius", {.flags = saved, .unit = "meters"});
    type.field<&Settings::height>("height", {.flags = saved, .unit = "meters"});
    type.field<&Settings::halfExtents>("halfExtents", {.flags = saved, .unit = "meters"});
    type.field<&Settings::moveThreshold>("moveThreshold", {.flags = saved, .unit = "meters"});
}

ObstacleComponent3D::ObstacleComponent3D(core::TypeRegistry& types, std::shared_ptr<const TreeMeshes3D> worlds) : ComponentType(types.add<Settings>()), meshes(std::move(worlds)) {}

// The store makes pools only for the trees of the dimensions that the type supports, which is 3D alone.
std::unique_ptr<nodes::ComponentPool> ObstacleComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, static_cast<nodes3d::NodeTree3D&>(tree));
}

NavObstacle3D ObstacleComponent3D::getShape(const Obstacle& obstacle) {
    const Settings& settings = obstacle.settings;
    const math::Vec3 position = obstacle.node.getWorldPosition();
    if (settings.shape == NavObstacle3D::Shape::Cylinder) {
        return NavObstacle3D::cylinder(position, settings.radius, settings.height);
    }

    const math::Vec3 side = obstacle.node.getWorldRotation().rotate(math::Vec3::right());
    return NavObstacle3D::box(position, settings.halfExtents, math::Math::atan2(-side.z, side.x));
}

NavObstacle3D ObstacleComponent3D::toMesh(const Obstacle& obstacle, const WorldMeshes3D::Place& place) {
    NavObstacle3D shape = *obstacle.carved;
    shape.position = place.toMesh(obstacle.node.getTree(), shape.position);
    return shape;
}

float ObstacleComponent3D::getTravel(const NavObstacle3D& from, const NavObstacle3D& to) noexcept {
    const float reach = to.shape == NavObstacle3D::Shape::Box ? math::Vec2{to.halfExtents.x, to.halfExtents.z}.getLength() : 0.0F;
    return math::Vec3::distance(from.position, to.position) + std::fabs(math::Math::wrapAngle(to.yaw - from.yaw)) * reach;
}

void ObstacleComponent3D::uncarve(Obstacle& obstacle, const WorldMeshes3D* world) {
    // clang-format off
    std::erase_if(obstacle.carvings, [world](const Carving& carving) {
        if (world != nullptr && world->find(carving.place->name) == carving.place) {
            return false;
        }

        carving.place->mesh->removeObstacle(carving.id);
        return true;
    });
    // clang-format on
    if (obstacle.carvings.empty()) {
        obstacle.carved.reset();
    }
}

void ObstacleComponent3D::carve(Obstacle& obstacle, const WorldMeshes3D& world) {
    const NavObstacle3D shape = getShape(obstacle);
    const bool moved = !obstacle.carved || obstacle.changed || getTravel(*obstacle.carved, shape) >= obstacle.settings.moveThreshold;
    obstacle.changed = false;
    if (moved) {
        obstacle.carved = shape;
        for (const Carving& carving : obstacle.carvings) {
            carving.place->mesh->setObstacle(carving.id, toMesh(obstacle, *carving.place));
        }
    }

    bool carvable = false;
    for (const std::shared_ptr<const WorldMeshes3D::Place>& place : world.getPlaces()) {
        if (!place->mesh->getSettings().obstacles) {
            continue;
        }

        carvable = true;
        if (std::ranges::find(obstacle.carvings, place, &Carving::place) == obstacle.carvings.end()) {
            obstacle.carvings.push_back({.place = place, .id = place->mesh->addObstacle(toMesh(obstacle, *place))});
        }
    }

    if (!carvable && !world.getPlaces().empty()) {
        throw std::invalid_argument("No navigation mesh of the world takes obstacles. Bake the mesh with the setting \"obstacles\".");
    }
}

// What the meshes hold stays as the origin of the tree moves, so an obstacle that stands still carves nothing again.
ObstacleComponent3D::Pool::Pool(const ObstacleComponent3D& obstacleType, nodes3d::NodeTree3D& owner) : ComponentPool(obstacleType), meshes(obstacleType.meshes), tree(owner) {
    // clang-format off
    shifted = tree.originShifted.connect([this](const nodes3d::OriginShift3D& shift) {
        for (Obstacle& obstacle : obstacles) {
            if (obstacle.carved) {
                obstacle.carved->position = shift.offset.rebase(obstacle.carved->position);
            }
        }
    }, {.priority = nodes3d::NodeTree3D::kPartPriority});
    // clang-format on
}

ObstacleComponent3D::Pool::~Pool() {
    shifted.disconnect();
    for (Obstacle& obstacle : obstacles) {
        uncarve(obstacle, nullptr);
    }
}

void ObstacleComponent3D::Pool::add(const nodes::Node& node) {
    obstacles.push_back({.node = nodes3d::Node3D::from(node)});
}

void ObstacleComponent3D::Pool::remove(std::size_t index) {
    uncarve(obstacles[index], nullptr);
    if (index + 1 != obstacles.size()) {
        obstacles[index] = std::move(obstacles.back());
    }

    obstacles.pop_back();
}

void ObstacleComponent3D::Pool::apply(std::size_t index) {
    const Settings& settings = obstacles[index].settings;
    const std::array<float, 5> sizes{settings.radius, settings.height, settings.halfExtents.x, settings.halfExtents.y, settings.halfExtents.z};
    if (!std::ranges::all_of(sizes, [](float size) { return std::isfinite(size) && size > 0.0F; })) {
        throw std::invalid_argument("The radius, the height and the half extents of the \"obstacle3d\" component must be finite numbers above zero.");
    }
    if (!std::isfinite(settings.moveThreshold) || settings.moveThreshold <= 0.0F) {
        throw std::invalid_argument("The property \"moveThreshold\" of the \"obstacle3d\" component takes a finite number of meters above zero.");
    }

    obstacles[index].changed = true;
}

void ObstacleComponent3D::Pool::run(nodes::Phase, const Batch& batch) {
    const std::shared_ptr<const WorldMeshes3D> world = meshes->find(tree);
    for (std::size_t index = 0; index < obstacles.size(); ++index) {
        Obstacle& obstacle = obstacles[index];
        const bool stands = world && batch.active[index] != 0;
        uncarve(obstacle, stands ? world.get() : nullptr);
        if (!stands) {
            continue;
        }

        try {
            carve(obstacle, *world);
        } catch (const std::invalid_argument& error) {
            throw std::invalid_argument("The obstacle of the node \"" + obstacle.node.getPath() + "\" does not carve the navigation. " + error.what());
        }
    }
}

} // namespace haylen::navigation3d
