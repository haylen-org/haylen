// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `4e820c5f1927af30d03fd986208d5735c3f64f369b57eb12b8e622d19a840237`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/physics/TrackedVehicleMotion3DClient.hpp"
#include "haylen/3d/physics/WheeledVehicleMotion3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// The client of the service `haylen.physics3d.Vehicles3D`, which calls the table of its provider. The vehicles of the 3D worlds, cars and motorcycles on wheels and tanks on tracks, which plugins add and drive, whoever made them: a plugin, a script, C++ or the component `vehicle3d` of a node. A vehicle is known by its world and the body of its chassis, which `Bodies3D` moves and `findNode` of `Bodies3D` leads to the node of. One that was removed fails with `stale`. A function that the kind of a vehicle lacks fails with `invalid`.
class Vehicles3DClient final {
  public:
    // What a vehicle rides on.
    enum class Kind : std::uint32_t {
        Wheeled,
        Tracked,
    };

    // A new vehicle on wheels, whose every option counts as it is.
    struct WheeledOptions {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_VEHICLES3D_WHEELED_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Vehicles3D.WheeledOptions";

        HaylenHandle shape{};
        haylen::math::Vec3 position{};
        haylen::math::Quat rotation{};
        float mass{};
        bool hasCenterOfMass{};
        haylen::math::Vec3 centerOfMass{};
        std::uint32_t category{};
        std::uint32_t mask{};
        haylen::math::Vec3 up{};
        haylen::math::Vec3 forward{};
        float maxPitchRollAngle{};
        std::span<const HaylenPhysics3DWheeledVehicleMotion3DWheel> wheels{};
        WheeledVehicleMotion3DClient::VehicleEngine engine{};
        WheeledVehicleMotion3DClient::Gearbox gearbox{};
        std::span<const HaylenPhysics3DWheeledVehicleMotion3DDifferential> differentials{};
        float differentialLimitedSlipRatio{};
        std::span<const HaylenPhysics3DWheeledVehicleMotion3DAntiRollBar> antiRollBars{};
        bool hasLean{};
        WheeledVehicleMotion3DClient::Lean lean{};
        float steeringSpeed{};
        float highSpeedLock{};
        float highSpeed{};
        float tractionControl{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DVehicles3DWheeledOptions toC(const WheeledOptions& value) noexcept {
            HaylenPhysics3DVehicles3DWheeledOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.shape = value.shape;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.rotation = haylen::core::ContractValues::toC(value.rotation);
            result.mass = value.mass;
            result.hasCenterOfMass = value.hasCenterOfMass;
            result.centerOfMass = haylen::core::ContractValues::toC(value.centerOfMass);
            result.category = value.category;
            result.mask = value.mask;
            result.up = haylen::core::ContractValues::toC(value.up);
            result.forward = haylen::core::ContractValues::toC(value.forward);
            result.maxPitchRollAngle = value.maxPitchRollAngle;
            result.wheels = value.wheels.data();
            result.wheelsCount = value.wheels.size();
            result.engine = WheeledVehicleMotion3DClient::VehicleEngine::toC(value.engine);
            result.gearbox = WheeledVehicleMotion3DClient::Gearbox::toC(value.gearbox);
            result.differentials = value.differentials.data();
            result.differentialsCount = value.differentials.size();
            result.differentialLimitedSlipRatio = value.differentialLimitedSlipRatio;
            result.antiRollBars = value.antiRollBars.data();
            result.antiRollBarsCount = value.antiRollBars.size();
            result.hasLean = value.hasLean;
            result.lean = WheeledVehicleMotion3DClient::Lean::toC(value.lean);
            result.steeringSpeed = value.steeringSpeed;
            result.highSpeedLock = value.highSpeedLock;
            result.highSpeed = value.highSpeed;
            result.tractionControl = value.tractionControl;
            return result;
        }
        [[nodiscard]] static WheeledOptions fromC(const HaylenPhysics3DVehicles3DWheeledOptions& value) noexcept {
            WheeledOptions result;
            result.shape = value.shape;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.rotation = haylen::core::ContractValues::fromC(value.rotation);
            result.mass = value.mass;
            result.hasCenterOfMass = value.hasCenterOfMass;
            result.centerOfMass = haylen::core::ContractValues::fromC(value.centerOfMass);
            result.category = value.category;
            result.mask = value.mask;
            result.up = haylen::core::ContractValues::fromC(value.up);
            result.forward = haylen::core::ContractValues::fromC(value.forward);
            result.maxPitchRollAngle = value.maxPitchRollAngle;
            result.wheels = value.wheelsCount == 0 ? std::span<const HaylenPhysics3DWheeledVehicleMotion3DWheel>() : std::span<const HaylenPhysics3DWheeledVehicleMotion3DWheel>(value.wheels, value.wheelsCount);
            result.engine = WheeledVehicleMotion3DClient::VehicleEngine::fromC(value.engine);
            result.gearbox = WheeledVehicleMotion3DClient::Gearbox::fromC(value.gearbox);
            result.differentials = value.differentialsCount == 0 ? std::span<const HaylenPhysics3DWheeledVehicleMotion3DDifferential>() : std::span<const HaylenPhysics3DWheeledVehicleMotion3DDifferential>(value.differentials, value.differentialsCount);
            result.differentialLimitedSlipRatio = value.differentialLimitedSlipRatio;
            result.antiRollBars = value.antiRollBarsCount == 0 ? std::span<const HaylenPhysics3DWheeledVehicleMotion3DAntiRollBar>() : std::span<const HaylenPhysics3DWheeledVehicleMotion3DAntiRollBar>(value.antiRollBars, value.antiRollBarsCount);
            result.hasLean = value.hasLean;
            result.lean = WheeledVehicleMotion3DClient::Lean::fromC(value.lean);
            result.steeringSpeed = value.steeringSpeed;
            result.highSpeedLock = value.highSpeedLock;
            result.highSpeed = value.highSpeed;
            result.tractionControl = value.tractionControl;
            result.next = value.header.next;
            return result;
        }
    };

    // A new vehicle on tracks, whose every option counts as it is.
    struct TrackedOptions {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_VEHICLES3D_TRACKED_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Vehicles3D.TrackedOptions";

        HaylenHandle shape{};
        haylen::math::Vec3 position{};
        haylen::math::Quat rotation{};
        float mass{};
        bool hasCenterOfMass{};
        haylen::math::Vec3 centerOfMass{};
        std::uint32_t category{};
        std::uint32_t mask{};
        haylen::math::Vec3 up{};
        haylen::math::Vec3 forward{};
        float maxPitchRollAngle{};
        std::span<const HaylenPhysics3DTrackedVehicleMotion3DWheel> wheels{};
        TrackedVehicleMotion3DClient::Track leftTrack{};
        TrackedVehicleMotion3DClient::Track rightTrack{};
        WheeledVehicleMotion3DClient::VehicleEngine engine{};
        WheeledVehicleMotion3DClient::Gearbox gearbox{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DVehicles3DTrackedOptions toC(const TrackedOptions& value) noexcept {
            HaylenPhysics3DVehicles3DTrackedOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.shape = value.shape;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.rotation = haylen::core::ContractValues::toC(value.rotation);
            result.mass = value.mass;
            result.hasCenterOfMass = value.hasCenterOfMass;
            result.centerOfMass = haylen::core::ContractValues::toC(value.centerOfMass);
            result.category = value.category;
            result.mask = value.mask;
            result.up = haylen::core::ContractValues::toC(value.up);
            result.forward = haylen::core::ContractValues::toC(value.forward);
            result.maxPitchRollAngle = value.maxPitchRollAngle;
            result.wheels = value.wheels.data();
            result.wheelsCount = value.wheels.size();
            result.leftTrack = TrackedVehicleMotion3DClient::Track::toC(value.leftTrack);
            result.rightTrack = TrackedVehicleMotion3DClient::Track::toC(value.rightTrack);
            result.engine = WheeledVehicleMotion3DClient::VehicleEngine::toC(value.engine);
            result.gearbox = WheeledVehicleMotion3DClient::Gearbox::toC(value.gearbox);
            return result;
        }
        [[nodiscard]] static TrackedOptions fromC(const HaylenPhysics3DVehicles3DTrackedOptions& value) noexcept {
            TrackedOptions result;
            result.shape = value.shape;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.rotation = haylen::core::ContractValues::fromC(value.rotation);
            result.mass = value.mass;
            result.hasCenterOfMass = value.hasCenterOfMass;
            result.centerOfMass = haylen::core::ContractValues::fromC(value.centerOfMass);
            result.category = value.category;
            result.mask = value.mask;
            result.up = haylen::core::ContractValues::fromC(value.up);
            result.forward = haylen::core::ContractValues::fromC(value.forward);
            result.maxPitchRollAngle = value.maxPitchRollAngle;
            result.wheels = value.wheelsCount == 0 ? std::span<const HaylenPhysics3DTrackedVehicleMotion3DWheel>() : std::span<const HaylenPhysics3DTrackedVehicleMotion3DWheel>(value.wheels, value.wheelsCount);
            result.leftTrack = TrackedVehicleMotion3DClient::Track::fromC(value.leftTrack);
            result.rightTrack = TrackedVehicleMotion3DClient::Track::fromC(value.rightTrack);
            result.engine = WheeledVehicleMotion3DClient::VehicleEngine::fromC(value.engine);
            result.gearbox = WheeledVehicleMotion3DClient::Gearbox::fromC(value.gearbox);
            result.next = value.header.next;
            return result;
        }
    };

    // What the driver does. Each kind of vehicle reads its own fields and leaves the others.
    struct Input {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_VEHICLES3D_INPUT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Vehicles3D.Input";

        float forward{};
        float right{};
        float brake{};
        float handBrake{};
        float leftRatio{};
        float rightRatio{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DVehicles3DInput toC(const Input& value) noexcept {
            HaylenPhysics3DVehicles3DInput result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.forward = value.forward;
            result.right = value.right;
            result.brake = value.brake;
            result.handBrake = value.handBrake;
            result.leftRatio = value.leftRatio;
            result.rightRatio = value.rightRatio;
            return result;
        }
        [[nodiscard]] static Input fromC(const HaylenPhysics3DVehicles3DInput& value) noexcept {
            Input result;
            result.forward = value.forward;
            result.right = value.right;
            result.brake = value.brake;
            result.handBrake = value.handBrake;
            result.leftRatio = value.leftRatio;
            result.rightRatio = value.rightRatio;
            result.next = value.header.next;
            return result;
        }
    };

    // A vehicle of a world.
    struct VehicleEntry {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_VEHICLES3D_VEHICLE_ENTRY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Vehicles3D.VehicleEntry";

        HaylenHandle vehicle{};
        Vehicles3DClient::Kind kind{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DVehicles3DVehicleEntry toC(const VehicleEntry& value) noexcept {
            HaylenPhysics3DVehicles3DVehicleEntry result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.vehicle = value.vehicle;
            result.kind = static_cast<std::uint32_t>(value.kind);
            return result;
        }
        [[nodiscard]] static VehicleEntry fromC(const HaylenPhysics3DVehicles3DVehicleEntry& value) noexcept {
            VehicleEntry result;
            result.vehicle = value.vehicle;
            result.kind = static_cast<Vehicles3DClient::Kind>(value.kind);
            result.next = value.header.next;
            return result;
        }
    };

    // A vehicle with its world.
    struct VehicleOfWorld {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_VEHICLES3D_VEHICLE_OF_WORLD_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Vehicles3D.VehicleOfWorld";

        HaylenHandle world{};
        HaylenHandle vehicle{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DVehicles3DVehicleOfWorld toC(const VehicleOfWorld& value) noexcept {
            HaylenPhysics3DVehicles3DVehicleOfWorld result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.world = value.world;
            result.vehicle = value.vehicle;
            return result;
        }
        [[nodiscard]] static VehicleOfWorld fromC(const HaylenPhysics3DVehicles3DVehicleOfWorld& value) noexcept {
            VehicleOfWorld result;
            result.world = value.world;
            result.vehicle = value.vehicle;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.physics3d.Vehicles3D";

    Vehicles3DClient() = default;
    explicit Vehicles3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics3DVehicles3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] Vehicles3DClient::WheeledOptions getDefaultWheeledOptions() const noexcept {
        HaylenPhysics3DVehicles3DWheeledOptions result{};
        table->getDefaultWheeledOptions(self, &result);
        return Vehicles3DClient::WheeledOptions::fromC(result);
    }

    [[nodiscard]] Vehicles3DClient::TrackedOptions getDefaultTrackedOptions() const noexcept {
        HaylenPhysics3DVehicles3DTrackedOptions result{};
        table->getDefaultTrackedOptions(self, &result);
        return Vehicles3DClient::TrackedOptions::fromC(result);
    }

    HaylenHandle addWheeled(HaylenHandle world, HaylenOwner owner, const Vehicles3DClient::WheeledOptions& options) const {
        const HaylenPhysics3DVehicles3DWheeledOptions optionsValue = Vehicles3DClient::WheeledOptions::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addWheeled(self, world, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "addWheeled");
        return result;
    }

    HaylenHandle addTracked(HaylenHandle world, HaylenOwner owner, const Vehicles3DClient::TrackedOptions& options) const {
        const HaylenPhysics3DVehicles3DTrackedOptions optionsValue = Vehicles3DClient::TrackedOptions::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addTracked(self, world, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "addTracked");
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

    [[nodiscard]] Vehicles3DClient::VehicleOfWorld findOfNode(std::uint64_t tree, std::uint64_t node) const {
        HaylenPhysics3DVehicles3DVehicleOfWorld result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->findOfNode(self, tree, node, &result, failure.getError());
        failure.check(code, kName, "findOfNode");
        return Vehicles3DClient::VehicleOfWorld::fromC(result);
    }

    [[nodiscard]] Vehicles3DClient::Kind getKind(HaylenHandle world, HaylenHandle vehicle) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getKind(self, world, vehicle, &result, failure.getError());
        failure.check(code, kName, "getKind");
        return static_cast<Vehicles3DClient::Kind>(result);
    }

    [[nodiscard]] Vehicles3DClient::Input getInput(HaylenHandle world, HaylenHandle vehicle) const {
        HaylenPhysics3DVehicles3DInput result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInput(self, world, vehicle, &result, failure.getError());
        failure.check(code, kName, "getInput");
        return Vehicles3DClient::Input::fromC(result);
    }

    void setInput(HaylenHandle world, HaylenHandle vehicle, const Vehicles3DClient::Input& input) const {
        const HaylenPhysics3DVehicles3DInput inputValue = Vehicles3DClient::Input::toC(input);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setInput(self, world, vehicle, &inputValue, failure.getError());
        failure.check(code, kName, "setInput");
    }

    [[nodiscard]] float getSteering(HaylenHandle world, HaylenHandle vehicle) const {
        float result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getSteering(self, world, vehicle, &result, failure.getError());
        failure.check(code, kName, "getSteering");
        return result;
    }

    [[nodiscard]] float getEngineRPM(HaylenHandle world, HaylenHandle vehicle) const {
        float result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getEngineRPM(self, world, vehicle, &result, failure.getError());
        failure.check(code, kName, "getEngineRPM");
        return result;
    }

    [[nodiscard]] std::int32_t getGear(HaylenHandle world, HaylenHandle vehicle) const {
        int32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getGear(self, world, vehicle, &result, failure.getError());
        failure.check(code, kName, "getGear");
        return result;
    }

    void setGear(HaylenHandle world, HaylenHandle vehicle, std::int32_t gear) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setGear(self, world, vehicle, gear, failure.getError());
        failure.check(code, kName, "setGear");
    }

    [[nodiscard]] std::uint64_t getWheelCount(HaylenHandle world, HaylenHandle vehicle) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getWheelCount(self, world, vehicle, &result, failure.getError());
        failure.check(code, kName, "getWheelCount");
        return result;
    }

    [[nodiscard]] WheeledVehicleMotion3DClient::WheelState getWheel(HaylenHandle world, HaylenHandle vehicle, std::uint64_t index) const {
        HaylenPhysics3DWheeledVehicleMotion3DWheelState result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getWheel(self, world, vehicle, index, &result, failure.getError());
        failure.check(code, kName, "getWheel");
        return WheeledVehicleMotion3DClient::WheelState::fromC(result);
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle world, HaylenHandle vehicle) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, world, vehicle, &result, failure.getError());
        failure.check(code, kName, "getInstance");
        return result;
    }

    [[nodiscard]] Vehicles3DClient::VehicleOfWorld fromInstance(HaylenInstance instance) const {
        HaylenPhysics3DVehicles3DVehicleOfWorld result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fromInstance(self, instance, &result, failure.getError());
        failure.check(code, kName, "fromInstance");
        return Vehicles3DClient::VehicleOfWorld::fromC(result);
    }

  private:
    const HaylenPhysics3DVehicles3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics3d

namespace haylen::core {

template <> struct EnumNames<haylen::physics3d::Vehicles3DClient::Kind> : EnumTable<haylen::physics3d::Vehicles3DClient::Kind> {
    static constexpr std::array<Entry, 2> kNames{{{"wheeled", Value::Wheeled}, {"tracked", Value::Tracked}}};
};

} // namespace haylen::core
