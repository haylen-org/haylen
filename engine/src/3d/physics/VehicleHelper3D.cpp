#include "3d/physics/VehicleHelper3D.hpp"

#include <algorithm>
#include <cmath>

#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::physics3d {

void VehicleHelper3D::checkChassis(const std::shared_ptr<const CollisionShape3D>& shape, math::Vec3 up, math::Vec3 forward, float maxPitchRollAngle) {
    if (shape == nullptr || !shape->isSolid()) {
        throw std::invalid_argument("The chassis of a 3D vehicle needs a shape with a volume, such as a box.");
    }

    if (!isUnit(up) || !isUnit(forward) || !isApart(up, forward)) {
        throw std::invalid_argument("The \"up\" and \"forward\" directions of a 3D vehicle must be vectors of length one that do not lie along one line.");
    }

    if (!(maxPitchRollAngle >= 0.0F && maxPitchRollAngle <= math::Math::kPi)) {
        throw std::invalid_argument("The \"maxPitchRollAngle\" of a 3D vehicle must be an angle from 0 to half a turn, in radians, where half a turn is no limit.");
    }
}

void VehicleHelper3D::checkWheel(std::span<const math::Vec3, 4> directions, std::span<const float, 6> sizes) {
    const math::Vec3 position = directions[0];
    const bool directed = std::ranges::all_of(directions.subspan<1>(), [](math::Vec3 each) { return each.isFinite() && !each.isZero(); });
    const bool facing = directed && isApart(directions[2], directions[3]);
    const float suspensionMinLength = sizes[0];
    const float suspensionMaxLength = sizes[1];
    const float suspensionFrequency = sizes[2];
    const float radius = sizes[4];
    if (!position.isFinite() || !facing || !isNonNegative(sizes) || radius <= 0.0F || suspensionFrequency <= 0.0F || suspensionMaxLength < suspensionMinLength) {
        throw std::invalid_argument("The wheels of a 3D vehicle need finite positions, directions that are not zero, an \"up\" and a \"forward\" that do not lie along one line, a radius and a \"suspensionFrequency\" above zero, a \"suspensionMaxLength\" of at least the \"suspensionMinLength\" and sizes and a \"suspensionDamping\" of zero or more.");
    }
}

void VehicleHelper3D::checkInput(const WheeledVehicle3D::Input& input) {
    if (!isWithin(input.forward, -1.0F) || !isWithin(input.right, -1.0F) || !isWithin(input.brake, 0.0F) || !isWithin(input.handBrake, 0.0F)) {
        throw std::invalid_argument("The \"forward\" and \"right\" inputs of a 3D vehicle go from -1 to 1, and its \"brake\" and \"handBrake\" from 0 to 1.");
    }
}

void VehicleHelper3D::checkInput(const TrackedVehicle3D::Input& input) {
    const bool ratios = isWithin(input.leftRatio, -1.0F) && isWithin(input.rightRatio, -1.0F) && input.leftRatio != 0.0F && input.rightRatio != 0.0F;
    if (!isWithin(input.forward, -1.0F) || !ratios || !isWithin(input.brake, 0.0F)) {
        throw std::invalid_argument("The \"forward\" input of a 3D tracked vehicle goes from -1 to 1, its \"leftRatio\" and \"rightRatio\" from -1 to 1 without 0, and its \"brake\" from 0 to 1.");
    }
}

bool VehicleHelper3D::isWithin(float value, float low) noexcept {
    return std::isfinite(value) && value >= low && value <= 1.0F;
}

// Every gearbox that passes keeps the rules of the controllers of the backend, so a shift never waits for revolutions that the engine never reaches.
void VehicleHelper3D::checkDrive(const VehicleEngine3D& engine, const VehicleGearbox3D& gearbox) {
    const std::array<float, 3> engineValues{engine.maxTorque, engine.inertia, engine.angularDamping};
    if (!isNonNegative(engineValues) || !(engine.minRPM > 0.0F && engine.minRPM < engine.maxRPM) || !std::isfinite(engine.maxRPM)) {
        throw std::invalid_argument("The engine of a 3D vehicle needs a \"maxTorque\", an \"inertia\" and an \"angularDamping\" of zero or more and a \"minRPM\" above zero and below its \"maxRPM\".");
    }

    const bool forwardGears = !gearbox.gearRatios.empty() && std::ranges::all_of(gearbox.gearRatios, [](float each) { return std::isfinite(each) && each > 0.0F; });
    const bool reverseGears = std::ranges::all_of(gearbox.reverseGearRatios, [](float each) { return std::isfinite(each) && each < 0.0F; });
    if (!forwardGears || !reverseGears) {
        throw std::invalid_argument("The gearbox of a 3D vehicle needs at least one gear with a ratio above zero, and reverse gears with ratios below zero.");
    }

    const std::array<float, 4> times{gearbox.switchTime, gearbox.clutchReleaseTime, gearbox.switchLatency, gearbox.clutchStrength};
    const bool automatic = gearbox.mode == VehicleGearbox3D::Mode::Automatic;
    const bool shifts = gearbox.shiftDownRPM > 0.0F && gearbox.shiftDownRPM < gearbox.shiftUpRPM && std::isfinite(gearbox.shiftUpRPM) && (!automatic || gearbox.shiftUpRPM < engine.maxRPM);
    if (!isNonNegative(times) || gearbox.clutchStrength <= 0.0F || !shifts) {
        throw std::invalid_argument("The gearbox of a 3D vehicle needs times of zero or more, a \"clutchStrength\" above zero and a \"shiftDownRPM\" above zero and below its \"shiftUpRPM\", which an automatic gearbox keeps below the \"maxRPM\" of the engine.");
    }
}

void VehicleHelper3D::checkGear(const VehicleGearbox3D& gearbox, int gear) {
    const auto forwardGears = static_cast<int>(gearbox.gearRatios.size());
    const auto reverseGears = static_cast<int>(gearbox.reverseGearRatios.size());
    if (gear > forwardGears || gear < -reverseGears) {
        throw std::invalid_argument("The gearbox of the 3D vehicle has no such gear.");
    }
}

bool VehicleHelper3D::isNonNegative(std::span<const float> values) {
    return std::ranges::all_of(values, [](float each) { return std::isfinite(each) && each >= 0.0F; });
}

bool VehicleHelper3D::isUnit(math::Vec3 direction) {
    const float length = direction.getLength();
    return std::isfinite(length) && std::abs(length - 1.0F) <= 1.0e-3F;
}

// Two directions along one line give the wheels no side to roll across.
bool VehicleHelper3D::isApart(math::Vec3 first, math::Vec3 second) {
    return math::Vec3::cross(first.getNormalized(), second.getNormalized()).getLength() > 1.0e-3F;
}

void VehicleHelper3D::findGround(PhysicsWorld3D& world, VehicleWheelState3D& state) {
    if (!state.groundId) {
        return;
    }

    const Body3D ground{&world, world.getKey(), *state.groundId};
    if (ground.isValid()) {
        state.ground = ground;
    }
}

} // namespace haylen::physics3d
