#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Vehicle/VehicleConstraint.h>
#include <Jolt/Physics/Vehicle/WheeledVehicleController.h>

#include <cstddef>
#include <vector>

#include "haylen/3d/physics/WheeledVehicleMotion3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics3d::jolt {

// The motion of a wheeled vehicle by a vehicle constraint of Jolt, with the controller of wheels or, for a motorcycle, of a motorcycle, which Jolt runs as a step listener of the physics system before every collision step. Its tires grip within the ellipse of their two frictions.
class WheeledConstraint3D final : public WheeledVehicleMotion3D {
  public:
    WheeledConstraint3D(JPH::PhysicsSystem& physics, JPH::Body& chassis, const WheeledVehicle3D::Options& options);
    ~WheeledConstraint3D() override;

    WheeledConstraint3D(const WheeledConstraint3D&) = delete;
    WheeledConstraint3D& operator=(const WheeledConstraint3D&) = delete;

    void setInput(const WheeledVehicle3D::Input& value) override;
    [[nodiscard]] float getEngineRPM() const override;
    [[nodiscard]] int getGear() const override;
    void setGear(int value) override;
    [[nodiscard]] VehicleWheelState3D getWheel(std::size_t index) const override;

  private:
    // The peaks of the friction curves of a tire, each a slip and a friction, whether the engine drives its wheel, the friction of the ground under it and how far across it slips as this step found it, as a share of the slip of its peak.
    struct Tire {
        math::Vec2 longitudinalPeak;
        math::Vec2 lateralPeak;
        bool driven = false;
        float ground = 0.0F;
        float sideways = 0.0F;
    };

    // The speed over the ground in meters per second under which a slip counts as at this speed.
    static constexpr float kSlowestSlip = 0.1F;

    // The traction control counts how far across a tire of a car slower than a walk slips as at a walk, in meters per second, since the sway of its springs would hold back a car that starts, and a friction curve that peaks at no slip as one that peaks at this slip angle in radians.
    static constexpr float kWalk = 1.0F;
    static constexpr float kLeastPeak = 0.01F;

    // Reads how much the tire of a wheel on the ground slips, with its center in the world.
    void readSlip(const JPH::Wheel& wheel, JPH::Vec3Arg center, VehicleWheelState3D& state) const;

    static constexpr float kDegreesPerRadian = 180.0F / math::Math::kPi;

    static void setCurve(JPH::LinearCurve& target, const std::vector<math::Vec2>& points, float slipScale);
    [[nodiscard]] static math::Vec2 getPeak(const std::vector<math::Vec2>& points);
    [[nodiscard]] JPH::WheeledVehicleController& getController() const;
    [[nodiscard]] JPH::Vec3 getVelocity(const JPH::Wheel& wheel) const;
    void combineFriction(JPH::uint wheelIndex, float& longitudinal, float& lateral, const JPH::Body& ground);
    void limitTire(JPH::uint wheelIndex, float& longitudinal, float& lateral, float suspensionImpulse, float longitudinalFriction, float lateralFriction, float longitudinalSlip);
    void holdPower(JPH::uint wheelIndex, float& longitudinal, float grip);

    JPH::PhysicsSystem& system;
    JPH::Ref<JPH::VehicleConstraint> constraint;
    std::vector<Tire> tires;
    float tractionControl;
};

} // namespace haylen::physics3d::jolt
