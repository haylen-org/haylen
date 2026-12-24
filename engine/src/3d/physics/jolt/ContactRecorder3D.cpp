#include "3d/physics/jolt/ContactRecorder3D.hpp"

#include <Jolt/Physics/Body/Body.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <tuple>
#include <utility>

#include "3d/physics/jolt/BodyEvents3D.hpp"
#include "3d/physics/jolt/Converter3D.hpp"

namespace haylen::physics3d::jolt {

ContactRecorder3D::ContactRecorder3D(const ContactFilter3D& joinedPairs, const StartVelocities3D& startVelocities, JPH::uint maxBodies) : joined(joinedPairs), velocities(startVelocities), asleepPairs(maxBodies) {}

std::uint64_t ContactRecorder3D::keyOf(const JPH::BodyID& first, const JPH::BodyID& second) noexcept {
    return (static_cast<std::uint64_t>(first.GetIndexAndSequenceNumber()) << 32) | second.GetIndexAndSequenceNumber();
}

JPH::BodyID ContactRecorder3D::firstOf(std::uint64_t key) noexcept {
    return JPH::BodyID(static_cast<JPH::uint32>(key >> 32));
}

JPH::BodyID ContactRecorder3D::secondOf(std::uint64_t key) noexcept {
    return JPH::BodyID(static_cast<JPH::uint32>(key & 0xFFFFFFFFU));
}

// The normal of Jolt points the way that moves the second body out of the first, and the bodies close in where the second moves against it relative to the first, with the velocities that the bodies had as the collision step began.
Simulation3D::Event ContactRecorder3D::describe(const JPH::Body& first, const JPH::Body& second, const JPH::ContactManifold& manifold) const {
    Simulation3D::Event contact{.first = Converter3D::fromJoltBody(first.GetID()), .second = Converter3D::fromJoltBody(second.GetID()), .normal = Converter3D::fromJolt(manifold.mWorldSpaceNormal)};
    const auto count = static_cast<JPH::uint>(std::min<std::size_t>(manifold.mRelativeContactPointsOn1.size(), ContactEvent3D::kMaxPoints));
    for (JPH::uint index = 0; index < count; ++index) {
        const JPH::RVec3 onFirst = manifold.GetWorldSpaceContactPointOn1(index);
        const JPH::RVec3 onSecond = manifold.GetWorldSpaceContactPointOn2(index);
        const JPH::RVec3 middle = (onFirst + onSecond) * 0.5F;
        const JPH::Vec3 relative = velocities.getPointVelocity(second, middle) - velocities.getPointVelocity(first, middle);
        contact.speed = std::max(contact.speed, -relative.Dot(manifold.mWorldSpaceNormal));
        contact.points[index] = {.point = Converter3D::fromJolt(middle), .separation = (onSecond - onFirst).Dot(manifold.mWorldSpaceNormal)};
    }

    contact.pointCount = static_cast<std::uint8_t>(count);
    return contact;
}

void ContactRecorder3D::adjust(const Simulation3D::Event& contact, JPH::ContactSettings& settings) const {
    physics3d::ContactListener3D::Settings material{.friction = settings.mCombinedFriction, .restitution = settings.mCombinedRestitution};
    handler->adjust(contact, material);
    settings.mCombinedFriction = material.friction;
    settings.mCombinedRestitution = material.restitution;
}

ContactRecorder3D::Touch& ContactRecorder3D::touch(std::uint64_t key, Simulation3D::BodyId first, Simulation3D::BodyId second) {
    const auto found = std::ranges::lower_bound(touches, key, {}, &Touch::key);
    if (found != touches.end() && found->key == key) {
        return *found;
    }

    return *touches.insert(found, {.key = key, .first = first, .second = second});
}

void ContactRecorder3D::setAsleep(Touch& pair, bool value) {
    if (pair.deadline != 0) {
        --wakingCount;
    }

    pair.asleep = value;
    pair.deadline = 0;
    std::uint32_t& first = asleepPairs[firstOf(pair.key).GetIndex()];
    std::uint32_t& second = asleepPairs[secondOf(pair.key).GetIndex()];
    if (value) {
        ++first;
        ++second;
        ++asleepCount;
        return;
    }

    --first;
    --second;
    --asleepCount;
}

void ContactRecorder3D::end(std::vector<Touch>::iterator pair) {
    if (pair->asleep) {
        setAsleep(*pair, false);
    }

    if (pair->end) {
        pending.push_back({.event = {.kind = *pair->end, .first = pair->first, .second = pair->second}});
    }

    touches.erase(pair);
}

// A pair parted when one of its bodies left the world or no dynamic body of it sleeps, and otherwise a body of it fell asleep, since a body that sleeps keeps its place.
void ContactRecorder3D::settle(const JPH::BodyLockInterfaceNoLock& bodies, std::uint64_t key) {
    const auto found = std::ranges::lower_bound(touches, key, {}, &Touch::key);
    if (found == touches.end() || found->key != key || found->parts > 0) {
        return;
    }

    const JPH::Body* first = bodies.TryGetBody(firstOf(key));
    const JPH::Body* second = bodies.TryGetBody(secondOf(key));
    const bool present = first != nullptr && second != nullptr && first->IsInBroadPhase() && second->IsInBroadPhase();
    const auto sleeps = [](const JPH::Body& body) { return body.IsDynamic() && !body.IsActive(); };
    if (present && (sleeps(*first) || sleeps(*second))) {
        setAsleep(*found, true);
        return;
    }

    end(found);
}

// A sleeping pair waits for the step after one of its bodies woke, in which Jolt finds the pair again if it still touches.
void ContactRecorder3D::checkWokenPairs(const JPH::BodyLockInterfaceNoLock& bodies) {
    std::ranges::sort(woken, {}, [](const Wake& wake) { return std::pair(wake.body, wake.deadline); });
    for (auto pair = touches.begin(); pair != touches.end();) {
        if (!pair->asleep) {
            ++pair;
            continue;
        }

        if (pair->deadline == 0) {
            pair->deadline = findDeadline(pair->key);
            if (pair->deadline != 0) {
                ++wakingCount;
            }
        }

        if (pair->deadline == 0 || pair->deadline > step) {
            ++pair;
            continue;
        }

        const JPH::Body* first = bodies.TryGetBody(firstOf(pair->key));
        const JPH::Body* second = bodies.TryGetBody(secondOf(pair->key));
        const bool awake = (first != nullptr && first->IsActive()) || (second != nullptr && second->IsActive());
        if (!awake) {
            --wakingCount;
            pair->deadline = 0;
            ++pair;
            continue;
        }

        const auto index = pair - touches.begin();
        end(pair);
        pair = touches.begin() + index;
    }
}

std::uint64_t ContactRecorder3D::findDeadline(std::uint64_t key) const {
    std::uint64_t deadline = 0;
    for (const JPH::BodyID body : {firstOf(key), secondOf(key)}) {
        const auto found = std::ranges::lower_bound(woken, Converter3D::fromJoltBody(body), {}, &Wake::body);
        if (found != woken.end() && found->body == Converter3D::fromJoltBody(body)) {
            deadline = deadline == 0 ? found->deadline : std::min(deadline, found->deadline);
        }
    }

    return deadline;
}

void ContactRecorder3D::beginStep() noexcept {
    ++step;
}

JPH::ValidateResult ContactRecorder3D::OnContactValidate(const JPH::Body& first, const JPH::Body& second, JPH::RVec3Arg, const JPH::CollideShapeResult&) {
    const Simulation3D::BodyId firstId = Converter3D::fromJoltBody(first.GetID());
    const Simulation3D::BodyId secondId = Converter3D::fromJoltBody(second.GetID());
    const bool refused = joined.isJoined(firstId, secondId) || (handler != nullptr && !handler->validate(firstId, secondId));
    return refused ? JPH::ValidateResult::RejectAllContactsForThisBodyPair : JPH::ValidateResult::AcceptAllContactsForThisBodyPair;
}

// The first part of a pair that touches begins its contact, and the events of a sensor name the sensor first. A pair that parted in an earlier collision step of the same step has not ended, so its contact goes on without a new begin.
void ContactRecorder3D::OnContactAdded(const JPH::Body& first, const JPH::Body& second, const JPH::ContactManifold& manifold, JPH::ContactSettings& settings) {
    const Body3D::Events firstEvents = BodyEvents3D::get(first.GetUserData());
    const Body3D::Events secondEvents = BodyEvents3D::get(second.GetUserData());
    const bool sensor = first.IsSensor() || second.IsSensor();
    const bool reportsSensor = sensor && firstEvents.sensor && secondEvents.sensor;
    const bool reportsContact = !sensor && (firstEvents.contact || secondEvents.contact);
    const bool reportsHit = !sensor && (firstEvents.hit || secondEvents.hit);
    const bool reportsPersist = !sensor && (firstEvents.persist || secondEvents.persist);
    const bool adjusts = !sensor && handler != nullptr;
    Simulation3D::Event contact = adjusts || reportsContact || reportsHit || reportsPersist ? describe(first, second, manifold) : Simulation3D::Event{};
    if (adjusts) {
        adjust(contact, settings);
    }

    if (!reportsSensor && !reportsContact && !reportsHit && !reportsPersist) {
        return;
    }

    contact.first = Converter3D::fromJoltBody(first.GetID());
    contact.second = Converter3D::fromJoltBody(second.GetID());
    if (sensor && !first.IsSensor()) {
        std::swap(contact.first, contact.second);
    }

    const JPH::SubShapeIDPair parts(first.GetID(), manifold.mSubShapeID1, second.GetID(), manifold.mSubShapeID2);
    const std::scoped_lock lock(mutex);
    Touch& pair = touch(keyOf(first.GetID(), second.GetID()), contact.first, contact.second);
    ++pair.parts;
    if (pair.asleep) {
        setAsleep(pair, false);
        return;
    }

    if (pair.parts > 1) {
        return;
    }

    if (reportsSensor) {
        if (!pair.end) {
            pair.end = Kind::SensorEnd;
            contact.kind = Kind::SensorBegin;
            pending.push_back({.event = contact, .parts = parts});
        }

        return;
    }

    if (reportsContact && !pair.end) {
        pair.end = Kind::ContactEnd;
        contact.kind = Kind::ContactBegin;
        pending.push_back({.event = contact, .parts = parts});
    }

    if (reportsHit && contact.speed > hitThreshold) {
        contact.kind = Kind::Hit;
        pending.push_back({.event = contact, .parts = parts});
    }
}

void ContactRecorder3D::OnContactPersisted(const JPH::Body& first, const JPH::Body& second, const JPH::ContactManifold& manifold, JPH::ContactSettings& settings) {
    if (first.IsSensor() || second.IsSensor()) {
        return;
    }

    const bool reportsPersist = BodyEvents3D::get(first.GetUserData()).persist || BodyEvents3D::get(second.GetUserData()).persist;
    if (handler == nullptr && !reportsPersist) {
        return;
    }

    Simulation3D::Event contact = describe(first, second, manifold);
    if (handler != nullptr) {
        adjust(contact, settings);
    }

    if (!reportsPersist) {
        return;
    }

    contact.kind = Kind::ContactPersist;
    const std::uint64_t key = keyOf(first.GetID(), second.GetID());
    const std::scoped_lock lock(mutex);
    const auto found = std::ranges::lower_bound(touches, key, {}, &Touch::key);
    if (found == touches.end() || found->key != key || found->persisted == step) {
        return;
    }

    found->persisted = step;
    pending.push_back({.event = contact, .parts = JPH::SubShapeIDPair(first.GetID(), manifold.mSubShapeID1, second.GetID(), manifold.mSubShapeID2)});
}

// The bodies of a contact that ended may be gone or busy on other threads, so the end of the step decides what the parting of a pair means. A pair that a body starts reporting while it touches counts fewer parts than Jolt removes.
void ContactRecorder3D::OnContactRemoved(const JPH::SubShapeIDPair& pair) {
    const std::uint64_t key = keyOf(pair.GetBody1ID(), pair.GetBody2ID());
    const std::scoped_lock lock(mutex);
    const auto found = std::ranges::lower_bound(touches, key, {}, &Touch::key);
    if (found == touches.end() || found->key != key || found->parts == 0) {
        return;
    }

    --found->parts;
    if (found->parts == 0) {
        parted.push_back(key);
    }
}

void ContactRecorder3D::OnBodyActivated(const JPH::BodyID& body, JPH::uint64 userData) {
    const std::scoped_lock lock(mutex);
    // A body that wakes in a step or between steps is awake for the whole next step.
    if (asleepPairs[body.GetIndex()] > 0) {
        woken.push_back({.body = Converter3D::fromJoltBody(body), .deadline = step + 1});
    }

    if (BodyEvents3D::get(userData).sleep) {
        pending.push_back({.event = {.kind = Kind::Wake, .first = Converter3D::fromJoltBody(body)}});
    }
}

void ContactRecorder3D::OnBodyDeactivated(const JPH::BodyID& body, JPH::uint64 userData) {
    if (!BodyEvents3D::get(userData).sleep) {
        return;
    }

    const std::scoped_lock lock(mutex);
    pending.push_back({.event = {.kind = Kind::Sleep, .first = Converter3D::fromJoltBody(body)}});
}

// The threads of a step record in any order, so the events take the order of their kinds and bodies, which the same steps repeat.
void ContactRecorder3D::endStep(const JPH::PhysicsSystem& system) {
    const std::scoped_lock lock(mutex);
    const JPH::BodyLockInterfaceNoLock& bodies = system.GetBodyLockInterfaceNoLock();
    for (const std::uint64_t key : parted) {
        settle(bodies, key);
    }

    parted.clear();
    if (!woken.empty() || wakingCount > 0) {
        checkWokenPairs(bodies);
    }

    woken.clear();
    published.clear();
    for (Record& record : pending) {
        Simulation3D::Event& event = record.event;
        const bool solved = event.kind == Kind::ContactBegin || event.kind == Kind::ContactPersist || event.kind == Kind::Hit;
        if (solved && event.pointCount > 0) {
            std::array<float, ContactEvent3D::kMaxPoints> impulses{};
            std::array<float, 2> friction{};
            const JPH::uint count = std::min<JPH::uint>(system.GetAppliedImpulses(record.parts, impulses.data(), static_cast<JPH::uint>(impulses.size()), friction.data()), event.pointCount);
            for (JPH::uint index = 0; index < count; ++index) {
                event.points[index].normalImpulse = impulses[index];
            }

            event.tangentImpulse = std::sqrt(friction[0] * friction[0] + friction[1] * friction[1]);
        }

        published.push_back(event);
    }

    pending.clear();
    const auto order = [](const Simulation3D::Event& event) { return std::tuple(event.kind, event.first, event.second); };
    std::ranges::sort(published, {}, order);
}

void ContactRecorder3D::removeBody(Simulation3D::BodyId id) {
    const std::scoped_lock lock(mutex);
    const JPH::BodyID body = Converter3D::toJoltBody(id);
    if (asleepPairs[body.GetIndex()] == 0) {
        return;
    }

    for (auto pair = touches.begin(); pair != touches.end();) {
        const bool ofBody = firstOf(pair->key) == body || secondOf(pair->key) == body;
        if (!pair->asleep || !ofBody) {
            ++pair;
            continue;
        }

        const auto index = pair - touches.begin();
        end(pair);
        pair = touches.begin() + index;
    }
}

void ContactRecorder3D::saveState(JPH::StreamOut& stream) const {
    stream.Write(step);
    stream.Write(static_cast<JPH::uint32>(touches.size()));
    for (const Touch& pair : touches) {
        const JPH::uint8 end = pair.end ? static_cast<JPH::uint8>(*pair.end) + 1U : 0U;
        stream.Write(pair.key);
        stream.Write(pair.first);
        stream.Write(pair.second);
        stream.Write(pair.parts);
        stream.Write(end);
        stream.Write(pair.persisted);
        stream.Write(static_cast<JPH::uint8>(pair.asleep ? 1U : 0U));
        stream.Write(pair.deadline);
    }

    stream.Write(static_cast<JPH::uint32>(woken.size()));
    for (const Wake& wake : woken) {
        stream.Write(wake.body);
        stream.Write(wake.deadline);
    }
}

// The counts of sleeping pairs of each body and of the pairs that wait for a woken body follow from the pairs, so the state holds only the pairs.
void ContactRecorder3D::restoreState(JPH::StreamIn& stream) {
    JPH::uint32 touchCount = 0;
    stream.Read(step);
    stream.Read(touchCount);
    touches.clear();
    std::ranges::fill(asleepPairs, 0U);
    asleepCount = 0;
    wakingCount = 0;
    for (JPH::uint32 index = 0; index < touchCount; ++index) {
        Touch pair;
        JPH::uint8 end = 0;
        JPH::uint8 asleep = 0;
        stream.Read(pair.key);
        stream.Read(pair.first);
        stream.Read(pair.second);
        stream.Read(pair.parts);
        stream.Read(end);
        stream.Read(pair.persisted);
        stream.Read(asleep);
        stream.Read(pair.deadline);
        if (end != 0U) {
            pair.end = static_cast<Kind>(end - 1U);
        }

        const std::uint64_t deadline = pair.deadline;
        pair.deadline = 0;
        touches.push_back(pair);
        if (asleep != 0U) {
            setAsleep(touches.back(), true);
        }

        touches.back().deadline = deadline;
        wakingCount += deadline != 0 ? 1U : 0U;
    }

    JPH::uint32 wakeCount = 0;
    stream.Read(wakeCount);
    woken.clear();
    for (JPH::uint32 index = 0; index < wakeCount; ++index) {
        Wake wake;
        stream.Read(wake.body);
        stream.Read(wake.deadline);
        woken.push_back(wake);
    }

    pending.clear();
    published.clear();
    parted.clear();
}

} // namespace haylen::physics3d::jolt
