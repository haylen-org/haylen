#include "haylen/3d/physics/Ragdoll3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>

#include "3d/physics/RagdollModifier3D.hpp"
#include "haylen/3d/animation/SkeletonModifier3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/physics/StateBytes.hpp"

namespace haylen::physics3d {

void Ragdoll3D::describe(core::TypeBuilder<Ragdoll3D>& type) {
    const core::TypeDescriptor::Flags shown{.inspect = true};
    type.name("Ragdoll3D");
    type.validity<&Ragdoll3D::isValid>();
    type.property<&Ragdoll3D::isKinematic, &Ragdoll3D::setKinematic>("kinematic", {.flags = {.serialize = true, .inspect = true}});
    type.property<&Ragdoll3D::getMotorStrength, &Ragdoll3D::setMotorStrength>("motorStrength", {.flags = {.serialize = true, .animate = true, .inspect = true}});
    type.property<&Ragdoll3D::getPartCount>("partCount", {.flags = shown});
}

Ragdoll3D::Ragdoll3D(PhysicsWorld3D& owner, Options settings) : world(owner), options(std::move(settings)) {
    if (world.isDestroyed()) {
        throw std::logic_error("The 3D physics world was destroyed.");
    }

    check();
    build();
    modifier = std::make_shared<RagdollModifier3D>(*this);
    ending = world.addDestroyHook([this] { destroy(); });
    hook = world.addStepHook(PhysicsWorld3D::StepPhase::Before, [this](float deltaSeconds) { followGoals(deltaSeconds); });
    originHook = world.addOriginHook([this](math::Vec3 offset) { shift(offset); });
    world.ragdolls.push_back(this);
    world.addHelper(*this);
}

Ragdoll3D::~Ragdoll3D() {
    destroy();
}

// Every part names a bone of the skeleton once, and exactly one part has no ancestor with a part, so the parts form one tree.
void Ragdoll3D::check() const {
    if (options.skeleton == nullptr) {
        throw std::invalid_argument("A 3D ragdoll needs the option \"skeleton\", the skeleton whose bones its parts follow.");
    }

    if (options.parts.empty()) {
        throw std::invalid_argument("A 3D ragdoll needs the option \"parts\", a part for each bone that has a body.");
    }

    std::vector<bool> taken(options.skeleton->getBoneCount(), false);
    for (const Part& part : options.parts) {
        const std::optional<std::size_t> bone = options.skeleton->findBone(part.bone);
        if (!bone) {
            throw std::invalid_argument(std::format("A part of a 3D ragdoll names the bone \"{}\", which its skeleton lacks.", part.bone));
        }

        if (taken[*bone]) {
            throw std::invalid_argument(std::format("Two parts of a 3D ragdoll name the bone \"{}\". Give each bone one part at most.", part.bone));
        }

        taken[*bone] = true;
        const bool turns = std::isfinite(part.swingLimit) && part.swingLimit >= 0.0F && std::isfinite(part.twistLower) && std::isfinite(part.twistUpper);
        if (!part.axis.isFinite() || part.axis.getLength() <= 0.0F || !part.position.isFinite() || !turns) {
            throw std::invalid_argument(std::format("The part of the bone \"{}\" of a 3D ragdoll needs a finite position, an axis of some length, a swing limit of zero or more and finite twist limits.", part.bone));
        }
    }

    std::size_t roots = 0;
    for (const Part& part : options.parts) {
        std::optional<std::size_t> above = options.skeleton->getBones()[*options.skeleton->findBone(part.bone)].parent;
        while (above && !taken[*above]) {
            above = options.skeleton->getBones()[*above].parent;
        }

        roots += above ? 0U : 1U;
    }

    if (roots != 1) {
        throw std::invalid_argument("The parts of a 3D ragdoll form one tree, so exactly one of them has no ancestor bone with a part.");
    }

    const bool driven = std::isfinite(options.motorFrequency) && options.motorFrequency > 0.0F && std::isfinite(options.motorDamping) && options.motorDamping >= 0.0F && std::isfinite(options.maxMotorTorque) && options.maxMotorTorque >= 0.0F;
    if (!driven) {
        throw std::invalid_argument("The motors of a 3D ragdoll need a frequency above zero and a damping and a max torque of zero or more.");
    }
}

Body3D::Transform Ragdoll3D::toBody(const math::Transform3D& value) {
    return {.position = value.position, .rotation = value.rotation.getNormalized()};
}

// The scale of the bone moves the offset of its part and mirrors its turn, so both leave the way they came at any scale, zero included.
math::Transform3D Ragdoll3D::toBone(const Built& built, math::Vec3 scale) {
    const math::Transform3D offset = math::Transform3D{.scale = scale} * built.offset;
    const math::Quat rotation = built.body.getRotation() * offset.rotation.getInverse();
    return {.position = built.body.getPosition() - rotation.rotate(offset.position), .rotation = rotation, .scale = scale};
}

math::Transform3D Ragdoll3D::toTransform(const Body3D::Transform& value) noexcept {
    return {.position = value.position, .rotation = value.rotation};
}

void Ragdoll3D::computeWorlds(std::span<const math::Transform3D> local, const math::Transform3D& origin) const {
    const std::span<const animation3d::Skeleton3D::Bone> bones = options.skeleton->getBones();
    for (std::size_t bone = 0; bone < bones.size(); ++bone) {
        const math::Transform3D& parent = bones[bone].parent ? worlds[*bones[bone].parent] : origin;
        worlds[bone] = parent * local[bone];
    }
}

// The bodies come first, so each joint finds the body of its parent. A joint frame has the twist axis of the part as its `x` and a direction at a right angle as its `y`, as the joint reads its axis and normal.
void Ragdoll3D::build() {
    const animation3d::Skeleton3D& skeleton = *options.skeleton;
    worlds.resize(skeleton.getBoneCount());
    partOfBone.assign(skeleton.getBoneCount(), std::nullopt);
    std::vector<math::Transform3D> rest;
    rest.reserve(skeleton.getBoneCount());
    for (const animation3d::Skeleton3D::Bone& bone : skeleton.getBones()) {
        rest.push_back(bone.rest);
    }

    computeWorlds(rest, toTransform(options.placement));
    for (std::size_t index = 0; index < options.parts.size(); ++index) {
        const Part& part = options.parts[index];
        const std::size_t bone = *skeleton.findBone(part.bone);
        partOfBone[bone] = index;
        parts.push_back({.bone = bone, .body = {}, .offset = {.position = part.position, .rotation = part.rotation.getNormalized()}});
    }

    for (Built& built : parts) {
        std::optional<std::size_t> above = skeleton.getBones()[built.bone].parent;
        while (above && !partOfBone[*above]) {
            above = skeleton.getBones()[*above].parent;
        }

        built.parent = above ? partOfBone[*above] : std::nullopt;
    }

    for (std::size_t index = 0; index < parts.size(); ++index) {
        if (!parts[index].parent) {
            root = index;
        }
    }

    try {
        for (std::size_t index = 0; index < parts.size(); ++index) {
            Built& built = parts[index];
            const Part& part = options.parts[index];
            const Body3D::Transform placed = toBody(worlds[built.bone] * built.offset);
            built.body = world.addBody({.shape = part.shape, .position = placed.position, .rotation = placed.rotation, .mass = part.mass, .linearDamping = options.linearDamping, .angularDamping = options.angularDamping, .filter = options.filter});
        }

        for (std::size_t index = 0; index < parts.size(); ++index) {
            Built& built = parts[index];
            if (!built.parent) {
                continue;
            }

            const Part& part = options.parts[index];
            const math::Transform3D& bone = worlds[built.bone];
            const math::Vec3 localAxis = part.axis.getNormalized();
            const math::Vec3 helper = std::abs(localAxis.x) < 0.9F ? math::Vec3{1.0F, 0.0F, 0.0F} : math::Vec3{0.0F, 1.0F, 0.0F};
            const math::Vec3 localNormal = math::Vec3::cross(localAxis, helper).getNormalized();
            const math::Vec3 axis = bone.rotation.rotate(localAxis).getNormalized();
            const math::Vec3 normal = bone.rotation.rotate(localNormal).getNormalized();
            const math::Quat frame = math::Quat::fromMatrix(math::Mat3::fromColumns(axis, normal, math::Vec3::cross(axis, normal)));
            const Built& parent = parts[*built.parent];
            built.frameInParent = parent.body.getRotation().getInverse() * frame;
            built.frameInChild = built.body.getRotation().getInverse() * frame;
            built.joint = world.addJoint(Joint3D::Type::SwingTwist, parent.body, built.body, {.point = bone.position, .axis = axis, .normal = normal, .lower = part.twistLower, .upper = part.twistUpper, .halfConeAngle = part.swingLimit, .planeHalfConeAngle = part.swingLimit});
        }
    } catch (...) {
        destroy();
        throw;
    }
}

void Ragdoll3D::destroy() noexcept {
    if (destroyed) {
        return;
    }

    destroyed = true;
    // Ending the lifetime may let go of the last share of the ragdoll, which stays until the call ends.
    const std::shared_ptr<Ragdoll3D> held = weak_from_this().lock();
    std::erase(world.ragdolls, this);
    world.removeHelper(*this);
    ending.disconnect();
    hook.disconnect();
    originHook.disconnect();
    if (modifier) {
        modifier->detach();
    }

    for (Built& built : parts) {
        if (built.body.isValid()) {
            built.body.destroy();
        }
    }

    lifetime.end();
}

bool Ragdoll3D::isValid() const noexcept {
    return !destroyed && !parts.empty() && parts.front().body.isValid();
}

void Ragdoll3D::requireLive() const {
    if (!isValid()) {
        throw std::logic_error("The 3D ragdoll was destroyed.");
    }
}

void Ragdoll3D::requirePose(const animation3d::Pose3D& pose) const {
    requireLive();
    if (&pose.getSkeleton() != options.skeleton.get()) {
        throw std::invalid_argument("A 3D ragdoll takes the poses of its own skeleton.");
    }
}

std::optional<std::size_t> Ragdoll3D::findPart(std::string_view bone) const {
    const std::optional<std::size_t> found = options.skeleton->findBone(bone);
    return found ? partOfBone[*found] : std::nullopt;
}

Body3D Ragdoll3D::getBody(std::size_t part) const {
    return parts.at(part).body;
}

std::optional<Joint3D> Ragdoll3D::getJoint(std::size_t part) const {
    return parts.at(part).joint;
}

std::shared_ptr<animation3d::SkeletonModifier3D> Ragdoll3D::getModifier() const {
    return modifier;
}

void Ragdoll3D::setPose(const animation3d::Pose3D& pose, const Body3D::Transform& placement) {
    requirePose(pose);
    placeParts(pose.getLocalTransforms(), toTransform(placement));
}

void Ragdoll3D::placeParts(std::span<const math::Transform3D> local, const math::Transform3D& origin) {
    computeWorlds(local, origin);
    goals.clear();
    for (Built& built : parts) {
        if (!built.body.isValid()) {
            continue;
        }

        built.body.setTransform(toBody(worlds[built.bone] * built.offset));
        built.body.setLinearVelocity({});
        built.body.setAngularVelocity({});
    }
}

void Ragdoll3D::moveToPose(const animation3d::Pose3D& pose, const Body3D::Transform& placement, float seconds) {
    requirePose(pose);
    if (!kinematic) {
        throw std::logic_error("Only a kinematic 3D ragdoll moves along a pose. Make it kinematic first, or drive a dynamic one with its motors.");
    }

    computeWorlds(pose.getLocalTransforms(), toTransform(placement));
    goals.clear();
    for (Built& built : parts) {
        if (built.body.isValid()) {
            built.body.moveTo(toBody(worlds[built.bone] * built.offset), seconds);
        }
    }
}

void Ragdoll3D::moveParts(std::span<const math::Transform3D> local, const math::Transform3D& origin, float seconds) {
    computeWorlds(local, origin);
    goals.clear();
    for (const Built& built : parts) {
        goals.push_back(toBody(worlds[built.bone] * built.offset));
    }

    goalSeconds = seconds;
}

// An update of the animator lasts a frame, which may be shorter or longer than a step, so the parts take the time of the step when the frame was shorter and the rest of the frame when several steps share it. The step after the last goal leaves the parts at rest there.
void Ragdoll3D::followGoals(float deltaSeconds) {
    if (goals.empty() || deltaSeconds <= 0.0F) {
        return;
    }

    const float seconds = std::max(goalSeconds, deltaSeconds);
    for (std::size_t index = 0; index < parts.size(); ++index) {
        Body3D& body = parts[index].body;
        if (body.isValid() && body.getType() != Body3D::Type::Static) {
            body.moveTo(goals[index], seconds);
        }
    }

    if (goalSeconds <= 0.0F) {
        goals.clear();
    }

    goalSeconds -= deltaSeconds;
}

void Ragdoll3D::shift(math::Vec3 offset) {
    for (Body3D::Transform& goal : goals) {
        goal.position -= offset;
    }
}

void Ragdoll3D::driveToPose(const animation3d::Pose3D& pose) {
    requirePose(pose);
    driveParts(pose.getLocalTransforms());
}

// The target of a joint is the rotation of the frame of the child against the frame of the parent that the pose gives their bodies, whatever the placement.
void Ragdoll3D::driveParts(std::span<const math::Transform3D> local) {
    computeWorlds(local, {});
    for (Built& built : parts) {
        if (!built.joint || !built.joint->isValid()) {
            continue;
        }

        const Built& parent = parts[*built.parent];
        const math::Quat parentRotation = (worlds[parent.bone] * parent.offset).rotation;
        const math::Quat childRotation = (worlds[built.bone] * built.offset).rotation;
        const math::Quat target = (parentRotation * built.frameInParent).getInverse() * (childRotation * built.frameInChild);
        built.joint->setTargetRotation(target.getNormalized());
    }
}

bool Ragdoll3D::isKinematic() const {
    requireLive();
    return kinematic;
}

void Ragdoll3D::setKinematic(bool value) {
    requireLive();
    kinematic = value;
    goals.clear();
    for (Built& built : parts) {
        if (built.body.isValid()) {
            built.body.setType(value ? Body3D::Type::Kinematic : Body3D::Type::Dynamic);
        }
    }
}

void Ragdoll3D::setMotorStrength(float value) {
    requireLive();
    if (!std::isfinite(value) || value < 0.0F || value > 1.0F) {
        throw std::invalid_argument("The motor strength of a 3D ragdoll goes from 0, limp, to 1, which drives at its max motor torque.");
    }

    motorStrength = value;
    applyMotors();
}

void Ragdoll3D::applyMotors() {
    const Joint3D::Motor motor{.state = motorStrength > 0.0F ? Joint3D::MotorState::Position : Joint3D::MotorState::Off, .maxTorque = motorStrength * options.maxMotorTorque, .spring = {.mode = Joint3D::SpringMode::Frequency, .frequency = options.motorFrequency, .damping = options.motorDamping}};
    for (Built& built : parts) {
        if (built.joint && built.joint->isValid()) {
            built.joint->setMotor(motor, Joint3D::MotorSlot::Main);
            built.joint->setMotor(motor, Joint3D::MotorSlot::Swing);
        }
    }
}

// The root part places the skeleton: the chain of local transforms from the root of the skeleton down to its bone stays as the pose has it, and every bone with a part takes the transform of its body.
Body3D::Transform Ragdoll3D::readPose(animation3d::Pose3D& pose) const {
    requirePose(pose);
    const std::span<const animation3d::Skeleton3D::Bone> bones = options.skeleton->getBones();
    const std::span<math::Transform3D> local = pose.getLocalTransforms();
    const Built& rootPart = parts[root];
    math::Transform3D chain = local[rootPart.bone];
    for (std::optional<std::size_t> above = bones[rootPart.bone].parent; above; above = bones[*above].parent) {
        chain = local[*above] * chain;
    }

    const math::Transform3D bone = toBone(rootPart, chain.scale);
    const math::Quat rotation = (bone.rotation * chain.rotation.getInverse()).getNormalized();
    const Body3D::Transform placement{.position = bone.position - rotation.rotate(chain.position), .rotation = rotation};
    readParts(local, toTransform(placement));
    return placement;
}

// The bones keep their scale, which bodies lack, and the bones without parts keep their local transforms under the bones above them. A bone under one that is scaled to nothing keeps its position too, since every position there lands on the same place.
void Ragdoll3D::readParts(std::span<math::Transform3D> local, const math::Transform3D& origin) const {
    const std::span<const animation3d::Skeleton3D::Bone> bones = options.skeleton->getBones();
    for (std::size_t bone = 0; bone < bones.size(); ++bone) {
        const math::Transform3D parent = bones[bone].parent ? worlds[*bones[bone].parent] : origin;
        worlds[bone] = parent * local[bone];
        const std::optional<std::size_t> part = partOfBone[bone];
        if (!part || !parts[*part].body.isValid()) {
            continue;
        }

        worlds[bone] = toBone(parts[*part], worlds[bone].scale);
        local[bone].rotation = parent.applyInverseRotation(worlds[bone].rotation);
        if (parent.scale.x != 0.0F && parent.scale.y != 0.0F && parent.scale.z != 0.0F) {
            local[bone].position = parent.applyInverse(worlds[bone].position);
        }
    }
}

void Ragdoll3D::saveState(WorldState3D::Writer& state) const {
    state.write(motorStrength);
    state.write(kinematic);
    state.write(goalSeconds);
    state.writeList(std::span<const Body3D::Transform>(goals));
}

// The bodies and the motors of the joints take their type, their place and their targets back with the state of the simulation.
bool Ragdoll3D::restoreState(WorldState3D::Reader& state) {
    return state.read(motorStrength) && state.read(kinematic) && state.read(goalSeconds) && state.readList(goals);
}

void Ragdoll3D::hashLayout(core::Fnv1a<std::uint64_t>& hash) const {
    hash.mix(kStateKind);
    hash.mix(static_cast<std::uint64_t>(parts.size()));
}

void Ragdoll3D::hashState(core::Fnv1a<std::uint64_t>& hash) const {
    physics::StateBytes::mix(hash, {motorStrength, goalSeconds});
    hash.mix(kinematic ? 1U : 0U);
    hash.mix(static_cast<std::uint64_t>(goals.size()));
    for (const auto& [position, rotation] : goals) {
        physics::StateBytes::mix(hash, {position.x, position.y, position.z, rotation.x, rotation.y, rotation.z, rotation.w});
    }
}

} // namespace haylen::physics3d
