#include "haylen/3d/physics/Vehicle3D.hpp"

#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>

#include "3d/physics/VehicleComponent3D.hpp"
#include "3d/physics/VehicleHelper3D.hpp"
#include "haylen/3d/physics/TrackedVehicle3D.hpp"
#include "haylen/3d/physics/WheeledVehicle3D.hpp"

namespace haylen::physics3d {

Vehicle3D::Vehicle3D(nodes::Component vehicle) : component(std::move(vehicle)) {
    if (dynamic_cast<const VehicleComponent3D*>(component.getType().get()) == nullptr) {
        throw std::invalid_argument("A vehicle handle needs a component of the type \"vehicle3d\".");
    }
}

Vehicle3D::Input Vehicle3D::getInput() const {
    return VehicleComponent3D::find(component).vehicle.input;
}

// The input is checked for the kind of the vehicle before the component keeps it, so a vehicle that builds later takes an input that it accepts.
void Vehicle3D::setInput(const Input& value) {
    VehicleComponent3D::Vehicle& vehicle = VehicleComponent3D::find(component).vehicle;
    if (vehicle.settings.drive == VehicleComponent3D::Drive::Wheels) {
        VehicleHelper3D::checkInput(WheeledVehicle3D::Input{.forward = value.forward, .right = value.right, .brake = value.brake, .handBrake = value.handBrake});
    } else {
        VehicleHelper3D::checkInput(TrackedVehicle3D::Input{.forward = value.forward, .leftRatio = value.leftRatio, .rightRatio = value.rightRatio, .brake = value.brake});
    }

    vehicle.input = value;
    VehicleComponent3D::Pool::applyInput(vehicle);
}

WheeledVehicle3D* Vehicle3D::getWheeled() const {
    const std::shared_ptr<WheeledVehicle3D>& wheeled = VehicleComponent3D::find(component).vehicle.wheeled;
    return wheeled != nullptr && wheeled->isValid() ? wheeled.get() : nullptr;
}

TrackedVehicle3D* Vehicle3D::getTracked() const {
    const std::shared_ptr<TrackedVehicle3D>& tracked = VehicleComponent3D::find(component).vehicle.tracked;
    return tracked != nullptr && tracked->isValid() ? tracked.get() : nullptr;
}

std::optional<Body> Vehicle3D::getBody() const {
    if (const WheeledVehicle3D* wheeled = getWheeled()) {
        return wheeled->getBody();
    }
    if (const TrackedVehicle3D* tracked = getTracked()) {
        return tracked->getBody();
    }

    return std::nullopt;
}

} // namespace haylen::physics3d
