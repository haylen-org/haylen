#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Core/StreamIn.h>
#include <Jolt/Core/StreamOut.h>
#include <Jolt/Physics/Body/BodyActivationListener.h>
#include <Jolt/Physics/Body/BodyLockInterface.h>
#include <Jolt/Physics/Collision/ContactListener.h>
#include <Jolt/Physics/Collision/Shape/SubShapeIDPair.h>
#include <Jolt/Physics/PhysicsSystem.h>

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <span>
#include <vector>

#include "3d/physics/jolt/ContactFilter3D.hpp"
#include "3d/physics/jolt/StartVelocities3D.hpp"
#include "haylen/3d/physics/Simulation3D.hpp"

namespace haylen::physics3d::jolt {

// The contact and activation listener of a world of Jolt. It refuses the contacts of the bodies that a joint holds and those that the handler of the world refuses, lets the handler change the material of a contact, and records the events that the switches of the bodies ask for. Jolt calls it on the threads of the step, many at once, so it records under a lock into lists that grow only past the most events of a step, and the end of each step reads the impulses that the solver applied, sorts the events and publishes them on the thread that steps the world. Jolt drops the contacts of a body that falls asleep and finds them again when it wakes, so a pair whose body sleeps stays touching without events until the body wakes, and ends only when it does not touch after a whole step awake or when one of its bodies leaves the world.
class ContactRecorder3D final : public JPH::ContactListener, public JPH::BodyActivationListener {
  public:
    ContactRecorder3D(const ContactFilter3D& joinedPairs, const StartVelocities3D& startVelocities, JPH::uint maxBodies);

    // The handler and the threshold change only between steps.
    void setHandler(Simulation3D::ContactHandler* value) noexcept {
        handler = value;
    }
    void setHitThreshold(float value) noexcept {
        hitThreshold = value;
    }

    // Marks the start of a step, so a pair reports one persisting contact in each step whatever the parts of it that touch.
    void beginStep() noexcept;

    // Reads the impulses of the contacts from the cache of the step, ends or keeps the pairs that stopped touching, then publishes the events of the step with those that came between the steps.
    void endStep(const JPH::PhysicsSystem& system);

    // Ends the pairs of a body that leaves the world while it sleeps, which Jolt no longer knows. Its pairs that are awake end through Jolt in the next step.
    void removeBody(Simulation3D::BodyId id);

    [[nodiscard]] std::span<const Simulation3D::Event> getEvents() const noexcept {
        return published;
    }

    // Writes the pairs that touch and the bodies that woke, which the events of the steps after a restore follow, and takes them back from a saved state.
    void saveState(JPH::StreamOut& stream) const;
    void restoreState(JPH::StreamIn& stream);

    [[nodiscard]] JPH::ValidateResult OnContactValidate(const JPH::Body& first, const JPH::Body& second, JPH::RVec3Arg baseOffset, const JPH::CollideShapeResult& result) override;
    void OnContactAdded(const JPH::Body& first, const JPH::Body& second, const JPH::ContactManifold& manifold, JPH::ContactSettings& settings) override;
    void OnContactPersisted(const JPH::Body& first, const JPH::Body& second, const JPH::ContactManifold& manifold, JPH::ContactSettings& settings) override;
    void OnContactRemoved(const JPH::SubShapeIDPair& pair) override;
    void OnBodyActivated(const JPH::BodyID& body, JPH::uint64 userData) override;
    void OnBodyDeactivated(const JPH::BodyID& body, JPH::uint64 userData) override;

  private:
    using Kind = Simulation3D::Event::Kind;

    // An event with the parts whose manifold holds the impulses of its points.
    struct Record {
        Simulation3D::Event event;
        JPH::SubShapeIDPair parts{};
    };

    // A pair of bodies that touch, with the parts of them that touch, the event that its end reports, the last step that reported it persisting, whether a body of it sleeps, and the step after which a sleeping pair whose body woke ends unless it touches again.
    struct Touch {
        std::uint64_t key = 0;
        Simulation3D::BodyId first = 0;
        Simulation3D::BodyId second = 0;
        std::uint32_t parts = 0;
        std::optional<Kind> end{};
        std::uint64_t persisted = 0;
        bool asleep = false;
        std::uint64_t deadline = 0;
    };

    // A body that woke and the step after which its sleeping pairs end unless they touch again.
    struct Wake {
        Simulation3D::BodyId body = 0;
        std::uint64_t deadline = 0;
    };

    [[nodiscard]] static std::uint64_t keyOf(const JPH::BodyID& first, const JPH::BodyID& second) noexcept;
    [[nodiscard]] static JPH::BodyID firstOf(std::uint64_t key) noexcept;
    [[nodiscard]] static JPH::BodyID secondOf(std::uint64_t key) noexcept;

    // The normal, the approach speed and the points of a manifold, from the first body toward the second.
    [[nodiscard]] Simulation3D::Event describe(const JPH::Body& first, const JPH::Body& second, const JPH::ContactManifold& manifold) const;

    // Lets the handler change the material of a contact.
    void adjust(const Simulation3D::Event& contact, JPH::ContactSettings& settings) const;

    // Returns the pair of the key, which a new pair joins in the sorted list. The caller holds the lock.
    [[nodiscard]] Touch& touch(std::uint64_t key, Simulation3D::BodyId first, Simulation3D::BodyId second);

    // Keeps a pair whose body fell asleep, or ends a pair whose bodies parted or left the world. The caller holds the lock.
    void settle(const JPH::BodyLockInterfaceNoLock& bodies, std::uint64_t key);
    void setAsleep(Touch& pair, bool value);
    void end(std::vector<Touch>::iterator pair);

    // Ends the sleeping pairs that did not touch again after a whole step with one of their bodies awake. The caller holds the lock.
    void checkWokenPairs(const JPH::BodyLockInterfaceNoLock& bodies);
    [[nodiscard]] std::uint64_t findDeadline(std::uint64_t key) const;

    const ContactFilter3D& joined;
    const StartVelocities3D& velocities;
    Simulation3D::ContactHandler* handler = nullptr;
    float hitThreshold = 1.0F;
    std::uint64_t step = 0;
    std::mutex mutex;
    std::vector<Record> pending;
    std::vector<Touch> touches;
    std::vector<Simulation3D::Event> published;

    // The pairs whose last part stopped touching in the step, the bodies that woke in it, and how many sleeping pairs each body has.
    std::vector<std::uint64_t> parted;
    std::vector<Wake> woken;
    std::vector<std::uint32_t> asleepPairs;
    std::size_t asleepCount = 0;
    std::size_t wakingCount = 0;
};

} // namespace haylen::physics3d::jolt
