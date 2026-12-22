#pragma once

#include <cstdint>
#include <memory>

#include "haylen/3d/physics/WheeledVehicleMotion3D.hpp"
#include "haylen/3d/physics/WheeledVehicleMotion3DClient.hpp"
#include "haylen/3d/physics/WheeledVehicleMotion3DProvider.hpp"

namespace haylen::physics3d {

// The motion of a wheeled vehicle of a backend of the engine lent through `haylen.physics3d.WheeledVehicleMotion3D`, which keeps the motion until the receiver releases it.
class LentWheeledVehicleMotion3D final : public WheeledVehicleMotion3DProvider {
  public:
    // Lends the motion and returns the client of the lent object, which the receiver releases once.
    [[nodiscard]] static WheeledVehicleMotion3DClient lend(std::unique_ptr<WheeledVehicleMotion3D> motion);

    void setInput(const WheeledVehicleMotion3DClient::Input& value) override;
    [[nodiscard]] float getEngineRPM() noexcept override;
    [[nodiscard]] std::int32_t getGear() noexcept override;
    void setGear(std::int32_t value) noexcept override;
    [[nodiscard]] WheeledVehicleMotion3DClient::WheelState getWheel(std::uint64_t index) noexcept override;
    void release() noexcept override;

  private:
    explicit LentWheeledVehicleMotion3D(std::unique_ptr<WheeledVehicleMotion3D> lent) noexcept;

    std::unique_ptr<WheeledVehicleMotion3D> motion;
};

} // namespace haylen::physics3d
