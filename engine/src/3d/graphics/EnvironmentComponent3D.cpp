#include "3d/graphics/EnvironmentComponent3D.hpp"

#include <cmath>
#include <memory>
#include <optional>
#include <utility>

#include "haylen/math/Quat.hpp"
#include "haylen/nodes/ComponentStore.hpp"

namespace haylen::graphics3d {

EnvironmentComponent3D::EnvironmentComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType) : ComponentType(types.add<Settings>()), meshes(std::move(meshType)) {}

void EnvironmentComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    type.name("EnvironmentComponent3D");
    type.defaults();
}

void EnvironmentComponent3D::setEnvironment(const nodes::Component& component, std::optional<lighting3d::Environment3D> environment) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    static_cast<Pool&>(place.pool).setEnvironment(place.index, std::move(environment));
}

std::optional<lighting3d::Environment3D> EnvironmentComponent3D::getEnvironment(const nodes::Component& component) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    return static_cast<const Pool&>(place.pool).getEnvironment(place.index);
}

// The twist of a unit quaternion around the up axis keeps its y and w parts, so its angle is twice the angle of that pair, which is 0 for a half turn around a level axis, the one rotation without a twist.
float EnvironmentComponent3D::getTurn(const math::Quat& rotation) noexcept {
    return 2.0F * std::atan2(rotation.y, rotation.w);
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 3D alone.
std::unique_ptr<nodes::ComponentPool> EnvironmentComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, static_cast<nodes3d::NodeTree3D&>(tree));
}

EnvironmentComponent3D::Pool::Pool(const EnvironmentComponent3D& environmentType, nodes3d::NodeTree3D& owner) : ComponentPool(environmentType), meshes(environmentType.meshes), tree(owner) {}

EnvironmentComponent3D::Pool::~Pool() {
    release();
}

void EnvironmentComponent3D::Pool::add(const nodes::Node& node) {
    entries.push_back({.node = nodes3d::Node3D::from(node)});
}

// The store runs no phase for a type without components, so the last component that leaves takes the environment of the world away itself.
void EnvironmentComponent3D::Pool::remove(std::size_t index) {
    if (index != entries.size() - 1) {
        entries[index] = std::move(entries.back());
    }

    entries.pop_back();
    if (entries.empty()) {
        release();
    }
}

// A clone holds the environment of its source too, which is no property of the component.
void EnvironmentComponent3D::Pool::copy(std::size_t index, const nodes::Node& node) {
    std::optional<lighting3d::Environment3D> environment = entries[index].environment;
    ComponentPool::copy(index, node);
    entries.back().environment = std::move(environment);
}

void EnvironmentComponent3D::Pool::setEnvironment(std::size_t index, std::optional<lighting3d::Environment3D> environment) {
    entries[index].environment = std::move(environment);
}

// The environment of the world changes only when the component that wins holds another one, and a tree that moves to another render world takes its environment away from the world it left.
void EnvironmentComponent3D::Pool::run(nodes::Phase, const Batch& batch) {
    const std::shared_ptr<RenderWorld3D> world = meshes->find(tree);
    if (world != held.lock()) {
        release();
    }

    if (!world) {
        return;
    }

    tree.update();
    for (std::size_t index = 0; index < batch.nodes.size(); ++index) {
        const Entry& entry = entries[index];
        if (batch.active[index] == 0 || !entry.environment) {
            continue;
        }

        if (world->getEnvironment() != entry.environment) {
            world->setEnvironment(entry.environment);
        }

        world->setEnvironmentRotation(getTurn(entry.node.getWorldRotation()));
        held = world;
        return;
    }

    release();
}

void EnvironmentComponent3D::Pool::release() {
    if (const std::shared_ptr<RenderWorld3D> world = held.lock()) {
        world->setEnvironment(std::nullopt);
        world->setEnvironmentRotation(0.0F);
    }

    held.reset();
}

} // namespace haylen::graphics3d
