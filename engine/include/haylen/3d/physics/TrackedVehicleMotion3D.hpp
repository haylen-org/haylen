#pragma once

#include <cstddef>

#include "haylen/3d/physics/TrackedVehicle3D.hpp"
#include "haylen/3d/physics/VehicleWheelState3D.hpp"

namespace haylen::physics3d {

// The motion of a tracked vehicle, which the simulation of a backend makes for `TrackedVehicle3D` on a chassis it made, and which drives the chassis in every step. The vehicle checks every value before it reaches the motion and calls it on the thread that steps the world, between steps.
class TrackedVehicleMotion3D {
  public:
    TrackedVehicleMotion3D() = default;
    virtual ~TrackedVehicleMotion3D() = default;

    TrackedVehicleMotion3D(const TrackedVehicleMotion3D&) = delete;
    TrackedVehicleMotion3D& operator=(const TrackedVehicleMotion3D&) = delete;

    virtual void setInput(const TrackedVehicle3D::Input& value) = 0;
    [[nodiscard]] virtual float getEngineRPM() const = 0;
    [[nodiscard]] virtual int getGear() const = 0;
    virtual void setGear(int value) = 0;
    [[nodiscard]] virtual VehicleWheelState3D getWheel(std::size_t index) const = 0;
};

} // namespace haylen::physics3d
