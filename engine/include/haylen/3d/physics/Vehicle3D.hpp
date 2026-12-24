#pragma once

#include <optional>

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/nodes/Component.hpp"

namespace haylen::physics3d {

class TrackedVehicle3D;
class WheeledVehicle3D;

// Handle to the `vehicle3d` component of a 3D node, which `Physics3DPlugin::getVehicleType` names: a car, a motorcycle or a tracked vehicle built from its node, the chassis, and the child nodes that hold a `vehicleWheel3d` component, its wheels. The vehicle builds in the physics world of the `nodes::World` of its tree, which `Physics3DPlugin::getWorld` gives, at the place of its node, and builds again when a property of it or of a wheel changes or a wheel joins or leaves, keeping its speed. After every frame it places its node where its chassis is and turns, steers and lowers the children of each wheel node as the wheel rides. The input of the driver stays with the component, so it drives a vehicle that builds again. Every method throws `std::logic_error` once the node is gone and `std::invalid_argument` once it holds no vehicle.
class Vehicle3D final {
  public:
    // What the driver does, with the meanings of `WheeledVehicle3D::Input` for a vehicle on wheels and of `TrackedVehicle3D::Input` for one on tracks: the throttle, the steering, the brake and the hand brake from 0 to 1, and the share of speed of each track.
    struct Input {
        float forward = 0.0F;
        float right = 0.0F;
        float brake = 0.0F;
        float handBrake = 0.0F;
        float leftRatio = 1.0F;
        float rightRatio = 1.0F;
    };

    // Throws `std::invalid_argument` for a component of another type.
    explicit Vehicle3D(nodes::Component vehicle);

    [[nodiscard]] bool isValid() const noexcept {
        return component.isValid();
    }
    [[nodiscard]] const nodes::Component& getComponent() const noexcept {
        return component;
    }

    // Throws `std::invalid_argument` for values out of the ranges of the inputs of both kinds of vehicle, so a vehicle keeps its input when its drive changes.
    [[nodiscard]] Input getInput() const;
    void setInput(const Input& value);

    // The vehicle that the component built, of the kind its `drive` names, or null until the world of its tree has a physics world and the late phase of a frame built it.
    [[nodiscard]] WheeledVehicle3D* getWheeled() const;
    [[nodiscard]] TrackedVehicle3D* getTracked() const;

    // The chassis of the built vehicle, or nothing before it builds.
    [[nodiscard]] std::optional<Body3D> getBody() const;

    friend bool operator==(const Vehicle3D& lhs, const Vehicle3D& rhs) noexcept {
        return lhs.component == rhs.component;
    }

  private:
    nodes::Component component;
};

} // namespace haylen::physics3d
