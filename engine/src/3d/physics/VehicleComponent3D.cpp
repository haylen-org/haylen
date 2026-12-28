#include "3d/physics/VehicleComponent3D.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "3d/physics/ComponentValues3D.hpp"
#include "haylen/3d/nodes/NodePlacer3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/physics/Backend3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/nodes/ComponentStore.hpp"

namespace haylen::physics3d {

VehicleComponent3D::VehicleComponent3D(core::TypeRegistry& types, std::shared_ptr<const TreeWorlds3D> attachments, std::shared_ptr<const VehicleWheelComponent3D> wheels) : ComponentType(types.add<Settings>()), worlds(std::move(attachments)), wheelType(std::move(wheels)) {}

void VehicleComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    type.name("VehicleComponent3D");
    type.defaults();
    type.field<&Settings::drive>("drive", {.flags = saved});
    type.field<&Settings::size>("size", {.flags = saved, .unit = "meters"});
    type.field<&Settings::mass>("mass", {.flags = saved, .unit = "kilograms"});
    type.field<&Settings::centerOfMass>("centerOfMass", {.flags = saved, .unit = "meters"});
    type.field<&Settings::maxTorque>("maxTorque", {.flags = saved, .unit = "newton meters"});
    type.field<&Settings::gearbox>("gearbox", {.flags = saved});
    type.field<&Settings::lean>("lean", {.flags = saved});
    type.field<&Settings::antiRollStiffness>("antiRollStiffness", {.flags = saved, .unit = "newtons per meter"});
    type.field<&Settings::steeringSpeed>("steeringSpeed", {.flags = saved, .unit = "radians per second"});
    type.field<&Settings::tractionControl>("tractionControl", {.flags = saved});
    type.field<&Settings::maxPitchRollAngle>("maxPitchRollAngle", {.flags = saved, .unit = "radians"});
}

VehicleComponent3D::Target VehicleComponent3D::find(const nodes::Component& component) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    auto& pool = static_cast<Pool&>(place.pool);
    return {.pool = pool, .vehicle = pool.at(place.index)};
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 3D alone.
std::unique_ptr<nodes::ComponentPool> VehicleComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, static_cast<nodes3d::NodeTree3D&>(tree));
}

VehicleComponent3D::Pool::Pool(const VehicleComponent3D& vehicleType, nodes3d::NodeTree3D& owner) noexcept : ComponentPool(vehicleType), worlds(vehicleType.worlds), wheelType(vehicleType.wheelType), clock(vehicleType.clock), tree(owner) {}

VehicleComponent3D::Pool::~Pool() {
    for (const std::unique_ptr<Vehicle>& vehicle : vehicles) {
        release(*vehicle);
    }
}

void VehicleComponent3D::Pool::add(const nodes::Node& node) {
    auto vehicle = std::make_unique<Vehicle>();
    vehicle->node = nodes3d::Node3D::from(node);
    vehicles.push_back(std::move(vehicle));
}

void VehicleComponent3D::Pool::remove(std::size_t index) {
    release(*vehicles[index]);
    vehicles[index] = std::move(vehicles.back());
    vehicles.pop_back();
}

void VehicleComponent3D::Pool::apply(std::size_t index) {
    Vehicle& vehicle = *vehicles[index];
    const Settings& settings = vehicle.settings;
    constexpr std::string_view kComponent = "vehicle3d";
    ComponentValues3D::requireFinite(kComponent, "size", settings.size);
    ComponentValues3D::requireFinite(kComponent, "mass", settings.mass);
    ComponentValues3D::requireFinite(kComponent, "centerOfMass", settings.centerOfMass);
    ComponentValues3D::requireFinite(kComponent, "maxTorque", settings.maxTorque);
    ComponentValues3D::requireFinite(kComponent, "antiRollStiffness", settings.antiRollStiffness);
    ComponentValues3D::requireFinite(kComponent, "steeringSpeed", settings.steeringSpeed);
    ComponentValues3D::requireFinite(kComponent, "tractionControl", settings.tractionControl);
    ComponentValues3D::requireFinite(kComponent, "maxPitchRollAngle", settings.maxPitchRollAngle);
    vehicle.changed = vehicle.changed || settings != vehicle.applied;
    vehicle.applied = settings;
}

// A vehicle builds once its tree has a world, builds again when it or its wheels changed, and then places its nodes. A vehicle whose tree lost its world or whose node is off lets go of what it built, and one that does not build waits for a change of itself, its wheels or its world.
void VehicleComponent3D::Pool::run(nodes::Phase, const Batch& batch) {
    const std::shared_ptr<PhysicsWorld3D> world = worlds->find(tree);
    for (std::size_t index = 0; index < batch.nodes.size(); ++index) {
        Vehicle& vehicle = *vehicles[index];
        if (!world || batch.active[index] == 0) {
            release(vehicle);
            continue;
        }

        gather(vehicle);
        if (vehicle.changed || vehicle.world != world || (!vehicle.refused && !isBuilt(vehicle))) {
            build(vehicle, world);
        }

        if (isBuilt(vehicle)) {
            place(vehicle);
        }
    }
}

void VehicleComponent3D::Pool::applyInput(Vehicle& vehicle) {
    const Vehicle3D::Input& input = vehicle.input;
    if (vehicle.wheeled && vehicle.wheeled->isValid()) {
        vehicle.wheeled->setInput({.forward = input.forward, .right = input.right, .brake = input.brake, .handBrake = input.handBrake});
    }
    if (vehicle.tracked && vehicle.tracked->isValid()) {
        vehicle.tracked->setInput({.forward = input.forward, .leftRatio = input.leftRatio, .rightRatio = input.rightRatio, .brake = input.brake});
    }
}

// The vehicles go before the world they hold, which they keep alive until then.
void VehicleComponent3D::Pool::release(Vehicle& vehicle) noexcept {
    clear(vehicle);
    vehicle.world.reset();
    vehicle.changed = true;
}

void VehicleComponent3D::Pool::clear(Vehicle& vehicle) noexcept {
    if (vehicle.wheeled) {
        vehicle.wheeled->destroy();
    }
    if (vehicle.tracked) {
        vehicle.tracked->destroy();
    }

    vehicle.wheeled.reset();
    vehicle.tracked.reset();
}

bool VehicleComponent3D::Pool::isBuilt(const Vehicle& vehicle) noexcept {
    return (vehicle.wheeled && vehicle.wheeled->isValid()) || (vehicle.tracked && vehicle.tracked->isValid());
}

// The wheels are gathered only when a wheel of any tree changed or the children of the vehicle or of a wheel changed in number, so a vehicle that rides allocates nothing.
void VehicleComponent3D::Pool::gather(Vehicle& vehicle) {
    const bool wheelsChanged = vehicle.revision != wheelType->getRevision() || vehicle.childCount != vehicle.node.getChildCount();
    const bool modelsChanged = std::ranges::any_of(vehicle.wheels, [](const BuiltWheel& built) { return built.node.isValid() && built.node.getChildCount() != built.models.size(); });
    if (!wheelsChanged && !modelsChanged) {
        return;
    }

    std::vector<BuiltWheel> wheels;
    nodes::ComponentStore& components = tree.getComponents();
    for (const nodes3d::Node3D& child : vehicle.node.getChildren()) {
        if (!components.has(child, *wheelType)) {
            continue;
        }

        const nodes::ComponentStore::Place place = components.locate(child, *wheelType);
        const VehicleWheelComponent3D::Wheel& wheel = static_cast<const VehicleWheelComponent3D::Pool&>(place.pool).at(place.index);
        wheels.push_back({.node = child, .wheel = wheel, .position = child.getPosition(), .rotation = child.getRotation(), .models = child.getChildren()});
    }

    const auto same = [](const BuiltWheel& lhs, const BuiltWheel& rhs) { return lhs.node == rhs.node && lhs.wheel == rhs.wheel && lhs.position == rhs.position; };
    vehicle.changed = vehicle.changed || !std::ranges::equal(wheels, vehicle.wheels, same);
    vehicle.wheels = std::move(wheels);
    vehicle.revision = wheelType->getRevision();
    vehicle.childCount = vehicle.node.getChildCount();
}

void VehicleComponent3D::Pool::build(Vehicle& vehicle, const std::shared_ptr<PhysicsWorld3D>& world) const {
    std::optional<Body3D> chassis;
    if (isBuilt(vehicle)) {
        chassis = vehicle.wheeled ? vehicle.wheeled->getBody() : vehicle.tracked->getBody();
    }

    const bool sameWorld = vehicle.world == world && chassis && chassis->isValid();
    const Body3D::Transform start = sameWorld ? chassis->getTransform() : Body3D::Transform{.position = vehicle.node.getWorldPosition(), .rotation = vehicle.node.getWorldRotation()};
    const math::Vec3 linear = sameWorld ? chassis->getLinearVelocity() : math::Vec3{};
    const math::Vec3 angular = sameWorld ? chassis->getAngularVelocity() : math::Vec3{};
    const std::optional<int> gear = sameWorld ? findGear(vehicle) : std::nullopt;
    clear(vehicle);
    vehicle.world = world;
    vehicle.changed = false;
    vehicle.refused = true;

    try {
        if (vehicle.settings.drive == Drive::Wheels) {
            WheeledVehicle3D::Options options = wheeledOptions(vehicle, *world);
            options.position = start.position;
            options.rotation = start.rotation;
            vehicle.wheeled = std::make_shared<WheeledVehicle3D>(*world, std::move(options));
        } else {
            TrackedVehicle3D::Options options = trackedOptions(vehicle, *world);
            options.position = start.position;
            options.rotation = start.rotation;
            vehicle.tracked = std::make_shared<TrackedVehicle3D>(*world, std::move(options));
        }
    } catch (const std::invalid_argument& error) {
        throw std::invalid_argument("The vehicle of the node \"" + vehicle.node.getPath() + "\" does not build. " + error.what());
    }

    Body3D body = vehicle.wheeled ? vehicle.wheeled->getBody() : vehicle.tracked->getBody();
    body.setLinearVelocity(linear);
    body.setAngularVelocity(angular);
    if (gear && vehicle.wheeled) {
        vehicle.wheeled->setGear(*gear);
    } else if (gear) {
        vehicle.tracked->setGear(*gear);
    }

    applyInput(vehicle);
    vehicle.refused = false;
}

std::optional<int> VehicleComponent3D::Pool::findGear(const Vehicle& vehicle) {
    if (vehicle.settings.gearbox != VehicleGearbox3D::Mode::Manual) {
        return std::nullopt;
    }

    if (vehicle.settings.drive == Drive::Wheels) {
        return vehicle.wheeled ? std::optional(vehicle.wheeled->getGear()) : std::nullopt;
    }

    return vehicle.tracked ? std::optional(vehicle.tracked->getGear()) : std::nullopt;
}

nodes3d::Node3D VehicleComponent3D::Pool::findNode(const Body3D& body) const noexcept {
    for (const std::unique_ptr<Vehicle>& vehicle : vehicles) {
        if (isBuilt(*vehicle) && (vehicle->wheeled ? vehicle->wheeled->getBody() : vehicle->tracked->getBody()) == body) {
            return vehicle->node;
        }
    }

    return {};
}

// The driven wheels that share an axle split a differential, left of the middle first, and a driven wheel alone on its axle takes one of its own, as the rear wheel of a motorcycle does. The engine splits its torque evenly between them, and every axle of two wheels gets an anti-roll bar.
WheeledVehicle3D::Options VehicleComponent3D::Pool::wheeledOptions(const Vehicle& vehicle, const PhysicsWorld3D& world) const {
    const Settings& settings = vehicle.settings;
    WheeledVehicle3D::Options options{.shape = world.getBackend().createShape({.geometry = CollisionShape3D::Box{.size = settings.size}}), .mass = settings.mass, .centerOfMass = settings.centerOfMass, .maxPitchRollAngle = settings.maxPitchRollAngle, .steeringSpeed = settings.steeringSpeed, .tractionControl = settings.tractionControl};
    options.engine.maxTorque = settings.maxTorque;
    options.gearbox.mode = settings.gearbox;
    if (settings.lean) {
        options.lean = WheeledVehicle3D::Lean{};
    }

    for (const BuiltWheel& built : vehicle.wheels) {
        const VehicleWheelComponent3D::Wheel& wheel = built.wheel;
        WheeledVehicle3D::Wheel tire{.position = built.position, .suspensionMinLength = wheel.suspensionMinLength, .suspensionMaxLength = wheel.suspensionMaxLength, .suspensionFrequency = wheel.suspensionFrequency, .suspensionDamping = wheel.suspensionDamping, .radius = wheel.radius, .width = wheel.width, .maxSteerAngle = wheel.maxSteerAngle, .maxBrakeTorque = wheel.maxBrakeTorque, .maxHandBrakeTorque = wheel.maxHandBrakeTorque};
        tire.longitudinalFriction = wheel.longitudinalFriction;
        tire.lateralFriction = wheel.lateralFriction;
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
TrackedVehicle3D::Options VehicleComponent3D::Pool::trackedOptions(const Vehicle& vehicle, const PhysicsWorld3D& world) const {
    const Settings& settings = vehicle.settings;
    TrackedVehicle3D::Options options{.shape = world.getBackend().createShape({.geometry = CollisionShape3D::Box{.size = settings.size}}), .mass = settings.mass, .centerOfMass = settings.centerOfMass, .maxPitchRollAngle = settings.maxPitchRollAngle};
    options.engine.maxTorque = settings.maxTorque;
    options.gearbox.mode = settings.gearbox;
    std::optional<std::size_t> leftDriven;
    std::optional<std::size_t> rightDriven;
    for (std::size_t index = 0; index < vehicle.wheels.size(); ++index) {
        const VehicleWheelComponent3D::Wheel& wheel = vehicle.wheels[index].wheel;
        const TrackedVehicle3D::Wheel trackWheel{.position = vehicle.wheels[index].position, .suspensionMinLength = wheel.suspensionMinLength, .suspensionMaxLength = wheel.suspensionMaxLength, .suspensionFrequency = wheel.suspensionFrequency, .suspensionDamping = wheel.suspensionDamping, .radius = wheel.radius, .width = wheel.width, .longitudinalFriction = wheel.trackLongitudinalFriction, .lateralFriction = wheel.trackLateralFriction};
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

void VehicleComponent3D::Pool::place(Vehicle& vehicle) const {
    const Body3D body = vehicle.wheeled ? vehicle.wheeled->getBody() : vehicle.tracked->getBody();
    const Body3D::Transform chassis = body.getTransform();
    const Body3D::Transform shown = vehicle.world->isInterpolating() && clock != nullptr ? vehicle.world->getInterpolatedTransform(body, static_cast<float>(clock->getInterpolation())) : chassis;
    if (nodes3d::NodePlacer3D::placeInWorld(vehicle.node, shown.position)) {
        vehicle.node.setWorldRotation(shown.rotation);
    }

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
