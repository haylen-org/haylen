#include "2d/navigation/ObstacleComponent2D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::navigation2d {

void ObstacleComponent2D::Settings::describe(core::TypeBuilder<Settings>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    type.name("ObstacleComponent2D");
    type.defaults();
    type.field<&Settings::shape>("shape", {.flags = saved});
    type.field<&Settings::radius>("radius", {.flags = saved});
    type.field<&Settings::halfExtents>("halfExtents", {.flags = saved});
    type.field<&Settings::points>("points", {.flags = saved});
    type.field<&Settings::moveThreshold>("moveThreshold", {.flags = saved});
}

ObstacleComponent2D::ObstacleComponent2D(core::TypeRegistry& types, std::shared_ptr<const TreeMeshes2D> worlds) : ComponentType(types.add<Settings>()), meshes(std::move(worlds)) {}

// The store makes pools only for the trees of the dimensions that the type supports, which is 2D alone.
std::unique_ptr<nodes::ComponentPool> ObstacleComponent2D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, static_cast<nodes2d::NodeTree2D&>(tree));
}

NavObstacle2D ObstacleComponent2D::getShape(const Settings& settings, math::Vec2 position, float rotation) {
    if (settings.shape == NavObstacle2D::Shape::Circle) {
        return NavObstacle2D::circle(position, settings.radius);
    }
    if (settings.shape == NavObstacle2D::Shape::Box) {
        return NavObstacle2D::box(position, settings.halfExtents, rotation);
    }

    return NavObstacle2D::polygon(position, settings.points, rotation);
}

float ObstacleComponent2D::getTravel(const NavObstacle2D& from, math::Vec2 position, float rotation) noexcept {
    float reach = from.shape == NavObstacle2D::Shape::Box ? from.halfExtents.getLength() : 0.0F;
    for (const math::Vec2 point : from.points) {
        reach = std::max(reach, point.getLength());
    }

    // A circle keeps no rotation, and its edge stays where it is as its node turns.
    return math::Vec2::distance(from.position, position) + std::fabs(math::Math::wrapAngle(rotation - from.rotation)) * reach;
}

void ObstacleComponent2D::uncarve(Obstacle& obstacle, const WorldMeshes2D* world) {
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

void ObstacleComponent2D::carve(Obstacle& obstacle, const WorldMeshes2D& world) {
    const math::Vec2 position = obstacle.node.getWorldPosition();
    const float rotation = obstacle.node.getWorldRotation();
    const bool moved = !obstacle.carved || obstacle.changed || getTravel(*obstacle.carved, position, rotation) >= obstacle.settings.moveThreshold;
    obstacle.changed = false;
    if (moved) {
        obstacle.carved = getShape(obstacle.settings, position, rotation);
        for (const Carving& carving : obstacle.carvings) {
            carving.place->mesh->setObstacle(carving.id, *obstacle.carved);
        }
    }

    bool carvable = false;
    for (const std::shared_ptr<const WorldMeshes2D::Place>& place : world.getPlaces()) {
        if (!place->mesh->getCapabilities().obstacles) {
            continue;
        }

        carvable = true;
        if (std::ranges::find(obstacle.carvings, place, &Carving::place) == obstacle.carvings.end()) {
            obstacle.carvings.push_back({.place = place, .id = place->mesh->addObstacle(*obstacle.carved)});
        }
    }

    if (!carvable && !world.getPlaces().empty()) {
        throw std::invalid_argument("No navigation mesh of the world takes obstacles, since the backend that baked them offers none.");
    }
}

ObstacleComponent2D::Pool::Pool(const ObstacleComponent2D& obstacleType, nodes2d::NodeTree2D& owner) : ComponentPool(obstacleType), meshes(obstacleType.meshes), tree(owner) {}

ObstacleComponent2D::Pool::~Pool() {
    for (Obstacle& obstacle : obstacles) {
        uncarve(obstacle, nullptr);
    }
}

void ObstacleComponent2D::Pool::add(const nodes::Node& node) {
    obstacles.push_back({.node = nodes2d::Node2D::from(node)});
}

void ObstacleComponent2D::Pool::remove(std::size_t index) {
    uncarve(obstacles[index], nullptr);
    if (index + 1 != obstacles.size()) {
        obstacles[index] = std::move(obstacles.back());
    }

    obstacles.pop_back();
}

void ObstacleComponent2D::Pool::apply(std::size_t index) {
    const Settings& settings = obstacles[index].settings;
    getShape(settings, {}, 0.0F).validate();
    if (!std::isfinite(settings.moveThreshold) || settings.moveThreshold <= 0.0F) {
        throw std::invalid_argument("The property \"moveThreshold\" of the \"obstacle2d\" component takes a finite number above zero.");
    }

    obstacles[index].changed = true;
}

void ObstacleComponent2D::Pool::run(nodes::Phase, const Batch& batch) {
    const std::shared_ptr<const WorldMeshes2D> world = meshes->find(tree);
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

} // namespace haylen::navigation2d
