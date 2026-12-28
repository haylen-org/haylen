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
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/physics/TrackedVehicle3D.hpp"
#include "haylen/3d/physics/Vehicle3D.hpp"
#include "haylen/3d/physics/VehicleGearbox3D.hpp"
#include "haylen/3d/physics/WheeledVehicle3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::physics3d {

class PhysicsWorld3D;

// The `vehicle3d` component type of 3D nodes: a vehicle whose node is its chassis and whose child nodes with a `vehicleWheel3d` are its wheels, which builds in the world of its tree. It runs in the late phase, after the scenes stepped their worlds, where it builds what changed and places its nodes.
class VehicleComponent3D final : public nodes::ComponentType {
  public:
    // How the vehicle drives: on wheels, as a car or a motorcycle, or on tracks.
    enum class Drive : std::uint8_t {
        Wheels,
        Tracks,
    };

    // A vehicle as its properties set it: how it drives, the size of the box of its chassis, its mass and center of mass, the torque of its engine, the mode of its gearbox, whether it leans as a motorcycle, the stiffness of the anti-roll bar of each axle, how fast its wheels steer, how much its traction control holds its power back and how far it pitches or rolls, with the meanings of the options of `WheeledVehicle3D` and `TrackedVehicle3D`.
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
        float tractionControl = 1.0F;
        float maxPitchRollAngle = math::Math::kPi;

        static void describe(core::TypeBuilder<Settings>& type);

        friend bool operator==(const Settings&, const Settings&) = default;
    };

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

    // One vehicle: its node, its settings, which are the values of its component, with the settings it last took, the input of its driver, the world it built in with what it built, and the counts that tell it to gather its wheels again.
    struct Vehicle {
        nodes3d::Node3D node{};
        Settings settings{};
        Settings applied{};
        Vehicle3D::Input input{};
        std::shared_ptr<PhysicsWorld3D> world{};
        std::shared_ptr<WheeledVehicle3D> wheeled{};
        std::shared_ptr<TrackedVehicle3D> tracked{};
        std::vector<BuiltWheel> wheels{};
        std::optional<std::uint64_t> revision{};
        std::size_t childCount = 0;
        bool changed = true;

        // Whether the last build failed, so the vehicle waits for a change instead of failing in every run.
        bool refused = false;
    };

    class Pool final : public nodes::ComponentPool {
      public:
        Pool(const VehicleComponent3D& vehicleType, nodes3d::NodeTree3D& owner) noexcept;
        ~Pool() override;
        Pool(const Pool&) = delete;
        Pool& operator=(const Pool&) = delete;

        [[nodiscard]] std::size_t size() const noexcept override {
            return vehicles.size();
        }
        void add(const nodes::Node& node) override;
        void remove(std::size_t index) override;
        [[nodiscard]] void* getValues(std::size_t index) noexcept override {
            return &vehicles[index]->settings;
        }
        [[nodiscard]] const void* getValues(std::size_t index) const noexcept override {
            return &vehicles[index]->settings;
        }

        // Checks the numbers of the settings, and builds the vehicle again in its next run when they changed. Throws `std::invalid_argument` for a number that is not finite.
        void apply(std::size_t index) override;
        void run(nodes::Phase phase, const Batch& batch) override;

        [[nodiscard]] Vehicle& at(std::size_t index) noexcept {
            return *vehicles[index];
        }

        // The node of the vehicle whose chassis the body is, or no node.
        [[nodiscard]] nodes3d::Node3D findNode(const Body3D& body) const noexcept;

        // Hands the input to the vehicle that the component built, with the errors of its input.
        static void applyInput(Vehicle& vehicle);

      private:
        static void release(Vehicle& vehicle) noexcept;

        // Destroys what the vehicle built, which scripts and plugins may hold too.
        static void clear(Vehicle& vehicle) noexcept;

        // Whether the vehicle that the component built lives, which a script or a plugin that reaches it may have destroyed.
        [[nodiscard]] static bool isBuilt(const Vehicle& vehicle) noexcept;

        // Gathers the wheels of the vehicle when a wheel or the children of its node changed, and marks it changed when they differ from those it built.
        void gather(Vehicle& vehicle);
        // Builds the vehicle in the world at the place of its chassis, or of its node for a first build, with the speed its chassis had and the gear that a manual gearbox was in.
        void build(Vehicle& vehicle, const std::shared_ptr<PhysicsWorld3D>& world) const;

        // The gear of the built vehicle, for a vehicle that shifts by hand and keeps its kind of drive.
        [[nodiscard]] static std::optional<int> findGear(const Vehicle& vehicle);
        [[nodiscard]] WheeledVehicle3D::Options wheeledOptions(const Vehicle& vehicle, const PhysicsWorld3D& world) const;
        [[nodiscard]] TrackedVehicle3D::Options trackedOptions(const Vehicle& vehicle, const PhysicsWorld3D& world) const;
        // Places the node of the vehicle where its chassis is, blended between the last two steps in a world that interpolates, unless its parent is scaled to nothing, and the models of its wheels where the wheels ride.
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

    // Registers the values of a vehicle in the types of the engine.
    VehicleComponent3D(core::TypeRegistry& types, std::shared_ptr<const TreeWorlds3D> attachments, std::shared_ptr<const VehicleWheelComponent3D> wheels);

    // Finds the vehicle of a component of this type, with the errors of `nodes::ComponentStore::locate`.
    [[nodiscard]] static Target find(const nodes::Component& component);

    // The clock whose interpolation blends the chassis of a world that interpolates, which the plugin sets as it starts.
    void setClock(const core::FrameClock* value) noexcept {
        clock = value;
    }

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "vehicle3d";
    }
    [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
        return kPhases;
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

  private:
    static constexpr std::array<nodes::Phase, 1> kPhases{nodes::Phase::LateUpdate};
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::ThreeD};

    std::shared_ptr<const TreeWorlds3D> worlds;
    std::shared_ptr<const VehicleWheelComponent3D> wheelType;
    const core::FrameClock* clock = nullptr;
};

} // namespace haylen::physics3d

namespace haylen::core {

template <> struct EnumNames<haylen::physics3d::VehicleComponent3D::Drive> : EnumTable<haylen::physics3d::VehicleComponent3D::Drive> {
    static constexpr std::array<Entry, 2> kNames{{{"wheels", Value::Wheels}, {"tracks", Value::Tracks}}};
};

} // namespace haylen::core
