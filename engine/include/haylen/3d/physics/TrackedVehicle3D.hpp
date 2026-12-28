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
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

class PhysicsWorld3D;
class TrackedVehicleMotion3D;

// A vehicle of a 3D world that runs on two tracks, such as a tank or a bulldozer: a dynamic body, its chassis, held up by the wheels of its tracks on springs that cast down to the ground in every step, and driven by an engine through a gearbox into the driven wheel of each track, which moves every wheel of its track. It steers by running its tracks at different speeds, and turns on the spot when they run opposite ways. The vehicle drives every step of its world until it or its world is destroyed, and the object of the world must outlive it.
class TrackedVehicle3D final : public std::enable_shared_from_this<TrackedVehicle3D>, public WorldHelper3D {
  public:
    // A wheel of a track, attached at `position` of the chassis, where its suspension starts, and travelling along `suspensionDirection` between the two lengths in meters, as a spring of the frequency in hertz and the damping ratio. The friction of the track on the ground under the wheel holds it along and across the direction of the vehicle. A track grips far more along than across, where its links slide so the vehicle can turn. Directions are in the space of the chassis.
    struct Wheel {
        math::Vec3 position{};
        math::Vec3 suspensionDirection{0.0F, -1.0F, 0.0F};
        math::Vec3 up{0.0F, 1.0F, 0.0F};
        math::Vec3 forward = math::Vec3::forward();
        float suspensionMinLength = 0.3F;
        float suspensionMaxLength = 0.5F;
        float suspensionFrequency = 1.0F;
        float suspensionDamping = 0.5F;
        float radius = 0.3F;
        float width = 0.1F;
        float longitudinalFriction = 4.0F;
        float lateralFriction = 1.0F;
    };

    // A track over some of the wheels, by their indexes in the list of wheels, one of which, `drivenWheel`, the engine turns. The inertia of the track and its wheels in kilograms times square meters, how fast they slow by themselves, the most torque its brake gives in newton meters and the ratio between the gearbox and the driven wheel are as seen on the driven wheel.
    struct Track {
        std::vector<std::size_t> wheels{};
        std::size_t drivenWheel = 0;
        float inertia = 10.0F;
        float angularDamping = 0.5F;
        float maxBrakeTorque = 15000.0F;
        float differentialRatio = 6.0F;
    };

    // The chassis is a dynamic body of the shape, the mass in kilograms and the center of mass. The up and forward directions are those of the chassis, the left track runs on its left side, and the vehicle limits how far it pitches or rolls, up to half a turn, which is no limit. Every wheel belongs to one track. The category and mask belong to the chassis, and the wheels find the bodies that the mask takes.
    struct Options {
        std::shared_ptr<const CollisionShape3D> shape{};
        math::Vec3 position{};
        math::Quat rotation = math::Quat::identity();
        float mass = 4000.0F;
        std::optional<math::Vec3> centerOfMass{};
        std::uint32_t category = 1;
        std::uint32_t mask = ~std::uint32_t{0};
        math::Vec3 up{0.0F, 1.0F, 0.0F};
        math::Vec3 forward = math::Vec3::forward();
        float maxPitchRollAngle = math::Math::kPi;
        std::vector<Wheel> wheels{};
        Track leftTrack{};
        Track rightTrack{};
        VehicleEngine3D engine{.maxTorque = 500.0F, .minRPM = 500.0F, .maxRPM = 4000.0F};
        VehicleGearbox3D gearbox{.gearRatios = {4.0F, 3.0F, 2.0F, 1.0F}, .reverseGearRatios = {-4.0F, -3.0F}, .shiftUpRPM = 3500.0F, .shiftDownRPM = 1000.0F};
    };

    // What the driver does: the throttle from -1 to 1, which reverses an automatic gearbox below 0, how fast each track runs as a share of the speed the engine gives it, from -1 to 1 but not 0, so a ratio below 0 runs that track backward, and the brake from 0 to 1. A vehicle whose tracks run opposite ways with the throttle open turns on the spot.
    struct Input {
        float forward = 0.0F;
        float leftRatio = 1.0F;
        float rightRatio = 1.0F;
        float brake = 0.0F;
    };

    // Throws `std::invalid_argument` with a sentence that names the option for a missing shape or one without a volume, no wheels, a wheel without a track or in both, a track without wheels or whose driven wheel is not one of them, values out of range or not finite, `std::length_error` when the world holds `maxBodies` bodies already, and `std::logic_error` once the world is destroyed.
    TrackedVehicle3D(PhysicsWorld3D& owner, Options settings);
    ~TrackedVehicle3D() override;

    TrackedVehicle3D(const TrackedVehicle3D&) = delete;
    TrackedVehicle3D& operator=(const TrackedVehicle3D&) = delete;

    static void describe(core::TypeBuilder<TrackedVehicle3D>& type);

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

    // Throws `std::invalid_argument` for values out of their ranges, and `std::logic_error` once the vehicle is destroyed. A throttle and a change of the throttle or the brake wake its chassis, while the same brake again leaves a parked vehicle asleep.
    [[nodiscard]] Input getInput() const;
    void setInput(const Input& value);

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
    static constexpr std::string_view kStateKind = "trackedVehicle3d";

    void check(const Options& value) const;
    void requireLive() const;

    PhysicsWorld3D& world;
    Options options;
    core::LifetimeSource lifetime;
    core::Connection ending;
    std::unique_ptr<TrackedVehicleMotion3D> motion;
    Body3D body;
    Input input{};
};

} // namespace haylen::physics3d
