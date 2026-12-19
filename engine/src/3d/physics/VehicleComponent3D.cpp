#include "3d/physics/VehicleComponent3D.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "3d/physics/ComponentValues3D.hpp"
#include "haylen/3d/nodes/ComponentStore3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/physics/Backend.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/World.hpp"

namespace haylen::physics3d {

VehicleComponent3D::VehicleComponent3D(std::shared_ptr<const TreeWorlds3D> attachments, std::shared_ptr<const VehicleWheelComponent3D> wheels)
    : properties{
          Property{.name = "drive", .kind = Kind::String, .defaultValue = "wheels", .description = "How the vehicle drives: \"wheels\" for a car or a motorcycle, or \"tracks\"."}, Property{.name = "size", .kind = Kind::Vec3, .defaultValue = {1.8F, 0.6F, 4.0F}, .description = "The size of the box of the chassis, in meters."}, Property{.name = "mass", .kind = Kind::Number, .defaultValue = 1500.0F, .description = "The mass of the chassis, in kilograms."}, Property{.name = "centerOfMass", .kind = Kind::Vec3, .defaultValue = {0.0F, -0.3F, 0.0F}, .description = "The center of mass in the space of the node, in meters, which a car keeps low."}, Property{.name = "maxTorque", .kind = Kind::Number, .defaultValue = 500.0F, .description = "The most torque of the engine, in newton meters."}, Property{.name = "gearbox", .kind = Kind::String, .defaultValue = "automatic", .description = "The mode of the gearbox: \"automatic\" or \"manual\"."}, Property{.name = "lean", .kind = Kind::Boolean, .defaultValue = false, .description = "Whether the vehicle is a motorcycle of two wheels, front wheel first, that leans into its turns."}, Property{.name = "antiRollStiffness", .kind = Kind::Number, .defaultValue = 20000.0F, .description = "The stiffness of the anti-roll bar of each axle, in newtons per meter, 0 for none."}, Property{.name = "steeringSpeed", .kind = Kind::Number, .defaultValue = 1.5F, .description = "How fast the wheels steer toward the input, in radians per second."}, Property{.name = "maxPitchRollAngle", .kind = Kind::Number, .defaultValue = math::Math::kPi, .description = "How far the vehicle pitches or rolls, in radians."},
      },
      worlds(std::move(attachments)), wheelType(std::move(wheels)) {}

VehicleComponent3D::Target VehicleComponent3D::find(const nodes3d::Component3D& component) {
    const nodes3d::Node3D& node = component.getNode();
    const nodes3d::ComponentStore3D::Place place = node.getTree().getComponents().locate(node, *component.getType());
    auto& pool = static_cast<Pool&>(place.pool);
    return {.pool = pool, .vehicle = pool.at(place.index)};
}

std::unique_ptr<nodes3d::ComponentPool3D> VehicleComponent3D::createPool(nodes3d::NodeTree3D& tree) const {
    return std::make_unique<Pool>(*this, tree);
}

VehicleComponent3D::Pool::Pool(const VehicleComponent3D& type, nodes3d::NodeTree3D& owner) noexcept : worlds(type.worlds), wheelType(type.wheelType), clock(type.clock), tree(owner) {}

VehicleComponent3D::Pool::~Pool() {
    for (const std::unique_ptr<Vehicle>& vehicle : vehicles) {
        release(*vehicle);
    }
}

void VehicleComponent3D::Pool::add(const nodes3d::Node3D& node, const core::Json& options) {
    if (!options.is_object()) {
        throw std::invalid_argument("The options of a vehicle are an object of its properties.");
    }

    auto vehicle = std::make_unique<Vehicle>();
    vehicle->node = node;
    for (const auto& [property, value] : options.items()) {
        write(vehicle->settings, property, value);
    }

    vehicles.push_back(std::move(vehicle));
}

void VehicleComponent3D::Pool::remove(std::size_t index) {
    release(*vehicles[index]);
    vehicles[index] = std::move(vehicles.back());
    vehicles.pop_back();
}

core::Json VehicleComponent3D::Pool::get(std::size_t index, std::string_view property) const {
    return read(vehicles[index]->settings, property);
}

void VehicleComponent3D::Pool::set(std::size_t index, std::string_view property, const core::Json& value) {
    Vehicle& vehicle = *vehicles[index];
    Settings changed = vehicle.settings;
    write(changed, property, value);
    vehicle.changed = vehicle.changed || changed != vehicle.settings;
    vehicle.settings = changed;
}

core::Json VehicleComponent3D::Pool::save(std::size_t index) const {
    const Settings& settings = vehicles[index]->settings;
    core::Json options = core::Json::object();
    for (const std::string_view property : {"drive", "size", "centerOfMass", "gearbox", "lean"}) {
        options[std::string(property)] = read(settings, property);
    }
    for (const auto& [name, member] : kNumbers) {
        options[std::string(name)] = settings.*member;
    }

    return options;
}

// A vehicle builds once its tree has a world, builds again when it or its wheels changed, and then places its nodes. A vehicle whose tree lost its world lets go of what it built.
void VehicleComponent3D::Pool::run(Phase, const Batch& batch) {
    const std::shared_ptr<World> world = worlds->find(tree);
    for (std::size_t index = 0; index < batch.nodes.size(); ++index) {
        Vehicle& vehicle = *vehicles[index];
        if (batch.active[index] == 0) {
            continue;
        }

        if (!world) {
            release(vehicle);
            continue;
        }

        gather(vehicle);
        if (vehicle.changed || vehicle.world != world) {
            build(vehicle, world);
        }

        place(vehicle);
    }
}

void VehicleComponent3D::Pool::apply(Vehicle& vehicle) {
    const Vehicle3D::Input& input = vehicle.input;
    if (vehicle.wheeled) {
        vehicle.wheeled->setInput({.forward = input.forward, .right = input.right, .brake = input.brake, .handBrake = input.handBrake});
    }
    if (vehicle.tracked) {
        vehicle.tracked->setInput({.forward = input.forward, .leftRatio = input.leftRatio, .rightRatio = input.rightRatio, .brake = input.brake});
    }
}

void VehicleComponent3D::Pool::write(Settings& settings, std::string_view property, const core::Json& value) {
    const auto number = std::ranges::find(kNumbers, property, &std::pair<std::string_view, float Settings::*>::first);
    if (number != kNumbers.end()) {
        settings.*number->second = ComponentValues3D::readNumber("vehicle", property, value);
        return;
    }
    if (property == "drive") {
        settings.drive = ComponentValues3D::readName<Drive>("vehicle", property, value);
        return;
    }
    if (property == "size" || property == "centerOfMass") {
        (property == "size" ? settings.size : settings.centerOfMass) = ComponentValues3D::readVector("vehicle", property, value);
        return;
    }
    if (property == "lean") {
        settings.lean = ComponentValues3D::readBoolean("vehicle", property, value);
        return;
    }
    if (property == "gearbox") {
        const std::optional<VehicleGearbox3D::Mode> mode = value.is_string() ? core::EnumNames<VehicleGearbox3D::Mode>::fromName(value.get<std::string>()) : std::nullopt;
        if (!mode) {
            throw std::invalid_argument("The vehicle property \"gearbox\" takes one of \"automatic\" or \"manual\".");
        }

        settings.gearbox = *mode;
        return;
    }

    throw std::invalid_argument(ComponentValues3D::unknown("vehicle", property));
}

core::Json VehicleComponent3D::Pool::read(const Settings& settings, std::string_view property) {
    const auto number = std::ranges::find(kNumbers, property, &std::pair<std::string_view, float Settings::*>::first);
    if (number != kNumbers.end()) {
        return settings.*number->second;
    }
    if (property == "drive") {
        return core::EnumNames<Drive>::name(settings.drive);
    }
    if (property == "size") {
        return ComponentValues3D::write(settings.size);
    }
    if (property == "centerOfMass") {
        return ComponentValues3D::write(settings.centerOfMass);
    }
    if (property == "lean") {
        return settings.lean;
    }
    if (property == "gearbox") {
        return core::EnumNames<VehicleGearbox3D::Mode>::name(settings.gearbox);
    }

    throw std::invalid_argument(ComponentValues3D::unknown("vehicle", property));
}

// The vehicles go before the world they hold, which they keep alive until then.
void VehicleComponent3D::Pool::release(Vehicle& vehicle) noexcept {
    vehicle.wheeled.reset();
    vehicle.tracked.reset();
    vehicle.world.reset();
    vehicle.changed = true;
}

// The wheels are gathered only when a wheel of any tree changed or the children of the vehicle or of a wheel changed in number, so a vehicle that rides allocates nothing.
void VehicleComponent3D::Pool::gather(Vehicle& vehicle) {
    const bool wheelsChanged = vehicle.revision != wheelType->getRevision() || vehicle.childCount != vehicle.node.getChildCount();
    const bool modelsChanged = std::ranges::any_of(vehicle.wheels, [](const BuiltWheel& built) { return built.node.isValid() && built.node.getChildCount() != built.models.size(); });
    if (!wheelsChanged && !modelsChanged) {
        return;
    }

    std::vector<BuiltWheel> wheels;
    nodes3d::ComponentStore3D& components = tree.getComponents();
    for (const nodes3d::Node3D& child : vehicle.node.getChildren()) {
        if (!components.has(child, *wheelType)) {
            continue;
        }

        const nodes3d::ComponentStore3D::Place place = components.locate(child, *wheelType);
        const VehicleWheelComponent3D::Wheel& wheel = static_cast<const VehicleWheelComponent3D::Pool&>(place.pool).at(place.index);
        wheels.push_back({.node = child, .wheel = wheel, .position = child.getPosition(), .rotation = child.getRotation(), .models = child.getChildren()});
    }

    const auto same = [](const BuiltWheel& lhs, const BuiltWheel& rhs) { return lhs.node == rhs.node && lhs.wheel == rhs.wheel && lhs.position == rhs.position; };
    vehicle.changed = vehicle.changed || !std::ranges::equal(wheels, vehicle.wheels, same);
    vehicle.wheels = std::move(wheels);
    vehicle.revision = wheelType->getRevision();
    vehicle.childCount = vehicle.node.getChildCount();
}

void VehicleComponent3D::Pool::build(Vehicle& vehicle, const std::shared_ptr<World>& world) const {
    std::optional<Body> chassis;
    if (vehicle.wheeled) {
        chassis = vehicle.wheeled->getBody();
    }
    if (vehicle.tracked) {
        chassis = vehicle.tracked->getBody();
    }

    const bool sameWorld = vehicle.world == world && chassis && chassis->isValid();
    const Body::Transform start = sameWorld ? chassis->getTransform() : Body::Transform{.position = vehicle.node.getWorldPosition(), .rotation = vehicle.node.getWorldRotation()};
    const math::Vec3 linear = sameWorld ? chassis->getLinearVelocity() : math::Vec3{};
    const math::Vec3 angular = sameWorld ? chassis->getAngularVelocity() : math::Vec3{};
    vehicle.wheeled.reset();
    vehicle.tracked.reset();
    vehicle.world = world;

    try {
        if (vehicle.settings.drive == Drive::Wheels) {
            WheeledVehicle3D::Options options = wheeledOptions(vehicle, *world);
            options.position = start.position;
            options.rotation = start.rotation;
            vehicle.wheeled = std::make_unique<WheeledVehicle3D>(*world, std::move(options));
        } else {
            TrackedVehicle3D::Options options = trackedOptions(vehicle, *world);
            options.position = start.position;
            options.rotation = start.rotation;
            vehicle.tracked = std::make_unique<TrackedVehicle3D>(*world, std::move(options));
        }
    } catch (const std::invalid_argument& error) {
        vehicle.world.reset();
        throw std::invalid_argument("The vehicle of the node \"" + vehicle.node.getPath() + "\" does not build. " + error.what());
    }

    Body body = vehicle.wheeled ? vehicle.wheeled->getBody() : vehicle.tracked->getBody();
    body.setLinearVelocity(linear);
    body.setAngularVelocity(angular);
    apply(vehicle);
    vehicle.changed = false;
}

// The driven wheels that share an axle split a differential, left of the middle first, and a driven wheel alone on its axle takes one of its own, as the rear wheel of a motorcycle does. The engine splits its torque evenly between them, and every axle of two wheels gets an anti-roll bar.
WheeledVehicle3D::Options VehicleComponent3D::Pool::wheeledOptions(const Vehicle& vehicle, const World& world) const {
    const Settings& settings = vehicle.settings;
    WheeledVehicle3D::Options options{.shape = world.getBackend().createShape({.geometry = CollisionShape3D::Box{.size = settings.size}}), .mass = settings.mass, .centerOfMass = settings.centerOfMass, .maxPitchRollAngle = settings.maxPitchRollAngle, .steeringSpeed = settings.steeringSpeed};
    options.engine.maxTorque = settings.maxTorque;
    options.gearbox.mode = settings.gearbox;
    if (settings.lean) {
        options.lean = WheeledVehicle3D::Lean{};
    }

    for (const BuiltWheel& built : vehicle.wheels) {
        const VehicleWheelComponent3D::Wheel& wheel = built.wheel;
        WheeledVehicle3D::Wheel tire{.position = built.position, .suspensionMinLength = wheel.suspensionMinLength, .suspensionMaxLength = wheel.suspensionMaxLength, .suspensionFrequency = wheel.suspensionFrequency, .suspensionDamping = wheel.suspensionDamping, .radius = wheel.radius, .width = wheel.width, .maxSteerAngle = wheel.maxSteerAngle, .maxBrakeTorque = wheel.maxBrakeTorque, .maxHandBrakeTorque = wheel.maxHandBrakeTorque};
        readTireFriction("longitudinalFriction", wheel.longitudinalFriction, tire.longitudinalFriction);
        readTireFriction("lateralFriction", wheel.lateralFriction, tire.lateralFriction);
        options.wheels.push_back(std::move(tire));
    }

    std::vector<bool> paired(vehicle.wheels.size(), false);
    for (std::size_t first = 0; first < vehicle.wheels.size(); ++first) {
        if (paired[first]) {
            continue;
        }

        std::optional<std::size_t> partner;
        for (std::size_t second = first + 1; second < vehicle.wheels.size() && !partner; ++second) {
            if (!paired[second] && std::abs(vehicle.wheels[first].position.z - vehicle.wheels[second].position.z) <= kAxleTolerance) {
                partner = second;
            }
        }

        paired[first] = true;
        if (!partner) {
            if (vehicle.wheels[first].wheel.driven) {
                options.differentials.push_back({.leftWheel = std::nullopt, .rightWheel = first});
            }
            continue;
        }

        paired[*partner] = true;
        const bool firstLeft = vehicle.wheels[first].position.x <= vehicle.wheels[*partner].position.x;
        const std::size_t left = firstLeft ? first : *partner;
        const std::size_t right = firstLeft ? *partner : first;
        if (vehicle.wheels[left].wheel.driven || vehicle.wheels[right].wheel.driven) {
            options.differentials.push_back({.leftWheel = left, .rightWheel = right});
        }
        if (settings.antiRollStiffness > 0.0F) {
            options.antiRollBars.push_back({.leftWheel = left, .rightWheel = right, .stiffness = settings.antiRollStiffness});
        }
    }

    for (WheeledVehicle3D::Differential& differential : options.differentials) {
        differential.engineTorqueRatio = 1.0F / static_cast<float>(options.differentials.size());
    }

    return options;
}

// Each track takes the wheels of its side in the order of the children, and its driven wheel is the first of them that the engine drives.
TrackedVehicle3D::Options VehicleComponent3D::Pool::trackedOptions(const Vehicle& vehicle, const World& world) const {
    const Settings& settings = vehicle.settings;
    TrackedVehicle3D::Options options{.shape = world.getBackend().createShape({.geometry = CollisionShape3D::Box{.size = settings.size}}), .mass = settings.mass, .centerOfMass = settings.centerOfMass, .maxPitchRollAngle = settings.maxPitchRollAngle};
    options.engine.maxTorque = settings.maxTorque;
    options.gearbox.mode = settings.gearbox;
    std::optional<std::size_t> leftDriven;
    std::optional<std::size_t> rightDriven;
    for (std::size_t index = 0; index < vehicle.wheels.size(); ++index) {
        const VehicleWheelComponent3D::Wheel& wheel = vehicle.wheels[index].wheel;
        TrackedVehicle3D::Wheel trackWheel{.position = vehicle.wheels[index].position, .suspensionMinLength = wheel.suspensionMinLength, .suspensionMaxLength = wheel.suspensionMaxLength, .suspensionFrequency = wheel.suspensionFrequency, .suspensionDamping = wheel.suspensionDamping, .radius = wheel.radius, .width = wheel.width};
        readTrackFriction("longitudinalFriction", wheel.longitudinalFriction, trackWheel.longitudinalFriction);
        readTrackFriction("lateralFriction", wheel.lateralFriction, trackWheel.lateralFriction);
        options.wheels.push_back(trackWheel);
        if (wheel.track == VehicleWheelComponent3D::Track::None) {
            throw std::invalid_argument("Every wheel of a vehicle on tracks names its \"track\", \"left\" or \"right\".");
        }

        const bool left = wheel.track == VehicleWheelComponent3D::Track::Left;
        (left ? options.leftTrack : options.rightTrack).wheels.push_back(index);
        std::optional<std::size_t>& driven = left ? leftDriven : rightDriven;
        if (wheel.driven && !driven) {
            driven = index;
        }
    }

    if (!leftDriven || !rightDriven) {
        throw std::invalid_argument("Each track of a vehicle on tracks has one wheel that the engine drives, marked \"driven\".");
    }

    options.leftTrack.drivenWheel = *leftDriven;
    options.rightTrack.drivenWheel = *rightDriven;
    return options;
}

void VehicleComponent3D::Pool::readTireFriction(std::string_view property, const core::Json& value, std::vector<math::Vec2>& target) {
    if (value.is_null()) {
        return;
    }

    const auto isPoint = [](const core::Json& point) { return point.is_array() && point.size() == 2 && point[0].is_number() && point[1].is_number(); };
    if (!value.is_array() || !std::ranges::all_of(value, isPoint)) {
        throw std::invalid_argument("The \"" + std::string(property) + "\" of a tire is a curve of {slip, friction} points, such as {{0, 0}, {0.05, 1.2}, {0.35, 1}}.");
    }

    target.clear();
    for (const core::Json& point : value) {
        target.push_back({point[0].get<float>(), point[1].get<float>()});
    }
}

void VehicleComponent3D::Pool::readTrackFriction(std::string_view property, const core::Json& value, float& target) {
    if (value.is_null()) {
        return;
    }

    if (!value.is_number()) {
        throw std::invalid_argument("The \"" + std::string(property) + "\" of a wheel of a track is one number.");
    }

    target = value.get<float>();
}

void VehicleComponent3D::Pool::place(Vehicle& vehicle) const {
    const Body body = vehicle.wheeled ? vehicle.wheeled->getBody() : vehicle.tracked->getBody();
    const Body::Transform chassis = body.getTransform();
    const Body::Transform shown = vehicle.world->isInterpolating() && clock != nullptr ? vehicle.world->getInterpolatedTransform(body, static_cast<float>(clock->getInterpolation())) : chassis;
    vehicle.node.setWorldPosition(shown.position);
    vehicle.node.setWorldRotation(shown.rotation);

    // A model sits in the space of its wheel node, which stays where the suspension starts in the space of the chassis.
    for (std::size_t index = 0; index < vehicle.wheels.size(); ++index) {
        const BuiltWheel& built = vehicle.wheels[index];
        const VehicleWheelState3D state = vehicle.wheeled ? vehicle.wheeled->getWheel(index) : vehicle.tracked->getWheel(index);
        const math::Quat mount = chassis.rotation * built.rotation;
        const math::Quat unmount = mount.getInverse();
        const math::Vec3 origin = chassis.position + chassis.rotation.rotate(built.position);
        const math::Vec3 position = unmount.rotate(state.transform.position - origin);
        const math::Quat rotation = unmount * state.transform.rotation;
        for (nodes3d::Node3D model : built.models) {
            if (model.isValid()) {
                model.setPosition(position);
                model.setRotation(rotation);
            }
        }
    }
}

} // namespace haylen::physics3d
