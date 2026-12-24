// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `17724bd67a219bb74eceba3458c511d9ed3f00a9728e2e9d69d7cffa9dfb145e`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/3d/physics/BodyTransform3D.hpp"
#include "haylen/3d/physics/CharacterMotion3DClient.hpp"
#include "haylen/3d/physics/ContactFilter3DClient.hpp"
#include "haylen/3d/physics/RigidCharacterMotion3DClient.hpp"
#include "haylen/3d/physics/Shape3DClient.hpp"
#include "haylen/3d/physics/ShapeChild3D.hpp"
#include "haylen/3d/physics/Simulation3DClient.hpp"
#include "haylen/3d/physics/TrackedVehicleMotion3DClient.hpp"
#include "haylen/3d/physics/WheeledVehicleMotion3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// The base of an implementation of `haylen.physics3d.Simulation3D`, whose object fills the table of the contract with the functions of the class.
class Simulation3DProvider {
  public:
    virtual ~Simulation3DProvider() = default;

    Simulation3DProvider(const Simulation3DProvider&) = delete;
    Simulation3DProvider& operator=(const Simulation3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Simulation3DClient getClient() noexcept {
        return Simulation3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Simulation3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Simulation3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual Simulation3DClient::StepReport step(float deltaSeconds) noexcept = 0;
    virtual void readEvents(HaylenSink events) noexcept = 0;
    virtual void setContactFilter(ContactFilter3DClient filter) noexcept = 0;
    virtual void configure(const Simulation3DClient::Settings& options) = 0;
    [[nodiscard]] virtual Simulation3DClient::Stats getStats() noexcept = 0;
    virtual void drawDebug(haylen::debug::DebugDrawClient target) noexcept = 0;
    virtual void shiftOrigin(haylen::math::Vec3 offset) noexcept = 0;
    [[nodiscard]] virtual std::uint64_t computeStateHash() noexcept = 0;
    virtual void saveState(HaylenSink bytes) noexcept = 0;
    [[nodiscard]] virtual bool restoreState(std::span<const std::byte> state) noexcept = 0;
    [[nodiscard]] virtual std::uint64_t computeLayoutHash() noexcept = 0;
    [[nodiscard]] virtual HaylenHandle addBody(const Simulation3DClient::BodyOptions& options) = 0;
    virtual void destroyBody(HaylenHandle body) noexcept = 0;
    [[nodiscard]] virtual bool isBodyValid(HaylenHandle body) noexcept = 0;
    [[nodiscard]] virtual Simulation3DClient::BodyOwner getBodyOwner(HaylenHandle body) noexcept = 0;
    virtual void setBodyOwner(HaylenHandle body, Simulation3DClient::BodyOwner value) noexcept = 0;
    [[nodiscard]] virtual std::uint64_t getBodySlot(HaylenHandle body) noexcept = 0;
    [[nodiscard]] virtual Simulation3DClient::BodyType getBodyType(HaylenHandle body) noexcept = 0;
    virtual void setBodyType(HaylenHandle body, Simulation3DClient::BodyType value) noexcept = 0;
    [[nodiscard]] virtual Simulation3DClient::MotionQuality getMotionQuality(HaylenHandle body) noexcept = 0;
    virtual void setMotionQuality(HaylenHandle body, Simulation3DClient::MotionQuality value) noexcept = 0;
    [[nodiscard]] virtual Simulation3DClient::MotionLocks getMotionLocks(HaylenHandle body) noexcept = 0;
    virtual void setMotionLocks(HaylenHandle body, const Simulation3DClient::MotionLocks& value) = 0;
    [[nodiscard]] virtual BodyTransform3D getBodyTransform(HaylenHandle body) noexcept = 0;
    virtual void setBodyTransform(HaylenHandle body, const BodyTransform3D& value) = 0;
    virtual void moveBody(HaylenHandle body, const BodyTransform3D& target, float seconds) = 0;
    virtual void readBodyTransforms(std::span<const HaylenHandle> bodies, varn_dataview* values) noexcept = 0;
    virtual void writeBodyTransforms(std::span<const HaylenHandle> bodies, varn_dataview* values) noexcept = 0;
    [[nodiscard]] virtual haylen::math::Vec3 getBodyVector(HaylenHandle body, Simulation3DClient::BodyVector which) noexcept = 0;
    virtual void setBodyVector(HaylenHandle body, Simulation3DClient::BodyVector which, haylen::math::Vec3 value) noexcept = 0;
    [[nodiscard]] virtual float getBodyValue(HaylenHandle body, Simulation3DClient::BodyValue which) noexcept = 0;
    virtual void setBodyValue(HaylenHandle body, Simulation3DClient::BodyValue which, float value) noexcept = 0;
    [[nodiscard]] virtual bool hasBodyFlag(HaylenHandle body, Simulation3DClient::BodyFlag which) noexcept = 0;
    virtual void enableBodyFlag(HaylenHandle body, Simulation3DClient::BodyFlag which) noexcept = 0;
    virtual void disableBodyFlag(HaylenHandle body, Simulation3DClient::BodyFlag which) noexcept = 0;
    [[nodiscard]] virtual Simulation3DClient::CombineRule getCombineRule(HaylenHandle body, Simulation3DClient::BodyMaterial which) noexcept = 0;
    virtual void setCombineRule(HaylenHandle body, Simulation3DClient::BodyMaterial which, Simulation3DClient::CombineRule value) noexcept = 0;
    virtual void resetMass(HaylenHandle body) noexcept = 0;
    [[nodiscard]] virtual haylen::math::Vec3 getVelocityAt(HaylenHandle body, haylen::math::Vec3 point) noexcept = 0;
    [[nodiscard]] virtual haylen::math::Mat3 getBodyInverseInertia(HaylenHandle body) noexcept = 0;
    virtual void pushBody(HaylenHandle body, const Simulation3DClient::Push& push) = 0;
    [[nodiscard]] virtual haylen::math::Box3D getBodyBounds(HaylenHandle body) noexcept = 0;
    [[nodiscard]] virtual bool applyBuoyancy(HaylenHandle body, const Simulation3DClient::Water& water) = 0;
    [[nodiscard]] virtual Simulation3DClient::Forces takeBodyForces(HaylenHandle body) noexcept = 0;
    virtual void addIgnoredPair(HaylenHandle first, HaylenHandle second) noexcept = 0;
    virtual void removeIgnoredPair(HaylenHandle first, HaylenHandle second) noexcept = 0;
    virtual void readJointRows(HaylenHandle body, HaylenSink rows) noexcept = 0;
    virtual void markJointSolved(HaylenHandle joint, const Simulation3DClient::Forces& load) = 0;
    [[nodiscard]] virtual Simulation3DClient::Events getBodyEvents(HaylenHandle body) noexcept = 0;
    virtual void setBodyEvents(HaylenHandle body, const Simulation3DClient::Events& value) = 0;
    [[nodiscard]] virtual Simulation3DClient::Filter getBodyFilter(HaylenHandle body) noexcept = 0;
    virtual void setBodyFilter(HaylenHandle body, const Simulation3DClient::Filter& value) = 0;
    [[nodiscard]] virtual Shape3DClient getBodyShape(HaylenHandle body) = 0;
    virtual void setBodyShape(HaylenHandle body, Shape3DClient shape, const Simulation3DClient::ShapeChange& change) = 0;
    [[nodiscard]] virtual std::uint64_t getChildCount(HaylenHandle body) noexcept = 0;
    [[nodiscard]] virtual std::uint64_t addChild(HaylenHandle body, const ShapeChild3D& child) = 0;
    virtual void removeChild(HaylenHandle body, std::uint64_t index) noexcept = 0;
    virtual void setChildTransform(HaylenHandle body, std::uint64_t index, const BodyTransform3D& transform) = 0;
    [[nodiscard]] virtual HaylenHandle addJoint(const Simulation3DClient::JointOptions& options) = 0;
    virtual void destroyJoint(HaylenHandle joint) noexcept = 0;
    [[nodiscard]] virtual bool isJointValid(HaylenHandle joint) noexcept = 0;
    [[nodiscard]] virtual Simulation3DClient::JointType getJointType(HaylenHandle joint) noexcept = 0;
    [[nodiscard]] virtual Simulation3DClient::JointBodies getJointBodies(HaylenHandle joint) noexcept = 0;
    [[nodiscard]] virtual bool isJointEnabled(HaylenHandle joint) noexcept = 0;
    virtual void enableJoint(HaylenHandle joint) noexcept = 0;
    virtual void disableJoint(HaylenHandle joint) noexcept = 0;
    [[nodiscard]] virtual std::int32_t getJointPriority(HaylenHandle joint) noexcept = 0;
    virtual void setJointPriority(HaylenHandle joint, std::int32_t value) noexcept = 0;
    [[nodiscard]] virtual Simulation3DClient::Load getJointLoad(HaylenHandle joint) noexcept = 0;
    [[nodiscard]] virtual float getJointValue(HaylenHandle joint, Simulation3DClient::JointValue which) noexcept = 0;
    virtual void setJointValue(HaylenHandle joint, Simulation3DClient::JointValue which, float value) noexcept = 0;
    virtual void setJointLimits(HaylenHandle joint, float lower, float upper) noexcept = 0;
    [[nodiscard]] virtual Simulation3DClient::Spring getLimitSpring(HaylenHandle joint) noexcept = 0;
    virtual void setLimitSpring(HaylenHandle joint, const Simulation3DClient::Spring& value) = 0;
    [[nodiscard]] virtual Simulation3DClient::Motor getJointMotor(HaylenHandle joint, Simulation3DClient::MotorSlot slot) noexcept = 0;
    virtual void setJointMotor(HaylenHandle joint, Simulation3DClient::MotorSlot slot, const Simulation3DClient::Motor& value) = 0;
    [[nodiscard]] virtual haylen::math::Quat getTargetRotation(HaylenHandle joint) noexcept = 0;
    virtual void setTargetRotation(HaylenHandle joint, haylen::math::Quat value) noexcept = 0;
    [[nodiscard]] virtual haylen::math::Vec3 getTargetAngularVelocity(HaylenHandle joint) noexcept = 0;
    virtual void setTargetAngularVelocity(HaylenHandle joint, haylen::math::Vec3 value) noexcept = 0;
    [[nodiscard]] virtual Simulation3DClient::AxisSettings getJointAxis(HaylenHandle joint, Simulation3DClient::JointAxis axis) noexcept = 0;
    virtual void setJointAxis(HaylenHandle joint, Simulation3DClient::JointAxis axis, const Simulation3DClient::AxisSettings& value) = 0;
    [[nodiscard]] virtual CharacterMotion3DClient createCharacter(const CharacterMotion3DClient::Options& options) = 0;
    [[nodiscard]] virtual RigidCharacterMotion3DClient createRigidCharacter(const RigidCharacterMotion3DClient::Options& options) = 0;
    [[nodiscard]] virtual WheeledVehicleMotion3DClient createWheeledVehicle(HaylenHandle chassis, const WheeledVehicleMotion3DClient::Options& options) = 0;
    [[nodiscard]] virtual TrackedVehicleMotion3DClient createTrackedVehicle(HaylenHandle chassis, const TrackedVehicleMotion3DClient::Options& options) = 0;
    [[nodiscard]] virtual HaylenHandle addSoftBody(const Simulation3DClient::SoftBodyOptions& options) = 0;
    virtual void destroySoftBody(HaylenHandle softBody) noexcept = 0;
    [[nodiscard]] virtual bool isSoftBodyValid(HaylenHandle softBody) noexcept = 0;
    [[nodiscard]] virtual haylen::math::Box3D getSoftBodyBounds(HaylenHandle softBody) noexcept = 0;
    [[nodiscard]] virtual bool isSoftBodyAwake(HaylenHandle softBody) noexcept = 0;
    virtual void wakeSoftBody(HaylenHandle softBody) noexcept = 0;
    virtual void sleepSoftBody(HaylenHandle softBody) noexcept = 0;
    [[nodiscard]] virtual std::int32_t getSoftBodyIterations(HaylenHandle softBody) noexcept = 0;
    virtual void setSoftBodyIterations(HaylenHandle softBody, std::int32_t value) noexcept = 0;
    [[nodiscard]] virtual float getSoftBodyValue(HaylenHandle softBody, Simulation3DClient::SoftBodyValue which) noexcept = 0;
    virtual void setSoftBodyValue(HaylenHandle softBody, Simulation3DClient::SoftBodyValue which, float value) noexcept = 0;
    [[nodiscard]] virtual Simulation3DClient::Filter getSoftBodyFilter(HaylenHandle softBody) noexcept = 0;
    virtual void setSoftBodyFilter(HaylenHandle softBody, const Simulation3DClient::Filter& value) = 0;
    virtual void readSoftBodyVertices(HaylenHandle softBody, Simulation3DClient::VertexData which, varn_dataview* values) noexcept = 0;
    virtual void writeSoftBodyVelocities(HaylenHandle softBody, varn_dataview* values) noexcept = 0;
    [[nodiscard]] virtual bool isSoftBodyVertexPinned(HaylenHandle softBody, std::uint32_t vertex) noexcept = 0;
    virtual void pinSoftBodyVertex(HaylenHandle softBody, std::uint32_t vertex) noexcept = 0;
    virtual void unpinSoftBodyVertex(HaylenHandle softBody, std::uint32_t vertex) noexcept = 0;
    virtual void moveSoftBodyVertex(HaylenHandle softBody, std::uint32_t vertex, haylen::math::Vec3 target, float seconds) noexcept = 0;
    virtual void blowSoftBody(HaylenHandle softBody, const Simulation3DClient::Air& air) = 0;
    virtual void skinSoftBody(HaylenHandle softBody, const Simulation3DClient::Skin& skin) = 0;
    virtual void collectSoftBodies(haylen::math::Box3D box, std::uint32_t mask, HaylenSink softBodies) noexcept = 0;
    virtual void collectActiveBodies(HaylenSink bodies) noexcept = 0;
    virtual void collectBodies(HaylenSink bodies) noexcept = 0;
    virtual void collectJoints(HaylenSink joints) noexcept = 0;
    [[nodiscard]] virtual haylen::math::Box3D getBounds() noexcept = 0;
    [[nodiscard]] virtual Simulation3DClient::Hit castRay(const Simulation3DClient::Ray& ray, Simulation3DClient::Collect collect, const Simulation3DClient::QueryFilter& filter) = 0;
    virtual void castRayAll(const Simulation3DClient::Ray& ray, const Simulation3DClient::QueryFilter& filter, HaylenSink hits) = 0;
    [[nodiscard]] virtual Simulation3DClient::Hit castShape(const Simulation3DClient::ShapeCast& cast, Simulation3DClient::Collect collect, const Simulation3DClient::QueryFilter& filter) = 0;
    virtual void castShapeAll(const Simulation3DClient::ShapeCast& cast, const Simulation3DClient::QueryFilter& filter, HaylenSink hits) = 0;
    virtual void collideShape(const Simulation3DClient::PlacedShape& placed, const Simulation3DClient::QueryFilter& filter, HaylenSink hits) = 0;
    virtual void collideContacts(const Simulation3DClient::PlacedShape& placed, const Simulation3DClient::QueryFilter& filter, HaylenSink hits) = 0;
    virtual void collidePoint(haylen::math::Vec3 point, const Simulation3DClient::QueryFilter& filter, HaylenSink bodies) = 0;
    virtual void collideSphere(const Simulation3DClient::Sphere& sphere, const Simulation3DClient::QueryFilter& filter, HaylenSink bodies) = 0;
    virtual void overlapBounds(haylen::math::Box3D box, const Simulation3DClient::QueryFilter& filter, HaylenSink bodies) = 0;
    virtual void release() noexcept = 0;

  protected:
    Simulation3DProvider() = default;

  private:
    static void stepEntry(void* self, float deltaSeconds, HaylenPhysics3DSimulation3DStepReport* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = Simulation3DClient::StepReport::toC(static_cast<Simulation3DProvider*>(self)->step(deltaSeconds)); });
    }

    static void readEventsEntry(void* self, HaylenSink events) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->readEvents(events); });
    }

    static void setContactFilterEntry(void* self, HaylenObject filter) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->setContactFilter(ContactFilter3DClient(filter)); });
    }

    static HaylenResult configureEntry(void* self, const HaylenPhysics3DSimulation3DSettings* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "configure", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS3D_SIMULATION3D_SETTINGS_TYPE, "haylen.physics3d.Simulation3D.Settings"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "configure");
            static_cast<Simulation3DProvider*>(self)->configure(Simulation3DClient::Settings::fromC(*options));
        });
        // clang-format on
    }

    static void getStatsEntry(void* self, HaylenPhysics3DSimulation3DStats* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = Simulation3DClient::Stats::toC(static_cast<Simulation3DProvider*>(self)->getStats()); });
    }

    static void drawDebugEntry(void* self, HaylenObject target) noexcept {
        // clang-format off
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Simulation3DClient::kName, "drawDebug", {}}, [&]() noexcept -> void {
            if (!haylen::core::ContractArguments::admit(target, Simulation3DClient::kName, "drawDebug", "target")) {
                return;
            }
            static_cast<Simulation3DProvider*>(self)->drawDebug(haylen::debug::DebugDrawClient(target));
        });
        // clang-format on
    }

    static void shiftOriginEntry(void* self, HaylenVec3 offset) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->shiftOrigin(haylen::core::ContractValues::fromC(offset)); });
    }

    static uint64_t computeStateHashEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation3DProvider*>(self)->computeStateHash(); });
    }

    static void saveStateEntry(void* self, HaylenSink bytes) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->saveState(bytes); });
    }

    static bool restoreStateEntry(void* self, HaylenBytes state) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation3DProvider*>(self)->restoreState(haylen::core::ContractValues::fromC(state)); });
    }

    static uint64_t computeLayoutHashEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation3DProvider*>(self)->computeLayoutHash(); });
    }

    static HaylenResult addBodyEntry(void* self, const HaylenPhysics3DSimulation3DBodyOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "addBody", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS3D_SIMULATION3D_BODY_OPTIONS_TYPE, "haylen.physics3d.Simulation3D.BodyOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "addBody");
            haylen::core::ContractArguments::require(options->shape, Simulation3DClient::kName, "addBody", "options.shape");
            *result = static_cast<Simulation3DProvider*>(self)->addBody(Simulation3DClient::BodyOptions::fromC(*options));
        });
        // clang-format on
    }

    static void destroyBodyEntry(void* self, HaylenHandle body) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->destroyBody(body); });
    }

    static bool isBodyValidEntry(void* self, HaylenHandle body) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation3DProvider*>(self)->isBodyValid(body); });
    }

    static uint32_t getBodyOwnerEntry(void* self, HaylenHandle body) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<std::uint32_t>(static_cast<Simulation3DProvider*>(self)->getBodyOwner(body)); });
    }

    static void setBodyOwnerEntry(void* self, HaylenHandle body, uint32_t value) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->setBodyOwner(body, static_cast<Simulation3DClient::BodyOwner>(value)); });
    }

    static uint64_t getBodySlotEntry(void* self, HaylenHandle body) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation3DProvider*>(self)->getBodySlot(body); });
    }

    static uint32_t getBodyTypeEntry(void* self, HaylenHandle body) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<std::uint32_t>(static_cast<Simulation3DProvider*>(self)->getBodyType(body)); });
    }

    static void setBodyTypeEntry(void* self, HaylenHandle body, uint32_t value) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->setBodyType(body, static_cast<Simulation3DClient::BodyType>(value)); });
    }

    static uint32_t getMotionQualityEntry(void* self, HaylenHandle body) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<std::uint32_t>(static_cast<Simulation3DProvider*>(self)->getMotionQuality(body)); });
    }

    static void setMotionQualityEntry(void* self, HaylenHandle body, uint32_t value) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->setMotionQuality(body, static_cast<Simulation3DClient::MotionQuality>(value)); });
    }

    static void getMotionLocksEntry(void* self, HaylenHandle body, HaylenPhysics3DSimulation3DMotionLocks* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = Simulation3DClient::MotionLocks::toC(static_cast<Simulation3DProvider*>(self)->getMotionLocks(body)); });
    }

    static HaylenResult setMotionLocksEntry(void* self, HaylenHandle body, const HaylenPhysics3DSimulation3DMotionLocks* value, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "setMotionLocks", {{value == nullptr ? nullptr : &value->header, HAYLEN_PHYSICS3D_SIMULATION3D_MOTION_LOCKS_TYPE, "haylen.physics3d.Simulation3D.MotionLocks"}}}, [&] {
            haylen::core::ContractChain::requireKnown(value->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "setMotionLocks");
            static_cast<Simulation3DProvider*>(self)->setMotionLocks(body, Simulation3DClient::MotionLocks::fromC(*value));
        });
        // clang-format on
    }

    static void getBodyTransformEntry(void* self, HaylenHandle body, HaylenPhysics3DBodyTransform3D* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = BodyTransform3D::toC(static_cast<Simulation3DProvider*>(self)->getBodyTransform(body)); });
    }

    static HaylenResult setBodyTransformEntry(void* self, HaylenHandle body, const HaylenPhysics3DBodyTransform3D* value, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "setBodyTransform", {{value == nullptr ? nullptr : &value->header, HAYLEN_PHYSICS3D_BODY_TRANSFORM3D_TYPE, "haylen.physics3d.BodyTransform3D"}}}, [&] {
            haylen::core::ContractChain::requireKnown(value->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "setBodyTransform");
            static_cast<Simulation3DProvider*>(self)->setBodyTransform(body, BodyTransform3D::fromC(*value));
        });
        // clang-format on
    }

    static HaylenResult moveBodyEntry(void* self, HaylenHandle body, const HaylenPhysics3DBodyTransform3D* target, float seconds, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "moveBody", {{target == nullptr ? nullptr : &target->header, HAYLEN_PHYSICS3D_BODY_TRANSFORM3D_TYPE, "haylen.physics3d.BodyTransform3D"}}}, [&] {
            haylen::core::ContractChain::requireKnown(target->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "moveBody");
            static_cast<Simulation3DProvider*>(self)->moveBody(body, BodyTransform3D::fromC(*target), seconds);
        });
        // clang-format on
    }

    static void readBodyTransformsEntry(void* self, const HaylenHandle* bodies, size_t bodiesCount, varn_dataview* values) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->readBodyTransforms(bodiesCount == 0 ? std::span<const HaylenHandle>() : std::span<const HaylenHandle>(bodies, bodiesCount), values); });
    }

    static void writeBodyTransformsEntry(void* self, const HaylenHandle* bodies, size_t bodiesCount, varn_dataview* values) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->writeBodyTransforms(bodiesCount == 0 ? std::span<const HaylenHandle>() : std::span<const HaylenHandle>(bodies, bodiesCount), values); });
    }

    static HaylenVec3 getBodyVectorEntry(void* self, HaylenHandle body, uint32_t which) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return haylen::core::ContractValues::toC(static_cast<Simulation3DProvider*>(self)->getBodyVector(body, static_cast<Simulation3DClient::BodyVector>(which))); });
    }

    static void setBodyVectorEntry(void* self, HaylenHandle body, uint32_t which, HaylenVec3 value) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->setBodyVector(body, static_cast<Simulation3DClient::BodyVector>(which), haylen::core::ContractValues::fromC(value)); });
    }

    static float getBodyValueEntry(void* self, HaylenHandle body, uint32_t which) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation3DProvider*>(self)->getBodyValue(body, static_cast<Simulation3DClient::BodyValue>(which)); });
    }

    static void setBodyValueEntry(void* self, HaylenHandle body, uint32_t which, float value) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->setBodyValue(body, static_cast<Simulation3DClient::BodyValue>(which), value); });
    }

    static bool hasBodyFlagEntry(void* self, HaylenHandle body, uint32_t which) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation3DProvider*>(self)->hasBodyFlag(body, static_cast<Simulation3DClient::BodyFlag>(which)); });
    }

    static void enableBodyFlagEntry(void* self, HaylenHandle body, uint32_t which) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->enableBodyFlag(body, static_cast<Simulation3DClient::BodyFlag>(which)); });
    }

    static void disableBodyFlagEntry(void* self, HaylenHandle body, uint32_t which) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->disableBodyFlag(body, static_cast<Simulation3DClient::BodyFlag>(which)); });
    }

    static uint32_t getCombineRuleEntry(void* self, HaylenHandle body, uint32_t which) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<std::uint32_t>(static_cast<Simulation3DProvider*>(self)->getCombineRule(body, static_cast<Simulation3DClient::BodyMaterial>(which))); });
    }

    static void setCombineRuleEntry(void* self, HaylenHandle body, uint32_t which, uint32_t value) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->setCombineRule(body, static_cast<Simulation3DClient::BodyMaterial>(which), static_cast<Simulation3DClient::CombineRule>(value)); });
    }

    static void resetMassEntry(void* self, HaylenHandle body) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->resetMass(body); });
    }

    static HaylenVec3 getVelocityAtEntry(void* self, HaylenHandle body, HaylenVec3 point) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return haylen::core::ContractValues::toC(static_cast<Simulation3DProvider*>(self)->getVelocityAt(body, haylen::core::ContractValues::fromC(point))); });
    }

    static HaylenMat3 getBodyInverseInertiaEntry(void* self, HaylenHandle body) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return haylen::core::ContractValues::toC(static_cast<Simulation3DProvider*>(self)->getBodyInverseInertia(body)); });
    }

    static HaylenResult pushBodyEntry(void* self, HaylenHandle body, const HaylenPhysics3DSimulation3DPush* push, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "pushBody", {{push == nullptr ? nullptr : &push->header, HAYLEN_PHYSICS3D_SIMULATION3D_PUSH_TYPE, "haylen.physics3d.Simulation3D.Push"}}}, [&] {
            haylen::core::ContractChain::requireKnown(push->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "pushBody");
            static_cast<Simulation3DProvider*>(self)->pushBody(body, Simulation3DClient::Push::fromC(*push));
        });
        // clang-format on
    }

    static HaylenBox3D getBodyBoundsEntry(void* self, HaylenHandle body) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return haylen::core::ContractValues::toC(static_cast<Simulation3DProvider*>(self)->getBodyBounds(body)); });
    }

    static HaylenResult applyBuoyancyEntry(void* self, HaylenHandle body, const HaylenPhysics3DSimulation3DWater* water, bool* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "applyBuoyancy", {{water == nullptr ? nullptr : &water->header, HAYLEN_PHYSICS3D_SIMULATION3D_WATER_TYPE, "haylen.physics3d.Simulation3D.Water"}}}, [&] {
            haylen::core::ContractChain::requireKnown(water->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "applyBuoyancy");
            *result = static_cast<Simulation3DProvider*>(self)->applyBuoyancy(body, Simulation3DClient::Water::fromC(*water));
        });
        // clang-format on
    }

    static void takeBodyForcesEntry(void* self, HaylenHandle body, HaylenPhysics3DSimulation3DForces* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = Simulation3DClient::Forces::toC(static_cast<Simulation3DProvider*>(self)->takeBodyForces(body)); });
    }

    static void addIgnoredPairEntry(void* self, HaylenHandle first, HaylenHandle second) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->addIgnoredPair(first, second); });
    }

    static void removeIgnoredPairEntry(void* self, HaylenHandle first, HaylenHandle second) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->removeIgnoredPair(first, second); });
    }

    static void readJointRowsEntry(void* self, HaylenHandle body, HaylenSink rows) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->readJointRows(body, rows); });
    }

    static HaylenResult markJointSolvedEntry(void* self, HaylenHandle joint, const HaylenPhysics3DSimulation3DForces* load, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "markJointSolved", {{load == nullptr ? nullptr : &load->header, HAYLEN_PHYSICS3D_SIMULATION3D_FORCES_TYPE, "haylen.physics3d.Simulation3D.Forces"}}}, [&] {
            haylen::core::ContractChain::requireKnown(load->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "markJointSolved");
            static_cast<Simulation3DProvider*>(self)->markJointSolved(joint, Simulation3DClient::Forces::fromC(*load));
        });
        // clang-format on
    }

    static void getBodyEventsEntry(void* self, HaylenHandle body, HaylenPhysics3DSimulation3DEvents* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = Simulation3DClient::Events::toC(static_cast<Simulation3DProvider*>(self)->getBodyEvents(body)); });
    }

    static HaylenResult setBodyEventsEntry(void* self, HaylenHandle body, const HaylenPhysics3DSimulation3DEvents* value, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "setBodyEvents", {{value == nullptr ? nullptr : &value->header, HAYLEN_PHYSICS3D_SIMULATION3D_EVENTS_TYPE, "haylen.physics3d.Simulation3D.Events"}}}, [&] {
            haylen::core::ContractChain::requireKnown(value->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "setBodyEvents");
            static_cast<Simulation3DProvider*>(self)->setBodyEvents(body, Simulation3DClient::Events::fromC(*value));
        });
        // clang-format on
    }

    static void getBodyFilterEntry(void* self, HaylenHandle body, HaylenPhysics3DSimulation3DFilter* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = Simulation3DClient::Filter::toC(static_cast<Simulation3DProvider*>(self)->getBodyFilter(body)); });
    }

    static HaylenResult setBodyFilterEntry(void* self, HaylenHandle body, const HaylenPhysics3DSimulation3DFilter* value, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "setBodyFilter", {{value == nullptr ? nullptr : &value->header, HAYLEN_PHYSICS3D_SIMULATION3D_FILTER_TYPE, "haylen.physics3d.Simulation3D.Filter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(value->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "setBodyFilter");
            static_cast<Simulation3DProvider*>(self)->setBodyFilter(body, Simulation3DClient::Filter::fromC(*value));
        });
        // clang-format on
    }

    static HaylenResult getBodyShapeEntry(void* self, HaylenHandle body, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<Simulation3DProvider*>(self)->getBodyShape(body).getObject(); });
    }

    static HaylenResult setBodyShapeEntry(void* self, HaylenHandle body, HaylenObject shape, const HaylenPhysics3DSimulation3DShapeChange* change, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "setBodyShape", {{change == nullptr ? nullptr : &change->header, HAYLEN_PHYSICS3D_SIMULATION3D_SHAPE_CHANGE_TYPE, "haylen.physics3d.Simulation3D.ShapeChange"}}}, [&] {
            haylen::core::ContractChain::requireKnown(change->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "setBodyShape");
            haylen::core::ContractArguments::require(shape, Simulation3DClient::kName, "setBodyShape", "shape");
            static_cast<Simulation3DProvider*>(self)->setBodyShape(body, Shape3DClient(shape), Simulation3DClient::ShapeChange::fromC(*change));
        });
        // clang-format on
    }

    static uint64_t getChildCountEntry(void* self, HaylenHandle body) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation3DProvider*>(self)->getChildCount(body); });
    }

    static HaylenResult addChildEntry(void* self, HaylenHandle body, const HaylenPhysics3DShapeChild3D* child, uint64_t* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "addChild", {{child == nullptr ? nullptr : &child->header, HAYLEN_PHYSICS3D_SHAPE_CHILD3D_TYPE, "haylen.physics3d.ShapeChild3D"}}}, [&] {
            haylen::core::ContractChain::requireKnown(child->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "addChild");
            haylen::core::ContractArguments::require(child->shape, Simulation3DClient::kName, "addChild", "child.shape");
            *result = static_cast<Simulation3DProvider*>(self)->addChild(body, ShapeChild3D::fromC(*child));
        });
        // clang-format on
    }

    static void removeChildEntry(void* self, HaylenHandle body, uint64_t index) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->removeChild(body, index); });
    }

    static HaylenResult setChildTransformEntry(void* self, HaylenHandle body, uint64_t index, const HaylenPhysics3DBodyTransform3D* transform, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "setChildTransform", {{transform == nullptr ? nullptr : &transform->header, HAYLEN_PHYSICS3D_BODY_TRANSFORM3D_TYPE, "haylen.physics3d.BodyTransform3D"}}}, [&] {
            haylen::core::ContractChain::requireKnown(transform->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "setChildTransform");
            static_cast<Simulation3DProvider*>(self)->setChildTransform(body, index, BodyTransform3D::fromC(*transform));
        });
        // clang-format on
    }

    static HaylenResult addJointEntry(void* self, const HaylenPhysics3DSimulation3DJointOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "addJoint", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS3D_SIMULATION3D_JOINT_OPTIONS_TYPE, "haylen.physics3d.Simulation3D.JointOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "addJoint");
            *result = static_cast<Simulation3DProvider*>(self)->addJoint(Simulation3DClient::JointOptions::fromC(*options));
        });
        // clang-format on
    }

    static void destroyJointEntry(void* self, HaylenHandle joint) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->destroyJoint(joint); });
    }

    static bool isJointValidEntry(void* self, HaylenHandle joint) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation3DProvider*>(self)->isJointValid(joint); });
    }

    static uint32_t getJointTypeEntry(void* self, HaylenHandle joint) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<std::uint32_t>(static_cast<Simulation3DProvider*>(self)->getJointType(joint)); });
    }

    static void getJointBodiesEntry(void* self, HaylenHandle joint, HaylenPhysics3DSimulation3DJointBodies* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = Simulation3DClient::JointBodies::toC(static_cast<Simulation3DProvider*>(self)->getJointBodies(joint)); });
    }

    static bool isJointEnabledEntry(void* self, HaylenHandle joint) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation3DProvider*>(self)->isJointEnabled(joint); });
    }

    static void enableJointEntry(void* self, HaylenHandle joint) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->enableJoint(joint); });
    }

    static void disableJointEntry(void* self, HaylenHandle joint) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->disableJoint(joint); });
    }

    static int32_t getJointPriorityEntry(void* self, HaylenHandle joint) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation3DProvider*>(self)->getJointPriority(joint); });
    }

    static void setJointPriorityEntry(void* self, HaylenHandle joint, int32_t value) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->setJointPriority(joint, value); });
    }

    static void getJointLoadEntry(void* self, HaylenHandle joint, HaylenPhysics3DSimulation3DLoad* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = Simulation3DClient::Load::toC(static_cast<Simulation3DProvider*>(self)->getJointLoad(joint)); });
    }

    static float getJointValueEntry(void* self, HaylenHandle joint, uint32_t which) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation3DProvider*>(self)->getJointValue(joint, static_cast<Simulation3DClient::JointValue>(which)); });
    }

    static void setJointValueEntry(void* self, HaylenHandle joint, uint32_t which, float value) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->setJointValue(joint, static_cast<Simulation3DClient::JointValue>(which), value); });
    }

    static void setJointLimitsEntry(void* self, HaylenHandle joint, float lower, float upper) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->setJointLimits(joint, lower, upper); });
    }

    static void getLimitSpringEntry(void* self, HaylenHandle joint, HaylenPhysics3DSimulation3DSpring* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = Simulation3DClient::Spring::toC(static_cast<Simulation3DProvider*>(self)->getLimitSpring(joint)); });
    }

    static HaylenResult setLimitSpringEntry(void* self, HaylenHandle joint, const HaylenPhysics3DSimulation3DSpring* value, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "setLimitSpring", {{value == nullptr ? nullptr : &value->header, HAYLEN_PHYSICS3D_SIMULATION3D_SPRING_TYPE, "haylen.physics3d.Simulation3D.Spring"}}}, [&] {
            haylen::core::ContractChain::requireKnown(value->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "setLimitSpring");
            static_cast<Simulation3DProvider*>(self)->setLimitSpring(joint, Simulation3DClient::Spring::fromC(*value));
        });
        // clang-format on
    }

    static void getJointMotorEntry(void* self, HaylenHandle joint, uint32_t slot, HaylenPhysics3DSimulation3DMotor* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = Simulation3DClient::Motor::toC(static_cast<Simulation3DProvider*>(self)->getJointMotor(joint, static_cast<Simulation3DClient::MotorSlot>(slot))); });
    }

    static HaylenResult setJointMotorEntry(void* self, HaylenHandle joint, uint32_t slot, const HaylenPhysics3DSimulation3DMotor* value, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "setJointMotor", {{value == nullptr ? nullptr : &value->header, HAYLEN_PHYSICS3D_SIMULATION3D_MOTOR_TYPE, "haylen.physics3d.Simulation3D.Motor"}}}, [&] {
            haylen::core::ContractChain::requireKnown(value->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "setJointMotor");
            static_cast<Simulation3DProvider*>(self)->setJointMotor(joint, static_cast<Simulation3DClient::MotorSlot>(slot), Simulation3DClient::Motor::fromC(*value));
        });
        // clang-format on
    }

    static HaylenQuat getTargetRotationEntry(void* self, HaylenHandle joint) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return haylen::core::ContractValues::toC(static_cast<Simulation3DProvider*>(self)->getTargetRotation(joint)); });
    }

    static void setTargetRotationEntry(void* self, HaylenHandle joint, HaylenQuat value) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->setTargetRotation(joint, haylen::core::ContractValues::fromC(value)); });
    }

    static HaylenVec3 getTargetAngularVelocityEntry(void* self, HaylenHandle joint) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return haylen::core::ContractValues::toC(static_cast<Simulation3DProvider*>(self)->getTargetAngularVelocity(joint)); });
    }

    static void setTargetAngularVelocityEntry(void* self, HaylenHandle joint, HaylenVec3 value) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->setTargetAngularVelocity(joint, haylen::core::ContractValues::fromC(value)); });
    }

    static void getJointAxisEntry(void* self, HaylenHandle joint, uint32_t axis, HaylenPhysics3DSimulation3DAxisSettings* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = Simulation3DClient::AxisSettings::toC(static_cast<Simulation3DProvider*>(self)->getJointAxis(joint, static_cast<Simulation3DClient::JointAxis>(axis))); });
    }

    static HaylenResult setJointAxisEntry(void* self, HaylenHandle joint, uint32_t axis, const HaylenPhysics3DSimulation3DAxisSettings* value, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "setJointAxis", {{value == nullptr ? nullptr : &value->header, HAYLEN_PHYSICS3D_SIMULATION3D_AXIS_SETTINGS_TYPE, "haylen.physics3d.Simulation3D.AxisSettings"}}}, [&] {
            haylen::core::ContractChain::requireKnown(value->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "setJointAxis");
            static_cast<Simulation3DProvider*>(self)->setJointAxis(joint, static_cast<Simulation3DClient::JointAxis>(axis), Simulation3DClient::AxisSettings::fromC(*value));
        });
        // clang-format on
    }

    static HaylenResult createCharacterEntry(void* self, const HaylenPhysics3DCharacterMotion3DOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "createCharacter", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS3D_CHARACTER_MOTION3D_OPTIONS_TYPE, "haylen.physics3d.CharacterMotion3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "createCharacter");
            haylen::core::ContractArguments::require(options->shape, Simulation3DClient::kName, "createCharacter", "options.shape");
            *result = static_cast<Simulation3DProvider*>(self)->createCharacter(CharacterMotion3DClient::Options::fromC(*options)).getObject();
        });
        // clang-format on
    }

    static HaylenResult createRigidCharacterEntry(void* self, const HaylenPhysics3DRigidCharacterMotion3DOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "createRigidCharacter", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS3D_RIGID_CHARACTER_MOTION3D_OPTIONS_TYPE, "haylen.physics3d.RigidCharacterMotion3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "createRigidCharacter");
            haylen::core::ContractArguments::require(options->shape, Simulation3DClient::kName, "createRigidCharacter", "options.shape");
            *result = static_cast<Simulation3DProvider*>(self)->createRigidCharacter(RigidCharacterMotion3DClient::Options::fromC(*options)).getObject();
        });
        // clang-format on
    }

    static HaylenResult createWheeledVehicleEntry(void* self, HaylenHandle chassis, const HaylenPhysics3DWheeledVehicleMotion3DOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "createWheeledVehicle", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS3D_WHEELED_VEHICLE_MOTION3D_OPTIONS_TYPE, "haylen.physics3d.WheeledVehicleMotion3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "createWheeledVehicle");
            haylen::core::ContractArguments::require(options->shape, Simulation3DClient::kName, "createWheeledVehicle", "options.shape");
            *result = static_cast<Simulation3DProvider*>(self)->createWheeledVehicle(chassis, WheeledVehicleMotion3DClient::Options::fromC(*options)).getObject();
        });
        // clang-format on
    }

    static HaylenResult createTrackedVehicleEntry(void* self, HaylenHandle chassis, const HaylenPhysics3DTrackedVehicleMotion3DOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "createTrackedVehicle", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS3D_TRACKED_VEHICLE_MOTION3D_OPTIONS_TYPE, "haylen.physics3d.TrackedVehicleMotion3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "createTrackedVehicle");
            haylen::core::ContractArguments::require(options->shape, Simulation3DClient::kName, "createTrackedVehicle", "options.shape");
            *result = static_cast<Simulation3DProvider*>(self)->createTrackedVehicle(chassis, TrackedVehicleMotion3DClient::Options::fromC(*options)).getObject();
        });
        // clang-format on
    }

    static HaylenResult addSoftBodyEntry(void* self, const HaylenPhysics3DSimulation3DSoftBodyOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "addSoftBody", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS3D_SIMULATION3D_SOFT_BODY_OPTIONS_TYPE, "haylen.physics3d.Simulation3D.SoftBodyOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "addSoftBody");
            haylen::core::ContractArguments::require(options->shape, Simulation3DClient::kName, "addSoftBody", "options.shape");
            *result = static_cast<Simulation3DProvider*>(self)->addSoftBody(Simulation3DClient::SoftBodyOptions::fromC(*options));
        });
        // clang-format on
    }

    static void destroySoftBodyEntry(void* self, HaylenHandle softBody) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->destroySoftBody(softBody); });
    }

    static bool isSoftBodyValidEntry(void* self, HaylenHandle softBody) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation3DProvider*>(self)->isSoftBodyValid(softBody); });
    }

    static HaylenBox3D getSoftBodyBoundsEntry(void* self, HaylenHandle softBody) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return haylen::core::ContractValues::toC(static_cast<Simulation3DProvider*>(self)->getSoftBodyBounds(softBody)); });
    }

    static bool isSoftBodyAwakeEntry(void* self, HaylenHandle softBody) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation3DProvider*>(self)->isSoftBodyAwake(softBody); });
    }

    static void wakeSoftBodyEntry(void* self, HaylenHandle softBody) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->wakeSoftBody(softBody); });
    }

    static void sleepSoftBodyEntry(void* self, HaylenHandle softBody) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->sleepSoftBody(softBody); });
    }

    static int32_t getSoftBodyIterationsEntry(void* self, HaylenHandle softBody) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation3DProvider*>(self)->getSoftBodyIterations(softBody); });
    }

    static void setSoftBodyIterationsEntry(void* self, HaylenHandle softBody, int32_t value) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->setSoftBodyIterations(softBody, value); });
    }

    static float getSoftBodyValueEntry(void* self, HaylenHandle softBody, uint32_t which) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation3DProvider*>(self)->getSoftBodyValue(softBody, static_cast<Simulation3DClient::SoftBodyValue>(which)); });
    }

    static void setSoftBodyValueEntry(void* self, HaylenHandle softBody, uint32_t which, float value) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->setSoftBodyValue(softBody, static_cast<Simulation3DClient::SoftBodyValue>(which), value); });
    }

    static void getSoftBodyFilterEntry(void* self, HaylenHandle softBody, HaylenPhysics3DSimulation3DFilter* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = Simulation3DClient::Filter::toC(static_cast<Simulation3DProvider*>(self)->getSoftBodyFilter(softBody)); });
    }

    static HaylenResult setSoftBodyFilterEntry(void* self, HaylenHandle softBody, const HaylenPhysics3DSimulation3DFilter* value, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "setSoftBodyFilter", {{value == nullptr ? nullptr : &value->header, HAYLEN_PHYSICS3D_SIMULATION3D_FILTER_TYPE, "haylen.physics3d.Simulation3D.Filter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(value->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "setSoftBodyFilter");
            static_cast<Simulation3DProvider*>(self)->setSoftBodyFilter(softBody, Simulation3DClient::Filter::fromC(*value));
        });
        // clang-format on
    }

    static void readSoftBodyVerticesEntry(void* self, HaylenHandle softBody, uint32_t which, varn_dataview* values) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->readSoftBodyVertices(softBody, static_cast<Simulation3DClient::VertexData>(which), values); });
    }

    static void writeSoftBodyVelocitiesEntry(void* self, HaylenHandle softBody, varn_dataview* values) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->writeSoftBodyVelocities(softBody, values); });
    }

    static bool isSoftBodyVertexPinnedEntry(void* self, HaylenHandle softBody, uint32_t vertex) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation3DProvider*>(self)->isSoftBodyVertexPinned(softBody, vertex); });
    }

    static void pinSoftBodyVertexEntry(void* self, HaylenHandle softBody, uint32_t vertex) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->pinSoftBodyVertex(softBody, vertex); });
    }

    static void unpinSoftBodyVertexEntry(void* self, HaylenHandle softBody, uint32_t vertex) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->unpinSoftBodyVertex(softBody, vertex); });
    }

    static void moveSoftBodyVertexEntry(void* self, HaylenHandle softBody, uint32_t vertex, HaylenVec3 target, float seconds) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->moveSoftBodyVertex(softBody, vertex, haylen::core::ContractValues::fromC(target), seconds); });
    }

    static HaylenResult blowSoftBodyEntry(void* self, HaylenHandle softBody, const HaylenPhysics3DSimulation3DAir* air, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "blowSoftBody", {{air == nullptr ? nullptr : &air->header, HAYLEN_PHYSICS3D_SIMULATION3D_AIR_TYPE, "haylen.physics3d.Simulation3D.Air"}}}, [&] {
            haylen::core::ContractChain::requireKnown(air->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "blowSoftBody");
            static_cast<Simulation3DProvider*>(self)->blowSoftBody(softBody, Simulation3DClient::Air::fromC(*air));
        });
        // clang-format on
    }

    static HaylenResult skinSoftBodyEntry(void* self, HaylenHandle softBody, const HaylenPhysics3DSimulation3DSkin* skin, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "skinSoftBody", {{skin == nullptr ? nullptr : &skin->header, HAYLEN_PHYSICS3D_SIMULATION3D_SKIN_TYPE, "haylen.physics3d.Simulation3D.Skin"}}}, [&] {
            haylen::core::ContractChain::requireKnown(skin->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "skinSoftBody");
            static_cast<Simulation3DProvider*>(self)->skinSoftBody(softBody, Simulation3DClient::Skin::fromC(*skin));
        });
        // clang-format on
    }

    static void collectSoftBodiesEntry(void* self, HaylenBox3D box, uint32_t mask, HaylenSink softBodies) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->collectSoftBodies(haylen::core::ContractValues::fromC(box), mask, softBodies); });
    }

    static void collectActiveBodiesEntry(void* self, HaylenSink bodies) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->collectActiveBodies(bodies); });
    }

    static void collectBodiesEntry(void* self, HaylenSink bodies) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->collectBodies(bodies); });
    }

    static void collectJointsEntry(void* self, HaylenSink joints) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->collectJoints(joints); });
    }

    static HaylenBox3D getBoundsEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return haylen::core::ContractValues::toC(static_cast<Simulation3DProvider*>(self)->getBounds()); });
    }

    static HaylenResult castRayEntry(void* self, const HaylenPhysics3DSimulation3DRay* ray, uint32_t collect, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenPhysics3DSimulation3DHit* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "castRay", {{ray == nullptr ? nullptr : &ray->header, HAYLEN_PHYSICS3D_SIMULATION3D_RAY_TYPE, "haylen.physics3d.Simulation3D.Ray"}, {filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS3D_SIMULATION3D_QUERY_FILTER_TYPE, "haylen.physics3d.Simulation3D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(ray->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "castRay");
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "castRay");
            *result = Simulation3DClient::Hit::toC(static_cast<Simulation3DProvider*>(self)->castRay(Simulation3DClient::Ray::fromC(*ray), static_cast<Simulation3DClient::Collect>(collect), Simulation3DClient::QueryFilter::fromC(*filter)));
        });
        // clang-format on
    }

    static HaylenResult castRayAllEntry(void* self, const HaylenPhysics3DSimulation3DRay* ray, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenSink hits, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "castRayAll", {{ray == nullptr ? nullptr : &ray->header, HAYLEN_PHYSICS3D_SIMULATION3D_RAY_TYPE, "haylen.physics3d.Simulation3D.Ray"}, {filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS3D_SIMULATION3D_QUERY_FILTER_TYPE, "haylen.physics3d.Simulation3D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(ray->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "castRayAll");
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "castRayAll");
            static_cast<Simulation3DProvider*>(self)->castRayAll(Simulation3DClient::Ray::fromC(*ray), Simulation3DClient::QueryFilter::fromC(*filter), hits);
        });
        // clang-format on
    }

    static HaylenResult castShapeEntry(void* self, const HaylenPhysics3DSimulation3DShapeCast* cast, uint32_t collect, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenPhysics3DSimulation3DHit* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "castShape", {{cast == nullptr ? nullptr : &cast->header, HAYLEN_PHYSICS3D_SIMULATION3D_SHAPE_CAST_TYPE, "haylen.physics3d.Simulation3D.ShapeCast"}, {filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS3D_SIMULATION3D_QUERY_FILTER_TYPE, "haylen.physics3d.Simulation3D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(cast->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "castShape");
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "castShape");
            haylen::core::ContractArguments::require(cast->shape, Simulation3DClient::kName, "castShape", "cast.shape");
            *result = Simulation3DClient::Hit::toC(static_cast<Simulation3DProvider*>(self)->castShape(Simulation3DClient::ShapeCast::fromC(*cast), static_cast<Simulation3DClient::Collect>(collect), Simulation3DClient::QueryFilter::fromC(*filter)));
        });
        // clang-format on
    }

    static HaylenResult castShapeAllEntry(void* self, const HaylenPhysics3DSimulation3DShapeCast* cast, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenSink hits, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "castShapeAll", {{cast == nullptr ? nullptr : &cast->header, HAYLEN_PHYSICS3D_SIMULATION3D_SHAPE_CAST_TYPE, "haylen.physics3d.Simulation3D.ShapeCast"}, {filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS3D_SIMULATION3D_QUERY_FILTER_TYPE, "haylen.physics3d.Simulation3D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(cast->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "castShapeAll");
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "castShapeAll");
            haylen::core::ContractArguments::require(cast->shape, Simulation3DClient::kName, "castShapeAll", "cast.shape");
            static_cast<Simulation3DProvider*>(self)->castShapeAll(Simulation3DClient::ShapeCast::fromC(*cast), Simulation3DClient::QueryFilter::fromC(*filter), hits);
        });
        // clang-format on
    }

    static HaylenResult collideShapeEntry(void* self, const HaylenPhysics3DSimulation3DPlacedShape* placed, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenSink hits, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "collideShape", {{placed == nullptr ? nullptr : &placed->header, HAYLEN_PHYSICS3D_SIMULATION3D_PLACED_SHAPE_TYPE, "haylen.physics3d.Simulation3D.PlacedShape"}, {filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS3D_SIMULATION3D_QUERY_FILTER_TYPE, "haylen.physics3d.Simulation3D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(placed->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "collideShape");
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "collideShape");
            haylen::core::ContractArguments::require(placed->shape, Simulation3DClient::kName, "collideShape", "placed.shape");
            static_cast<Simulation3DProvider*>(self)->collideShape(Simulation3DClient::PlacedShape::fromC(*placed), Simulation3DClient::QueryFilter::fromC(*filter), hits);
        });
        // clang-format on
    }

    static HaylenResult collideContactsEntry(void* self, const HaylenPhysics3DSimulation3DPlacedShape* placed, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenSink hits, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "collideContacts", {{placed == nullptr ? nullptr : &placed->header, HAYLEN_PHYSICS3D_SIMULATION3D_PLACED_SHAPE_TYPE, "haylen.physics3d.Simulation3D.PlacedShape"}, {filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS3D_SIMULATION3D_QUERY_FILTER_TYPE, "haylen.physics3d.Simulation3D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(placed->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "collideContacts");
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "collideContacts");
            haylen::core::ContractArguments::require(placed->shape, Simulation3DClient::kName, "collideContacts", "placed.shape");
            static_cast<Simulation3DProvider*>(self)->collideContacts(Simulation3DClient::PlacedShape::fromC(*placed), Simulation3DClient::QueryFilter::fromC(*filter), hits);
        });
        // clang-format on
    }

    static HaylenResult collidePointEntry(void* self, HaylenVec3 point, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenSink bodies, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "collidePoint", {{filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS3D_SIMULATION3D_QUERY_FILTER_TYPE, "haylen.physics3d.Simulation3D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "collidePoint");
            static_cast<Simulation3DProvider*>(self)->collidePoint(haylen::core::ContractValues::fromC(point), Simulation3DClient::QueryFilter::fromC(*filter), bodies);
        });
        // clang-format on
    }

    static HaylenResult collideSphereEntry(void* self, const HaylenPhysics3DSimulation3DSphere* sphere, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenSink bodies, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "collideSphere", {{sphere == nullptr ? nullptr : &sphere->header, HAYLEN_PHYSICS3D_SIMULATION3D_SPHERE_TYPE, "haylen.physics3d.Simulation3D.Sphere"}, {filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS3D_SIMULATION3D_QUERY_FILTER_TYPE, "haylen.physics3d.Simulation3D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(sphere->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "collideSphere");
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "collideSphere");
            static_cast<Simulation3DProvider*>(self)->collideSphere(Simulation3DClient::Sphere::fromC(*sphere), Simulation3DClient::QueryFilter::fromC(*filter), bodies);
        });
        // clang-format on
    }

    static HaylenResult overlapBoundsEntry(void* self, HaylenBox3D box, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenSink bodies, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "overlapBounds", {{filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS3D_SIMULATION3D_QUERY_FILTER_TYPE, "haylen.physics3d.Simulation3D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "overlapBounds");
            static_cast<Simulation3DProvider*>(self)->overlapBounds(haylen::core::ContractValues::fromC(box), Simulation3DClient::QueryFilter::fromC(*filter), bodies);
        });
        // clang-format on
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenPhysics3DSimulation3DTable& getTable() noexcept {
        static constexpr HaylenPhysics3DSimulation3DTable table{.step = &Simulation3DProvider::stepEntry, .readEvents = &Simulation3DProvider::readEventsEntry, .setContactFilter = &Simulation3DProvider::setContactFilterEntry, .configure = &Simulation3DProvider::configureEntry, .getStats = &Simulation3DProvider::getStatsEntry, .drawDebug = &Simulation3DProvider::drawDebugEntry, .shiftOrigin = &Simulation3DProvider::shiftOriginEntry, .computeStateHash = &Simulation3DProvider::computeStateHashEntry, .saveState = &Simulation3DProvider::saveStateEntry, .restoreState = &Simulation3DProvider::restoreStateEntry, .computeLayoutHash = &Simulation3DProvider::computeLayoutHashEntry, .addBody = &Simulation3DProvider::addBodyEntry, .destroyBody = &Simulation3DProvider::destroyBodyEntry, .isBodyValid = &Simulation3DProvider::isBodyValidEntry, .getBodyOwner = &Simulation3DProvider::getBodyOwnerEntry, .setBodyOwner = &Simulation3DProvider::setBodyOwnerEntry, .getBodySlot = &Simulation3DProvider::getBodySlotEntry, .getBodyType = &Simulation3DProvider::getBodyTypeEntry, .setBodyType = &Simulation3DProvider::setBodyTypeEntry, .getMotionQuality = &Simulation3DProvider::getMotionQualityEntry, .setMotionQuality = &Simulation3DProvider::setMotionQualityEntry, .getMotionLocks = &Simulation3DProvider::getMotionLocksEntry, .setMotionLocks = &Simulation3DProvider::setMotionLocksEntry, .getBodyTransform = &Simulation3DProvider::getBodyTransformEntry, .setBodyTransform = &Simulation3DProvider::setBodyTransformEntry, .moveBody = &Simulation3DProvider::moveBodyEntry, .readBodyTransforms = &Simulation3DProvider::readBodyTransformsEntry, .writeBodyTransforms = &Simulation3DProvider::writeBodyTransformsEntry, .getBodyVector = &Simulation3DProvider::getBodyVectorEntry, .setBodyVector = &Simulation3DProvider::setBodyVectorEntry, .getBodyValue = &Simulation3DProvider::getBodyValueEntry, .setBodyValue = &Simulation3DProvider::setBodyValueEntry, .hasBodyFlag = &Simulation3DProvider::hasBodyFlagEntry, .enableBodyFlag = &Simulation3DProvider::enableBodyFlagEntry, .disableBodyFlag = &Simulation3DProvider::disableBodyFlagEntry, .getCombineRule = &Simulation3DProvider::getCombineRuleEntry, .setCombineRule = &Simulation3DProvider::setCombineRuleEntry, .resetMass = &Simulation3DProvider::resetMassEntry, .getVelocityAt = &Simulation3DProvider::getVelocityAtEntry, .getBodyInverseInertia = &Simulation3DProvider::getBodyInverseInertiaEntry, .pushBody = &Simulation3DProvider::pushBodyEntry, .getBodyBounds = &Simulation3DProvider::getBodyBoundsEntry, .applyBuoyancy = &Simulation3DProvider::applyBuoyancyEntry, .takeBodyForces = &Simulation3DProvider::takeBodyForcesEntry, .addIgnoredPair = &Simulation3DProvider::addIgnoredPairEntry, .removeIgnoredPair = &Simulation3DProvider::removeIgnoredPairEntry, .readJointRows = &Simulation3DProvider::readJointRowsEntry, .markJointSolved = &Simulation3DProvider::markJointSolvedEntry, .getBodyEvents = &Simulation3DProvider::getBodyEventsEntry, .setBodyEvents = &Simulation3DProvider::setBodyEventsEntry, .getBodyFilter = &Simulation3DProvider::getBodyFilterEntry, .setBodyFilter = &Simulation3DProvider::setBodyFilterEntry, .getBodyShape = &Simulation3DProvider::getBodyShapeEntry, .setBodyShape = &Simulation3DProvider::setBodyShapeEntry, .getChildCount = &Simulation3DProvider::getChildCountEntry, .addChild = &Simulation3DProvider::addChildEntry, .removeChild = &Simulation3DProvider::removeChildEntry, .setChildTransform = &Simulation3DProvider::setChildTransformEntry, .addJoint = &Simulation3DProvider::addJointEntry, .destroyJoint = &Simulation3DProvider::destroyJointEntry, .isJointValid = &Simulation3DProvider::isJointValidEntry, .getJointType = &Simulation3DProvider::getJointTypeEntry, .getJointBodies = &Simulation3DProvider::getJointBodiesEntry, .isJointEnabled = &Simulation3DProvider::isJointEnabledEntry, .enableJoint = &Simulation3DProvider::enableJointEntry, .disableJoint = &Simulation3DProvider::disableJointEntry, .getJointPriority = &Simulation3DProvider::getJointPriorityEntry, .setJointPriority = &Simulation3DProvider::setJointPriorityEntry, .getJointLoad = &Simulation3DProvider::getJointLoadEntry, .getJointValue = &Simulation3DProvider::getJointValueEntry, .setJointValue = &Simulation3DProvider::setJointValueEntry, .setJointLimits = &Simulation3DProvider::setJointLimitsEntry, .getLimitSpring = &Simulation3DProvider::getLimitSpringEntry, .setLimitSpring = &Simulation3DProvider::setLimitSpringEntry, .getJointMotor = &Simulation3DProvider::getJointMotorEntry, .setJointMotor = &Simulation3DProvider::setJointMotorEntry, .getTargetRotation = &Simulation3DProvider::getTargetRotationEntry, .setTargetRotation = &Simulation3DProvider::setTargetRotationEntry, .getTargetAngularVelocity = &Simulation3DProvider::getTargetAngularVelocityEntry, .setTargetAngularVelocity = &Simulation3DProvider::setTargetAngularVelocityEntry, .getJointAxis = &Simulation3DProvider::getJointAxisEntry, .setJointAxis = &Simulation3DProvider::setJointAxisEntry, .createCharacter = &Simulation3DProvider::createCharacterEntry, .createRigidCharacter = &Simulation3DProvider::createRigidCharacterEntry, .createWheeledVehicle = &Simulation3DProvider::createWheeledVehicleEntry, .createTrackedVehicle = &Simulation3DProvider::createTrackedVehicleEntry, .addSoftBody = &Simulation3DProvider::addSoftBodyEntry, .destroySoftBody = &Simulation3DProvider::destroySoftBodyEntry, .isSoftBodyValid = &Simulation3DProvider::isSoftBodyValidEntry, .getSoftBodyBounds = &Simulation3DProvider::getSoftBodyBoundsEntry, .isSoftBodyAwake = &Simulation3DProvider::isSoftBodyAwakeEntry, .wakeSoftBody = &Simulation3DProvider::wakeSoftBodyEntry, .sleepSoftBody = &Simulation3DProvider::sleepSoftBodyEntry, .getSoftBodyIterations = &Simulation3DProvider::getSoftBodyIterationsEntry, .setSoftBodyIterations = &Simulation3DProvider::setSoftBodyIterationsEntry, .getSoftBodyValue = &Simulation3DProvider::getSoftBodyValueEntry, .setSoftBodyValue = &Simulation3DProvider::setSoftBodyValueEntry, .getSoftBodyFilter = &Simulation3DProvider::getSoftBodyFilterEntry, .setSoftBodyFilter = &Simulation3DProvider::setSoftBodyFilterEntry, .readSoftBodyVertices = &Simulation3DProvider::readSoftBodyVerticesEntry, .writeSoftBodyVelocities = &Simulation3DProvider::writeSoftBodyVelocitiesEntry, .isSoftBodyVertexPinned = &Simulation3DProvider::isSoftBodyVertexPinnedEntry, .pinSoftBodyVertex = &Simulation3DProvider::pinSoftBodyVertexEntry, .unpinSoftBodyVertex = &Simulation3DProvider::unpinSoftBodyVertexEntry, .moveSoftBodyVertex = &Simulation3DProvider::moveSoftBodyVertexEntry, .blowSoftBody = &Simulation3DProvider::blowSoftBodyEntry, .skinSoftBody = &Simulation3DProvider::skinSoftBodyEntry, .collectSoftBodies = &Simulation3DProvider::collectSoftBodiesEntry, .collectActiveBodies = &Simulation3DProvider::collectActiveBodiesEntry, .collectBodies = &Simulation3DProvider::collectBodiesEntry, .collectJoints = &Simulation3DProvider::collectJointsEntry, .getBounds = &Simulation3DProvider::getBoundsEntry, .castRay = &Simulation3DProvider::castRayEntry, .castRayAll = &Simulation3DProvider::castRayAllEntry, .castShape = &Simulation3DProvider::castShapeEntry, .castShapeAll = &Simulation3DProvider::castShapeAllEntry, .collideShape = &Simulation3DProvider::collideShapeEntry, .collideContacts = &Simulation3DProvider::collideContactsEntry, .collidePoint = &Simulation3DProvider::collidePointEntry, .collideSphere = &Simulation3DProvider::collideSphereEntry, .overlapBounds = &Simulation3DProvider::overlapBoundsEntry, .release = &Simulation3DProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::physics3d
