#include "haylen/3d/physics/Sight3D.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>
#include <utility>

#include "3d/physics/QueryValidator3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/Senses3D.hpp"
#include "haylen/3d/physics/Simulation3DClient.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::physics3d {

Sight3D::Sight3D(Senses3D& owner, Options settings) : options(std::move(settings)) {
    owner.requireLive();
    if (options.body.getWorld() != &owner.getWorld() || !options.body.isValid()) {
        throw std::invalid_argument("The body of a 3D sight must be a live body of the world of its senses.");
    }
    const PhysicsWorld3D& world = owner.getWorld();
    world.requireCapability(world.getCapabilities().rayQueries, Simulation3DClient::kWithoutRayQueries);
    world.requireCapability(world.getCapabilities().shapeQueries, Simulation3DClient::kWithoutShapeQueries);
    checkAngle(options.angle);
    checkRange(options.range);
    checkLoseRange(options.loseRange);
    QueryValidator3D::checkPoint("eye of a sight", options.eye);
    setForward(options.forward);
    if (options.perception == nullptr) {
        options.perception = std::make_shared<ai::Perception>();
    }

    senses = &owner;
    senses->sights.push_back(this);
    senses->perceptionClock.follow(options.perception);
}

Sight3D::~Sight3D() {
    destroy();
}

void Sight3D::destroy() noexcept {
    if (senses == nullptr) {
        return;
    }

    std::erase(senses->sights, this);
    senses = nullptr;
    visible.clear();
    visibleIds.clear();
}

void Sight3D::checkAngle(float value) {
    if (!(value > 0.0F && value <= 2.0F * std::numbers::pi_v<float>)) {
        throw std::invalid_argument("The angle of a 3D sight must be a number of radians above 0 and at most two pi.");
    }
}

void Sight3D::checkRange(float value) {
    if (!(value > 0.0F) || value > QueryValidator3D::kMaxCoordinate) {
        throw std::invalid_argument("The range of a 3D sight must be a finite number of meters above zero.");
    }
}

void Sight3D::checkLoseRange(std::optional<float> value) const {
    if (value && (!std::isfinite(*value) || *value < options.range || *value > QueryValidator3D::kMaxCoordinate)) {
        throw std::invalid_argument("The lose range of a 3D sight must be a finite number of meters at or above its range.");
    }
}

float Sight3D::getReach() const noexcept {
    return options.loseRange.value_or(options.range);
}

bool Sight3D::wasVisible(std::uint64_t id) const noexcept {
    return std::ranges::binary_search(visibleIds, id);
}

bool Sight3D::isLooking() const {
    return options.enabled && options.body.isValid() && options.body.isEnabled();
}

void Sight3D::setEnabled(bool value) {
    options.enabled = value;
}

void Sight3D::setAngle(float value) {
    checkAngle(value);
    options.angle = value;
}

void Sight3D::setRange(float value) {
    checkRange(value);
    if (options.loseRange && *options.loseRange < value) {
        throw std::invalid_argument("The lose range of a 3D sight must be a finite number of meters at or above its range.");
    }
    options.range = value;
}

void Sight3D::setLoseRange(std::optional<float> value) {
    checkLoseRange(value);
    options.loseRange = value;
}

void Sight3D::setEye(math::Vec3 value) {
    QueryValidator3D::checkPoint("eye of a sight", value);
    options.eye = value;
}

void Sight3D::setForward(math::Vec3 value) {
    if (!value.isFinite() || value.isZero()) {
        throw std::invalid_argument("The forward direction of a 3D sight must be a vector of finite numbers that is not zero.");
    }
    options.forward = value.getNormalized();
}

void Sight3D::setMask(std::uint32_t value) {
    options.mask = value;
}

void Sight3D::setOccluders(std::uint32_t value) {
    options.occluders = value;
}

// The rim of the cone is a circle around the direction of the eye, at the range along every line from the eye that the cone holds at its edge.
void Sight3D::getDebugLines(std::vector<math::Segment3D>& lines, std::size_t rimSegments) const {
    lines.clear();
    if (!options.body.isValid()) {
        throw std::logic_error("The body of the 3D sight was destroyed.");
    }

    const Body3D::Transform transform = options.body.getTransform();
    const math::Vec3 eye = transform.position + transform.rotation.rotate(options.eye);
    const math::Vec3 forward = transform.rotation.rotate(options.forward);
    const math::Vec3 helper = std::fabs(forward.y) < 0.99F ? math::Vec3::up() : math::Vec3::right();
    const math::Vec3 side = math::Vec3::cross(forward, helper).getNormalized();
    const math::Vec3 lift = math::Vec3::cross(side, forward);
    const float half = options.angle * 0.5F;
    const math::Vec3 center = eye + forward * (options.range * math::Math::cos(half));
    const float radius = options.range * math::Math::sin(half);
    const std::size_t segments = std::max<std::size_t>(rimSegments, 4);

    // clang-format off
    const auto rimAt = [&](std::size_t index) {
        const float around = 2.0F * std::numbers::pi_v<float> * static_cast<float>(index) / static_cast<float>(segments);
        return center + (side * math::Math::cos(around) + lift * math::Math::sin(around)) * radius;
    };
    // clang-format on
    for (std::size_t index = 0; index < segments; ++index) {
        lines.push_back({rimAt(index), rimAt(index + 1)});
    }
    for (std::size_t index = 0; index < 4; ++index) {
        lines.push_back({eye, rimAt(index * segments / 4)});
    }
    for (const Body3D& body : visible) {
        if (body.isValid()) {
            lines.push_back({eye, body.getBounds().getCenter()});
        }
    }
}

} // namespace haylen::physics3d
