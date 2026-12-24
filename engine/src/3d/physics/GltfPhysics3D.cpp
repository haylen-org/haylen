#include "haylen/3d/physics/GltfPhysics3D.hpp"

#include <algorithm>
#include <stdexcept>

#include "3d/physics/GltfPhysicsBuilder3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"

namespace haylen::physics3d {

// A physics that fails to build takes out what it made before the failure leaves the constructor.
GltfPhysics3D::GltfPhysics3D(PhysicsWorld3D& owner, const gltf::GltfDocument3D& document, const Options& settings) : world(owner) {
    if (world.isDestroyed()) {
        throw std::logic_error("The 3D physics world was destroyed.");
    }

    valid = true;
    try {
        GltfPhysicsBuilder3D builder(world, document, settings);
        builder.build(bodies, joints, followers);
    } catch (...) {
        destroy();
        throw;
    }

    // The body of a node that moves goes before the trigger of the same node, as the builder made them.
    std::ranges::stable_sort(bodies, {}, &NodeBody::node);

    if (!followers.empty()) {
        for (const Follower& each : followers) {
            world.changeSimulation().addIgnoredPair(each.sensor.getId(), each.body.getId());
        }

        hook = world.addStepHook(PhysicsWorld3D::StepPhase::After, [this](float) { follow(); });
    }
}

GltfPhysics3D::~GltfPhysics3D() {
    destroy();
}

void GltfPhysics3D::destroy() noexcept {
    if (!valid) {
        return;
    }

    valid = false;
    hook.disconnect();
    if (!world.isDestroyed()) {
        for (const Follower& each : followers) {
            world.changeSimulation().removeIgnoredPair(each.sensor.getId(), each.body.getId());
        }
    }

    followers.clear();
    for (NodeJoint& each : joints) {
        each.joint.destroy();
    }

    for (NodeBody& each : bodies) {
        each.body.destroy();
    }

    joints.clear();
    bodies.clear();
}

std::optional<Body3D> GltfPhysics3D::findBody(std::size_t node) const {
    const auto found = std::ranges::find(bodies, node, &NodeBody::node);
    return found != bodies.end() ? std::optional(found->body) : std::nullopt;
}

std::optional<Joint3D> GltfPhysics3D::findJoint(std::size_t node) const {
    const auto found = std::ranges::find(joints, node, &NodeJoint::node);
    return found != joints.end() ? std::optional(found->joint) : std::nullopt;
}

// A trigger that its body left behind in the step takes its place in that body again.
void GltfPhysics3D::follow() {
    for (Follower& each : followers) {
        if (!each.sensor.isValid() || !each.body.isValid()) {
            continue;
        }

        const Body3D::Transform carrier = each.body.getTransform();
        each.sensor.setTransform({.position = carrier.position + carrier.rotation.rotate(each.offset.position), .rotation = carrier.rotation * each.offset.rotation});
    }
}

} // namespace haylen::physics3d
