#include "haylen/3d/physics/Senses3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <span>
#include <stdexcept>

#include "3d/physics/QueryValidator3D.hpp"
#include "haylen/3d/physics/Hearing3D.hpp"
#include "haylen/3d/physics/Sight3D.hpp"
#include "haylen/3d/physics/World.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Ray3D.hpp"

namespace haylen::physics3d {

Senses3D::Senses3D(World& owner) : world(owner) {
    if (world.isDestroyed()) {
        throw std::logic_error("The 3D physics world was destroyed.");
    }

    hook = world.addStepHook(World::StepPhase::After, [this](float deltaSeconds) { step(deltaSeconds); });
    originHook = world.addOriginHook([this](math::Vec3 offset) { shift(offset); });
}

Senses3D::~Senses3D() {
    destroy();
}

void Senses3D::destroy() noexcept {
    if (hook == 0) {
        return;
    }

    world.removeStepHook(hook);
    world.removeOriginHook(originHook);
    hook = 0;
    originHook = 0;
    for (Sight3D* sight : sights) {
        sight->senses = nullptr;
    }
    for (Hearing3D* hearing : hearings) {
        hearing->senses = nullptr;
    }
    sights.clear();
    hearings.clear();
    noises.clear();
    perceptions.clear();
}

void Senses3D::requireLive() const {
    if (hook == 0) {
        throw std::logic_error("The senses of the 3D physics world were destroyed.");
    }
}

void Senses3D::reportNoise(const Noise& noise) {
    requireLive();
    QueryValidator3D::checkPoint("position of a noise", noise.position);
    if (!(noise.range > 0.0F) || noise.range > QueryValidator3D::kMaxCoordinate) {
        throw std::invalid_argument("The range of a noise must be a finite number of meters above zero.");
    }
    if (!(noise.loudness >= 0.0F && noise.loudness <= 1.0F)) {
        throw std::invalid_argument("The loudness of a noise must be a number from 0 to 1.");
    }
    if (noise.source && (noise.source->getWorld() != &world || !noise.source->isValid())) {
        throw std::invalid_argument("The source of a noise must be a live body of the world of its senses.");
    }

    noises.push_back(noise);
}

void Senses3D::addPerception(ai::Perception& perception) {
    if (std::ranges::find(perceptions, &perception) == perceptions.end()) {
        perceptions.push_back(&perception);
    }
}

// Every perception of a sense keeps the clock of the world, so it forgets on time while its senses rest.
void Senses3D::step(float deltaSeconds) {
    collectPerceptions();
    look();
    listen();
    for (ai::Perception* perception : perceptions) {
        perception->update(deltaSeconds);
    }
}

// What the agents remember moves with the bodies, and so do the noises that the next step hears.
void Senses3D::shift(math::Vec3 offset) {
    collectPerceptions();
    for (ai::Perception* perception : perceptions) {
        perception->shiftOrigin(math::DVec3::fromVec3(offset));
    }

    for (Noise& noise : noises) {
        noise.position -= offset;
    }

    for (Sight3D* sight : sights) {
        sight->eyePoint -= offset;
    }
}

void Senses3D::collectPerceptions() {
    perceptions.clear();
    for (const Sight3D* sight : sights) {
        addPerception(*sight->options.perception);
    }
    for (const Hearing3D* hearing : hearings) {
        addPerception(*hearing->options.perception);
    }
}

// The eyes stand where their bodies stand after the step, the broad phase finds the bodies near each eye, and the rays of line of sight of every sight go out side by side, since the simulation does not change while its hooks run.
void Senses3D::look() {
    Simulation& simulation = world.getSimulation();
    looking.clear();
    for (Sight3D* sight : sights) {
        sight->candidates.clear();
        if (!sight->options.enabled || !sight->options.body.isValid()) {
            sight->visible.clear();
            sight->visibleIds.clear();
            continue;
        }

        const Body::Transform transform = simulation.getBodyTransform(sight->options.body.getId());
        sight->eyePoint = transform.position + transform.rotation.rotate(sight->options.eye);
        sight->lookDirection = transform.rotation.rotate(sight->options.forward);
        looking.push_back(sight);
    }

    // clang-format off
    const auto findNearby = [&simulation, this](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            Sight3D& sight = *looking[index];
            const Simulation::BodyId self = sight.options.body.getId();
            const float reach = sight.getReach();
            const math::Box3D area{sight.eyePoint - math::Vec3{reach, reach, reach}, sight.eyePoint + math::Vec3{reach, reach, reach}};
            simulation.overlapBounds(area, {.mask = sight.options.mask, .sensors = false, .ignored = std::span(&self, 1)}, sight.nearby);
        }
    };
    // clang-format on
    core::JobSystem* jobs = world.jobs;
    if (jobs != nullptr) {
        jobs->parallelFor(0, looking.size(), kSightChunk, findNearby);
    } else {
        findNearby(0, looking.size());
    }

    for (Sight3D* sight : looking) {
        for (const std::uint64_t id : sight->nearby) {
            sight->candidates.push_back({.id = id, .point = simulation.getBodyBounds(id).getCenter(), .team = simulation.getBodyFilter(id).category, .visible = false});
        }
    }

    // A body is in view within the reach and the cone of the eye when the first body on the line to its middle is the body itself or nothing.
    // clang-format off
    const auto see = [&simulation, this](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            Sight3D& sight = *looking[index];
            const Simulation::BodyId self = sight.options.body.getId();
            const float halfCosine = math::Math::cos(sight.options.angle * 0.5F);
            for (Sight3D::Candidate& candidate : sight.candidates) {
                const math::Vec3 offset = candidate.point - sight.eyePoint;
                const float distance = offset.getLength();
                const float reach = sight.wasVisible(candidate.id) ? sight.getReach() : sight.options.range;
                if (distance > reach) {
                    continue;
                }
                if (distance <= kTouching) {
                    candidate.visible = true;
                    continue;
                }

                const math::Vec3 direction = offset / distance;
                if (math::Vec3::dot(direction, sight.lookDirection) < halfCosine) {
                    continue;
                }

                const std::optional<Simulation::Hit> hit = simulation.castRay({.origin = sight.eyePoint, .direction = direction, .length = distance}, Simulation::Collect::Closest, {.mask = sight.options.occluders, .sensors = false, .ignored = std::span(&self, 1)});
                candidate.visible = !hit || hit->body == candidate.id;
            }
        }
    };
    // clang-format on
    if (jobs != nullptr) {
        jobs->parallelFor(0, looking.size(), kSightChunk, see);
    } else {
        see(0, looking.size());
    }

    for (Sight3D* sight : looking) {
        sight->visible.clear();
        sight->visibleIds.clear();
        ai::Perception& perception = *sight->options.perception;
        for (const Sight3D::Candidate& candidate : sight->candidates) {
            if (!candidate.visible) {
                continue;
            }

            sight->visible.emplace_back(&world, world.key, candidate.id);
            sight->visibleIds.push_back(candidate.id);
            perception.report({.target = candidate.id, .sense = ai::Sense::Sight, .team = candidate.team, .position = candidate.point, .strength = 1.0F});
        }
        std::ranges::sort(sight->visibleIds);
    }
}

// Each hearing measures every noise of the step at its ear, side by side when walls muffle noises, since the rays of occlusion read the simulation alone.
void Senses3D::listen() {
    Simulation& simulation = world.getSimulation();
    heard.clear();
    for (const Noise& noise : noises) {
        const bool sourced = noise.source && noise.source->isValid();
        const std::optional<Simulation::BodyId> source = sourced ? std::optional(noise.source->getId()) : std::nullopt;
        const std::uint32_t team = noise.team.value_or(source ? simulation.getBodyFilter(*source).category : ~std::uint32_t{0});
        heard.push_back({.position = noise.position, .range = noise.range, .loudness = noise.loudness, .team = team, .source = source});
    }
    noises.clear();
    for (Hearing3D* hearing : hearings) {
        hearing->strengths.assign(heard.size(), 0.0F);
        if (hearing->options.enabled && hearing->options.body.isValid()) {
            const Body::Transform transform = simulation.getBodyTransform(hearing->options.body.getId());
            hearing->earPoint = transform.position + transform.rotation.rotate(hearing->options.ear);
        }
    }
    if (heard.empty()) {
        return;
    }

    // clang-format off
    const auto measure = [&simulation, this](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            Hearing3D& hearing = *hearings[index];
            if (!hearing.options.enabled || !hearing.options.body.isValid()) {
                continue;
            }

            const Simulation::BodyId self = hearing.options.body.getId();
            for (std::size_t noise = 0; noise < heard.size(); ++noise) {
                const HeardNoise& sound = heard[noise];
                const float distance = math::Vec3::distance(hearing.earPoint, sound.position);
                if ((sound.team & hearing.options.mask) == 0 || distance > hearing.options.range || distance > sound.range) {
                    continue;
                }

                float strength = sound.loudness * (1.0F - distance / sound.range);
                if (hearing.options.occlusion > 0.0F && distance > kTouching) {
                    const std::array<Simulation::BodyId, 2> ignored{self, sound.source.value_or(self)};
                    const math::Ray3D line{.origin = sound.position, .direction = (hearing.earPoint - sound.position) / distance, .length = distance};
                    const std::optional<Simulation::Hit> wall = simulation.castRay(line, Simulation::Collect::Any, {.mask = hearing.options.occluders, .sensors = false, .ignored = ignored});
                    strength = wall ? strength * (1.0F - hearing.options.occlusion) : strength;
                }
                hearing.strengths[noise] = strength;
            }
        }
    };
    // clang-format on
    if (world.jobs != nullptr) {
        world.jobs->parallelFor(0, hearings.size(), kSightChunk, measure);
    } else {
        measure(0, hearings.size());
    }

    for (Hearing3D* hearing : hearings) {
        ai::Perception& perception = *hearing->options.perception;
        for (std::size_t noise = 0; noise < heard.size(); ++noise) {
            if (hearing->strengths[noise] <= 0.0F) {
                continue;
            }

            const HeardNoise& sound = heard[noise];
            const std::uint64_t target = sound.source ? std::uint64_t{*sound.source} : ai::Perception::kUnknownTarget;
            perception.report({.target = target, .sense = ai::Sense::Hearing, .team = sound.team, .position = sound.position, .strength = hearing->strengths[noise]});
        }
    }
}

} // namespace haylen::physics3d
