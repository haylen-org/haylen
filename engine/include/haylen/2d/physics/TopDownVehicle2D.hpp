#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionFilter2D.hpp"
#include "haylen/2d/physics/Vehicle2D.hpp"
#include "haylen/2d/physics/WorldHelper2D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

class PhysicsWorld2D;

// A car seen from above on a world without gravity: a box body with a front and a rear axle whose tires grip sideways up to a limit, so it steers, drifts when a turn asks for more grip than the tires have, skids on the hand brake and slows down by rolling drag. It faces its positive x axis at rotation 0. The vehicle owns its body and acts on it every step of its world, and the end of its world destroys it.
class TopDownVehicle2D final : public WorldHelper2D, public std::enable_shared_from_this<TopDownVehicle2D> {
  public:
    // The axles are distances along the car from its center, front positive. Accelerations are in world units per second squared and speeds in world units per second. Grip is the sideways acceleration the tires hold before they slide, and the hand brake keeps `handBrakeGrip` of the rear grip. Steering turns the front tires up to `maxSteerAngle` radians at `steeringSpeed` radians per second, and the lock shrinks toward `highSpeedLock` of itself at the top speed. Rolling drag slows the car by that share of its speed every second.
    struct Options {
        math::Vec2 position{};
        float rotation = 0.0F;
        math::Vec2 size{80.0F, 40.0F};
        float density = 1.0F;
        float friction = 0.3F;
        float restitution = 0.2F;
        float frontAxle = 26.0F;
        float rearAxle = -26.0F;
        float acceleration = 700.0F;
        float reverseAcceleration = 350.0F;
        float topSpeed = 900.0F;
        float reverseSpeed = 300.0F;
        float brakeAcceleration = 1500.0F;
        float grip = 1400.0F;
        float handBrakeGrip = 0.25F;
        float maxSteerAngle = 0.6F;
        float steeringSpeed = 4.0F;
        float highSpeedLock = 0.4F;
        float rollingDrag = 0.4F;
        float angularDamping = 2.0F;
        Vehicle2D::Drive drive = Vehicle2D::Drive::Rear;
        CollisionFilter2D filter{};
        bool bullet = false;
    };

    static void describe(core::TypeBuilder<TopDownVehicle2D>& type);

    // Throws `std::invalid_argument` for a car without size, an acceleration, speed, brake or grip that is not positive, a hand brake grip or high speed lock outside 0 to 1, a front axle that is not ahead of the rear one or an invalid material, and then leaves no body behind.
    TopDownVehicle2D(PhysicsWorld2D& owner, const Options& settings);
    ~TopDownVehicle2D();

    TopDownVehicle2D(const TopDownVehicle2D&) = delete;
    TopDownVehicle2D& operator=(const TopDownVehicle2D&) = delete;

    // The input `forward` is the throttle from -1, full reverse, to 1, full ahead, and the input `right` the steering from -1, full left as seen from the driver, to 1, full right. The brake runs from 0 to 1. Values outside are clamped, and a value that is not finite throws `std::invalid_argument`. A parked car falls asleep, and a throttle wakes it and keeps it awake.
    void setForward(float value);
    [[nodiscard]] float getForward() const noexcept {
        return forward;
    }
    void setRight(float value);
    [[nodiscard]] float getRight() const noexcept {
        return right;
    }
    void setBrake(float value);
    [[nodiscard]] float getBrake() const noexcept {
        return brake;
    }
    void setHandBrake(bool value) noexcept {
        handBrake = value;
    }
    [[nodiscard]] bool isHandBrake() const noexcept {
        return handBrake;
    }

    // The angle the front tires turn now, the speed along the car, positive forward, and the sideways speed of the rear axle, which grows while the car drifts.
    [[nodiscard]] float getSteeringAngle() const noexcept {
        return steeringAngle;
    }
    [[nodiscard]] float getSpeed() const;
    [[nodiscard]] float getSlip() const;
    // Tells whether a tire slid in the last step because the turn asked for more grip than it has.
    [[nodiscard]] bool isDrifting() const noexcept {
        return drifting;
    }

    [[nodiscard]] Body2D getBody() const noexcept {
        return body;
    }
    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }
    [[nodiscard]] bool isValid() const noexcept {
        return body.isValid();
    }

    // The lifetime of the vehicle, which ends as it is destroyed, for what follows it without owning it.
    [[nodiscard]] core::Lifetime getLifetime() const noexcept {
        return lifetime.getLifetime();
    }

    // The world of the vehicle, which an ended vehicle may have outlived.
    [[nodiscard]] PhysicsWorld2D& getWorld() const noexcept {
        return world;
    }

    // Takes the body of the vehicle out of the world. Destroying a destroyed vehicle does nothing.
    void destroy();

    void saveState(std::vector<std::byte>& bytes) const override;
    [[nodiscard]] bool restoreState(std::span<const std::byte>& bytes) override;
    void hashLayout(core::Fnv1a<std::uint64_t>& hash) const override;
    void hashState(core::Fnv1a<std::uint64_t>& hash) const override;

  private:
    static constexpr std::string_view kStateKind = "topDownVehicle2d";

    // Cancels the sideways speed of one axle up to its grip and drives or brakes it, and returns whether it slid.
    bool updateAxle(float distance, float angle, float grip, bool driven, float deltaSeconds);
    void update(float deltaSeconds);

    PhysicsWorld2D& world;
    Options options;
    Body2D body;
    float forward = 0.0F;
    float right = 0.0F;
    float brake = 0.0F;
    bool handBrake = false;
    float steeringAngle = 0.0F;
    bool drifting = false;
    core::Connection hook;
    core::Connection ending;
    core::LifetimeSource lifetime;
};

} // namespace haylen::physics2d
