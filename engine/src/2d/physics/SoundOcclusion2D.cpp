#include "haylen/2d/physics/SoundOcclusion2D.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/2d/physics/PhysicsQueryFilter2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/math/Ray2D.hpp"
#include "haylen/math/Vec3.hpp"
#include "physics/OccludedVoices.hpp"

namespace haylen::physics2d {

SoundOcclusion2D::SoundOcclusion2D(PhysicsWorld2D& owner, audio::MixerClient sounds, Options settings) : world(owner), mixer(sounds), options(std::move(settings)), voices(std::make_unique<physics::OccludedVoices>(sounds, audio::SpatializerClient::Space::Plane)) {
    if (world.isDestroyed()) {
        throw std::logic_error("The 2D physics world was destroyed.");
    }

    check(options);
    world.requireCapability(world.getCapabilities().rayQueries, Simulation2DClient::kWithoutRayQueries);
    hook = world.addStepHook(PhysicsWorld2D::StepPhase::After, [this](float deltaSeconds) { update(deltaSeconds); });
    ending = world.addDestroyHook([this] { remove(); });
}

SoundOcclusion2D::~SoundOcclusion2D() {
    remove();
}

void SoundOcclusion2D::remove() noexcept {
    if (destroyed) {
        return;
    }

    destroyed = true;
    hook.disconnect();
    ending.disconnect();
    voices->clear();
}

void SoundOcclusion2D::check(const Options& value) const {
    physics::OccludedVoices::check("2D", "world units", value.direct, value.reverb, value.spread, value.smoothing);
    const bool foreign = std::ranges::any_of(value.ignore, [this](const Body2D& body) { return body.getWorldKey() != world.getKey() || !body.isValid(); });
    if (foreign) {
        throw std::invalid_argument("A 2D sound occlusion ignores only live bodies of its world.");
    }
}

// A body to ignore that the world destroyed since can block no sound, so it leaves the options.
void SoundOcclusion2D::setOptions(Options value) {
    std::erase_if(value.ignore, [this](const Body2D& body) { return !body.isValid() && std::ranges::find(options.ignore, body) != options.ignore.end(); });
    check(value);
    options = std::move(value);
}

void SoundOcclusion2D::addVoice(HaylenHandle voice) {
    if (destroyed) {
        throw std::logic_error("The 2D sound occlusion was removed.");
    }

    if (!voices->canFollow(voice)) {
        throw std::invalid_argument("A 2D sound occlusion follows only a voice that plays in the plane of a 2D scene. Place the voice with \"x\" and \"y\" instead of a \"position\".");
    }

    voices->add(voice);
}

void SoundOcclusion2D::removeVoice(HaylenHandle voice) {
    voices->remove(voice);
}

bool SoundOcclusion2D::hasVoice(HaylenHandle voice) const noexcept {
    return voices->has(voice);
}

std::size_t SoundOcclusion2D::size() const noexcept {
    return voices->size();
}

float SoundOcclusion2D::getBlocked(HaylenHandle voice) const noexcept {
    return voices->getBlocked(voice);
}

void SoundOcclusion2D::aim(std::size_t index, math::Vec2 listener, math::Vec2 target) {
    const math::Vec2 offset = target - listener;
    const float distance = offset.getLength();
    const float margin = kEndMargin * world.getPixelsPerMeter();
    if (distance <= margin) {
        batch.setRay(index, {.origin = listener, .direction = {1.0F, 0.0F}, .length = 0.0F});
        return;
    }

    batch.setRay(index, {.origin = listener, .direction = offset / distance, .length = distance - margin});
}

void SoundOcclusion2D::update(float deltaSeconds) {
    const std::span<const math::Vec3> targets = voices->readPlaces();
    if (targets.empty()) {
        return;
    }

    // A body to ignore that the world destroyed since can block no sound.
    std::erase_if(options.ignore, [](const Body2D& body) { return !body.isValid(); });

    // The side points of a voice lie across the line from the listener, so they hide behind the edges of an obstacle the way the voice would.
    const math::Vec3 ears = mixer.getListener().position;
    const math::Vec2 listener{ears.x, ears.y};
    batch.resize(targets.size() * kRaysPerVoice);
    for (std::size_t index = 0; index < targets.size(); ++index) {
        const math::Vec2 target{targets[index].x, targets[index].y};
        const math::Vec2 line = (target - listener).getNormalized();
        const math::Vec2 side = math::Vec2{-line.y, line.x} * options.spread;

        const std::size_t first = index * kRaysPerVoice;
        aim(first, listener, target);
        aim(first + 1, listener, target + side);
        aim(first + 2, listener, target - side);
        aim(first + 3, listener, target + side * 0.5F);
        aim(first + 4, listener, target - side * 0.5F);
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

} // namespace haylen::physics2d
