#pragma once

#include <cstddef>

#include "haylen/3d/physics/WheeledVehicleMotion3D.hpp"
#include "haylen/3d/physics/WheeledVehicleMotion3DClient.hpp"

namespace haylen::physics3d {

// The motion of a wheeled vehicle that the simulation of a plugin makes through `haylen.physics3d.WheeledVehicleMotion3D`, which releases the motion as it ends.
class ContractWheeledVehicleMotion3D final : public WheeledVehicleMotion3D {
  public:
    explicit ContractWheeledVehicleMotion3D(WheeledVehicleMotion3DClient motion) noexcept : client(motion) {}
    ~ContractWheeledVehicleMotion3D() override;

    ContractWheeledVehicleMotion3D(const ContractWheeledVehicleMotion3D&) = delete;
    ContractWheeledVehicleMotion3D& operator=(const ContractWheeledVehicleMotion3D&) = delete;

    void setInput(const WheeledVehicle3D::Input& value) override;
    [[nodiscard]] float getEngineRPM() const override;
    [[nodiscard]] int getGear() const override;
    void setGear(int value) override;
    [[nodiscard]] VehicleWheelState3D getWheel(std::size_t index) const override;

  private:
    WheeledVehicleMotion3DClient client;
};

} // namespace haylen::physics3d
