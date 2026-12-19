#include "3d/physics/VehicleWheelComponent3D.hpp"

#include <memory>
#include <stdexcept>
#include <string>

namespace haylen::physics3d {

VehicleWheelComponent3D::VehicleWheelComponent3D(core::TypeRegistry& types) : ComponentType3D(describe<Wheel>(types)) {}

void VehicleWheelComponent3D::Wheel::describe(core::TypeBuilder<Wheel>& type) {
    constexpr core::TypeDescriptor::Flags kSaved{.serialize = true, .inspect = true};
    // clang-format off
    type.name("VehicleWheelComponent3D")
        .field<&Wheel::radius>("radius", {.flags = kSaved, .unit = "meters"})
        .field<&Wheel::width>("width", {.flags = kSaved, .unit = "meters"})
        .field<&Wheel::suspensionMinLength>("suspensionMinLength", {.flags = kSaved, .unit = "meters"})
        .field<&Wheel::suspensionMaxLength>("suspensionMaxLength", {.flags = kSaved, .unit = "meters"})
        .field<&Wheel::suspensionFrequency>("suspensionFrequency", {.flags = kSaved, .unit = "hertz"})
        .field<&Wheel::suspensionDamping>("suspensionDamping", {.flags = kSaved})
        .field<&Wheel::maxSteerAngle>("maxSteerAngle", {.flags = kSaved, .unit = "radians"})
        .field<&Wheel::maxBrakeTorque>("maxBrakeTorque", {.flags = kSaved, .unit = "newton meters"})
        .field<&Wheel::maxHandBrakeTorque>("maxHandBrakeTorque", {.flags = kSaved, .unit = "newton meters"})
        .field<&Wheel::longitudinalFriction>("longitudinalFriction", {.flags = kSaved})
        .field<&Wheel::lateralFriction>("lateralFriction", {.flags = kSaved})
        .field<&Wheel::driven>("driven", {.flags = kSaved})
        .field<&Wheel::track>("track", {.flags = kSaved});
    // clang-format on
}

std::unique_ptr<nodes3d::ComponentPool3D> VehicleWheelComponent3D::createPool(nodes3d::NodeTree3D&) const {
    return std::make_unique<Pool>(*this, revision);
}

void VehicleWheelComponent3D::Pool::add(const nodes3d::Node3D&, std::span<const Value> values) {
    Wheel wheel;
    for (const Value& value : values) {
        write(wheel, *value.property, value.value);
    }

    wheels.push_back(wheel);
    ++*revision;
}

void VehicleWheelComponent3D::Pool::remove(std::size_t index) {
    wheels[index] = wheels.back();
    wheels.pop_back();
    ++*revision;
}

core::Variant VehicleWheelComponent3D::Pool::get(std::size_t index, const core::TypeDescriptor::Property& property) const {
    return property.read(&wheels[index]);
}

void VehicleWheelComponent3D::Pool::set(std::size_t index, const core::TypeDescriptor::Property& property, const core::Variant& value) {
    write(wheels[index], property, value);
    ++*revision;
}

void VehicleWheelComponent3D::Pool::run(Phase, const Batch&) {}

void VehicleWheelComponent3D::Pool::write(Wheel& wheel, const core::TypeDescriptor::Property& property, const core::Variant& value) const {
    const core::Variant::Kind kind = value.getKind();
    const bool friction = kind == core::Variant::Kind::Null || kind == core::Variant::Kind::Number || kind == core::Variant::Kind::Integer || kind == core::Variant::Kind::List;
    if (property.isAny() && !friction) {
        throw std::invalid_argument("The \"vehicleWheel\" component property \"" + property.getName() + "\" takes a curve of {slip, friction} points for a tire, one number for a wheel of a track, or nil for the friction of a road tire or of a track.");
    }

    requireFinite(property, value);
    property.write(&wheel, value);
}

} // namespace haylen::physics3d
