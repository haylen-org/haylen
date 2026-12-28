// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `501f2c9d31672bed2bf89dd72c4cd9169167e587dab378cc0c999ee57ab2c354`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// The client of the service `haylen.physics2d.Vehicles2D`, which calls the table of its provider. The vehicles of the 2D worlds, cars seen from the side on springs and cars seen from above on tires that grip and drift, which plugins add and drive, whoever made them: a plugin, a script or C++. A vehicle is known by its world and the body of its chassis, which `Bodies2D` moves. One that was removed, or that lost its chassis or a wheel, fails with `stale`. A function that the kind of a vehicle lacks fails with `invalid`.
class Vehicles2DClient final {
  public:
    // Where a vehicle is seen from.
    enum class Kind : std::uint32_t {
        Side,
        TopDown,
    };

    // The axles that the engine turns.
    enum class Drive : std::uint32_t {
        Rear,
        Front,
        All,
    };

    // A new vehicle seen from the side, whose every option counts as it is. The wheels are places in the space of the chassis.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_VEHICLES2D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.Vehicles2D.Options";

        haylen::math::Vec2 position{};
        haylen::math::Vec2 chassisSize{};
        float wheelRadius{};
        haylen::math::Vec2 rearWheel{};
        haylen::math::Vec2 frontWheel{};
        float density{};
        float wheelDensity{};
        float wheelFriction{};
        float suspensionFrequency{};
        float suspensionDamping{};
        float suspensionTravel{};
        float acceleration{};
        float topSpeed{};
        float brakeAcceleration{};
        bool hasCenterOfMass{};
        haylen::math::Vec2 centerOfMass{};
        float airControl{};
        float antiRoll{};
        Vehicles2DClient::Drive drive{};
        Simulation2DClient::Filter filter{};
        bool bullet{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DVehicles2DOptions toC(const Options& value) noexcept {
            HaylenPhysics2DVehicles2DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.chassisSize = haylen::core::ContractValues::toC(value.chassisSize);
            result.wheelRadius = value.wheelRadius;
            result.rearWheel = haylen::core::ContractValues::toC(value.rearWheel);
            result.frontWheel = haylen::core::ContractValues::toC(value.frontWheel);
            result.density = value.density;
            result.wheelDensity = value.wheelDensity;
            result.wheelFriction = value.wheelFriction;
            result.suspensionFrequency = value.suspensionFrequency;
            result.suspensionDamping = value.suspensionDamping;
            result.suspensionTravel = value.suspensionTravel;
            result.acceleration = value.acceleration;
            result.topSpeed = value.topSpeed;
            result.brakeAcceleration = value.brakeAcceleration;
            result.hasCenterOfMass = value.hasCenterOfMass;
            result.centerOfMass = haylen::core::ContractValues::toC(value.centerOfMass);
            result.airControl = value.airControl;
            result.antiRoll = value.antiRoll;
            result.drive = static_cast<std::uint32_t>(value.drive);
            result.filter = Simulation2DClient::Filter::toC(value.filter);
            result.bullet = value.bullet;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenPhysics2DVehicles2DOptions& value) noexcept {
            Options result;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.chassisSize = haylen::core::ContractValues::fromC(value.chassisSize);
            result.wheelRadius = value.wheelRadius;
            result.rearWheel = haylen::core::ContractValues::fromC(value.rearWheel);
            result.frontWheel = haylen::core::ContractValues::fromC(value.frontWheel);
            result.density = value.density;
            result.wheelDensity = value.wheelDensity;
            result.wheelFriction = value.wheelFriction;
            result.suspensionFrequency = value.suspensionFrequency;
            result.suspensionDamping = value.suspensionDamping;
            result.suspensionTravel = value.suspensionTravel;
            result.acceleration = value.acceleration;
            result.topSpeed = value.topSpeed;
            result.brakeAcceleration = value.brakeAcceleration;
            result.hasCenterOfMass = value.hasCenterOfMass;
            result.centerOfMass = haylen::core::ContractValues::fromC(value.centerOfMass);
            result.airControl = value.airControl;
            result.antiRoll = value.antiRoll;
            result.drive = static_cast<Vehicles2DClient::Drive>(value.drive);
            result.filter = Simulation2DClient::Filter::fromC(value.filter);
            result.bullet = value.bullet;
            result.next = value.header.next;
            return result;
        }
    };

    // A new vehicle seen from above, whose every option counts as it is. It faces its positive x axis.
    struct TopDownOptions {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_VEHICLES2D_TOP_DOWN_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.Vehicles2D.TopDownOptions";

        haylen::math::Vec2 position{};
        float rotation{};
        haylen::math::Vec2 size{};
        float density{};
        float friction{};
        float restitution{};
        float frontAxle{};
        float rearAxle{};
        float acceleration{};
        float reverseAcceleration{};
        float topSpeed{};
        float reverseSpeed{};
        float brakeAcceleration{};
        float grip{};
        float handBrakeGrip{};
        float maxSteerAngle{};
        float steeringSpeed{};
        float highSpeedLock{};
        float rollingDrag{};
        float angularDamping{};
        Vehicles2DClient::Drive drive{};
        Simulation2DClient::Filter filter{};
        bool bullet{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DVehicles2DTopDownOptions toC(const TopDownOptions& value) noexcept {
            HaylenPhysics2DVehicles2DTopDownOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.rotation = value.rotation;
            result.size = haylen::core::ContractValues::toC(value.size);
            result.density = value.density;
            result.friction = value.friction;
            result.restitution = value.restitution;
            result.frontAxle = value.frontAxle;
            result.rearAxle = value.rearAxle;
            result.acceleration = value.acceleration;
            result.reverseAcceleration = value.reverseAcceleration;
            result.topSpeed = value.topSpeed;
            result.reverseSpeed = value.reverseSpeed;
            result.brakeAcceleration = value.brakeAcceleration;
            result.grip = value.grip;
            result.handBrakeGrip = value.handBrakeGrip;
            result.maxSteerAngle = value.maxSteerAngle;
            result.steeringSpeed = value.steeringSpeed;
            result.highSpeedLock = value.highSpeedLock;
            result.rollingDrag = value.rollingDrag;
            result.angularDamping = value.angularDamping;
            result.drive = static_cast<std::uint32_t>(value.drive);
            result.filter = Simulation2DClient::Filter::toC(value.filter);
            result.bullet = value.bullet;
            return result;
        }
        [[nodiscard]] static TopDownOptions fromC(const HaylenPhysics2DVehicles2DTopDownOptions& value) noexcept {
            TopDownOptions result;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.rotation = value.rotation;
            result.size = haylen::core::ContractValues::fromC(value.size);
            result.density = value.density;
            result.friction = value.friction;
            result.restitution = value.restitution;
            result.frontAxle = value.frontAxle;
            result.rearAxle = value.rearAxle;
            result.acceleration = value.acceleration;
            result.reverseAcceleration = value.reverseAcceleration;
            result.topSpeed = value.topSpeed;
            result.reverseSpeed = value.reverseSpeed;
            result.brakeAcceleration = value.brakeAcceleration;
            result.grip = value.grip;
            result.handBrakeGrip = value.handBrakeGrip;
            result.maxSteerAngle = value.maxSteerAngle;
            result.steeringSpeed = value.steeringSpeed;
            result.highSpeedLock = value.highSpeedLock;
            result.rollingDrag = value.rollingDrag;
            result.angularDamping = value.angularDamping;
            result.drive = static_cast<Vehicles2DClient::Drive>(value.drive);
            result.filter = Simulation2DClient::Filter::fromC(value.filter);
            result.bullet = value.bullet;
            result.next = value.header.next;
            return result;
        }
    };

    // What the driver does, whose values outside their range are clamped. Each kind of vehicle reads its own fields and leaves the others.
    struct Input {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_VEHICLES2D_INPUT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.Vehicles2D.Input";

        float forward{};
        float right{};
        float brake{};
        bool handBrake{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DVehicles2DInput toC(const Input& value) noexcept {
            HaylenPhysics2DVehicles2DInput result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.forward = value.forward;
            result.right = value.right;
            result.brake = value.brake;
            result.handBrake = value.handBrake;
            return result;
        }
        [[nodiscard]] static Input fromC(const HaylenPhysics2DVehicles2DInput& value) noexcept {
            Input result;
            result.forward = value.forward;
            result.right = value.right;
            result.brake = value.brake;
            result.handBrake = value.handBrake;
            result.next = value.header.next;
            return result;
        }
    };

    // How a vehicle moves. Each kind of vehicle fills its own fields and leaves the others at 0 and `false`.
    struct State {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_VEHICLES2D_STATE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.Vehicles2D.State";

        float speed{};
        bool onGround{};
        float steeringAngle{};
        float slip{};
        bool drifting{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DVehicles2DState toC(const State& value) noexcept {
            HaylenPhysics2DVehicles2DState result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.speed = value.speed;
            result.onGround = value.onGround;
            result.steeringAngle = value.steeringAngle;
            result.slip = value.slip;
            result.drifting = value.drifting;
            return result;
        }
        [[nodiscard]] static State fromC(const HaylenPhysics2DVehicles2DState& value) noexcept {
            State result;
            result.speed = value.speed;
            result.onGround = value.onGround;
            result.steeringAngle = value.steeringAngle;
            result.slip = value.slip;
            result.drifting = value.drifting;
            result.next = value.header.next;
            return result;
        }
    };

    // The wheels of a vehicle seen from the side.
    struct Wheels {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_VEHICLES2D_WHEELS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.Vehicles2D.Wheels";

        HaylenHandle rearWheel{};
        HaylenHandle frontWheel{};
        HaylenHandle rearJoint{};
        HaylenHandle frontJoint{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DVehicles2DWheels toC(const Wheels& value) noexcept {
            HaylenPhysics2DVehicles2DWheels result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.rearWheel = value.rearWheel;
            result.frontWheel = value.frontWheel;
            result.rearJoint = value.rearJoint;
            result.frontJoint = value.frontJoint;
            return result;
        }
        [[nodiscard]] static Wheels fromC(const HaylenPhysics2DVehicles2DWheels& value) noexcept {
            Wheels result;
            result.rearWheel = value.rearWheel;
            result.frontWheel = value.frontWheel;
            result.rearJoint = value.rearJoint;
            result.frontJoint = value.frontJoint;
            result.next = value.header.next;
            return result;
        }
    };

    // A vehicle of a world.
    struct VehicleEntry {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_VEHICLES2D_VEHICLE_ENTRY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.Vehicles2D.VehicleEntry";

        HaylenHandle vehicle{};
        Vehicles2DClient::Kind kind{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DVehicles2DVehicleEntry toC(const VehicleEntry& value) noexcept {
            HaylenPhysics2DVehicles2DVehicleEntry result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.vehicle = value.vehicle;
            result.kind = static_cast<std::uint32_t>(value.kind);
            return result;
        }
        [[nodiscard]] static VehicleEntry fromC(const HaylenPhysics2DVehicles2DVehicleEntry& value) noexcept {
            VehicleEntry result;
            result.vehicle = value.vehicle;
            result.kind = static_cast<Vehicles2DClient::Kind>(value.kind);
            result.next = value.header.next;
            return result;
        }
    };

    // A vehicle with its world.
    struct VehicleOfWorld {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_VEHICLES2D_VEHICLE_OF_WORLD_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.Vehicles2D.VehicleOfWorld";

        HaylenHandle world{};
        HaylenHandle vehicle{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DVehicles2DVehicleOfWorld toC(const VehicleOfWorld& value) noexcept {
            HaylenPhysics2DVehicles2DVehicleOfWorld result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.world = value.world;
            result.vehicle = value.vehicle;
            return result;
        }
        [[nodiscard]] static VehicleOfWorld fromC(const HaylenPhysics2DVehicles2DVehicleOfWorld& value) noexcept {
            VehicleOfWorld result;
            result.world = value.world;
            result.vehicle = value.vehicle;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.physics2d.Vehicles2D";

    Vehicles2DClient() = default;
    explicit Vehicles2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics2DVehicles2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] Vehicles2DClient::Options getDefaultOptions() const noexcept {
        HaylenPhysics2DVehicles2DOptions result{};
        table->getDefaultOptions(self, &result);
        return Vehicles2DClient::Options::fromC(result);
    }

    [[nodiscard]] Vehicles2DClient::TopDownOptions getDefaultTopDownOptions() const noexcept {
        HaylenPhysics2DVehicles2DTopDownOptions result{};
        table->getDefaultTopDownOptions(self, &result);
        return Vehicles2DClient::TopDownOptions::fromC(result);
    }

    HaylenHandle add(HaylenHandle world, HaylenOwner owner, const Vehicles2DClient::Options& options) const {
        const HaylenPhysics2DVehicles2DOptions optionsValue = Vehicles2DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, world, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    HaylenHandle addTopDown(HaylenHandle world, HaylenOwner owner, const Vehicles2DClient::TopDownOptions& options) const {
        const HaylenPhysics2DVehicles2DTopDownOptions optionsValue = Vehicles2DClient::TopDownOptions::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addTopDown(self, world, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "addTopDown");
        return result;
    }

    void remove(HaylenHandle world, HaylenHandle vehicle) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, world, vehicle, failure.getError());
        failure.check(code, kName, "remove");
    }

    void listVehicles(HaylenHandle world, HaylenSink vehicles) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listVehicles(self, world, vehicles, failure.getError());
        failure.check(code, kName, "listVehicles");
    }

    [[nodiscard]] Vehicles2DClient::Kind getKind(HaylenHandle world, HaylenHandle vehicle) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getKind(self, world, vehicle, &result, failure.getError());
        failure.check(code, kName, "getKind");
        return static_cast<Vehicles2DClient::Kind>(result);
    }

    [[nodiscard]] Vehicles2DClient::Input getInput(HaylenHandle world, HaylenHandle vehicle) const {
        HaylenPhysics2DVehicles2DInput result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInput(self, world, vehicle, &result, failure.getError());
        failure.check(code, kName, "getInput");
        return Vehicles2DClient::Input::fromC(result);
    }

    void setInput(HaylenHandle world, HaylenHandle vehicle, const Vehicles2DClient::Input& input) const {
        const HaylenPhysics2DVehicles2DInput inputValue = Vehicles2DClient::Input::toC(input);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setInput(self, world, vehicle, &inputValue, failure.getError());
        failure.check(code, kName, "setInput");
    }

    [[nodiscard]] Vehicles2DClient::State getState(HaylenHandle world, HaylenHandle vehicle) const {
        HaylenPhysics2DVehicles2DState result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getState(self, world, vehicle, &result, failure.getError());
        failure.check(code, kName, "getState");
        return Vehicles2DClient::State::fromC(result);
    }

    [[nodiscard]] Vehicles2DClient::Wheels getWheels(HaylenHandle world, HaylenHandle vehicle) const {
        HaylenPhysics2DVehicles2DWheels result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getWheels(self, world, vehicle, &result, failure.getError());
        failure.check(code, kName, "getWheels");
        return Vehicles2DClient::Wheels::fromC(result);
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle world, HaylenHandle vehicle) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, world, vehicle, &result, failure.getError());
        failure.check(code, kName, "getInstance");
        return result;
    }

    [[nodiscard]] Vehicles2DClient::VehicleOfWorld fromInstance(HaylenInstance instance) const {
        HaylenPhysics2DVehicles2DVehicleOfWorld result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fromInstance(self, instance, &result, failure.getError());
        failure.check(code, kName, "fromInstance");
        return Vehicles2DClient::VehicleOfWorld::fromC(result);
    }

  private:
    const HaylenPhysics2DVehicles2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics2d

namespace haylen::core {

template <> struct EnumNames<haylen::physics2d::Vehicles2DClient::Kind> : EnumTable<haylen::physics2d::Vehicles2DClient::Kind> {
    static constexpr std::array<Entry, 2> kNames{{{"side", Value::Side}, {"topDown", Value::TopDown}}};
};

template <> struct EnumNames<haylen::physics2d::Vehicles2DClient::Drive> : EnumTable<haylen::physics2d::Vehicles2DClient::Drive> {
    static constexpr std::array<Entry, 3> kNames{{{"rear", Value::Rear}, {"front", Value::Front}, {"all", Value::All}}};
};

} // namespace haylen::core
