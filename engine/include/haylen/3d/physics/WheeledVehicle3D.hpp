#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/VehicleEngine3D.hpp"
#include "haylen/3d/physics/VehicleGearbox3D.hpp"
#include "haylen/3d/physics/VehicleWheelState3D.hpp"
#include "haylen/3d/physics/WorldHelper3D.hpp"
#include "haylen/3d/physics/WorldState3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

class PhysicsWorld3D;
class WheeledVehicleMotion3D;

// A car or a motorcycle of a 3D world: a dynamic body, its chassis, held up by wheels on springs that cast down to the ground in every step, driven by an engine through a gearbox and differentials, steered by its front wheels, which turn toward the steering of the driver at a speed and less far as the vehicle goes faster, and kept from rolling by its anti-roll bars. With `lean`, it is a motorcycle of two wheels, front wheel first, which leans into its turns and stays upright as it rides. The vehicle drives every step of its world until it or its world is destroyed, and the object of the world must outlive it.
class WheeledVehicle3D final : public std::enable_shared_from_this<WheeledVehicle3D>, public WorldHelper3D {
  public:
    // A wheel, attached at `position` of the chassis, where its suspension starts, and travelling along `suspensionDirection` between the two lengths in meters, as a spring of the frequency in hertz and the damping ratio. The wheel turns around `steeringAxis` up to `maxSteerAngle` radians, and its brakes give at most the torques in newton meters. Directions are in the space of the chassis.
    // The friction of the tire is two curves of points, each a slip and the friction at that slip, joined by straight lines and flat past their ends: `longitudinalFriction` along the wheel over the slip ratio, 0 while the tire rolls with the ground and 1 when it slides locked, and `lateralFriction` across it over the slip angle in radians. The defaults are a road tire, which peaks at 1.2 just past a small slip and slides at 1. The friction of the ground combines with the curve, and the tire pushes the ground with at most that friction times its load, whichever way it pushes: what drives or brakes the wheel takes its share first, and the grip across the wheel keeps what is left of the ellipse of the two frictions, so a wheel that spins or locks slides sideways.
    struct Wheel {
        math::Vec3 position{};
        math::Vec3 suspensionDirection{0.0F, -1.0F, 0.0F};
        math::Vec3 steeringAxis{0.0F, 1.0F, 0.0F};
        math::Vec3 up{0.0F, 1.0F, 0.0F};
        math::Vec3 forward = math::Vec3::forward();
        float suspensionMinLength = 0.3F;
        float suspensionMaxLength = 0.5F;
        float suspensionFrequency = 1.5F;
        float suspensionDamping = 0.5F;
        float radius = 0.3F;
        float width = 0.1F;
        float maxSteerAngle = 35.0F * math::Math::kPi / 180.0F;
        float maxBrakeTorque = 1500.0F;
        float maxHandBrakeTorque = 4000.0F;
        std::vector<math::Vec2> longitudinalFriction{{0.0F, 0.0F}, {0.06F, 1.2F}, {0.2F, 1.0F}};
        std::vector<math::Vec2> lateralFriction{{0.0F, 0.0F}, {0.05F, 1.2F}, {0.35F, 1.0F}};
    };

    // A differential between two wheels, by their indexes in the list of wheels, or of one wheel, which takes all its torque, as the rear wheel of a motorcycle does: its ratio, the share of the torque that goes to the left wheel, how much faster one wheel may spin than the other before the differential locks, and the share of the torque of the engine that it takes. A vehicle has at least one differential, and the shares of the engine of its differentials add up to 1.
    struct Differential {
        std::optional<std::size_t> leftWheel = 0;
        std::optional<std::size_t> rightWheel = 1;
        float ratio = 3.42F;
        float leftRightSplit = 0.5F;
        float limitedSlipRatio = 1.4F;
        float engineTorqueRatio = 1.0F;
    };

    // An anti-roll bar between two wheels, by their indexes, whose stiffness in newtons per meter keeps the chassis from rolling in turns: the bar pushes each wheel with its stiffness times the difference between the lengths of their suspensions, and a car of 1500 kilograms takes about 20000.
    struct AntiRollBar {
        std::size_t leftWheel = 0;
        std::size_t rightWheel = 1;
        float stiffness = 20000.0F;
    };

    // How a motorcycle leans: the most it leans in radians and the spring and damping that keep it at the lean of its turn.
    struct Lean {
        float maxAngle = 45.0F * math::Math::kPi / 180.0F;
        float springConstant = 5000.0F;
        float springDamping = 1000.0F;
    };

    // The chassis is a dynamic body of the shape, the mass in kilograms and the center of mass, which a car keeps low so it does not roll over. The up and forward directions are those of the chassis, and the vehicle limits how far it pitches or rolls, up to half a turn, which is no limit. The category and mask belong to the chassis, and the wheels find the bodies that the mask takes. The steered wheels turn toward the steering of the input at `steeringSpeed` radians per second, and their lock shrinks with the speed of the chassis toward the share `highSpeedLock` of their `maxSteerAngle`, which it reaches at `highSpeed` meters per second, so a sharp input at speed turns the car without rolling it.
    // The share `tractionControl`, from 0, off, to 1, whole, holds back the power of a driven wheel before its tire breaks away: at 1 a wheel spins no faster than its tire grips and keeps the grip that a turn takes from it sideways, and at a smaller share the tire slips up to one over the share times as far, along the wheel and across it, so a car that drifts takes little of it or none.
    struct Options {
        std::shared_ptr<const CollisionShape3D> shape{};
        math::Vec3 position{};
        math::Quat rotation = math::Quat::identity();
        float mass = 1500.0F;
        std::optional<math::Vec3> centerOfMass{};
        std::uint32_t category = 1;
        std::uint32_t mask = ~std::uint32_t{0};
        math::Vec3 up{0.0F, 1.0F, 0.0F};
        math::Vec3 forward = math::Vec3::forward();
        float maxPitchRollAngle = math::Math::kPi;
        std::vector<Wheel> wheels{};
        VehicleEngine3D engine{};
        VehicleGearbox3D gearbox{};
        std::vector<Differential> differentials{};
        float differentialLimitedSlipRatio = 1.4F;
        std::vector<AntiRollBar> antiRollBars{};
        std::optional<Lean> lean{};
        float steeringSpeed = 1.5F;
        float highSpeedLock = 0.3F;
        float highSpeed = 25.0F;
        float tractionControl = 1.0F;
    };

    // What the driver does: the throttle from -1 to 1, which reverses an automatic gearbox below 0, the steering from -1, left, to 1, right, and the brake and the hand brake from 0 to 1.
    struct Input {
        float forward = 0.0F;
        float right = 0.0F;
        float brake = 0.0F;
        float handBrake = 0.0F;

        [[nodiscard]] bool operator==(const Input&) const = default;
    };

    // Throws `std::invalid_argument` with a sentence that names the option for a missing shape or one without a volume, no wheels, a wheel, a differential or an anti-roll bar out of range, a motorcycle without two wheels and values that are not finite, `std::length_error` when the world holds `maxBodies` bodies already, and `std::logic_error` once the world is destroyed.
    WheeledVehicle3D(PhysicsWorld3D& owner, Options settings);
    ~WheeledVehicle3D() override;

    WheeledVehicle3D(const WheeledVehicle3D&) = delete;
    WheeledVehicle3D& operator=(const WheeledVehicle3D&) = delete;

    static void describe(core::TypeBuilder<WheeledVehicle3D>& type);

    // Takes the vehicle and its chassis out of the world at once. Destroying a destroyed vehicle does nothing.
    void destroy() noexcept;
    [[nodiscard]] bool isValid() const noexcept {
        return motion != nullptr;
    }

    // The lifetime of the vehicle, which ends as it is destroyed, for what follows it without owning it.
    [[nodiscard]] core::Lifetime getLifetime() const noexcept {
        return lifetime.getLifetime();
    }

    // The world of the vehicle, which an ended vehicle may have outlived.
    [[nodiscard]] PhysicsWorld3D& getWorld() const noexcept {
        return world;
    }

    // Throws `std::invalid_argument` for values out of their ranges, and `std::logic_error` once the vehicle is destroyed. A throttle and every change of the input wake its chassis, while the same brake or steering again leaves a parked vehicle asleep.
    [[nodiscard]] Input getInput() const;
    void setInput(const Input& value);

    // The steering that the wheels follow now, from -1, the full lock to the left, to 1, which eases toward the steering of the input and is held within the lock of the speed.
    [[nodiscard]] float getSteering() const;

    [[nodiscard]] float getEngineRPM() const;

    // The gear of the gearbox: above 0 forward, below 0 reverse and 0 for neutral. Setting it shifts a manual gearbox, and throws `std::invalid_argument` for a gear it does not have.
    [[nodiscard]] int getGear() const;
    void setGear(int value);

    [[nodiscard]] std::size_t getWheelCount() const;

    // Throws `std::out_of_range` for an index past the last wheel.
    [[nodiscard]] VehicleWheelState3D getWheel(std::size_t index) const;

    // The chassis, a dynamic body of the world, whose events, data, friction and filters change through it, and which goes with the vehicle.
    [[nodiscard]] Body3D getBody() const;

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // The state of the helper, as `WorldHelper3D` describes.
    void saveState(WorldState3D::Writer& state) const override;
    [[nodiscard]] bool restoreState(WorldState3D::Reader& state) override;
    void hashLayout(core::Fnv1a<std::uint64_t>& hash) const override;
    void hashState(core::Fnv1a<std::uint64_t>& hash) const override;

  private:
    // The name of the helper in the layout of a world.
    static constexpr std::string_view kStateKind = "wheeledVehicle3d";

    // How far the shares of the engine of the differentials may add up from 1, which leaves room for the rounding of shares such as thirds.
    static constexpr float kShareTolerance = 1.0e-4F;

    void check(const Options& value) const;
    static void checkDifferentials(const Options& value);
    [[nodiscard]] static bool isFrictionCurve(const std::vector<math::Vec2>& points);
    void requireLive() const;
    void steer(float deltaSeconds);

    PhysicsWorld3D& world;
    Options options;
    core::LifetimeSource lifetime;
    core::Connection ending;
    core::Connection steering;
    std::unique_ptr<WheeledVehicleMotion3D> motion;
    Body3D body;
    Input input{};

    // The steering that the motion drives the wheels with, as a share of their lock, and the largest lock of the wheels in radians.
    float applied = 0.0F;
    float largestLock = 0.0F;
};

} // namespace haylen::physics3d
