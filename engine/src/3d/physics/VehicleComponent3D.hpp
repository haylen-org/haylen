#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/physics/TreeWorlds3D.hpp"
#include "3d/physics/VehicleWheelComponent3D.hpp"
#include "haylen/3d/nodes/Component3D.hpp"
#include "haylen/3d/nodes/ComponentPool3D.hpp"
#include "haylen/3d/nodes/ComponentType3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/physics/TrackedVehicle3D.hpp"
#include "haylen/3d/physics/Vehicle3D.hpp"
#include "haylen/3d/physics/VehicleGearbox3D.hpp"
#include "haylen/3d/physics/WheeledVehicle3D.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

class World;

// The `vehicle` component type of 3D nodes: a vehicle whose node is its chassis and whose child nodes with a `vehicleWheel` are its wheels, which builds in the world of its tree. It runs in the late phase, after the scenes stepped their worlds, where it builds what changed and places its nodes.
class VehicleComponent3D final : public nodes3d::ComponentType3D {
  public:
    // How the vehicle drives: on wheels, as a car or a motorcycle, or on tracks.
    enum class Drive : std::uint8_t {
        Wheels,
        Tracks,
    };

    // A vehicle as its properties set it: how it drives, the size of the box of its chassis, its mass and center of mass, the torque of its engine, the mode of its gearbox, whether it leans as a motorcycle, the stiffness of the anti-roll bar of each axle, how fast its wheels steer and how far it pitches or rolls, with the meanings of the options of `WheeledVehicle3D` and `TrackedVehicle3D`.
    struct Settings {
        Drive drive = Drive::Wheels;
        math::Vec3 size{1.8F, 0.6F, 4.0F};
        float mass = 1500.0F;
        math::Vec3 centerOfMass{0.0F, -0.3F, 0.0F};
        float maxTorque = 500.0F;
        VehicleGearbox3D::Mode gearbox = VehicleGearbox3D::Mode::Automatic;
        bool lean = false;
        float antiRollStiffness = 20000.0F;
        float steeringSpeed = 1.5F;
        float maxPitchRollAngle = math::Math::kPi;

        friend bool operator==(const Settings&, const Settings&) = default;
    };

    // The properties of a vehicle that are numbers, by their names.
    static constexpr std::array<std::pair<std::string_view, float Settings::*>, 5> kNumbers{{{"mass", &Settings::mass}, {"maxTorque", &Settings::maxTorque}, {"antiRollStiffness", &Settings::antiRollStiffness}, {"steeringSpeed", &Settings::steeringSpeed}, {"maxPitchRollAngle", &Settings::maxPitchRollAngle}}};

    // Wheels whose places along the chassis lie this close, in meters, share an axle.
    static constexpr float kAxleTolerance = 0.01F;

    // A wheel as the vehicle built it: its node, the wheel, and the children of its node that show it.
    struct BuiltWheel {
        nodes3d::Node3D node{};
        VehicleWheelComponent3D::Wheel wheel{};
        math::Vec3 position{};
        math::Quat rotation = math::Quat::identity();
        std::vector<nodes3d::Node3D> models{};
    };

    // One vehicle: its node, its settings and the input of its driver, the world it built in with what it built, and the counts that tell it to gather its wheels again.
    struct Vehicle {
        nodes3d::Node3D node{};
        Settings settings{};
        Vehicle3D::Input input{};
        std::shared_ptr<World> world{};
        std::unique_ptr<WheeledVehicle3D> wheeled{};
        std::unique_ptr<TrackedVehicle3D> tracked{};
        std::vector<BuiltWheel> wheels{};
        std::optional<std::uint64_t> revision{};
        std::size_t childCount = 0;
        bool changed = true;
    };

    class Pool final : public nodes3d::ComponentPool3D {
      public:
        Pool(const VehicleComponent3D& type, nodes3d::NodeTree3D& owner) noexcept;
        ~Pool() override;
        Pool(const Pool&) = delete;
        Pool& operator=(const Pool&) = delete;

        void add(const nodes3d::Node3D& node, const core::Json& options) override;
        void remove(std::size_t index) override;
        [[nodiscard]] core::Json get(std::size_t index, std::string_view property) const override;
        void set(std::size_t index, std::string_view property, const core::Json& value) override;
        [[nodiscard]] core::Json save(std::size_t index) const override;
        void run(Phase phase, const Batch& batch) override;

        [[nodiscard]] Vehicle& at(std::size_t index) noexcept {
            return *vehicles[index];
        }

        // Hands the input to the vehicle that the component built, with the errors of its input.
        static void apply(Vehicle& vehicle);

      private:
        static void write(Settings& settings, std::string_view property, const core::Json& value);
        [[nodiscard]] static core::Json read(const Settings& settings, std::string_view property);
        static void release(Vehicle& vehicle) noexcept;

        // Gathers the wheels of the vehicle when a wheel or the children of its node changed, and marks it changed when they differ from those it built.
        void gather(Vehicle& vehicle);
        // Builds the vehicle in the world at the place of its chassis, or of its node for a first build, with the speed its chassis had.
        void build(Vehicle& vehicle, const std::shared_ptr<World>& world) const;
        [[nodiscard]] WheeledVehicle3D::Options wheeledOptions(const Vehicle& vehicle, const World& world) const;
        [[nodiscard]] TrackedVehicle3D::Options trackedOptions(const Vehicle& vehicle, const World& world) const;
        // Reads the friction of a wheel from its property: a curve of {slip, friction} points for a tire, one number for a wheel of a track, and null keeps the friction it has.
        static void readTireFriction(std::string_view property, const core::Json& value, std::vector<math::Vec2>& target);
        static void readTrackFriction(std::string_view property, const core::Json& value, float& target);
        // Places the node of the vehicle where its chassis is, blended between the last two steps in a world that interpolates, and the models of its wheels where the wheels ride.
        void place(Vehicle& vehicle) const;

        std::shared_ptr<const TreeWorlds3D> worlds;
        std::shared_ptr<const VehicleWheelComponent3D> wheelType;
        const core::FrameClock* clock = nullptr;
        nodes3d::NodeTree3D& tree;
        std::vector<std::unique_ptr<Vehicle>> vehicles;
    };

    // The pool and the state of the vehicle of a component.
    struct Target {
        Pool& pool;
        Vehicle& vehicle;
    };

    VehicleComponent3D(std::shared_ptr<const TreeWorlds3D> attachments, std::shared_ptr<const VehicleWheelComponent3D> wheels);

    // Finds the vehicle of a component of this type, with the errors of `ComponentStore3D::locate`.
    [[nodiscard]] static Target find(const nodes3d::Component3D& component);

    // The clock whose interpolation blends the chassis of a world that interpolates, which the plugin sets as it starts.
    void setClock(const core::FrameClock* value) noexcept {
        clock = value;
    }

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "vehicle";
    }
    [[nodiscard]] std::span<const Phase> getPhases() const noexcept override {
        return kPhases;
    }
    [[nodiscard]] std::span<const Property> getProperties() const noexcept override {
        return properties;
    }
    [[nodiscard]] std::unique_ptr<nodes3d::ComponentPool3D> createPool(nodes3d::NodeTree3D& tree) const override;

  private:
    static constexpr std::array<Phase, 1> kPhases{Phase::LateUpdate};

    std::array<Property, 10> properties;
    std::shared_ptr<const TreeWorlds3D> worlds;
    std::shared_ptr<const VehicleWheelComponent3D> wheelType;
    const core::FrameClock* clock = nullptr;
};

} // namespace haylen::physics3d

namespace haylen::core {

template <> struct EnumNames<haylen::physics3d::VehicleComponent3D::Drive> {
    using Value = haylen::physics3d::VehicleComponent3D::Drive;

    static constexpr std::array<std::pair<std::string_view, Value>, 2> kNames{{{"wheels", Value::Wheels}, {"tracks", Value::Tracks}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
