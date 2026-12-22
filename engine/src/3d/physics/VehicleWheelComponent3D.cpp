#include "3d/physics/VehicleWheelComponent3D.hpp"

#include <memory>
#include <string_view>

#include "3d/physics/ComponentValues3D.hpp"

namespace haylen::physics3d {

VehicleWheelComponent3D::VehicleWheelComponent3D(core::TypeRegistry& types) : ComponentType(types.add<Wheel>()) {}

void VehicleWheelComponent3D::Wheel::describe(core::TypeBuilder<Wheel>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    type.name("VehicleWheelComponent3D");
    type.defaults();
    type.field<&Wheel::radius>("radius", {.flags = saved, .unit = "meters"});
    type.field<&Wheel::width>("width", {.flags = saved, .unit = "meters"});
    type.field<&Wheel::suspensionMinLength>("suspensionMinLength", {.flags = saved, .unit = "meters"});
    type.field<&Wheel::suspensionMaxLength>("suspensionMaxLength", {.flags = saved, .unit = "meters"});
    type.field<&Wheel::suspensionFrequency>("suspensionFrequency", {.flags = saved, .unit = "hertz"});
    type.field<&Wheel::suspensionDamping>("suspensionDamping", {.flags = saved});
    type.field<&Wheel::maxSteerAngle>("maxSteerAngle", {.flags = saved, .unit = "radians"});
    type.field<&Wheel::maxBrakeTorque>("maxBrakeTorque", {.flags = saved, .unit = "newton meters"});
    type.field<&Wheel::maxHandBrakeTorque>("maxHandBrakeTorque", {.flags = saved, .unit = "newton meters"});
    type.field<&Wheel::longitudinalFriction>("longitudinalFriction", {.flags = saved});
    type.field<&Wheel::lateralFriction>("lateralFriction", {.flags = saved});
    type.field<&Wheel::trackLongitudinalFriction>("trackLongitudinalFriction", {.flags = saved});
    type.field<&Wheel::trackLateralFriction>("trackLateralFriction", {.flags = saved});
    type.field<&Wheel::driven>("driven", {.flags = saved});
    type.field<&Wheel::track>("track", {.flags = saved});
}

std::unique_ptr<nodes::ComponentPool> VehicleWheelComponent3D::createPool(nodes::NodeTree&) const {
    return std::make_unique<Pool>(*this, revision);
}

void VehicleWheelComponent3D::Pool::add(const nodes::Node&) {
    wheels.emplace_back();
    ++*revision;
}

void VehicleWheelComponent3D::Pool::remove(std::size_t index) {
    wheels[index] = std::move(wheels.back());
    wheels.pop_back();
    ++*revision;
}

void VehicleWheelComponent3D::Pool::apply(std::size_t index) {
    const Wheel& wheel = wheels[index];
    constexpr std::string_view kComponent = "vehicleWheel3d";
    ComponentValues3D::requireFinite(kComponent, "radius", wheel.radius);
    ComponentValues3D::requireFinite(kComponent, "width", wheel.width);
    ComponentValues3D::requireFinite(kComponent, "suspensionMinLength", wheel.suspensionMinLength);
    ComponentValues3D::requireFinite(kComponent, "suspensionMaxLength", wheel.suspensionMaxLength);
    ComponentValues3D::requireFinite(kComponent, "suspensionFrequency", wheel.suspensionFrequency);
    ComponentValues3D::requireFinite(kComponent, "suspensionDamping", wheel.suspensionDamping);
    ComponentValues3D::requireFinite(kComponent, "maxSteerAngle", wheel.maxSteerAngle);
    ComponentValues3D::requireFinite(kComponent, "maxBrakeTorque", wheel.maxBrakeTorque);
    ComponentValues3D::requireFinite(kComponent, "maxHandBrakeTorque", wheel.maxHandBrakeTorque);
    ComponentValues3D::requireFinite(kComponent, "trackLongitudinalFriction", wheel.trackLongitudinalFriction);
    ComponentValues3D::requireFinite(kComponent, "trackLateralFriction", wheel.trackLateralFriction);
    ComponentValues3D::requireFinite(kComponent, "longitudinalFriction", wheel.longitudinalFriction);
    ComponentValues3D::requireFinite(kComponent, "lateralFriction", wheel.lateralFriction);
    ++*revision;
}

void VehicleWheelComponent3D::Pool::run(nodes::Phase, const Batch&) {}

} // namespace haylen::physics3d
