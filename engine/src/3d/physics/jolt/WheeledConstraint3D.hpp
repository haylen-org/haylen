#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Vehicle/VehicleConstraint.h>
#include <Jolt/Physics/Vehicle/WheeledVehicleController.h>

#include <cstddef>

#include "haylen/3d/physics/WheeledVehicleMotion3D.hpp"

namespace haylen::physics3d::jolt {

// The motion of a wheeled vehicle by a vehicle constraint of Jolt, with the controller of wheels or, for a motorcycle, of a motorcycle, which Jolt runs as a step listener of the physics system before every collision step.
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
    [[nodiscard]] JPH::WheeledVehicleController& getController() const;

    JPH::PhysicsSystem& system;
    JPH::Ref<JPH::VehicleConstraint> constraint;
};

} // namespace haylen::physics3d::jolt
