#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionFilter2D.hpp"
#include "haylen/2d/physics/Joint2D.hpp"
#include "haylen/2d/physics/WorldHelper2D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

class PhysicsWorld2D;

// A car seen from the side: a box chassis on two wheels held by wheel joints on springy suspension along the vertical axis of the chassis. The motors size their torque from the mass of the car and the acceleration it asks for, so the car accelerates, brakes and coasts without lifting its nose or flipping. The center of mass sits at the height of the axles, the wheels may spin fast, an anti-roll coupling between the axles resists pitching, and the throttle turns the car in the air. The parts share a negative collision group, so the wheels never hit the chassis. The vehicle owns its bodies and acts on them every step of its world, and the end of its world destroys it.
class Vehicle2D final : public WorldHelper2D, public std::enable_shared_from_this<Vehicle2D> {
  public:
    enum class Drive : std::uint8_t {
        Rear,
        Front,
        All,
    };

    // Wheel positions are offsets from the chassis center, and the suspension travels up and down by `suspensionTravel` from where the wheels start. Accelerations are in world units per second squared and the top speed in world units per second at the rim of the wheels. The center of mass is an offset from the chassis center, the height of the axles when unset. Air control is the angular acceleration in radians per second squared that a full throttle gives the chassis while no wheel touches the ground. Anti-roll from 0 to 1 couples the springs of the two axles, which keeps the chassis level when it speeds up and slows down.
    struct Options {
        math::Vec2 position{};
        math::Vec2 chassisSize{120.0F, 30.0F};
        float wheelRadius = 16.0F;
        math::Vec2 rearWheel{-40.0F, 20.0F};
        math::Vec2 frontWheel{40.0F, 20.0F};
        float density = 2.0F;
        float wheelDensity = 1.0F;
        float wheelFriction = 0.9F;
        float suspensionFrequency = 5.0F;
        float suspensionDamping = 0.7F;
        float suspensionTravel = 10.0F;
        float acceleration = 600.0F;
        float topSpeed = 900.0F;
        float brakeAcceleration = 1600.0F;
        std::optional<math::Vec2> centerOfMass{};
        float airControl = 6.0F;
        float antiRoll = 0.5F;
        Drive drive = Drive::Rear;
        CollisionFilter2D filter{.group = -2};
        bool bullet = false;
    };

    static void describe(core::TypeBuilder<Vehicle2D>& type);

    // Throws `std::invalid_argument` for a chassis or wheel without size, a negative suspension travel, a group that is not negative, an acceleration, top speed or brake that is not positive, an anti-roll outside 0 to 1 or an invalid material, and then leaves no bodies behind.
    Vehicle2D(PhysicsWorld2D& owner, const Options& settings);
    ~Vehicle2D();

    Vehicle2D(const Vehicle2D&) = delete;
    Vehicle2D& operator=(const Vehicle2D&) = delete;

    // The input `forward` is the throttle from -1, full reverse, to 1, full ahead, and 0 lets the car roll. The brake runs from 0 to 1 and holds the wheels with that share of the brake. Values outside are clamped, and a value that is not finite throws `std::invalid_argument`. A parked car falls asleep, a control that changes wakes it and a throttle keeps it awake.
    void setForward(float value);
    [[nodiscard]] float getForward() const noexcept {
        return forward;
    }
    void setBrake(float value);
    [[nodiscard]] float getBrake() const noexcept {
        return brake;
    }

    // Tells whether a wheel touched the ground in the last step.
    [[nodiscard]] bool isOnGround() const;
    // Returns the speed of the chassis along its own axis in world units per second, positive when it drives toward its front.
    [[nodiscard]] float getSpeed() const;

    [[nodiscard]] Body2D getBody() const noexcept {
        return body;
    }
    [[nodiscard]] Body2D getRearWheel() const noexcept {
        return wheels[0];
    }
    [[nodiscard]] Body2D getFrontWheel() const noexcept {
        return wheels[1];
    }
    [[nodiscard]] const std::array<Joint2D, 2>& getJoints() const noexcept {
        return suspension;
    }
    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }
    [[nodiscard]] bool isValid() const noexcept;

    // The lifetime of the vehicle, which ends as it is destroyed, for what follows it without owning it.
    [[nodiscard]] core::Lifetime getLifetime() const noexcept {
        return lifetime.getLifetime();
    }

    // The world of the vehicle, which an ended vehicle may have outlived.
    [[nodiscard]] PhysicsWorld2D& getWorld() const noexcept {
        return world;
    }

    // Takes the bodies of the vehicle out of the world. Destroying a destroyed vehicle does nothing.
    void destroy();

    void saveState(std::vector<std::byte>& bytes) const override;
    [[nodiscard]] bool restoreState(std::span<const std::byte>& bytes) override;
    void hashLayout(core::Fnv1a<std::uint64_t>& hash) const override;
    void hashState(core::Fnv1a<std::uint64_t>& hash) const override;

  private:
    static constexpr std::string_view kStateKind = "vehicle2d";

    void build();
    void destroyBodies();
    [[nodiscard]] bool isDriven(std::size_t wheel) const noexcept;
    // Sets the motors from the throttle and the brake.
    void applyControls();
    // Turns the chassis by the throttle in the air and couples the springs of the axles on the ground.
    void update(float deltaSeconds);
    [[nodiscard]] float getCompression(std::size_t wheel) const;

    PhysicsWorld2D& world;
    Options options;
    Body2D body;
    std::array<Body2D, 2> wheels{};
    std::array<Joint2D, 2> suspension{};
    std::array<math::Vec2, 2> axles{};
    float forward = 0.0F;
    float brake = 0.0F;
    float driveTorque = 0.0F;
    float brakeTorque = 0.0F;
    core::Connection hook;
    core::Connection ending;
    core::LifetimeSource lifetime;
};

} // namespace haylen::physics2d

namespace haylen::core {

template <> struct EnumNames<haylen::physics2d::Vehicle2D::Drive> : EnumTable<haylen::physics2d::Vehicle2D::Drive> {
    static constexpr std::array<Entry, 3> kNames{{{"rear", Value::Rear}, {"front", Value::Front}, {"all", Value::All}}};
};

} // namespace haylen::core
