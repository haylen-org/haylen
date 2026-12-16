#include "3d/physics/VehicleWheelComponent3D.hpp"

#include <algorithm>
#include <memory>
#include <stdexcept>
#include <string>

#include "3d/physics/ComponentValues3D.hpp"

namespace haylen::physics3d {

VehicleWheelComponent3D::VehicleWheelComponent3D()
    : properties{
          Property{.name = "radius", .kind = Kind::Number, .defaultValue = 0.3F, .description = "The radius of the wheel, in meters."}, Property{.name = "width", .kind = Kind::Number, .defaultValue = 0.1F, .description = "The width of the wheel, in meters."}, Property{.name = "suspensionMinLength", .kind = Kind::Number, .defaultValue = 0.3F, .description = "The shortest the suspension gets, in meters below the node."}, Property{.name = "suspensionMaxLength", .kind = Kind::Number, .defaultValue = 0.5F, .description = "The longest the suspension gets, in meters below the node."}, Property{.name = "suspensionFrequency", .kind = Kind::Number, .defaultValue = 1.5F, .description = "How fast the spring of the suspension swings, in hertz."}, Property{.name = "suspensionDamping", .kind = Kind::Number, .defaultValue = 0.5F, .description = "How much the suspension damps its spring, as a ratio."}, Property{.name = "maxSteerAngle", .kind = Kind::Number, .defaultValue = 0.0F, .description = "How far the wheel steers, in radians, 0 for a wheel that does not steer."}, Property{.name = "maxBrakeTorque", .kind = Kind::Number, .defaultValue = 1500.0F, .description = "The most torque of the brake, in newton meters."}, Property{.name = "maxHandBrakeTorque", .kind = Kind::Number, .defaultValue = 4000.0F, .description = "The most torque of the hand brake, in newton meters."}, Property{.name = "longitudinalFriction", .kind = Kind::Json, .defaultValue = nullptr, .description = "The friction along the wheel: for a tire a curve of {slip ratio, friction} points, for a wheel of a track one number, and nil for the friction of a road tire or of a track."}, Property{.name = "lateralFriction", .kind = Kind::Json, .defaultValue = nullptr, .description = "The friction across the wheel: for a tire a curve of {slip angle in radians, friction} points, for a wheel of a track one number, and nil for the friction of a road tire or of a track."}, Property{.name = "driven", .kind = Kind::Boolean, .defaultValue = false, .description = "Whether the engine drives the wheel."}, Property{.name = "track", .kind = Kind::String, .defaultValue = "none", .description = "The track of a tracked vehicle the wheel runs in: \"left\", \"right\" or \"none\"."},
      } {}

std::unique_ptr<nodes3d::ComponentPool3D> VehicleWheelComponent3D::createPool(nodes3d::NodeTree3D&) const {
    return std::make_unique<Pool>(revision);
}

void VehicleWheelComponent3D::Pool::add(const nodes3d::Node3D&, const core::Json& options) {
    if (!options.is_object()) {
        throw std::invalid_argument("The options of a vehicle wheel are an object of its properties.");
    }

    Wheel wheel;
    for (const auto& [property, value] : options.items()) {
        write(wheel, property, value);
    }

    wheels.push_back(wheel);
    ++*revision;
}

void VehicleWheelComponent3D::Pool::remove(std::size_t index) {
    wheels[index] = wheels.back();
    wheels.pop_back();
    ++*revision;
}

core::Json VehicleWheelComponent3D::Pool::get(std::size_t index, std::string_view property) const {
    return read(wheels[index], property);
}

void VehicleWheelComponent3D::Pool::set(std::size_t index, std::string_view property, const core::Json& value) {
    Wheel changed = wheels[index];
    write(changed, property, value);
    wheels[index] = changed;
    ++*revision;
}

core::Json VehicleWheelComponent3D::Pool::save(std::size_t index) const {
    const Wheel& wheel = wheels[index];
    core::Json options = core::Json::object();
    for (const auto& [name, member] : kNumbers) {
        options[std::string(name)] = wheel.*member;
    }

    for (const auto& [name, member] : kFrictions) {
        if (!(wheel.*member).is_null()) {
            options[std::string(name)] = wheel.*member;
        }
    }

    options["driven"] = wheel.driven;
    options["track"] = core::EnumNames<Track>::name(wheel.track);
    return options;
}

void VehicleWheelComponent3D::Pool::run(Phase, const Batch&) {}

void VehicleWheelComponent3D::Pool::write(Wheel& wheel, std::string_view property, const core::Json& value) {
    const auto number = std::ranges::find(kNumbers, property, &std::pair<std::string_view, float Wheel::*>::first);
    if (number != kNumbers.end()) {
        wheel.*number->second = ComponentValues3D::readNumber("vehicle wheel", property, value);
        return;
    }
    const auto friction = std::ranges::find(kFrictions, property, &std::pair<std::string_view, core::Json Wheel::*>::first);
    if (friction != kFrictions.end()) {
        if (!value.is_null() && !value.is_number() && !value.is_array()) {
            throw std::invalid_argument("The vehicle wheel property \"" + std::string(property) + "\" takes a curve of {slip, friction} points for a tire, one number for a wheel of a track, or nil for the friction of a road tire or of a track.");
        }

        wheel.*friction->second = value;
        return;
    }
    if (property == "driven") {
        wheel.driven = ComponentValues3D::readBoolean("vehicle wheel", property, value);
        return;
    }
    if (property == "track") {
        wheel.track = ComponentValues3D::readName<Track>("vehicle wheel", property, value);
        return;
    }

    throw std::invalid_argument(ComponentValues3D::unknown("vehicle wheel", property));
}

core::Json VehicleWheelComponent3D::Pool::read(const Wheel& wheel, std::string_view property) {
    const auto number = std::ranges::find(kNumbers, property, &std::pair<std::string_view, float Wheel::*>::first);
    if (number != kNumbers.end()) {
        return wheel.*number->second;
    }
    const auto friction = std::ranges::find(kFrictions, property, &std::pair<std::string_view, core::Json Wheel::*>::first);
    if (friction != kFrictions.end()) {
        return wheel.*friction->second;
    }
    if (property == "driven") {
        return wheel.driven;
    }
    if (property == "track") {
        return core::EnumNames<Track>::name(wheel.track);
    }

    throw std::invalid_argument(ComponentValues3D::unknown("vehicle wheel", property));
}

} // namespace haylen::physics3d
