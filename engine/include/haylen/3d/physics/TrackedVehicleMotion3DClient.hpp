// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `a10eeed5ee817e3d1cb4bacf60f4e3907cc58f394a4812d3869987b5ca123ef9`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/physics/Shape3DClient.hpp"
#include "haylen/3d/physics/WheeledVehicleMotion3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// The client of the interface `haylen.physics3d.TrackedVehicleMotion3D`, which calls the table of its provider. The motion of a tracked vehicle that a simulation made on its chassis.
class TrackedVehicleMotion3DClient final {
  public:
    // What the driver of a tracked vehicle does.
    struct Input {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_TRACKED_VEHICLE_MOTION3D_INPUT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.TrackedVehicleMotion3D.Input";

        float forward{};
        float leftRatio{};
        float rightRatio{};
        float brake{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DTrackedVehicleMotion3DInput toC(const Input& value) noexcept {
            HaylenPhysics3DTrackedVehicleMotion3DInput result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.forward = value.forward;
            result.leftRatio = value.leftRatio;
            result.rightRatio = value.rightRatio;
            result.brake = value.brake;
            return result;
        }
        [[nodiscard]] static Input fromC(const HaylenPhysics3DTrackedVehicleMotion3DInput& value) noexcept {
            Input result;
            result.forward = value.forward;
            result.leftRatio = value.leftRatio;
            result.rightRatio = value.rightRatio;
            result.brake = value.brake;
            result.next = value.header.next;
            return result;
        }
    };

    // A wheel of a tracked vehicle.
    struct Wheel {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_TRACKED_VEHICLE_MOTION3D_WHEEL_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.TrackedVehicleMotion3D.Wheel";

        haylen::math::Vec3 position{};
        haylen::math::Vec3 suspensionDirection{};
        haylen::math::Vec3 up{};
        haylen::math::Vec3 forward{};
        float suspensionMinLength{};
        float suspensionMaxLength{};
        float suspensionFrequency{};
        float suspensionDamping{};
        float radius{};
        float width{};
        float longitudinalFriction{};
        float lateralFriction{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DTrackedVehicleMotion3DWheel toC(const Wheel& value) noexcept {
            HaylenPhysics3DTrackedVehicleMotion3DWheel result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.suspensionDirection = haylen::core::ContractValues::toC(value.suspensionDirection);
            result.up = haylen::core::ContractValues::toC(value.up);
            result.forward = haylen::core::ContractValues::toC(value.forward);
            result.suspensionMinLength = value.suspensionMinLength;
            result.suspensionMaxLength = value.suspensionMaxLength;
            result.suspensionFrequency = value.suspensionFrequency;
            result.suspensionDamping = value.suspensionDamping;
            result.radius = value.radius;
            result.width = value.width;
            result.longitudinalFriction = value.longitudinalFriction;
            result.lateralFriction = value.lateralFriction;
            return result;
        }
        [[nodiscard]] static Wheel fromC(const HaylenPhysics3DTrackedVehicleMotion3DWheel& value) noexcept {
            Wheel result;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.suspensionDirection = haylen::core::ContractValues::fromC(value.suspensionDirection);
            result.up = haylen::core::ContractValues::fromC(value.up);
            result.forward = haylen::core::ContractValues::fromC(value.forward);
            result.suspensionMinLength = value.suspensionMinLength;
            result.suspensionMaxLength = value.suspensionMaxLength;
            result.suspensionFrequency = value.suspensionFrequency;
            result.suspensionDamping = value.suspensionDamping;
            result.radius = value.radius;
            result.width = value.width;
            result.longitudinalFriction = value.longitudinalFriction;
            result.lateralFriction = value.lateralFriction;
            result.next = value.header.next;
            return result;
        }
    };

    // A track of a tracked vehicle.
    struct Track {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_TRACKED_VEHICLE_MOTION3D_TRACK_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.TrackedVehicleMotion3D.Track";

        std::span<const uint32_t> wheels{};
        std::uint32_t drivenWheel{};
        float inertia{};
        float angularDamping{};
        float maxBrakeTorque{};
        float differentialRatio{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DTrackedVehicleMotion3DTrack toC(const Track& value) noexcept {
            HaylenPhysics3DTrackedVehicleMotion3DTrack result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.wheels = value.wheels.data();
            result.wheelsCount = value.wheels.size();
            result.drivenWheel = value.drivenWheel;
            result.inertia = value.inertia;
            result.angularDamping = value.angularDamping;
            result.maxBrakeTorque = value.maxBrakeTorque;
            result.differentialRatio = value.differentialRatio;
            return result;
        }
        [[nodiscard]] static Track fromC(const HaylenPhysics3DTrackedVehicleMotion3DTrack& value) noexcept {
            Track result;
            result.wheels = value.wheelsCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.wheels, value.wheelsCount);
            result.drivenWheel = value.drivenWheel;
            result.inertia = value.inertia;
            result.angularDamping = value.angularDamping;
            result.maxBrakeTorque = value.maxBrakeTorque;
            result.differentialRatio = value.differentialRatio;
            result.next = value.header.next;
            return result;
        }
    };

    // A new tracked vehicle on its chassis.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_TRACKED_VEHICLE_MOTION3D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.TrackedVehicleMotion3D.Options";

        Shape3DClient shape{};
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

        [[nodiscard]] static HaylenPhysics3DTrackedVehicleMotion3DOptions toC(const Options& value) noexcept {
            HaylenPhysics3DTrackedVehicleMotion3DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.shape = value.shape.getObject();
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
        [[nodiscard]] static Options fromC(const HaylenPhysics3DTrackedVehicleMotion3DOptions& value) noexcept {
            Options result;
            result.shape = Shape3DClient(value.shape);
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

    static constexpr std::string_view kName = "haylen.physics3d.TrackedVehicleMotion3D";

    TrackedVehicleMotion3DClient() = default;
    explicit TrackedVehicleMotion3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics3DTrackedVehicleMotion3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->setInput == nullptr) {
            return "the function \"setInput\"";
        }
        if (table->getEngineRPM == nullptr) {
            return "the function \"getEngineRPM\"";
        }
        if (table->getGear == nullptr) {
            return "the function \"getGear\"";
        }
        if (table->setGear == nullptr) {
            return "the function \"setGear\"";
        }
        if (table->getWheel == nullptr) {
            return "the function \"getWheel\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    void setInput(const TrackedVehicleMotion3DClient::Input& value) const {
        const HaylenPhysics3DTrackedVehicleMotion3DInput valueValue = TrackedVehicleMotion3DClient::Input::toC(value);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setInput(self, &valueValue, failure.getError());
        failure.check(code, kName, "setInput");
    }

    [[nodiscard]] float getEngineRPM() const noexcept {
        return table->getEngineRPM(self);
    }

    [[nodiscard]] std::int32_t getGear() const noexcept {
        return table->getGear(self);
    }

    void setGear(std::int32_t value) const noexcept {
        table->setGear(self, value);
    }

    [[nodiscard]] WheeledVehicleMotion3DClient::WheelState getWheel(std::uint64_t index) const noexcept {
        HaylenPhysics3DWheeledVehicleMotion3DWheelState result{};
        table->getWheel(self, index, &result);
        return WheeledVehicleMotion3DClient::WheelState::fromC(result);
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenPhysics3DTrackedVehicleMotion3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics3d
