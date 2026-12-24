#pragma once

#include <array>
#include <memory>
#include <span>
#include <stdexcept>

#include "3d/physics/QueryValidator3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/TrackedVehicle3D.hpp"
#include "haylen/3d/physics/VehicleEngine3D.hpp"
#include "haylen/3d/physics/VehicleGearbox3D.hpp"
#include "haylen/3d/physics/VehicleWheelState3D.hpp"
#include "haylen/3d/physics/WheeledVehicle3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

class PhysicsWorld3D;

// What the vehicles share: the checks of their options, which throw `std::invalid_argument` with a sentence that names the option, the body of the chassis of the wheeled and the tracked vehicles and the ground under their wheels.
class VehicleHelper3D final {
  public:
    // Checks the chassis and the wheels of the options of a vehicle, whose wheels have the fields that every wheel has, and returns the options of the chassis, a dynamic body at the position and the normalized rotation.
    template <typename Options> [[nodiscard]] static Body3D::Options describeChassis(const Options& options) {
        checkChassis(options.shape, options.up, options.forward, options.maxPitchRollAngle);
        if (options.wheels.empty()) {
            throw std::invalid_argument("A 3D vehicle needs at least one wheel.");
        }

        for (const auto& wheel : options.wheels) {
            const std::array<math::Vec3, 4> directions{wheel.position, wheel.suspensionDirection, wheel.up, wheel.forward};
            const std::array<float, 6> sizes{wheel.suspensionMinLength, wheel.suspensionMaxLength, wheel.suspensionFrequency, wheel.suspensionDamping, wheel.radius, wheel.width};
            checkWheel(directions, sizes);
        }

        QueryValidator3D::checkTransform({.position = options.position, .rotation = options.rotation});
        Body3D::Options chassis;
        chassis.shape = options.shape;
        chassis.position = options.position;
        chassis.rotation = options.rotation.getNormalized();
        chassis.mass = options.mass;
        chassis.centerOfMass = options.centerOfMass;
        chassis.filter.category = options.category;
        chassis.filter.mask = options.mask;
        return chassis;
    }

    static void checkDrive(const VehicleEngine3D& engine, const VehicleGearbox3D& gearbox);

    // Throw `std::invalid_argument` for an input of a vehicle on wheels or on tracks out of its ranges.
    static void checkInput(const WheeledVehicle3D::Input& input);
    static void checkInput(const TrackedVehicle3D::Input& input);

    // Throws `std::invalid_argument` for a gear that the gearbox does not have.
    static void checkGear(const VehicleGearbox3D& gearbox, int gear);

    // Whether every value is finite and of zero or more.
    [[nodiscard]] static bool isNonNegative(std::span<const float> values);

    // Fills the ground of the state from the id of the body that the backend reported, while that body lives.
    static void findGround(PhysicsWorld3D& world, VehicleWheelState3D& state);

    // Whether the direction is a finite vector of length one.
    [[nodiscard]] static bool isUnit(math::Vec3 direction);

  private:
    [[nodiscard]] static bool isWithin(float value, float low) noexcept;
    [[nodiscard]] static bool isApart(math::Vec3 first, math::Vec3 second);

    static void checkChassis(const std::shared_ptr<const CollisionShape3D>& shape, math::Vec3 up, math::Vec3 forward, float maxPitchRollAngle);

    // The position and the directions of the suspension, the up and the forward of a wheel, then its suspension lengths, spring, radius and width.
    static void checkWheel(std::span<const math::Vec3, 4> directions, std::span<const float, 6> sizes);
};

} // namespace haylen::physics3d
