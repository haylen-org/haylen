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

// A vehicle that built tells its own input, since a world that goes back to a state gives its vehicles the input of that moment.
Vehicle3D::Input Vehicle3D::getInput() const {
    Input input = VehicleComponent3D::find(component).vehicle.input;
    if (const WheeledVehicle3D* wheeled = getWheeled()) {
        const WheeledVehicle3D::Input driven = wheeled->getInput();
        input.forward = driven.forward;
        input.right = driven.right;
        input.brake = driven.brake;
        input.handBrake = driven.handBrake;
    }
    if (const TrackedVehicle3D* tracked = getTracked()) {
        const TrackedVehicle3D::Input driven = tracked->getInput();
        input.forward = driven.forward;
        input.leftRatio = driven.leftRatio;
        input.rightRatio = driven.rightRatio;
        input.brake = driven.brake;
    }

    return input;
}

// The input is checked for both kinds of vehicle before the component keeps it, so a vehicle that builds later, or again after its drive changed, takes it.
void Vehicle3D::setInput(const Input& value) {
    VehicleComponent3D::Vehicle& vehicle = VehicleComponent3D::find(component).vehicle;
    VehicleHelper3D::checkInput(WheeledVehicle3D::Input{.forward = value.forward, .right = value.right, .brake = value.brake, .handBrake = value.handBrake});
    VehicleHelper3D::checkInput(TrackedVehicle3D::Input{.forward = value.forward, .leftRatio = value.leftRatio, .rightRatio = value.rightRatio, .brake = value.brake});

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

std::optional<Body3D> Vehicle3D::getBody() const {
    if (const WheeledVehicle3D* wheeled = getWheeled()) {
        return wheeled->getBody();
    }
    if (const TrackedVehicle3D* tracked = getTracked()) {
        return tracked->getBody();
    }

    return std::nullopt;
}

} // namespace haylen::physics3d
