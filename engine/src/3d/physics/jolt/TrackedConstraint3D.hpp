#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Vehicle/TrackedVehicleController.h>
#include <Jolt/Physics/Vehicle/VehicleConstraint.h>

#include <cstddef>

#include "haylen/3d/physics/TrackedVehicleMotion3D.hpp"

namespace haylen::physics3d::jolt {

// The motion of a tracked vehicle by a vehicle constraint of Jolt with the controller of tracks, which Jolt runs as a step listener of the physics system before every collision step.
class TrackedConstraint3D final : public TrackedVehicleMotion3D {
  public:
    TrackedConstraint3D(JPH::PhysicsSystem& physics, JPH::Body& chassis, const TrackedVehicle3D::Options& options);
    ~TrackedConstraint3D() override;

    TrackedConstraint3D(const TrackedConstraint3D&) = delete;
    TrackedConstraint3D& operator=(const TrackedConstraint3D&) = delete;

    void setInput(const TrackedVehicle3D::Input& value) override;
    [[nodiscard]] float getEngineRPM() const override;
    [[nodiscard]] int getGear() const override;
    void setGear(int value) override;
    [[nodiscard]] VehicleWheelState3D getWheel(std::size_t index) const override;

  private:
    static void setTrack(JPH::VehicleTrackSettings& target, const TrackedVehicle3D::Track& track);
    [[nodiscard]] JPH::TrackedVehicleController& getController() const;

    JPH::PhysicsSystem& system;
    JPH::Ref<JPH::VehicleConstraint> constraint;
};

} // namespace haylen::physics3d::jolt
