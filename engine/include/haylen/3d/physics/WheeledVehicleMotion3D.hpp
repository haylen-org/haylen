#pragma once

#include <cstddef>

#include "haylen/3d/physics/VehicleWheelState3D.hpp"
#include "haylen/3d/physics/WheeledVehicle3D.hpp"

namespace haylen::physics3d {

// The motion of a wheeled vehicle, which the simulation of a backend makes for `WheeledVehicle3D` on a chassis it made, and which drives the chassis in every step. The vehicle checks every value before it reaches the motion and calls it on the thread that steps the world, between steps.
class WheeledVehicleMotion3D {
  public:
    WheeledVehicleMotion3D() = default;
    virtual ~WheeledVehicleMotion3D() = default;

    WheeledVehicleMotion3D(const WheeledVehicleMotion3D&) = delete;
    WheeledVehicleMotion3D& operator=(const WheeledVehicleMotion3D&) = delete;

    virtual void setInput(const WheeledVehicle3D::Input& value) = 0;
    [[nodiscard]] virtual float getEngineRPM() const = 0;
    [[nodiscard]] virtual int getGear() const = 0;
    virtual void setGear(int value) = 0;
    [[nodiscard]] virtual VehicleWheelState3D getWheel(std::size_t index) const = 0;
};

} // namespace haylen::physics3d
