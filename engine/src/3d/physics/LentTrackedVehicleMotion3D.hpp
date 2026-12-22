#pragma once

#include <cstdint>
#include <memory>

#include "haylen/3d/physics/TrackedVehicleMotion3D.hpp"
#include "haylen/3d/physics/TrackedVehicleMotion3DClient.hpp"
#include "haylen/3d/physics/TrackedVehicleMotion3DProvider.hpp"

namespace haylen::physics3d {

// The motion of a tracked vehicle of a backend of the engine lent through `haylen.physics3d.TrackedVehicleMotion3D`, which keeps the motion until the receiver releases it.
class LentTrackedVehicleMotion3D final : public TrackedVehicleMotion3DProvider {
  public:
    // Lends the motion and returns the client of the lent object, which the receiver releases once.
    [[nodiscard]] static TrackedVehicleMotion3DClient lend(std::unique_ptr<TrackedVehicleMotion3D> motion);

    void setInput(const TrackedVehicleMotion3DClient::Input& value) override;
    [[nodiscard]] float getEngineRPM() noexcept override;
    [[nodiscard]] std::int32_t getGear() noexcept override;
    void setGear(std::int32_t value) noexcept override;
    [[nodiscard]] WheeledVehicleMotion3DClient::WheelState getWheel(std::uint64_t index) noexcept override;
    void release() noexcept override;

  private:
    explicit LentTrackedVehicleMotion3D(std::unique_ptr<TrackedVehicleMotion3D> lent) noexcept;

    std::unique_ptr<TrackedVehicleMotion3D> motion;
};

} // namespace haylen::physics3d
