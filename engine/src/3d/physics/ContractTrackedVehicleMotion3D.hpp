#pragma once

#include <cstddef>

#include "haylen/3d/physics/TrackedVehicleMotion3D.hpp"
#include "haylen/3d/physics/TrackedVehicleMotion3DClient.hpp"

namespace haylen::physics3d {

// The motion of a tracked vehicle that the simulation of a plugin makes through `haylen.physics3d.TrackedVehicleMotion3D`, which releases the motion as it ends.
class ContractTrackedVehicleMotion3D final : public TrackedVehicleMotion3D {
  public:
    explicit ContractTrackedVehicleMotion3D(TrackedVehicleMotion3DClient motion) noexcept : client(motion) {}
    ~ContractTrackedVehicleMotion3D() override;

    ContractTrackedVehicleMotion3D(const ContractTrackedVehicleMotion3D&) = delete;
    ContractTrackedVehicleMotion3D& operator=(const ContractTrackedVehicleMotion3D&) = delete;

    void setInput(const TrackedVehicle3D::Input& value) override;
    [[nodiscard]] float getEngineRPM() const override;
    [[nodiscard]] int getGear() const override;
    void setGear(int value) override;
    [[nodiscard]] VehicleWheelState3D getWheel(std::size_t index) const override;

  private:
    TrackedVehicleMotion3DClient client;
};

} // namespace haylen::physics3d
