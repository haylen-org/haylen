#include "haylen/3d/physics/SoundOcclusion3D.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/3d/physics/PhysicsQueryFilter3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/Simulation3DClient.hpp"
#include "haylen/math/Ray3D.hpp"
#include "physics/OccludedVoices.hpp"

namespace haylen::physics3d {

SoundOcclusion3D::SoundOcclusion3D(PhysicsWorld3D& owner, audio::MixerClient sounds, Options settings) : world(owner), mixer(sounds), options(std::move(settings)), voices(std::make_unique<physics::OccludedVoices>(sounds, audio::SpatializerClient::Space::World)) {
    if (world.isDestroyed()) {
        throw std::logic_error("The 3D physics world was destroyed.");
    }

    check(options);
    world.requireCapability(world.getCapabilities().rayQueries, Simulation3DClient::kWithoutRayQueries);
    hook = world.addStepHook(PhysicsWorld3D::StepPhase::After, [this](float deltaSeconds) { update(deltaSeconds); });
    ending = world.addDestroyHook([this] { remove(); });
}

SoundOcclusion3D::~SoundOcclusion3D() {
    remove();
}

void SoundOcclusion3D::remove() noexcept {
    if (destroyed) {
        return;
    }

    destroyed = true;
    hook.disconnect();
    ending.disconnect();
    voices->clear();
}

void SoundOcclusion3D::check(const Options& value) const {
    physics::OccludedVoices::check("3D", "meters", value.direct, value.reverb, value.spread, value.smoothing);
    const bool foreign = std::ranges::any_of(value.ignore, [this](const Body3D& body) { return body.getWorldKey() != world.getKey() || !body.isValid(); });
    if (foreign) {
        throw std::invalid_argument("A 3D sound occlusion ignores only live bodies of its world.");
    }
}

// A body to ignore that the world destroyed since can block no sound, so it leaves the options.
void SoundOcclusion3D::setOptions(Options value) {
    std::erase_if(value.ignore, [this](const Body3D& body) { return !body.isValid() && std::ranges::find(options.ignore, body) != options.ignore.end(); });
    check(value);
    options = std::move(value);
}

void SoundOcclusion3D::addVoice(HaylenHandle voice) {
    if (destroyed) {
        throw std::logic_error("The 3D sound occlusion was removed.");
    }

    if (!voices->canFollow(voice)) {
        throw std::invalid_argument("A 3D sound occlusion follows only a voice that plays in the world of a 3D scene. Give the voice a \"position\" with a \"z\".");
    }

    voices->add(voice);
}

void SoundOcclusion3D::removeVoice(HaylenHandle voice) {
    voices->remove(voice);
}

bool SoundOcclusion3D::hasVoice(HaylenHandle voice) const noexcept {
    return voices->has(voice);
}

std::size_t SoundOcclusion3D::size() const noexcept {
    return voices->size();
}

float SoundOcclusion3D::getBlocked(HaylenHandle voice) const noexcept {
    return voices->getBlocked(voice);
}

void SoundOcclusion3D::aim(std::size_t index, math::Vec3 listener, math::Vec3 target) {
    const math::Vec3 offset = target - listener;
    const float distance = offset.getLength();
    if (distance <= kEndMargin) {
        batch.setRay(index, {.origin = listener, .direction = math::Vec3::forward(), .length = 0.0F});
        return;
    }

    batch.setRay(index, {.origin = listener, .direction = offset / distance, .length = distance - kEndMargin});
}

void SoundOcclusion3D::update(float deltaSeconds) {
    const std::span<const math::Vec3> targets = voices->readPlaces();
    if (targets.empty()) {
        return;
    }

    // A body to ignore that the world destroyed since can block no sound.
    std::erase_if(options.ignore, [](const Body3D& body) { return !body.isValid(); });

    // The four side points of a voice lie across the line from the listener, so they hide behind the edges of an obstacle the way the voice would.
    const math::Vec3 listener = mixer.getListener().position;
    batch.resize(targets.size() * kRaysPerVoice);
    for (std::size_t index = 0; index < targets.size(); ++index) {
        const math::Vec3 target = targets[index];
        const math::Vec3 offset = target - listener;
        const math::Vec3 line = offset.getLengthSquared() > 0.0F ? offset / offset.getLength() : math::Vec3::forward();
        const math::Vec3 across = std::fabs(math::Vec3::dot(line, math::Vec3::up())) < 0.99F ? math::Vec3::cross(line, math::Vec3::up()) : math::Vec3::cross(line, math::Vec3::right());
        const math::Vec3 side = across / across.getLength() * options.spread;
        const math::Vec3 lift = math::Vec3::cross(side, line);

        const std::size_t first = index * kRaysPerVoice;
        aim(first, listener, target);
        aim(first + 1, listener, target + side);
        aim(first + 2, listener, target - side);
        aim(first + 3, listener, target + lift);
        aim(first + 4, listener, target - lift);
    }

    world.raycastBatch(batch, {.mask = options.mask, .sensors = options.sensors, .ignore = options.ignore});

    const float follow = physics::OccludedVoices::getFollow(deltaSeconds, options.smoothing);
    for (std::size_t index = 0; index < targets.size(); ++index) {
        std::size_t hits = 0;
        for (std::size_t ray = 0; ray < kRaysPerVoice; ++ray) {
            hits += batch.getHit(index * kRaysPerVoice + ray).has_value() ? 1U : 0U;
        }

        voices->apply(index, static_cast<float>(hits) / static_cast<float>(kRaysPerVoice), follow, options.direct, options.reverb);
    }
}

} // namespace haylen::physics3d
