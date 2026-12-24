#include "haylen/2d/physics/Ragdoll2D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::physics2d {

// The head is a capsule with both ends at its center, which makes it a circle.
const std::array<Ragdoll2D::Bone, Ragdoll2D::kPartCount> Ragdoll2D::kBones{{
    {-0.42F, -0.42F, 0.075F},
    {-0.31F, -0.12F, 0.07F},
    {-0.06F, 0.0F, 0.065F},
    {-0.29F, -0.13F, 0.035F},
    {-0.11F, 0.04F, 0.03F},
    {-0.29F, -0.13F, 0.035F},
    {-0.11F, 0.04F, 0.03F},
    {0.04F, 0.24F, 0.045F},
    {0.27F, 0.46F, 0.04F},
    {0.04F, 0.24F, 0.045F},
    {0.27F, 0.46F, 0.04F},
}};

// Facing right with y pointing down, positive angles turn a limb backward: knees bend back while elbows and hips swing forward.
const std::array<Ragdoll2D::Link, Ragdoll2D::kPartCount - 1> Ragdoll2D::kLinks{{
    {Part::Chest, Part::Head, -0.35F, -0.6F, 0.6F},
    {Part::Chest, Part::Hips, -0.09F, -0.5F, 0.5F},
    {Part::Chest, Part::UpperArmLeft, -0.3F, -2.8F, 0.8F},
    {Part::UpperArmLeft, Part::LowerArmLeft, -0.12F, -2.4F, 0.0F},
    {Part::Chest, Part::UpperArmRight, -0.3F, -2.8F, 0.8F},
    {Part::UpperArmRight, Part::LowerArmRight, -0.12F, -2.4F, 0.0F},
    {Part::Hips, Part::UpperLegLeft, 0.02F, -1.6F, 0.5F},
    {Part::UpperLegLeft, Part::LowerLegLeft, 0.255F, 0.0F, 2.4F},
    {Part::Hips, Part::UpperLegRight, 0.02F, -1.6F, 0.5F},
    {Part::UpperLegRight, Part::LowerLegRight, 0.255F, 0.0F, 2.4F},
}};

void Ragdoll2D::describe(core::TypeBuilder<Ragdoll2D>& type) {
    type.name("Ragdoll2D");
    type.validity<&Ragdoll2D::isValid>();
    type.property<&Ragdoll2D::getMass>("mass", {.flags = {.inspect = true}, .unit = "kilograms"});
}

Ragdoll2D Ragdoll2D::create(PhysicsWorld2D& world, const Options& options) {
    if (options.height <= 0.0F || options.filter.group >= 0 || !(options.stiffness >= 0.0F && options.stiffness <= 1.0F)) {
        throw std::invalid_argument("A ragdoll needs a positive height, a negative collision group and a stiffness from 0 to 1.");
    }

    // A ragdoll that fails halfway, such as on a bad material, leaves no bodies behind.
    Ragdoll2D ragdoll;
    try {
        ragdoll.build(world, options);
    } catch (...) {
        ragdoll.destroy();
        throw;
    }

    world.addRagdoll(ragdoll);
    return ragdoll;
}

void Ragdoll2D::build(PhysicsWorld2D& world, const Options& options) {
    const float scale = options.height;
    const PhysicsMaterial2D material{.density = options.density, .friction = options.friction};
    for (std::size_t part = 0; part < kPartCount; ++part) {
        const Bone& bone = kBones[part];
        const float middle = (bone.top + bone.bottom) * 0.5F;
        const float reach = (bone.bottom - bone.top) * 0.5F * scale;
        const std::shared_ptr<const CollisionShape2D> shape = reach > 0.0F ? CollisionShape2D::make(CollisionShape2D::Capsule{.first = {0.0F, -reach}, .second = {0.0F, reach}, .radius = bone.radius * scale}) : CollisionShape2D::make(CollisionShape2D::Circle{.radius = bone.radius * scale});
        bodies[part] = world.addBody({.shape = shape, .material = material, .filter = options.filter, .position = options.position + math::Vec2{0.0F, middle * scale}, .linearVelocity = options.linearVelocity});
    }

    // Each joint resists bending with the torque that holds the limb below it out against standard gravity, times the stiffness, as a motor that aims at no motion.
    for (const Link& link : kLinks) {
        float mass = 0.0F;
        const float reach = measureLimb(link.child, link.at, mass) * scale;
        const float torque = options.stiffness * mass * math::Math::kStandardGravity * world.getPixelsPerMeter() * reach;
        const Joint2D::MotorState state = torque > 0.0F ? Joint2D::MotorState::Velocity : Joint2D::MotorState::Off;
        const Joint2D::Options joint{.point = options.position + math::Vec2{0.0F, link.at * scale}, .lower = link.lower, .upper = link.upper, .motor = {.state = state, .maxTorque = torque}};
        joints.push_back(world.addJoint(Joint2D::Type::Hinge, getBody(link.parent), getBody(link.child), joint));
    }
}

float Ragdoll2D::measureLimb(Part part, float at, float& mass) const {
    const Bone& bone = kBones[static_cast<std::size_t>(part)];
    mass += getBody(part).getMass();
    float reach = std::max(std::abs(bone.top - at), std::abs(bone.bottom - at)) + bone.radius;
    for (const Link& link : kLinks) {
        if (link.parent == part) {
            reach = std::max(reach, measureLimb(link.child, at, mass));
        }
    }

    return reach;
}

// The joints stand in the order of the links that made them.
std::optional<Joint2D> Ragdoll2D::getJoint(Part part) const {
    for (std::size_t link = 0; link < joints.size(); ++link) {
        if (kLinks[link].child == part) {
            return joints[link];
        }
    }

    return std::nullopt;
}

float Ragdoll2D::getMass() const {
    float mass = 0.0F;
    for (const Body2D& body : bodies) {
        mass += body.isValid() ? body.getMass() : 0.0F;
    }

    return mass;
}

bool Ragdoll2D::isValid() const noexcept {
    return std::all_of(bodies.begin(), bodies.end(), [](const Body2D& body) { return body.isValid(); });
}

void Ragdoll2D::destroy() {
    for (Body2D& body : bodies) {
        body.destroy();
    }

    joints.clear();
}

} // namespace haylen::physics2d
