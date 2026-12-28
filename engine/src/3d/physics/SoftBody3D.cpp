#include "haylen/3d/physics/SoftBody3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <stdexcept>

#include "3d/physics/WorldSlots3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/Simulation3D.hpp"

namespace haylen::physics3d {

void SoftBody3D::describe(core::TypeBuilder<SoftBody3D>& type) {
    const core::TypeDescriptor::Flags moving{.serialize = true, .animate = true, .inspect = true};
    const core::TypeDescriptor::Flags shown{.inspect = true};
    type.name("SoftBody3D");
    type.validity<&SoftBody3D::isValid>();
    type.property<&SoftBody3D::getVertexCount>("vertexCount", {.flags = shown});
    type.property<&SoftBody3D::isAwake, &SoftBody3D::setAwake>("awake", {.flags = shown});
    type.property<&SoftBody3D::getIterations, &SoftBody3D::setIterations>("iterations", {.flags = {.serialize = true, .inspect = true}});
    type.property<&SoftBody3D::getPressure, &SoftBody3D::setPressure>("pressure", {.flags = moving, .unit = "pascal cubic meters"});
    type.property<&SoftBody3D::getLinearDamping, &SoftBody3D::setLinearDamping>("linearDamping", {.flags = moving});
    type.property<&SoftBody3D::getMaxLinearSpeed, &SoftBody3D::setMaxLinearSpeed>("maxLinearSpeed", {.flags = moving, .unit = "meters per second"});
    type.property<&SoftBody3D::getGravityScale, &SoftBody3D::setGravityScale>("gravityScale", {.flags = moving});
    type.property<&SoftBody3D::getFriction, &SoftBody3D::setFriction>("friction", {.flags = moving});
    type.property<&SoftBody3D::getRestitution, &SoftBody3D::setRestitution>("restitution", {.flags = moving});
    type.property<&SoftBody3D::getVertexRadius, &SoftBody3D::setVertexRadius>("vertexRadius", {.flags = moving, .unit = "meters"});
    type.property<&SoftBody3D::getVolume>("volume", {.flags = shown, .unit = "cubic meters"});
}

void SoftBody3D::Options::validate(std::string_view backend) const {
    if (shape == nullptr) {
        throw std::invalid_argument("A 3D soft body needs a template, the option \"shape\".");
    }

    if (shape->getBackendName() != backend) {
        throw std::invalid_argument(std::format("The template of a 3D soft body was made by the 3D physics backend \"{}\", and the world takes only templates of its own backend \"{}\".", shape->getBackendName(), backend));
    }

    if (!Body3D::holdsPlace(position)) {
        throw std::invalid_argument("The position of a 3D soft body must be a point of three finite numbers within a billion kilometers of the origin.");
    }

    const float length = rotation.getLength();
    if (!std::isfinite(length) || std::abs(length - 1.0F) > 1.0e-3F) {
        throw std::invalid_argument("The rotation of a 3D soft body must be a rotation, a quaternion of length one.");
    }

    if (iterations < 1 || iterations > kMaxIterations) {
        throw std::invalid_argument(std::format("The iterations of a 3D soft body take 1 to {}.", kMaxIterations));
    }

    const std::array<float, 6> amounts{pressure, linearDamping, maxLinearSpeed, friction, restitution, vertexRadius};
    if (!std::ranges::all_of(amounts, [](float each) { return std::isfinite(each) && each >= 0.0F; }) || !std::isfinite(gravityScale)) {
        throw std::invalid_argument("The pressure, linear damping, max linear speed, friction, restitution and vertex radius of a 3D soft body must be finite numbers of zero or more, and its gravity scale a finite number.");
    }
}

PhysicsWorld3D& SoftBody3D::checkedWorld() const {
    if (world == nullptr || !WorldSlots3D::isLive(key)) {
        throw std::logic_error("The 3D physics world of the soft body was destroyed.");
    }

    if (!world->getSimulation().isSoftBodyValid(id)) {
        throw std::logic_error("The 3D soft body was destroyed.");
    }

    return *world;
}

bool SoftBody3D::isValid() const noexcept {
    return world != nullptr && WorldSlots3D::isLive(key) && world->simulation->isSoftBodyValid(id);
}

void SoftBody3D::destroy() {
    if (!isValid()) {
        return;
    }

    world->destroySoftBody(id);
}

std::shared_ptr<const SoftBodyShape3D> SoftBody3D::getShape() const {
    return checkedWorld().getSimulation().getSoftBodyShape(id);
}

std::size_t SoftBody3D::getVertexCount() const {
    return getShape()->getVertexCount();
}

math::Box3D SoftBody3D::getBounds() const {
    return checkedWorld().getSimulation().getSoftBodyBounds(id);
}

bool SoftBody3D::isAwake() const {
    return checkedWorld().getSimulation().isSoftBodyAwake(id);
}

void SoftBody3D::setAwake(bool value) {
    checkedWorld().changeSimulation().setSoftBodyAwake(id, value);
}

int SoftBody3D::getIterations() const {
    return checkedWorld().getSimulation().getSoftBodyIterations(id);
}

void SoftBody3D::setIterations(int value) {
    PhysicsWorld3D& owner = checkedWorld();
    if (value < 1 || value > kMaxIterations) {
        throw std::invalid_argument(std::format("The iterations of a 3D soft body take 1 to {}.", kMaxIterations));
    }

    owner.changeSimulation().setSoftBodyIterations(id, value);
}

float SoftBody3D::getValue(Value which) const {
    return checkedWorld().getSimulation().getSoftBodyValue(id, which);
}

// Every number of a soft body is zero or more, but the gravity scale, which turns gravity around below zero.
void SoftBody3D::setValue(Value which, std::string_view name, float value) {
    PhysicsWorld3D& owner = checkedWorld();
    const bool signedValue = which == Value::GravityScale;
    if (!std::isfinite(value) || (!signedValue && value < 0.0F)) {
        throw std::invalid_argument(std::format("The {} of a 3D soft body must be a finite number{}.", name, signedValue ? "" : " of zero or more"));
    }

    owner.changeSimulation().setSoftBodyValue(id, which, value);
}

float SoftBody3D::getPressure() const {
    return getValue(Value::Pressure);
}

void SoftBody3D::setPressure(float value) {
    setValue(Value::Pressure, "pressure", value);
}

float SoftBody3D::getLinearDamping() const {
    return getValue(Value::LinearDamping);
}

void SoftBody3D::setLinearDamping(float value) {
    setValue(Value::LinearDamping, "linear damping", value);
}

float SoftBody3D::getMaxLinearSpeed() const {
    return getValue(Value::MaxLinearSpeed);
}

void SoftBody3D::setMaxLinearSpeed(float value) {
    setValue(Value::MaxLinearSpeed, "max linear speed", value);
}

float SoftBody3D::getGravityScale() const {
    return getValue(Value::GravityScale);
}

void SoftBody3D::setGravityScale(float value) {
    setValue(Value::GravityScale, "gravity scale", value);
}

float SoftBody3D::getFriction() const {
    return getValue(Value::Friction);
}

void SoftBody3D::setFriction(float value) {
    setValue(Value::Friction, "friction", value);
}

float SoftBody3D::getRestitution() const {
    return getValue(Value::Restitution);
}

void SoftBody3D::setRestitution(float value) {
    setValue(Value::Restitution, "restitution", value);
}

float SoftBody3D::getVertexRadius() const {
    return getValue(Value::VertexRadius);
}

void SoftBody3D::setVertexRadius(float value) {
    setValue(Value::VertexRadius, "vertex radius", value);
}

float SoftBody3D::getVolume() const {
    return getValue(Value::Volume);
}

CollisionFilter3D SoftBody3D::getFilter() const {
    return checkedWorld().getSimulation().getSoftBodyFilter(id);
}

void SoftBody3D::setFilter(const CollisionFilter3D& value) {
    checkedWorld().changeSimulation().setSoftBodyFilter(id, value);
}

void SoftBody3D::requireVertex(std::uint32_t vertex) const {
    const std::size_t count = getVertexCount();
    if (vertex >= count) {
        throw std::out_of_range(std::format("The 3D soft body has {} vertices, and the call names a vertex past the last one.", count));
    }
}

void SoftBody3D::requireValues(std::size_t count) const {
    const std::size_t needed = getVertexCount() * 3;
    if (count < needed) {
        throw std::invalid_argument(std::format("The vertices of the 3D soft body take {} floats, three for each vertex, and the values hold {}.", needed, count));
    }
}

void SoftBody3D::readVertices(VertexData which, std::span<float> values) const {
    const PhysicsWorld3D& owner = checkedWorld();
    requireValues(values.size());
    owner.getSimulation().readSoftBodyVertices(id, which, values);
}

void SoftBody3D::writeVelocities(std::span<const float> values) {
    PhysicsWorld3D& owner = checkedWorld();
    requireValues(values.size());
    const std::span<const float> used = values.first(getVertexCount() * 3);
    if (!std::ranges::all_of(used, [](float each) { return std::isfinite(each); })) {
        throw std::invalid_argument("The velocities of the vertices of a 3D soft body must be finite numbers.");
    }

    owner.changeSimulation().writeSoftBodyVelocities(id, used);
}

bool SoftBody3D::isPinned(std::uint32_t vertex) const {
    const PhysicsWorld3D& owner = checkedWorld();
    requireVertex(vertex);
    return owner.getSimulation().isSoftBodyVertexPinned(id, vertex);
}

// A vertex that stops being pinned also stops following its body.
void SoftBody3D::setPinned(std::uint32_t vertex, bool value) {
    PhysicsWorld3D& owner = checkedWorld();
    requireVertex(vertex);
    if (!value) {
        owner.detachSoftVertex(id, vertex);
    }

    owner.changeSimulation().setSoftBodyVertexPinned(id, vertex, value);
}

void SoftBody3D::moveVertices(std::span<const std::uint32_t> vertices, std::span<const float> targets, float seconds) {
    PhysicsWorld3D& owner = checkedWorld();
    if (!std::isfinite(seconds) || seconds <= 0.0F) {
        throw std::invalid_argument("A 3D soft body moves its pinned vertices over a time above zero.");
    }

    if (targets.size() < vertices.size() * 3 || !std::ranges::all_of(targets.first(vertices.size() * 3), [](float each) { return std::isfinite(each); })) {
        throw std::invalid_argument("The targets of the pinned vertices of a 3D soft body take three finite numbers for each vertex.");
    }

    Simulation3D& simulation = owner.changeSimulation();
    for (const std::uint32_t vertex : vertices) {
        requireVertex(vertex);
        if (!simulation.isSoftBodyVertexPinned(id, vertex)) {
            throw std::invalid_argument("Only a pinned vertex of a 3D soft body moves to a target. Pin each vertex before it moves.");
        }
    }

    for (std::size_t index = 0; index < vertices.size(); ++index) {
        const math::Vec3 target{targets[index * 3], targets[index * 3 + 1], targets[index * 3 + 2]};
        simulation.moveSoftBodyVertex(id, vertices[index], target, seconds);
    }
}

void SoftBody3D::attach(std::uint32_t vertex, const Body3D& body) {
    PhysicsWorld3D& owner = checkedWorld();
    requireVertex(vertex);
    if (body.getWorldKey() != key || !owner.getSimulation().isBodyValid(body.getId())) {
        throw std::invalid_argument("A vertex of a 3D soft body attaches to a live body of its own world.");
    }

    owner.attachSoftVertex(id, vertex, body);
}

void SoftBody3D::detach(std::uint32_t vertex) {
    PhysicsWorld3D& owner = checkedWorld();
    requireVertex(vertex);
    owner.detachSoftVertex(id, vertex);
}

void SoftBody3D::applyWind(math::Vec3 air, float drag, bool acceleration, float deltaSeconds) {
    PhysicsWorld3D& owner = checkedWorld();
    if (!air.isFinite() || !std::isfinite(drag) || drag < 0.0F || !std::isfinite(deltaSeconds) || deltaSeconds < 0.0F) {
        throw std::invalid_argument("The wind on a 3D soft body takes a finite air velocity and a drag and a time of zero or more.");
    }

    owner.changeSimulation().blowSoftBody(id, air, drag, acceleration, deltaSeconds);
}

void SoftBody3D::skin(std::span<const math::Mat4> joints, bool hard) {
    PhysicsWorld3D& owner = checkedWorld();
    const std::size_t expected = getShape()->getJointCount();
    if (joints.size() != expected) {
        throw std::invalid_argument(std::format("The template of the 3D soft body skins its vertices to {} joints, and the skin received {} matrices.", expected, joints.size()));
    }

    for (const math::Mat4& joint : joints) {
        if (!std::ranges::all_of(joint.values, [](float value) { return std::isfinite(value); })) {
            throw std::invalid_argument("The matrices of the joints of a 3D soft body must hold finite numbers.");
        }
    }

    owner.changeSimulation().skinSoftBody(id, joints, hard);
}

} // namespace haylen::physics3d
