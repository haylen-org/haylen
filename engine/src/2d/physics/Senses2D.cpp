#include "haylen/2d/physics/Senses2D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "haylen/2d/physics/Hearing2D.hpp"
#include "haylen/2d/physics/Sight2D.hpp"
#include "haylen/2d/physics/Simulation2D.hpp"
#include "haylen/2d/physics/World2D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::physics2d {

Senses2D::Senses2D(World2D& owner) : world(owner) {
    if (world.isDestroyed()) {
        throw std::logic_error("The 2D physics world was destroyed.");
    }

    hook = world.addStepHook(World2D::StepPhase::After, [this](float deltaSeconds) { step(deltaSeconds); });
}

Senses2D::~Senses2D() {
    destroy();
}

void Senses2D::destroy() noexcept {
    if (hook == 0) {
        return;
    }

    if (!world.isDestroyed()) {
        world.removeStepHook(hook);
    }
    hook = 0;
    for (Sight2D* sight : sights) {
        sight->senses = nullptr;
    }
    for (Hearing2D* hearing : hearings) {
        hearing->senses = nullptr;
    }
    sights.clear();
    hearings.clear();
    noises.clear();
    perceptions.clear();
}

void Senses2D::requireLive() const {
    if (hook == 0) {
        throw std::logic_error("The senses of the 2D physics world were destroyed.");
    }
}

void Senses2D::reportNoise(const Noise& noise) {
    requireLive();
    if (!noise.position.isFinite()) {
        throw std::invalid_argument("The position of a noise must be a vector of finite numbers.");
    }
    if (!(noise.range > 0.0F) || !std::isfinite(noise.range)) {
        throw std::invalid_argument("The range of a noise must be a finite number of world units above zero.");
    }
    if (!(noise.loudness >= 0.0F && noise.loudness <= 1.0F)) {
        throw std::invalid_argument("The loudness of a noise must be a number from 0 to 1.");
    }
    if (noise.source && (noise.source->getWorld() != &world || !noise.source->isValid())) {
        throw std::invalid_argument("The source of a noise must be a live body of the world of its senses.");
    }

    noises.push_back(noise);
}

void Senses2D::addPerception(ai::Perception& perception) {
    if (std::ranges::find(perceptions, &perception) == perceptions.end()) {
        perceptions.push_back(&perception);
    }
}

// Every perception of a sense keeps the clock of the world, so it forgets on time while its senses rest.
void Senses2D::step(float deltaSeconds) {
    perceptions.clear();
    for (const Sight2D* sight : sights) {
        addPerception(*sight->options.perception);
    }
    for (const Hearing2D* hearing : hearings) {
        addPerception(*hearing->options.perception);
    }

    look();
    listen();
    for (ai::Perception* perception : perceptions) {
        perception->update(deltaSeconds);
    }
}

// The eyes stand where their bodies stand after the step, and the broad phase and the rays of line of sight of every sight go out side by side, since the simulation does not change while the hooks of a step run.
void Senses2D::look() {
    looking.clear();
    for (Sight2D* sight : sights) {
        sight->candidates.clear();
        if (!sight->options.enabled || !sight->options.body.isValid()) {
            sight->visible.clear();
            sight->visibleIds.clear();
            continue;
        }

        const float rotation = sight->options.body.getRotation();
        sight->eyePoint = sight->options.body.getPosition() + sight->options.eye.rotated(rotation);
        sight->lookDirection = sight->options.forward.rotated(rotation);
        looking.push_back(sight);
    }

    const Simulation2D& simulation = world.getSimulation();
    // clang-format off
    const auto see = [this, &simulation](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            Sight2D& sight = *looking[index];
            const std::uint64_t self = sight.options.body.getId();
            simulation.findBodies(sight.eyePoint, sight.getReach(), sight.options.mask, self, sight.nearby);
            for (const Simulation2D::Nearby& found : sight.nearby) {
                sight.candidates.push_back({.id = found.body, .point = found.point, .team = found.category, .visible = false});
            }

            const float halfCosine = math::Math::cos(sight.options.angle * 0.5F);
            for (Sight2D::Candidate& candidate : sight.candidates) {
                const math::Vec2 offset = candidate.point - sight.eyePoint;
                const float distance = offset.getLength();
                const float reach = sight.wasVisible(candidate.id) ? sight.getReach() : sight.options.range;
                if (distance > reach) {
                    continue;
                }
                if (distance <= kTouching) {
                    candidate.visible = true;
                    continue;
                }
                if (math::Vec2::dot(offset / distance, sight.lookDirection) < halfCosine) {
                    continue;
                }

                const std::optional<std::uint64_t> blocker = simulation.castLine(sight.eyePoint, candidate.point, sight.options.occluders, self, self);
                candidate.visible = !blocker || *blocker == candidate.id;
            }
        }
    };
    // clang-format on
    core::JobSystem* jobs = world.getJobs();
    if (jobs != nullptr) {
        jobs->parallelFor(0, looking.size(), kSightChunk, see);
    } else {
        see(0, looking.size());
    }

    for (Sight2D* sight : looking) {
        sight->visible.clear();
        sight->visibleIds.clear();
        ai::Perception& perception = *sight->options.perception;
        for (const Sight2D::Candidate& candidate : sight->candidates) {
            if (!candidate.visible) {
                continue;
            }

            sight->visible.emplace_back(&world, candidate.id);
            sight->visibleIds.push_back(candidate.id);
            perception.report({.target = candidate.id, .sense = ai::Perception::Sense::Sight, .team = candidate.team, .position = {candidate.point.x, candidate.point.y, 0.0F}, .strength = 1.0F});
        }
        std::ranges::sort(sight->visibleIds);
    }
}

// Each hearing measures every noise of the step at its ear, side by side when walls muffle noises, since the rays of occlusion only read the simulation.
void Senses2D::listen() {
    heard.clear();
    for (const Noise& noise : noises) {
        const bool sourced = noise.source && noise.source->isValid();
        const std::optional<std::uint64_t> source = sourced ? std::optional(noise.source->getId()) : std::nullopt;
        const std::uint32_t team = noise.team.value_or(source ? world.getSimulation().getBodyCategory(*source) : ~std::uint32_t{0});
        heard.push_back({.position = noise.position, .range = noise.range, .loudness = noise.loudness, .team = team, .source = source});
    }
    noises.clear();
    for (Hearing2D* hearing : hearings) {
        hearing->strengths.assign(heard.size(), 0.0F);
        if (hearing->options.enabled && hearing->options.body.isValid()) {
            hearing->earPoint = hearing->options.body.getPosition() + hearing->options.ear.rotated(hearing->options.body.getRotation());
        }
    }
    if (heard.empty()) {
        return;
    }

    const Simulation2D& simulation = world.getSimulation();
    // clang-format off
    const auto measure = [this, &simulation](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            Hearing2D& hearing = *hearings[index];
            if (!hearing.options.enabled || !hearing.options.body.isValid()) {
                continue;
            }

            const std::uint64_t self = hearing.options.body.getId();
            for (std::size_t noise = 0; noise < heard.size(); ++noise) {
                const HeardNoise& sound = heard[noise];
                const float distance = math::Vec2::distance(hearing.earPoint, sound.position);
                if ((sound.team & hearing.options.mask) == 0 || distance > hearing.options.range || distance > sound.range) {
                    continue;
                }

                float strength = sound.loudness * (1.0F - distance / sound.range);
                if (hearing.options.occlusion > 0.0F && distance > kTouching) {
                    const bool muffled = simulation.castLine(sound.position, hearing.earPoint, hearing.options.occluders, self, sound.source.value_or(self)).has_value();
                    strength = muffled ? strength * (1.0F - hearing.options.occlusion) : strength;
                }
                hearing.strengths[noise] = strength;
            }
        }
    };
    // clang-format on
    core::JobSystem* jobs = world.getJobs();
    if (jobs != nullptr) {
        jobs->parallelFor(0, hearings.size(), kSightChunk, measure);
    } else {
        measure(0, hearings.size());
    }

    for (Hearing2D* hearing : hearings) {
        ai::Perception& perception = *hearing->options.perception;
        for (std::size_t noise = 0; noise < heard.size(); ++noise) {
            if (hearing->strengths[noise] <= 0.0F) {
                continue;
            }

            const HeardNoise& sound = heard[noise];
            const std::uint64_t target = sound.source.value_or(ai::Perception::kUnknownTarget);
            perception.report({.target = target, .sense = ai::Perception::Sense::Hearing, .team = sound.team, .position = {sound.position.x, sound.position.y, 0.0F}, .strength = hearing->strengths[noise]});
        }
    }
}

} // namespace haylen::physics2d
