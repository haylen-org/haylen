#include "haylen/2d/physics/Sight2D.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>
#include <utility>

#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/Senses2D.hpp"
#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics2d {

const math::Color Sight2D::kConeColor = math::Color::fromHex(0xFFCC44CCU);
const math::Color Sight2D::kSeenColor = math::Color::fromHex(0xFF5544EEU);

Sight2D::Sight2D(Senses2D& owner, Options settings) : options(std::move(settings)) {
    owner.requireLive();
    if (options.body.getWorld() != &owner.getWorld() || !options.body.isValid()) {
        throw std::invalid_argument("The body of a 2D sight must be a live body of the world of its senses.");
    }
    owner.getWorld().requireCapability(owner.getWorld().getCapabilities().rayQueries, Simulation2DClient::kWithoutRayQueries);
    owner.getWorld().requireCapability(owner.getWorld().getCapabilities().shapeQueries, Simulation2DClient::kWithoutShapeQueries);
    checkAngle(options.angle);
    checkRange(options.range);
    checkLoseRange(options.loseRange);
    setEye(options.eye);
    setForward(options.forward);
    if (options.perception == nullptr) {
        options.perception = std::make_shared<ai::Perception>();
    }

    senses = &owner;
    senses->sights.push_back(this);
    senses->perceptionClock.follow(options.perception);
}

Sight2D::~Sight2D() {
    destroy();
}

void Sight2D::destroy() noexcept {
    if (senses == nullptr) {
        return;
    }

    std::erase(senses->sights, this);
    senses = nullptr;
    visible.clear();
    visibleIds.clear();
}

void Sight2D::checkAngle(float value) {
    if (!(value > 0.0F && value <= 2.0F * std::numbers::pi_v<float>)) {
        throw std::invalid_argument("The angle of a 2D sight must be a number of radians above 0 and at most two pi.");
    }
}

void Sight2D::checkRange(float value) {
    if (!(value > 0.0F) || !std::isfinite(value)) {
        throw std::invalid_argument("The range of a 2D sight must be a finite number of world units above zero.");
    }
}

void Sight2D::checkLoseRange(std::optional<float> value) const {
    if (value && (!std::isfinite(*value) || *value < options.range)) {
        throw std::invalid_argument("The lose range of a 2D sight must be a finite number of world units at or above its range.");
    }
}

float Sight2D::getReach() const noexcept {
    return options.loseRange.value_or(options.range);
}

bool Sight2D::wasVisible(std::uint64_t id) const noexcept {
    return std::ranges::binary_search(visibleIds, id);
}

bool Sight2D::isLooking() const {
    return options.enabled && options.body.isValid() && options.body.isEnabled();
}

void Sight2D::setEnabled(bool value) {
    options.enabled = value;
}

void Sight2D::setAngle(float value) {
    checkAngle(value);
    options.angle = value;
}

void Sight2D::setRange(float value) {
    checkRange(value);
    if (options.loseRange && *options.loseRange < value) {
        throw std::invalid_argument("The lose range of a 2D sight must be a finite number of world units at or above its range.");
    }
    options.range = value;
}

void Sight2D::setLoseRange(std::optional<float> value) {
    checkLoseRange(value);
    options.loseRange = value;
}

void Sight2D::setEye(math::Vec2 value) {
    if (!value.isFinite()) {
        throw std::invalid_argument("The eye of a 2D sight must be a vector of finite numbers.");
    }
    options.eye = value;
}

void Sight2D::setForward(math::Vec2 value) {
    if (!value.isFinite() || (value.x == 0.0F && value.y == 0.0F)) {
        throw std::invalid_argument("The forward direction of a 2D sight must be a vector of finite numbers that is not zero.");
    }
    options.forward = value / value.getLength();
}

void Sight2D::setMask(std::uint32_t value) {
    options.mask = value;
}

void Sight2D::setOccluders(std::uint32_t value) {
    options.occluders = value;
}

void Sight2D::debugDraw(const debug::DebugDrawClient& target) const {
    if (!options.body.isValid()) {
        throw std::logic_error("The body of the 2D sight was destroyed.");
    }

    const float rotation = options.body.getRotation();
    const math::Vec2 eye = options.body.getPosition() + options.eye.rotated(rotation);
    const math::Vec3 center{eye.x, eye.y, 0.0F};
    const float facing = math::Math::atan2(options.forward.y, options.forward.x) + rotation;
    const float half = options.angle * 0.5F;
    const float width = kLineWidth * target.getUnitSize();
    target.drawArc(center, options.range, width, facing - half, facing + half, kConeColor);
    if (options.angle < 2.0F * std::numbers::pi_v<float>) {
        for (const float edge : {facing - half, facing + half}) {
            const math::Vec2 end = eye + math::Vec2::fromAngle(edge, options.range);
            target.drawLine(center, {end.x, end.y, 0.0F}, width, kConeColor);
        }
    }

    for (const Body2D& body : visible) {
        if (body.isValid()) {
            const math::Vec2 seen = body.getWorldCenter();
            target.drawLine(center, {seen.x, seen.y, 0.0F}, width, kSeenColor);
        }
    }
}

} // namespace haylen::physics2d
