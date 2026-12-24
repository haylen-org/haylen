#include "haylen/3d/physics/SoundOcclusion3D.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/3d/physics/PhysicsQueryFilter3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/Simulation3DClient.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Ray3D.hpp"

namespace haylen::physics3d {

SoundOcclusion3D::SoundOcclusion3D(PhysicsWorld3D& owner, audio::MixerClient sounds, Options settings) : world(owner), mixer(sounds), options(std::move(settings)) {
    if (world.isDestroyed()) {
        throw std::logic_error("The 3D physics world was destroyed.");
    }

    check(options);
    world.requireCapability(world.getCapabilities().rayQueries, Simulation3DClient::kWithoutRayQueries);
    hook = world.addStepHook(PhysicsWorld3D::StepPhase::After, [this](float deltaSeconds) { update(deltaSeconds); });
    ending = world.addDestroyHook([this] { destroy(); });
}

SoundOcclusion3D::~SoundOcclusion3D() {
    destroy();
}

void SoundOcclusion3D::destroy() noexcept {
    if (destroyed) {
        return;
    }

    destroyed = true;
    hook.disconnect();
    ending.disconnect();
    for (const Followed& followed : voices) {
        clear(followed.voice);
    }

    voices.clear();
}

void SoundOcclusion3D::check(const Options& value) const {
    if (!(value.direct >= 0.0F && value.direct <= 1.0F) || !(value.reverb >= 0.0F && value.reverb <= 1.0F)) {
        throw std::invalid_argument("A 3D sound occlusion needs a \"direct\" and a \"reverb\" from 0 to 1.");
    }

    if (!std::isfinite(value.spread) || value.spread < 0.0F) {
        throw std::invalid_argument("A 3D sound occlusion needs a \"spread\" of 0 meters or more.");
    }

    if (!std::isfinite(value.smoothing) || value.smoothing < 0.0F) {
        throw std::invalid_argument("A 3D sound occlusion needs a \"smoothing\" of 0 seconds or more.");
    }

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

void SoundOcclusion3D::add(HaylenHandle voice) {
    if (destroyed) {
        throw std::logic_error("The 3D sound occlusion was destroyed.");
    }

    if (!findWorldEmitter(voice)) {
        throw std::invalid_argument("A 3D sound occlusion follows only a voice that plays in the world of a 3D scene. Give the voice a \"position\" with a \"z\".");
    }

    if (!has(voice)) {
        voices.push_back({.voice = voice});
    }
}

void SoundOcclusion3D::remove(HaylenHandle voice) {
    const auto found = std::ranges::find(voices, voice, &Followed::voice);
    if (found == voices.end()) {
        return;
    }

    voices.erase(found);
    clear(voice);
}

bool SoundOcclusion3D::has(HaylenHandle voice) const noexcept {
    return std::ranges::find(voices, voice, &Followed::voice) != voices.end();
}

float SoundOcclusion3D::getBlocked(HaylenHandle voice) const noexcept {
    const auto found = std::ranges::find(voices, voice, &Followed::voice);
    return found != voices.end() ? found->blocked : 0.0F;
}

// The voice that ends keeps no occlusion to clear, and a voice that still plays sounds open again.
void SoundOcclusion3D::clear(HaylenHandle voice) noexcept {
    if (!findWorldEmitter(voice)) {
        return;
    }

    mixer.setOcclusion(voice, {});
}

// A mixer answers `notFound` for the emitter of a voice that is not positional.
std::optional<audio::SpatializerClient::Emitter> SoundOcclusion3D::findWorldEmitter(HaylenHandle voice) const {
    if (!mixer.isActive(voice)) {
        return std::nullopt;
    }

    try {
        const audio::SpatializerClient::Emitter emitter = mixer.getEmitter(voice);
        return emitter.space == audio::SpatializerClient::Space::World ? std::optional(emitter) : std::nullopt;
    } catch (const core::ContractError& error) {
        if (error.getResult() != HAYLEN_RESULT_NOT_FOUND) {
            throw;
        }

        return std::nullopt;
    }
}

void SoundOcclusion3D::dropEnded() {
    targets.clear();
    std::size_t kept = 0;
    for (std::size_t index = 0; index < voices.size(); ++index) {
        const std::optional<audio::SpatializerClient::Emitter> emitter = findWorldEmitter(voices[index].voice);
        if (!emitter) {
            continue;
        }

        voices[kept] = voices[index];
        targets.push_back(emitter->position);
        ++kept;
    }

    voices.resize(kept);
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
    dropEnded();
    if (voices.empty()) {
        return;
    }

    // A body to ignore that the world destroyed since can block no sound.
    std::erase_if(options.ignore, [](const Body3D& body) { return !body.isValid(); });

    // The four side points of a voice lie across the line from the listener, so they hide behind the edges of an obstacle the way the voice would.
    const math::Vec3 listener = mixer.getListener().position;
    batch.resize(voices.size() * kRaysPerVoice);
    for (std::size_t index = 0; index < voices.size(); ++index) {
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

    // The blocked share moves toward the share of this step by the time that passed, so the change takes about `smoothing` seconds at any step rate.
    const float follow = options.smoothing > 0.0F ? 1.0F - math::Math::exp(-deltaSeconds / options.smoothing) : 1.0F;
    for (std::size_t index = 0; index < voices.size(); ++index) {
        std::size_t hits = 0;
        for (std::size_t ray = 0; ray < kRaysPerVoice; ++ray) {
            hits += batch.getHit(index * kRaysPerVoice + ray).has_value() ? 1U : 0U;
        }

        Followed& followed = voices[index];
        const float share = static_cast<float>(hits) / static_cast<float>(kRaysPerVoice);
        followed.blocked += (share - followed.blocked) * follow;
        mixer.setOcclusion(followed.voice, {.direct = followed.blocked * options.direct, .reverb = followed.blocked * options.reverb});
    }
}

} // namespace haylen::physics3d
