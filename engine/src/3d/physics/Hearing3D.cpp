#include "haylen/3d/physics/Hearing3D.hpp"

#include <stdexcept>
#include <utility>

#include "3d/physics/QueryValidator3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/Senses3D.hpp"
#include "haylen/3d/physics/Simulation3DClient.hpp"

namespace haylen::physics3d {

Hearing3D::Hearing3D(Senses3D& owner, Options settings) : options(std::move(settings)) {
    owner.requireLive();
    if (options.body.getWorld() != &owner.getWorld() || !options.body.isValid()) {
        throw std::invalid_argument("The body of a 3D hearing must be a live body of the world of its senses.");
    }
    checkRange(options.range);
    checkOcclusion(options.occlusion);
    requireRays(owner, options.occlusion);
    QueryValidator3D::checkPoint("ear of a hearing", options.ear);
    if (options.perception == nullptr) {
        options.perception = std::make_shared<ai::Perception>();
    }

    senses = &owner;
    senses->hearings.push_back(this);
    senses->perceptionClock.follow(options.perception);
}

Hearing3D::~Hearing3D() {
    destroy();
}

void Hearing3D::destroy() noexcept {
    if (senses == nullptr) {
        return;
    }

    std::erase(senses->hearings, this);
    senses = nullptr;
}

void Hearing3D::checkRange(float value) {
    if (!(value > 0.0F) || value > QueryValidator3D::kMaxCoordinate) {
        throw std::invalid_argument("The range of a 3D hearing must be a finite number of meters above zero.");
    }
}

void Hearing3D::checkOcclusion(float value) {
    if (!(value >= 0.0F && value <= 1.0F)) {
        throw std::invalid_argument("The occlusion of a 3D hearing must be a number from 0 to 1.");
    }
}

// Walls muffle a noise by the rays that they block.
void Hearing3D::requireRays(const Senses3D& owner, float occlusion) {
    const PhysicsWorld3D& world = owner.getWorld();
    world.requireCapability(world.getCapabilities().rayQueries || occlusion == 0.0F, Simulation3DClient::kWithoutRayQueries);
}

bool Hearing3D::isListening() const {
    return options.enabled && options.body.isValid() && options.body.isEnabled();
}

void Hearing3D::setEnabled(bool value) {
    options.enabled = value;
}

void Hearing3D::setRange(float value) {
    checkRange(value);
    options.range = value;
}

void Hearing3D::setEar(math::Vec3 value) {
    QueryValidator3D::checkPoint("ear of a hearing", value);
    options.ear = value;
}

void Hearing3D::setMask(std::uint32_t value) {
    options.mask = value;
}

void Hearing3D::setOcclusion(float value) {
    checkOcclusion(value);
    if (senses != nullptr) {
        requireRays(*senses, value);
    }

    options.occlusion = value;
}

void Hearing3D::setOccluders(std::uint32_t value) {
    options.occluders = value;
}

} // namespace haylen::physics3d
