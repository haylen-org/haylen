#include "3d/particles/ParticleMotion3D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "3d/particles/ParticleLook3D.hpp"
#include "haylen/3d/particles/HeightField3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/Simulation3DClient.hpp"
#include "haylen/math/Ray3D.hpp"
#include "math/NoiseHelper.hpp"

namespace haylen::particles3d {

void ParticleMotion3D::setCollisionWorld(std::shared_ptr<physics3d::PhysicsWorld3D> world, std::uint32_t mask) noexcept {
    collisionWorld = std::move(world);
    collisionMask = mask;
}

void ParticleMotion3D::setCollisionHeights(std::shared_ptr<const HeightField3D> heights) noexcept {
    collisionHeights = std::move(heights);
}

void ParticleMotion3D::setCollisionField(const PlacedDistanceField3D& value) noexcept {
    collisionField = value;
}

void ParticleMotion3D::setVectorField(const PlacedVectorField3D& value) noexcept {
    vectorField = value;
}

void ParticleMotion3D::requireSurfaces() const {
    using Type = EmitterConfig3D::Collision::Type;
    if (config.collision.type == Type::World && !collisionWorld) {
        throw std::logic_error("The particles of an emitter whose collision has the type \"world\" need a physics world. Give the emitter one with \"setCollisionWorld\" before it updates.");
    }

    if (config.collision.type == Type::World) {
        collisionWorld->requireCapability(collisionWorld->getCapabilities().rayQueries, physics3d::Simulation3DClient::kWithoutRayQueries);
    }

    if (config.collision.type == Type::Heights && !collisionHeights) {
        throw std::logic_error("The particles of an emitter whose collision has the type \"heights\" need a height field. Give the emitter one with \"setCollisionHeights\" before it updates.");
    }

    if (config.collision.type == Type::Field && !collisionField.field) {
        throw std::logic_error("The particles of an emitter whose collision has the type \"field\" need a distance field. Give the emitter one with \"setCollisionField\" before it updates.");
    }
}

bool ParticleMotion3D::castsRays() const noexcept {
    return config.collision.type == EmitterConfig3D::Collision::Type::World;
}

void ParticleMotion3D::prepare(const Forces& forces, double clock) {
    current = forces;
    current.gravity = place.fromWorldDirection(forces.gravity) * place.scale;
    axis = place.fromEmitterDirection(math::Vec3::up());
    flow = static_cast<float>(math::NoiseHelper::wrapSimplex3D(clock * forces.turbulence.speed));
    pulls.clear();
    for (const EmitterConfig3D::Attractor& attractor : config.attractors) {
        const bool inWorld = attractor.space == EmitterConfig3D::Attractor::Space::World;
        pulls.push_back({
            .position = inWorld ? place.fromWorld(attractor.position) : place.fromEmitter(attractor.position * place.scale),
            .strength = attractor.strength * place.scale,
            .reach = attractor.radius * place.scale,
            .killReach = attractor.killRadius * place.scale,
        });
    }
}

math::Vec3 ParticleMotion3D::getAcceleration(std::size_t index) const noexcept {
    const math::Vec3 point = store.positions[index];
    math::Vec3 acceleration = current.gravity;
    const float radial = store.radial[index];
    const float tangential = store.tangential[index];
    if (radial != 0.0F || tangential != 0.0F) {
        // A particle right on the center has no way out of it, and one on the axis has no way around it, so neither acceleration moves it there.
        const math::Vec3 outward = point - place.getCenter();
        const float distance = outward.getLength();
        const math::Vec3 around = math::Vec3::cross(axis, outward);
        const float turning = around.getLength();
        acceleration += distance > 0.0F ? outward * (radial / distance) : math::Vec3{};
        acceleration += turning > 0.0F ? around * (tangential / turning) : math::Vec3{};
    }

    const EmitterConfig3D::Turbulence& turbulence = current.turbulence;
    if (turbulence.strength != 0.0F) {
        // Three samples far apart in one noise give the three axes, each moving along its own axis with the time.
        const math::Vec3 sample = place.toWorld(point) * turbulence.frequency;
        const math::Vec3 push{
            noise.simplex(math::Vec3{sample.x + flow, sample.y, sample.z}),
            noise.simplex(math::Vec3{sample.x - 37.1F, sample.y + 11.3F + flow, sample.z + 5.7F}),
            noise.simplex(math::Vec3{sample.x + 71.9F, sample.y - 23.5F, sample.z - 41.3F + flow}),
        };
        acceleration += place.fromWorldDirection(push) * (turbulence.strength * place.scale);
    }

    return acceleration;
}

std::optional<math::Vec3> ParticleMotion3D::getPush(math::Vec3 point) const noexcept {
    if (!vectorField.field) {
        return std::nullopt;
    }

    const bool inWorld = vectorField.space == PlacedVectorField3D::Space::World;
    const math::Vec3 inside = (inWorld ? place.toWorld(point) : place.toEmitter(point) / place.scale) - vectorField.position;
    const std::optional<math::Vec3> value = vectorField.field->getValue(inside);
    if (!value) {
        return std::nullopt;
    }

    return (inWorld ? place.fromWorldDirection(*value) : place.fromEmitterDirection(*value)) * vectorField.getStrength(place.scale);
}

bool ParticleMotion3D::addPulls(math::Vec3 point, math::Vec3& acceleration) const noexcept {
    for (const Pull& pull : pulls) {
        const math::Vec3 toward = pull.position - point;
        const float distance = toward.getLength();
        if (pull.killReach > 0.0F && distance <= pull.killReach) {
            return true;
        }

        if (distance > 0.0F && distance < pull.reach) {
            acceleration += toward * (pull.strength * (1.0F - distance / pull.reach) / distance);
        }
    }

    return false;
}

void ParticleMotion3D::expire(std::size_t index) noexcept {
    store.ages[index] = store.lifetimes[index];
}

bool ParticleMotion3D::settle(std::size_t index, math::Vec3 position, math::Vec3 velocity) noexcept {
    if (!position.isFinite() || !velocity.isFinite()) {
        expire(index);
        return false;
    }

    store.positions[index] = position;
    store.velocities[index] = velocity;
    return true;
}

void ParticleMotion3D::move(float deltaSeconds, std::size_t begin, std::size_t end) noexcept {
    using Type = EmitterConfig3D::Collision::Type;
    const float slowing = std::exp(-current.damping * deltaSeconds);
    const float carrying = 1.0F - std::exp(-vectorField.grip * deltaSeconds);
    const Type type = config.collision.type;
    for (std::size_t index = begin; index < end; ++index) {
        store.ages[index] += deltaSeconds;
        if (!store.flags.empty()) {
            store.flags[index] &= static_cast<std::uint8_t>(~(ParticleStore3D::kHit | ParticleStore3D::kWrapped));
            if ((store.flags[index] & ParticleStore3D::kStuck) != 0) {
                continue;
            }
        }

        math::Vec3 acceleration = getAcceleration(index);
        if (addPulls(store.positions[index], acceleration)) {
            expire(index);
            continue;
        }

        const std::optional<math::Vec3> push = getPush(store.positions[index]);
        if (push && vectorField.grip == 0.0F) {
            acceleration += *push;
        }

        const float life = store.getLife(index);
        math::Vec3 motion = (store.velocities[index] + acceleration * deltaSeconds) * slowing;
        if (push && vectorField.grip > 0.0F) {
            motion += (*push - motion) * carrying;
        }

        const math::Vec3 point = store.positions[index] + motion * (ParticleLook3D::easeDown(config.speedCurve, life) * deltaSeconds);
        if (!settle(index, point, motion)) {
            continue;
        }

        store.rotations[index] += store.spins[index] * (ParticleLook3D::easeDown(config.spinCurve, life) * deltaSeconds);
        if (type == Type::Floor) {
            collideWithFloor(index);
        } else if (type == Type::Bounds) {
            collideWithArea(index);
        } else if (type == Type::Heights) {
            collideWithHeights(index);
        } else if (type == Type::Field) {
            collideWithField(index);
        }

        if (config.bounds) {
            keepInBounds(index);
        }
    }
}

float ParticleMotion3D::getReach(std::size_t index) const noexcept {
    return ParticleLook3D::getSize(config, store, index) * 0.5F * config.collision.sizeScale;
}

void ParticleMotion3D::collideWithFloor(std::size_t index) noexcept {
    const math::Vec3 inside = place.toEmitter(store.positions[index]);
    const float floor = config.collision.y * place.scale + getReach(index);
    if (inside.y < floor) {
        collide(index, place.fromEmitter({inside.x, floor, inside.z}), axis);
    }
}

// The walls stand as far inside the area as the particle reaches, and meet in the middle of an area smaller than the particle.
void ParticleMotion3D::collideWithArea(std::size_t index) noexcept {
    const float reach = getReach(index);
    const math::Vec3 lowest = config.collision.area.min * place.scale;
    const math::Vec3 highest = config.collision.area.max * place.scale;
    const math::Vec3 middle = (lowest + highest) * 0.5F;
    const math::Vec3 margin{reach, reach, reach};
    const math::Vec3 low = math::Vec3::min(lowest + margin, middle);
    const math::Vec3 high = math::Vec3::max(highest - margin, middle);

    // Each axis hits its own wall, so a particle in a corner bounces off both.
    // clang-format off
    const auto meet = [&](float math::Vec3::*side, math::Vec3 normal) {
        math::Vec3 inside = place.toEmitter(store.positions[index]);
        if (inside.*side < low.*side) {
            inside.*side = low.*side;
            collide(index, place.fromEmitter(inside), place.fromEmitterDirection(normal));
        } else if (inside.*side > high.*side) {
            inside.*side = high.*side;
            collide(index, place.fromEmitter(inside), place.fromEmitterDirection(-normal));
        }
    };
    // clang-format on
    meet(&math::Vec3::x, {1.0F, 0.0F, 0.0F});
    meet(&math::Vec3::y, {0.0F, 1.0F, 0.0F});
    meet(&math::Vec3::z, {0.0F, 0.0F, 1.0F});
}

void ParticleMotion3D::collideWithHeights(std::size_t index) noexcept {
    const math::Vec3 point = place.toWorld(store.positions[index]);
    const std::optional<HeightField3D::Ground> ground = collisionHeights->findGround(point);
    if (!ground) {
        return;
    }

    // The distance to the plane of the triangle under the particle, below 0 for a particle under the ground.
    const float gap = (point.y - ground->height) * ground->normal.y - getReach(index);
    if (gap < 0.0F) {
        collide(index, place.fromWorld(point - ground->normal * gap), place.fromWorldDirection(ground->normal));
    }
}

// A particle deeper in the solid than the band of the field has no way out that the samples know, so it stays as it is.
void ParticleMotion3D::collideWithField(std::size_t index) noexcept {
    const math::Vec3 point = place.toWorld(store.positions[index]);
    const math::Vec3 inside = point - collisionField.position;
    const std::optional<float> distance = collisionField.field->getDistance(inside);
    const float reach = getReach(index);
    if (!distance || *distance >= reach) {
        return;
    }

    const math::Vec3 normal = collisionField.field->getNormal(inside);
    if (!normal.isZero()) {
        collide(index, place.fromWorld(point - normal * (*distance - reach)), place.fromWorldDirection(normal));
    }
}

void ParticleMotion3D::keepInBounds(std::size_t index) noexcept {
    const math::Vec3 low = config.bounds->min * place.scale;
    const math::Vec3 high = config.bounds->max * place.scale;
    math::Vec3 inside = place.toEmitter(store.positions[index]);
    const bool holds = inside.x >= low.x && inside.x <= high.x && inside.y >= low.y && inside.y <= high.y && inside.z >= low.z && inside.z <= high.z;
    if (holds) {
        return;
    }

    if (config.boundsMode == EmitterConfig3D::BoundsMode::Kill) {
        expire(index);
        return;
    }

    // clang-format off
    const auto wrap = [](float value, float from, float to) {
        const float length = to - from;
        return length > 0.0F ? from + std::fmod(std::fmod(value - from, length) + length, length) : from;
    };
    // clang-format on
    inside = {wrap(inside.x, low.x, high.x), wrap(inside.y, low.y, high.y), wrap(inside.z, low.z, high.z)};
    if (!settle(index, place.fromEmitter(inside), store.velocities[index])) {
        return;
    }

    if (castsRays()) {
        store.flags[index] |= ParticleStore3D::kWrapped;
    }

    // The trail starts again on this side, so no ribbon runs across the bounds.
    if (!store.trailCounts.empty()) {
        store.trailCounts[index] = 0;
    }
}

void ParticleMotion3D::collide(std::size_t index, math::Vec3 contact, math::Vec3 normal) noexcept {
    using Result = EmitterConfig3D::Collision::Result;
    const EmitterConfig3D::Collision& collision = config.collision;
    const math::Vec3 motion = store.velocities[index];
    const float into = math::Vec3::dot(motion, normal);
    const float resting = collision.result == Result::Bounce ? kRestingSpeed * place.scale : 0.0F;
    if (into >= -resting) {
        settle(index, contact, motion - normal * std::min(into, 0.0F));
        return;
    }

    store.flags[index] |= ParticleStore3D::kHit;
    store.ages[index] += collision.lifeLoss * store.lifetimes[index];
    if (collision.result == Result::Die) {
        settle(index, contact, motion);
        expire(index);
    } else if (collision.result == Result::Stick) {
        settle(index, contact, {});
        store.flags[index] |= ParticleStore3D::kStuck;
    } else {
        const math::Vec3 along = motion - normal * into;
        settle(index, contact, along * (1.0F - collision.friction) - normal * (into * collision.bounce));
    }
}

void ParticleMotion3D::noteStarts() {
    starts.assign(store.positions.begin(), store.positions.end());
}

void ParticleMotion3D::clearStarts() noexcept {
    starts.clear();
}

void ParticleMotion3D::noteStart(math::Vec3 position) {
    starts.push_back(position);
}

// Each ray reaches past the way of its particle by the reach of the particle, and a particle that hits stops that far from the surface.
void ParticleMotion3D::collideWithWorld(std::size_t begin) {
    const std::size_t count = store.size();
    if (begin >= count) {
        return;
    }

    rays.resize(count - begin);
    for (std::size_t index = begin; index < count; ++index) {
        const math::Vec3 from = place.toWorld(starts[index - begin]);
        const math::Vec3 way = place.toWorld(store.positions[index]) - from;
        const float length = way.getLength();
        const bool moves = length > 0.0F && (store.flags[index] & kNoRay) == 0;
        rays.setRay(index - begin, moves ? math::Ray3D{.origin = from, .direction = way / length, .length = length + getReach(index)} : math::Ray3D{.origin = from, .direction = math::Vec3::up(), .length = 0.0F});
    }

    collisionWorld->raycastBatch(rays, {.mask = collisionMask});
    for (std::size_t index = begin; index < count; ++index) {
        if ((store.flags[index] & kNoRay) != 0) {
            continue;
        }

        if (const std::optional<physics3d::RaycastHit3D>& hit = rays.getHit(index - begin)) {
            const math::Vec3 contact = hit->hit.point + hit->hit.normal * (getReach(index) + kSkin);
            collide(index, place.fromWorld(contact), place.fromWorldDirection(hit->hit.normal));
        }
    }
}

} // namespace haylen::particles3d
