// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `509f20edbdcdabce8a16ef74a4bd9f908eeb1033cf0ddb8a6c40be45b4038d2d`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/physics/BodyTransform3D.hpp"
#include "haylen/3d/physics/Shape3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// The client of the interface `haylen.physics3d.WheeledVehicleMotion3D`, which calls the table of its provider. The motion of a wheeled vehicle that a simulation made on its chassis.
class WheeledVehicleMotion3DClient final {
  public:
    // How a gearbox shifts.
    enum class GearboxMode : std::uint32_t {
        Automatic,
        Manual,
    };

    // What the driver of a wheeled vehicle does.
    struct Input {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_WHEELED_VEHICLE_MOTION3D_INPUT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.WheeledVehicleMotion3D.Input";

        float forward{};
        float right{};
        float brake{};
        float handBrake{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DWheeledVehicleMotion3DInput toC(const Input& value) noexcept {
            HaylenPhysics3DWheeledVehicleMotion3DInput result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.forward = value.forward;
            result.right = value.right;
            result.brake = value.brake;
            result.handBrake = value.handBrake;
            return result;
        }
        [[nodiscard]] static Input fromC(const HaylenPhysics3DWheeledVehicleMotion3DInput& value) noexcept {
            Input result;
            result.forward = value.forward;
            result.right = value.right;
            result.brake = value.brake;
            result.handBrake = value.handBrake;
            result.next = value.header.next;
            return result;
        }
    };

    // Where a wheel of a vehicle stands and what it touches.
    struct WheelState {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_WHEELED_VEHICLE_MOTION3D_WHEEL_STATE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.WheeledVehicleMotion3D.WheelState";

        BodyTransform3D transform{};
        bool contact{};
        HaylenHandle ground{};
        haylen::math::Vec3 contactPoint{};
        haylen::math::Vec3 contactNormal{};
        float suspensionLength{};
        float angularVelocity{};
        float steerAngle{};
        float longitudinalSlip{};
        float lateralSlip{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DWheeledVehicleMotion3DWheelState toC(const WheelState& value) noexcept {
            HaylenPhysics3DWheeledVehicleMotion3DWheelState result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.transform = BodyTransform3D::toC(value.transform);
            result.contact = value.contact;
            result.ground = value.ground;
            result.contactPoint = haylen::core::ContractValues::toC(value.contactPoint);
            result.contactNormal = haylen::core::ContractValues::toC(value.contactNormal);
            result.suspensionLength = value.suspensionLength;
            result.angularVelocity = value.angularVelocity;
            result.steerAngle = value.steerAngle;
            result.longitudinalSlip = value.longitudinalSlip;
            result.lateralSlip = value.lateralSlip;
            return result;
        }
        [[nodiscard]] static WheelState fromC(const HaylenPhysics3DWheeledVehicleMotion3DWheelState& value) noexcept {
            WheelState result;
            result.transform = BodyTransform3D::fromC(value.transform);
            result.contact = value.contact;
            result.ground = value.ground;
            result.contactPoint = haylen::core::ContractValues::fromC(value.contactPoint);
            result.contactNormal = haylen::core::ContractValues::fromC(value.contactNormal);
            result.suspensionLength = value.suspensionLength;
            result.angularVelocity = value.angularVelocity;
            result.steerAngle = value.steerAngle;
            result.longitudinalSlip = value.longitudinalSlip;
            result.lateralSlip = value.lateralSlip;
            result.next = value.header.next;
            return result;
        }
    };

    // The engine of a vehicle.
    struct VehicleEngine {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_WHEELED_VEHICLE_MOTION3D_VEHICLE_ENGINE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.WheeledVehicleMotion3D.VehicleEngine";

        float maxTorque{};
        float minRPM{};
        float maxRPM{};
        float inertia{};
        float angularDamping{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DWheeledVehicleMotion3DVehicleEngine toC(const VehicleEngine& value) noexcept {
            HaylenPhysics3DWheeledVehicleMotion3DVehicleEngine result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.maxTorque = value.maxTorque;
            result.minRPM = value.minRPM;
            result.maxRPM = value.maxRPM;
            result.inertia = value.inertia;
            result.angularDamping = value.angularDamping;
            return result;
        }
        [[nodiscard]] static VehicleEngine fromC(const HaylenPhysics3DWheeledVehicleMotion3DVehicleEngine& value) noexcept {
            VehicleEngine result;
            result.maxTorque = value.maxTorque;
            result.minRPM = value.minRPM;
            result.maxRPM = value.maxRPM;
            result.inertia = value.inertia;
            result.angularDamping = value.angularDamping;
            result.next = value.header.next;
            return result;
        }
    };

    // The gearbox of a vehicle.
    struct Gearbox {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_WHEELED_VEHICLE_MOTION3D_GEARBOX_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.WheeledVehicleMotion3D.Gearbox";

        WheeledVehicleMotion3DClient::GearboxMode mode{};
        std::span<const float> gearRatios{};
        std::span<const float> reverseGearRatios{};
        float switchTime{};
        float clutchReleaseTime{};
        float switchLatency{};
        float shiftUpRPM{};
        float shiftDownRPM{};
        float clutchStrength{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DWheeledVehicleMotion3DGearbox toC(const Gearbox& value) noexcept {
            HaylenPhysics3DWheeledVehicleMotion3DGearbox result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.mode = static_cast<std::uint32_t>(value.mode);
            result.gearRatios = value.gearRatios.data();
            result.gearRatiosCount = value.gearRatios.size();
            result.reverseGearRatios = value.reverseGearRatios.data();
            result.reverseGearRatiosCount = value.reverseGearRatios.size();
            result.switchTime = value.switchTime;
            result.clutchReleaseTime = value.clutchReleaseTime;
            result.switchLatency = value.switchLatency;
            result.shiftUpRPM = value.shiftUpRPM;
            result.shiftDownRPM = value.shiftDownRPM;
            result.clutchStrength = value.clutchStrength;
            return result;
        }
        [[nodiscard]] static Gearbox fromC(const HaylenPhysics3DWheeledVehicleMotion3DGearbox& value) noexcept {
            Gearbox result;
            result.mode = static_cast<WheeledVehicleMotion3DClient::GearboxMode>(value.mode);
            result.gearRatios = value.gearRatiosCount == 0 ? std::span<const float>() : std::span<const float>(value.gearRatios, value.gearRatiosCount);
            result.reverseGearRatios = value.reverseGearRatiosCount == 0 ? std::span<const float>() : std::span<const float>(value.reverseGearRatios, value.reverseGearRatiosCount);
            result.switchTime = value.switchTime;
            result.clutchReleaseTime = value.clutchReleaseTime;
            result.switchLatency = value.switchLatency;
            result.shiftUpRPM = value.shiftUpRPM;
            result.shiftDownRPM = value.shiftDownRPM;
            result.clutchStrength = value.clutchStrength;
            result.next = value.header.next;
            return result;
        }
    };

    // A wheel of a wheeled vehicle.
    struct Wheel {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_WHEELED_VEHICLE_MOTION3D_WHEEL_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.WheeledVehicleMotion3D.Wheel";

        haylen::math::Vec3 position{};
        haylen::math::Vec3 suspensionDirection{};
        haylen::math::Vec3 steeringAxis{};
        haylen::math::Vec3 up{};
        haylen::math::Vec3 forward{};
        float suspensionMinLength{};
        float suspensionMaxLength{};
        float suspensionFrequency{};
        float suspensionDamping{};
        float radius{};
        float width{};
        float maxSteerAngle{};
        float maxBrakeTorque{};
        float maxHandBrakeTorque{};
        std::span<const HaylenVec2> longitudinalFriction{};
        std::span<const HaylenVec2> lateralFriction{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DWheeledVehicleMotion3DWheel toC(const Wheel& value) noexcept {
            HaylenPhysics3DWheeledVehicleMotion3DWheel result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.suspensionDirection = haylen::core::ContractValues::toC(value.suspensionDirection);
            result.steeringAxis = haylen::core::ContractValues::toC(value.steeringAxis);
            result.up = haylen::core::ContractValues::toC(value.up);
            result.forward = haylen::core::ContractValues::toC(value.forward);
            result.suspensionMinLength = value.suspensionMinLength;
            result.suspensionMaxLength = value.suspensionMaxLength;
            result.suspensionFrequency = value.suspensionFrequency;
            result.suspensionDamping = value.suspensionDamping;
            result.radius = value.radius;
            result.width = value.width;
            result.maxSteerAngle = value.maxSteerAngle;
            result.maxBrakeTorque = value.maxBrakeTorque;
            result.maxHandBrakeTorque = value.maxHandBrakeTorque;
            result.longitudinalFriction = value.longitudinalFriction.data();
            result.longitudinalFrictionCount = value.longitudinalFriction.size();
            result.lateralFriction = value.lateralFriction.data();
            result.lateralFrictionCount = value.lateralFriction.size();
            return result;
        }
        [[nodiscard]] static Wheel fromC(const HaylenPhysics3DWheeledVehicleMotion3DWheel& value) noexcept {
            Wheel result;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.suspensionDirection = haylen::core::ContractValues::fromC(value.suspensionDirection);
            result.steeringAxis = haylen::core::ContractValues::fromC(value.steeringAxis);
            result.up = haylen::core::ContractValues::fromC(value.up);
            result.forward = haylen::core::ContractValues::fromC(value.forward);
            result.suspensionMinLength = value.suspensionMinLength;
            result.suspensionMaxLength = value.suspensionMaxLength;
            result.suspensionFrequency = value.suspensionFrequency;
            result.suspensionDamping = value.suspensionDamping;
            result.radius = value.radius;
            result.width = value.width;
            result.maxSteerAngle = value.maxSteerAngle;
            result.maxBrakeTorque = value.maxBrakeTorque;
            result.maxHandBrakeTorque = value.maxHandBrakeTorque;
            result.longitudinalFriction = value.longitudinalFrictionCount == 0 ? std::span<const HaylenVec2>() : std::span<const HaylenVec2>(value.longitudinalFriction, value.longitudinalFrictionCount);
            result.lateralFriction = value.lateralFrictionCount == 0 ? std::span<const HaylenVec2>() : std::span<const HaylenVec2>(value.lateralFriction, value.lateralFrictionCount);
            result.next = value.header.next;
            return result;
        }
    };

    // A differential of a wheeled vehicle.
    struct Differential {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_WHEELED_VEHICLE_MOTION3D_DIFFERENTIAL_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.WheeledVehicleMotion3D.Differential";

        bool hasLeftWheel{};
        std::uint32_t leftWheel{};
        bool hasRightWheel{};
        std::uint32_t rightWheel{};
        float ratio{};
        float leftRightSplit{};
        float limitedSlipRatio{};
        float engineTorqueRatio{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DWheeledVehicleMotion3DDifferential toC(const Differential& value) noexcept {
            HaylenPhysics3DWheeledVehicleMotion3DDifferential result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.hasLeftWheel = value.hasLeftWheel;
            result.leftWheel = value.leftWheel;
            result.hasRightWheel = value.hasRightWheel;
            result.rightWheel = value.rightWheel;
            result.ratio = value.ratio;
            result.leftRightSplit = value.leftRightSplit;
            result.limitedSlipRatio = value.limitedSlipRatio;
            result.engineTorqueRatio = value.engineTorqueRatio;
            return result;
        }
        [[nodiscard]] static Differential fromC(const HaylenPhysics3DWheeledVehicleMotion3DDifferential& value) noexcept {
            Differential result;
            result.hasLeftWheel = value.hasLeftWheel;
            result.leftWheel = value.leftWheel;
            result.hasRightWheel = value.hasRightWheel;
            result.rightWheel = value.rightWheel;
            result.ratio = value.ratio;
            result.leftRightSplit = value.leftRightSplit;
            result.limitedSlipRatio = value.limitedSlipRatio;
            result.engineTorqueRatio = value.engineTorqueRatio;
            result.next = value.header.next;
            return result;
        }
    };

    // A bar that keeps a wheeled vehicle from rolling.
    struct AntiRollBar {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_WHEELED_VEHICLE_MOTION3D_ANTI_ROLL_BAR_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.WheeledVehicleMotion3D.AntiRollBar";

        std::uint32_t leftWheel{};
        std::uint32_t rightWheel{};
        float stiffness{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DWheeledVehicleMotion3DAntiRollBar toC(const AntiRollBar& value) noexcept {
            HaylenPhysics3DWheeledVehicleMotion3DAntiRollBar result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.leftWheel = value.leftWheel;
            result.rightWheel = value.rightWheel;
            result.stiffness = value.stiffness;
            return result;
        }
        [[nodiscard]] static AntiRollBar fromC(const HaylenPhysics3DWheeledVehicleMotion3DAntiRollBar& value) noexcept {
            AntiRollBar result;
            result.leftWheel = value.leftWheel;
            result.rightWheel = value.rightWheel;
            result.stiffness = value.stiffness;
            result.next = value.header.next;
            return result;
        }
    };

    // How a vehicle of two wheels leans.
    struct Lean {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_WHEELED_VEHICLE_MOTION3D_LEAN_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.WheeledVehicleMotion3D.Lean";

        float maxAngle{};
        float springConstant{};
        float springDamping{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DWheeledVehicleMotion3DLean toC(const Lean& value) noexcept {
            HaylenPhysics3DWheeledVehicleMotion3DLean result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.maxAngle = value.maxAngle;
            result.springConstant = value.springConstant;
            result.springDamping = value.springDamping;
            return result;
        }
        [[nodiscard]] static Lean fromC(const HaylenPhysics3DWheeledVehicleMotion3DLean& value) noexcept {
            Lean result;
            result.maxAngle = value.maxAngle;
            result.springConstant = value.springConstant;
            result.springDamping = value.springDamping;
            result.next = value.header.next;
            return result;
        }
    };

    // A new wheeled vehicle on its chassis.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_WHEELED_VEHICLE_MOTION3D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.WheeledVehicleMotion3D.Options";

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

        [[nodiscard]] static HaylenPhysics3DWheeledVehicleMotion3DOptions toC(const Options& value) noexcept {
            HaylenPhysics3DWheeledVehicleMotion3DOptions result{};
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
        [[nodiscard]] static Options fromC(const HaylenPhysics3DWheeledVehicleMotion3DOptions& value) noexcept {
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

    static constexpr std::string_view kName = "haylen.physics3d.WheeledVehicleMotion3D";

    WheeledVehicleMotion3DClient() = default;
    explicit WheeledVehicleMotion3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics3DWheeledVehicleMotion3DTable*>(object.table)), self(object.self) {}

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

    void setInput(const WheeledVehicleMotion3DClient::Input& value) const {
        const HaylenPhysics3DWheeledVehicleMotion3DInput valueValue = WheeledVehicleMotion3DClient::Input::toC(value);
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
    const HaylenPhysics3DWheeledVehicleMotion3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics3d

namespace haylen::core {

template <> struct EnumNames<haylen::physics3d::WheeledVehicleMotion3DClient::GearboxMode> : EnumTable<haylen::physics3d::WheeledVehicleMotion3DClient::GearboxMode> {
    static constexpr std::array<Entry, 2> kNames{{{"automatic", Value::Automatic}, {"manual", Value::Manual}}};
};

} // namespace haylen::core
