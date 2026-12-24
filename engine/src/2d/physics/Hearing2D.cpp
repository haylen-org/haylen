#include "haylen/2d/physics/Hearing2D.hpp"

#include <cmath>
#include <stdexcept>
#include <utility>

#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/Senses2D.hpp"
#include "haylen/2d/physics/Simulation2DClient.hpp"

namespace haylen::physics2d {

Hearing2D::Hearing2D(Senses2D& owner, Options settings) : options(std::move(settings)) {
    owner.requireLive();
    if (options.body.getWorld() != &owner.getWorld() || !options.body.isValid()) {
        throw std::invalid_argument("The body of a 2D hearing must be a live body of the world of its senses.");
    }
    checkRange(options.range);
    checkOcclusion(options.occlusion);
    requireRays(owner, options.occlusion);
    setEar(options.ear);
    if (options.perception == nullptr) {
        options.perception = std::make_shared<ai::Perception>();
    }

    senses = &owner;
    senses->hearings.push_back(this);
    senses->perceptionClock.follow(options.perception);
}

Hearing2D::~Hearing2D() {
    destroy();
}

void Hearing2D::destroy() noexcept {
    if (senses == nullptr) {
        return;
    }

    std::erase(senses->hearings, this);
    senses = nullptr;
}

void Hearing2D::checkRange(float value) {
    if (!(value > 0.0F) || !std::isfinite(value)) {
        throw std::invalid_argument("The range of a 2D hearing must be a finite number of world units above zero.");
    }
}

void Hearing2D::checkOcclusion(float value) {
    if (!(value >= 0.0F && value <= 1.0F)) {
        throw std::invalid_argument("The occlusion of a 2D hearing must be a number from 0 to 1.");
    }
}

// Walls muffle a noise by the lines that they block.
void Hearing2D::requireRays(const Senses2D& owner, float occlusion) {
    const PhysicsWorld2D& world = owner.getWorld();
    world.requireCapability(world.getCapabilities().rayQueries || occlusion == 0.0F, Simulation2DClient::kWithoutRayQueries);
}

bool Hearing2D::isListening() const {
    return options.enabled && options.body.isValid() && options.body.isEnabled();
}

void Hearing2D::setEnabled(bool value) {
    options.enabled = value;
}

void Hearing2D::setRange(float value) {
    checkRange(value);
    options.range = value;
}

void Hearing2D::setEar(math::Vec2 value) {
    if (!value.isFinite()) {
        throw std::invalid_argument("The ear of a 2D hearing must be a vector of finite numbers.");
    }
    options.ear = value;
}

void Hearing2D::setMask(std::uint32_t value) {
    options.mask = value;
}

void Hearing2D::setOcclusion(float value) {
    checkOcclusion(value);
    if (senses != nullptr) {
        requireRays(*senses, value);
    }

    options.occlusion = value;
}

void Hearing2D::setOccluders(std::uint32_t value) {
    options.occluders = value;
}

} // namespace haylen::physics2d
