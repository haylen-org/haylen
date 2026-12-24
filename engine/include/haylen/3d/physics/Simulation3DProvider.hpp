// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `ee94af9dd1891be62920c900b7cde8ffacb73b6905fb29846159bfa144f73415`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>

#include "haylen/3d/physics/BodyTransform3D.hpp"
#include "haylen/3d/physics/CharacterMotion3DClient.hpp"
#include "haylen/3d/physics/ContactFilter3DClient.hpp"
#include "haylen/3d/physics/RigidCharacterMotion3DClient.hpp"
#include "haylen/3d/physics/Shape3DClient.hpp"
#include "haylen/3d/physics/ShapeChild3D.hpp"
#include "haylen/3d/physics/Simulation3DClient.hpp"
#include "haylen/3d/physics/SoftBodyShape3DClient.hpp"
#include "haylen/3d/physics/TrackedVehicleMotion3DClient.hpp"
#include "haylen/3d/physics/WheeledVehicleMotion3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractError.hpp"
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
        return {table, this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Simulation3DClient getClient() noexcept {
        return Simulation3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Simulation3DProvider* findProvider(HaylenObject object) noexcept {
        return isOwn(object) ? static_cast<Simulation3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual Simulation3DClient::StepReport step(float deltaSeconds) noexcept = 0;
    virtual void readEvents(HaylenSink events) noexcept = 0;
    virtual void setContactFilter(ContactFilter3DClient /*filter*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend lets no listener take part in its contacts.");
    }
    virtual void configure(const Simulation3DClient::Settings& options) = 0;
    [[nodiscard]] virtual Simulation3DClient::Stats getStats() noexcept = 0;
    virtual void drawDebug(haylen::debug::DebugDrawClient /*target*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend draws no debug view.");
    }
    virtual void shiftOrigin(haylen::math::Vec3 /*offset*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend moves no world to a new origin.");
    }
    [[nodiscard]] virtual std::uint64_t computeStateHash() {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend saves no states.");
    }
    virtual void saveState(HaylenSink /*bytes*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend saves no states.");
    }
    [[nodiscard]] virtual bool restoreState(std::span<const std::byte> /*state*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend saves no states.");
    }
    [[nodiscard]] virtual std::uint64_t computeLayoutHash() {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend saves no states.");
    }
    [[nodiscard]] virtual HaylenHandle addBody(const Simulation3DClient::BodyOptions& options) = 0;
    virtual void destroyBody(HaylenHandle body) noexcept = 0;
    [[nodiscard]] virtual bool isBodyValid(HaylenHandle body) noexcept = 0;
    [[nodiscard]] virtual Simulation3DClient::BodyOwner getBodyOwner(HaylenHandle body) noexcept = 0;
    virtual void setBodyOwner(HaylenHandle body, Simulation3DClient::BodyOwner value) noexcept = 0;
    [[nodiscard]] virtual std::uint64_t getBodySlot(HaylenHandle body) noexcept = 0;
    [[nodiscard]] virtual Simulation3DClient::BodyType getBodyType(HaylenHandle body) noexcept = 0;
    virtual void setBodyType(HaylenHandle body, Simulation3DClient::BodyType value) noexcept = 0;
    [[nodiscard]] virtual Simulation3DClient::MotionQuality getMotionQuality(HaylenHandle /*body*/) noexcept {
        return Simulation3DClient::MotionQuality::Discrete;
    }
    virtual void setMotionQuality(HaylenHandle /*body*/, Simulation3DClient::MotionQuality /*value*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend sweeps no fast body along its way.");
    }
    [[nodiscard]] virtual Simulation3DClient::MotionLocks getMotionLocks(HaylenHandle /*body*/) noexcept {
        return {};
    }
    virtual void setMotionLocks(HaylenHandle /*body*/, const Simulation3DClient::MotionLocks& /*value*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend locks no motion of a body.");
    }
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
    [[nodiscard]] virtual Simulation3DClient::CombineRule getCombineRule(HaylenHandle /*body*/, Simulation3DClient::BodyMaterial /*which*/) noexcept {
        return Simulation3DClient::CombineRule::Average;
    }
    virtual void setCombineRule(HaylenHandle /*body*/, Simulation3DClient::BodyMaterial /*which*/, Simulation3DClient::CombineRule /*value*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend combines materials only by their average.");
    }
    virtual void resetMass(HaylenHandle body) noexcept = 0;
    [[nodiscard]] virtual haylen::math::Vec3 getVelocityAt(HaylenHandle /*body*/, haylen::math::Vec3 /*point*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The world works the velocity out from the velocities and the center of mass of the body.");
    }
    [[nodiscard]] virtual haylen::math::Mat3 getBodyInverseInertia(HaylenHandle /*body*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend carries no articulations.");
    }
    virtual void pushBody(HaylenHandle body, const Simulation3DClient::Push& push) = 0;
    [[nodiscard]] virtual haylen::math::Box3D getBodyBounds(HaylenHandle body) noexcept = 0;
    [[nodiscard]] virtual bool applyBuoyancy(HaylenHandle /*body*/, const Simulation3DClient::Water& /*water*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend floats no bodies.");
    }
    [[nodiscard]] virtual Simulation3DClient::Forces takeBodyForces(HaylenHandle /*body*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend carries no articulations.");
    }
    virtual void addIgnoredPair(HaylenHandle /*first*/, HaylenHandle /*second*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend lets no pair of bodies pass through each other.");
    }
    virtual void removeIgnoredPair(HaylenHandle /*first*/, HaylenHandle /*second*/) noexcept {}
    virtual void readJointRows(HaylenHandle /*body*/, HaylenSink /*rows*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend carries no articulations.");
    }
    virtual void markJointSolved(HaylenHandle /*joint*/, const Simulation3DClient::Forces& /*load*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend carries no articulations.");
    }
    [[nodiscard]] virtual Simulation3DClient::Events getBodyEvents(HaylenHandle body) noexcept = 0;
    virtual void setBodyEvents(HaylenHandle body, const Simulation3DClient::Events& value) = 0;
    [[nodiscard]] virtual Simulation3DClient::Filter getBodyFilter(HaylenHandle body) noexcept = 0;
    virtual void setBodyFilter(HaylenHandle body, const Simulation3DClient::Filter& value) = 0;
    [[nodiscard]] virtual Shape3DClient getBodyShape(HaylenHandle body) = 0;
    virtual void setBodyShape(HaylenHandle body, Shape3DClient shape, const Simulation3DClient::ShapeChange& change) = 0;
    [[nodiscard]] virtual std::uint64_t getChildCount(HaylenHandle /*body*/) noexcept {
        return 0;
    }
    [[nodiscard]] virtual std::uint64_t addChild(HaylenHandle /*body*/, const ShapeChild3D& /*child*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend changes no children of a compound.");
    }
    virtual void removeChild(HaylenHandle /*body*/, std::uint64_t /*index*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend changes no children of a compound.");
    }
    virtual void setChildTransform(HaylenHandle /*body*/, std::uint64_t /*index*/, const BodyTransform3D& /*value*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend changes no children of a compound.");
    }
    [[nodiscard]] virtual HaylenHandle addJoint(const Simulation3DClient::JointOptions& /*options*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend simulates no joints.");
    }
    virtual void destroyJoint(HaylenHandle /*joint*/) noexcept {}
    [[nodiscard]] virtual bool isJointValid(HaylenHandle /*joint*/) noexcept {
        return false;
    }
    [[nodiscard]] virtual Simulation3DClient::JointType getJointType(HaylenHandle /*joint*/) noexcept {
        return Simulation3DClient::JointType::Fixed;
    }
    [[nodiscard]] virtual Simulation3DClient::JointBodies getJointBodies(HaylenHandle /*joint*/) noexcept {
        return {};
    }
    [[nodiscard]] virtual bool isJointEnabled(HaylenHandle /*joint*/) noexcept {
        return false;
    }
    virtual void enableJoint(HaylenHandle /*joint*/) noexcept {}
    virtual void disableJoint(HaylenHandle /*joint*/) noexcept {}
    [[nodiscard]] virtual std::int32_t getJointPriority(HaylenHandle /*joint*/) noexcept {
        return 0;
    }
    virtual void setJointPriority(HaylenHandle /*joint*/, std::int32_t /*value*/) noexcept {}
    [[nodiscard]] virtual Simulation3DClient::Load getJointLoad(HaylenHandle /*joint*/) noexcept {
        return {};
    }
    [[nodiscard]] virtual float getJointValue(HaylenHandle /*joint*/, Simulation3DClient::JointValue /*which*/) noexcept {
        return 0.0F;
    }
    virtual void setJointValue(HaylenHandle /*joint*/, Simulation3DClient::JointValue /*which*/, float /*value*/) noexcept {}
    virtual void setJointLimits(HaylenHandle /*joint*/, float /*lower*/, float /*upper*/) noexcept {}
    [[nodiscard]] virtual Simulation3DClient::Spring getLimitSpring(HaylenHandle /*joint*/) noexcept {
        return {};
    }
    virtual void setLimitSpring(HaylenHandle /*joint*/, const Simulation3DClient::Spring& /*value*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend simulates no joints.");
    }
    [[nodiscard]] virtual Simulation3DClient::Motor getJointMotor(HaylenHandle /*joint*/, Simulation3DClient::MotorSlot /*slot*/) noexcept {
        return {};
    }
    virtual void setJointMotor(HaylenHandle /*joint*/, Simulation3DClient::MotorSlot /*slot*/, const Simulation3DClient::Motor& /*value*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend simulates no joints.");
    }
    [[nodiscard]] virtual haylen::math::Quat getTargetRotation(HaylenHandle /*joint*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend drives no rotation of a joint.");
    }
    virtual void setTargetRotation(HaylenHandle /*joint*/, haylen::math::Quat /*value*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend drives no rotation of a joint.");
    }
    [[nodiscard]] virtual haylen::math::Vec3 getTargetAngularVelocity(HaylenHandle /*joint*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend drives no rotation of a joint.");
    }
    virtual void setTargetAngularVelocity(HaylenHandle /*joint*/, haylen::math::Vec3 /*value*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend drives no rotation of a joint.");
    }
    [[nodiscard]] virtual Simulation3DClient::AxisSettings getJointAxis(HaylenHandle /*joint*/, Simulation3DClient::JointAxis /*axis*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend drives no rotation of a joint.");
    }
    virtual void setJointAxis(HaylenHandle /*joint*/, Simulation3DClient::JointAxis /*axis*/, const Simulation3DClient::AxisSettings& /*value*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend drives no rotation of a joint.");
    }
    [[nodiscard]] virtual CharacterMotion3DClient createCharacter(const CharacterMotion3DClient::Options& /*options*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend moves no characters.");
    }
    [[nodiscard]] virtual RigidCharacterMotion3DClient createRigidCharacter(const RigidCharacterMotion3DClient::Options& /*options*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend moves no rigid characters.");
    }
    [[nodiscard]] virtual WheeledVehicleMotion3DClient createWheeledVehicle(HaylenHandle /*chassis*/, const WheeledVehicleMotion3DClient::Options& /*options*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend drives no wheeled vehicles.");
    }
    [[nodiscard]] virtual TrackedVehicleMotion3DClient createTrackedVehicle(HaylenHandle /*chassis*/, const TrackedVehicleMotion3DClient::Options& /*options*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend drives no tracked vehicles.");
    }
    [[nodiscard]] virtual HaylenHandle addSoftBody(const Simulation3DClient::SoftBodyOptions& /*options*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend simulates no soft bodies.");
    }
    virtual void destroySoftBody(HaylenHandle /*softBody*/) noexcept {}
    [[nodiscard]] virtual bool isSoftBodyValid(HaylenHandle /*softBody*/) noexcept {
        return false;
    }
    [[nodiscard]] virtual haylen::math::Box3D getSoftBodyBounds(HaylenHandle /*softBody*/) noexcept {
        return {};
    }
    [[nodiscard]] virtual bool isSoftBodyAwake(HaylenHandle /*softBody*/) noexcept {
        return false;
    }
    virtual void wakeSoftBody(HaylenHandle /*softBody*/) noexcept {}
    virtual void sleepSoftBody(HaylenHandle /*softBody*/) noexcept {}
    [[nodiscard]] virtual std::int32_t getSoftBodyIterations(HaylenHandle /*softBody*/) noexcept {
        return 0;
    }
    virtual void setSoftBodyIterations(HaylenHandle /*softBody*/, std::int32_t /*value*/) noexcept {}
    [[nodiscard]] virtual float getSoftBodyValue(HaylenHandle /*softBody*/, Simulation3DClient::SoftBodyValue /*which*/) noexcept {
        return 0.0F;
    }
    virtual void setSoftBodyValue(HaylenHandle /*softBody*/, Simulation3DClient::SoftBodyValue /*which*/, float /*value*/) noexcept {}
    [[nodiscard]] virtual Simulation3DClient::Filter getSoftBodyFilter(HaylenHandle /*softBody*/) noexcept {
        return {};
    }
    virtual void setSoftBodyFilter(HaylenHandle /*softBody*/, const Simulation3DClient::Filter& /*value*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend simulates no soft bodies.");
    }
    virtual void readSoftBodyVertices(HaylenHandle /*softBody*/, Simulation3DClient::VertexData /*which*/, varn_dataview* /*values*/) noexcept {}
    virtual void writeSoftBodyVelocities(HaylenHandle /*softBody*/, varn_dataview* /*values*/) noexcept {}
    [[nodiscard]] virtual bool isSoftBodyVertexPinned(HaylenHandle /*softBody*/, std::uint32_t /*vertex*/) noexcept {
        return false;
    }
    virtual void pinSoftBodyVertex(HaylenHandle /*softBody*/, std::uint32_t /*vertex*/) noexcept {}
    virtual void unpinSoftBodyVertex(HaylenHandle /*softBody*/, std::uint32_t /*vertex*/) noexcept {}
    virtual void moveSoftBodyVertex(HaylenHandle /*softBody*/, std::uint32_t /*vertex*/, haylen::math::Vec3 /*target*/, float /*seconds*/) noexcept {}
    virtual void blowSoftBody(HaylenHandle /*softBody*/, const Simulation3DClient::Air& /*air*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend simulates no soft bodies.");
    }
    virtual void skinSoftBody(HaylenHandle /*softBody*/, const Simulation3DClient::Skin& /*skin*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend simulates no soft bodies.");
    }
    virtual void collectSoftBodies(haylen::math::Box3D /*box*/, std::uint32_t /*mask*/, HaylenSink /*softBodies*/) noexcept {}
    virtual void collectActiveBodies(HaylenSink bodies) noexcept = 0;
    virtual void collectBodies(HaylenSink bodies) noexcept = 0;
    virtual void collectJoints(HaylenSink /*joints*/) noexcept {}
    [[nodiscard]] virtual haylen::math::Box3D getBounds() noexcept = 0;
    [[nodiscard]] virtual Simulation3DClient::Hit castRay(const Simulation3DClient::Ray& /*ray*/, Simulation3DClient::Collect /*collect*/, const Simulation3DClient::QueryFilter& /*filter*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend casts no rays.");
    }
    virtual void castRayAll(const Simulation3DClient::Ray& /*ray*/, const Simulation3DClient::QueryFilter& /*filter*/, HaylenSink /*hits*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend casts no rays.");
    }
    [[nodiscard]] virtual Simulation3DClient::Hit castShape(const Simulation3DClient::ShapeCast& /*cast*/, Simulation3DClient::Collect /*collect*/, const Simulation3DClient::QueryFilter& /*filter*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend casts and overlaps no shapes.");
    }
    virtual void castShapeAll(const Simulation3DClient::ShapeCast& /*cast*/, const Simulation3DClient::QueryFilter& /*filter*/, HaylenSink /*hits*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend casts and overlaps no shapes.");
    }
    virtual void collideShape(const Simulation3DClient::PlacedShape& /*placed*/, const Simulation3DClient::QueryFilter& /*filter*/, HaylenSink /*hits*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend casts and overlaps no shapes.");
    }
    virtual void collideContacts(const Simulation3DClient::PlacedShape& /*placed*/, const Simulation3DClient::QueryFilter& /*filter*/, HaylenSink /*hits*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend carries no articulations.");
    }
    virtual void queryPoint(haylen::math::Vec3 /*point*/, const Simulation3DClient::QueryFilter& /*filter*/, HaylenSink /*bodies*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend casts and overlaps no shapes.");
    }
    virtual void querySphere(const Simulation3DClient::Sphere& /*sphere*/, const Simulation3DClient::QueryFilter& /*filter*/, HaylenSink /*bodies*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend casts and overlaps no shapes.");
    }
    virtual void queryBox(haylen::math::Box3D /*box*/, const Simulation3DClient::QueryFilter& /*filter*/, HaylenSink /*bodies*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend casts and overlaps no shapes.");
    }
    virtual void release() noexcept = 0;

  protected:
    // Takes `this` of the final class that implements the interface, whose table leaves out every function that may be left out and that the class does not override.
    template <typename Implementation> explicit Simulation3DProvider(const Implementation* /*implementation*/) noexcept : table(&getTable<Implementation>()) {}

  private:
    static void stepEntry(void* self, float deltaSeconds, HaylenPhysics3DSimulation3DStepReport* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = Simulation3DClient::StepReport::toC(static_cast<Simulation3DProvider*>(self)->step(deltaSeconds)); });
    }

    static void readEventsEntry(void* self, HaylenSink events) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->readEvents(events); });
    }

    static HaylenResult setContactFilterEntry(void* self, HaylenObject filter, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<Simulation3DProvider*>(self)->setContactFilter(ContactFilter3DClient(filter)); });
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

    static HaylenResult drawDebugEntry(void* self, HaylenObject target, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Simulation3DClient::kName, "drawDebug", {}}, [&] {
            haylen::core::ContractArguments::require(target, Simulation3DClient::kName, "drawDebug", "target");
            static_cast<Simulation3DProvider*>(self)->drawDebug(haylen::debug::DebugDrawClient(target));
        });
        // clang-format on
    }

    static HaylenResult shiftOriginEntry(void* self, HaylenVec3 offset, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<Simulation3DProvider*>(self)->shiftOrigin(haylen::core::ContractValues::fromC(offset)); });
    }

    static HaylenResult computeStateHashEntry(void* self, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<Simulation3DProvider*>(self)->computeStateHash(); });
    }

    static HaylenResult saveStateEntry(void* self, HaylenSink bytes, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<Simulation3DProvider*>(self)->saveState(bytes); });
    }

    static HaylenResult restoreStateEntry(void* self, HaylenBytes state, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<Simulation3DProvider*>(self)->restoreState(haylen::core::ContractValues::fromC(state)); });
    }

    static HaylenResult computeLayoutHashEntry(void* self, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<Simulation3DProvider*>(self)->computeLayoutHash(); });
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

    static HaylenResult setMotionQualityEntry(void* self, HaylenHandle body, uint32_t value, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<Simulation3DProvider*>(self)->setMotionQuality(body, static_cast<Simulation3DClient::MotionQuality>(value)); });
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

    static HaylenResult setCombineRuleEntry(void* self, HaylenHandle body, uint32_t which, uint32_t value, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<Simulation3DProvider*>(self)->setCombineRule(body, static_cast<Simulation3DClient::BodyMaterial>(which), static_cast<Simulation3DClient::CombineRule>(value)); });
    }

    static void resetMassEntry(void* self, HaylenHandle body) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->resetMass(body); });
    }

    static HaylenResult getVelocityAtEntry(void* self, HaylenHandle body, HaylenVec3 point, HaylenVec3* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = haylen::core::ContractValues::toC(static_cast<Simulation3DProvider*>(self)->getVelocityAt(body, haylen::core::ContractValues::fromC(point))); });
    }

    static HaylenResult getBodyInverseInertiaEntry(void* self, HaylenHandle body, HaylenMat3* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = haylen::core::ContractValues::toC(static_cast<Simulation3DProvider*>(self)->getBodyInverseInertia(body)); });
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

    static HaylenResult takeBodyForcesEntry(void* self, HaylenHandle body, HaylenPhysics3DSimulation3DForces* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = Simulation3DClient::Forces::toC(static_cast<Simulation3DProvider*>(self)->takeBodyForces(body)); });
    }

    static HaylenResult addIgnoredPairEntry(void* self, HaylenHandle first, HaylenHandle second, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<Simulation3DProvider*>(self)->addIgnoredPair(first, second); });
    }

    static void removeIgnoredPairEntry(void* self, HaylenHandle first, HaylenHandle second) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->removeIgnoredPair(first, second); });
    }

    static HaylenResult readJointRowsEntry(void* self, HaylenHandle body, HaylenSink rows, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<Simulation3DProvider*>(self)->readJointRows(body, rows); });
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

    static HaylenResult removeChildEntry(void* self, HaylenHandle body, uint64_t index, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<Simulation3DProvider*>(self)->removeChild(body, index); });
    }

    static HaylenResult setChildTransformEntry(void* self, HaylenHandle body, uint64_t index, const HaylenPhysics3DBodyTransform3D* value, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "setChildTransform", {{value == nullptr ? nullptr : &value->header, HAYLEN_PHYSICS3D_BODY_TRANSFORM3D_TYPE, "haylen.physics3d.BodyTransform3D"}}}, [&] {
            haylen::core::ContractChain::requireKnown(value->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "setChildTransform");
            static_cast<Simulation3DProvider*>(self)->setChildTransform(body, index, BodyTransform3D::fromC(*value));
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

    static HaylenResult getTargetRotationEntry(void* self, HaylenHandle joint, HaylenQuat* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = haylen::core::ContractValues::toC(static_cast<Simulation3DProvider*>(self)->getTargetRotation(joint)); });
    }

    static HaylenResult setTargetRotationEntry(void* self, HaylenHandle joint, HaylenQuat value, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<Simulation3DProvider*>(self)->setTargetRotation(joint, haylen::core::ContractValues::fromC(value)); });
    }

    static HaylenResult getTargetAngularVelocityEntry(void* self, HaylenHandle joint, HaylenVec3* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = haylen::core::ContractValues::toC(static_cast<Simulation3DProvider*>(self)->getTargetAngularVelocity(joint)); });
    }

    static HaylenResult setTargetAngularVelocityEntry(void* self, HaylenHandle joint, HaylenVec3 value, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<Simulation3DProvider*>(self)->setTargetAngularVelocity(joint, haylen::core::ContractValues::fromC(value)); });
    }

    static HaylenResult getJointAxisEntry(void* self, HaylenHandle joint, uint32_t axis, HaylenPhysics3DSimulation3DAxisSettings* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = Simulation3DClient::AxisSettings::toC(static_cast<Simulation3DProvider*>(self)->getJointAxis(joint, static_cast<Simulation3DClient::JointAxis>(axis))); });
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

    static HaylenResult queryPointEntry(void* self, HaylenVec3 point, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenSink bodies, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "queryPoint", {{filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS3D_SIMULATION3D_QUERY_FILTER_TYPE, "haylen.physics3d.Simulation3D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "queryPoint");
            static_cast<Simulation3DProvider*>(self)->queryPoint(haylen::core::ContractValues::fromC(point), Simulation3DClient::QueryFilter::fromC(*filter), bodies);
        });
        // clang-format on
    }

    static HaylenResult querySphereEntry(void* self, const HaylenPhysics3DSimulation3DSphere* sphere, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenSink bodies, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "querySphere", {{sphere == nullptr ? nullptr : &sphere->header, HAYLEN_PHYSICS3D_SIMULATION3D_SPHERE_TYPE, "haylen.physics3d.Simulation3D.Sphere"}, {filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS3D_SIMULATION3D_QUERY_FILTER_TYPE, "haylen.physics3d.Simulation3D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(sphere->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "querySphere");
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "querySphere");
            static_cast<Simulation3DProvider*>(self)->querySphere(Simulation3DClient::Sphere::fromC(*sphere), Simulation3DClient::QueryFilter::fromC(*filter), bodies);
        });
        // clang-format on
    }

    static HaylenResult queryBoxEntry(void* self, HaylenBox3D box, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenSink bodies, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation3DClient::kName, "queryBox", {{filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS3D_SIMULATION3D_QUERY_FILTER_TYPE, "haylen.physics3d.Simulation3D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Simulation3DProvider*>(self)->getKnownChains(), Simulation3DClient::kName, "queryBox");
            static_cast<Simulation3DProvider*>(self)->queryBox(haylen::core::ContractValues::fromC(box), Simulation3DClient::QueryFilter::fromC(*filter), bodies);
        });
        // clang-format on
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation3DProvider*>(self)->release(); });
    }

    // The table of every class holds the same required functions, by which the provider knows its own objects.
    [[nodiscard]] static bool isOwn(HaylenObject object) noexcept {
        return object.table != nullptr && static_cast<const HaylenPhysics3DSimulation3DTable*>(object.table)->step == &Simulation3DProvider::stepEntry;
    }

    template <typename Implementation> [[nodiscard]] static constexpr HaylenPhysics3DSimulation3DTable makeTable() noexcept {
        HaylenPhysics3DSimulation3DTable made{.step = &Simulation3DProvider::stepEntry, .readEvents = &Simulation3DProvider::readEventsEntry, .setContactFilter = &Simulation3DProvider::setContactFilterEntry, .configure = &Simulation3DProvider::configureEntry, .getStats = &Simulation3DProvider::getStatsEntry, .drawDebug = &Simulation3DProvider::drawDebugEntry, .shiftOrigin = &Simulation3DProvider::shiftOriginEntry, .computeStateHash = &Simulation3DProvider::computeStateHashEntry, .saveState = &Simulation3DProvider::saveStateEntry, .restoreState = &Simulation3DProvider::restoreStateEntry, .computeLayoutHash = &Simulation3DProvider::computeLayoutHashEntry, .addBody = &Simulation3DProvider::addBodyEntry, .destroyBody = &Simulation3DProvider::destroyBodyEntry, .isBodyValid = &Simulation3DProvider::isBodyValidEntry, .getBodyOwner = &Simulation3DProvider::getBodyOwnerEntry, .setBodyOwner = &Simulation3DProvider::setBodyOwnerEntry, .getBodySlot = &Simulation3DProvider::getBodySlotEntry, .getBodyType = &Simulation3DProvider::getBodyTypeEntry, .setBodyType = &Simulation3DProvider::setBodyTypeEntry, .getMotionQuality = &Simulation3DProvider::getMotionQualityEntry, .setMotionQuality = &Simulation3DProvider::setMotionQualityEntry, .getMotionLocks = &Simulation3DProvider::getMotionLocksEntry, .setMotionLocks = &Simulation3DProvider::setMotionLocksEntry, .getBodyTransform = &Simulation3DProvider::getBodyTransformEntry, .setBodyTransform = &Simulation3DProvider::setBodyTransformEntry, .moveBody = &Simulation3DProvider::moveBodyEntry, .readBodyTransforms = &Simulation3DProvider::readBodyTransformsEntry, .writeBodyTransforms = &Simulation3DProvider::writeBodyTransformsEntry, .getBodyVector = &Simulation3DProvider::getBodyVectorEntry, .setBodyVector = &Simulation3DProvider::setBodyVectorEntry, .getBodyValue = &Simulation3DProvider::getBodyValueEntry, .setBodyValue = &Simulation3DProvider::setBodyValueEntry, .hasBodyFlag = &Simulation3DProvider::hasBodyFlagEntry, .enableBodyFlag = &Simulation3DProvider::enableBodyFlagEntry, .disableBodyFlag = &Simulation3DProvider::disableBodyFlagEntry, .getCombineRule = &Simulation3DProvider::getCombineRuleEntry, .setCombineRule = &Simulation3DProvider::setCombineRuleEntry, .resetMass = &Simulation3DProvider::resetMassEntry, .getVelocityAt = &Simulation3DProvider::getVelocityAtEntry, .getBodyInverseInertia = &Simulation3DProvider::getBodyInverseInertiaEntry, .pushBody = &Simulation3DProvider::pushBodyEntry, .getBodyBounds = &Simulation3DProvider::getBodyBoundsEntry, .applyBuoyancy = &Simulation3DProvider::applyBuoyancyEntry, .takeBodyForces = &Simulation3DProvider::takeBodyForcesEntry, .addIgnoredPair = &Simulation3DProvider::addIgnoredPairEntry, .removeIgnoredPair = &Simulation3DProvider::removeIgnoredPairEntry, .readJointRows = &Simulation3DProvider::readJointRowsEntry, .markJointSolved = &Simulation3DProvider::markJointSolvedEntry, .getBodyEvents = &Simulation3DProvider::getBodyEventsEntry, .setBodyEvents = &Simulation3DProvider::setBodyEventsEntry, .getBodyFilter = &Simulation3DProvider::getBodyFilterEntry, .setBodyFilter = &Simulation3DProvider::setBodyFilterEntry, .getBodyShape = &Simulation3DProvider::getBodyShapeEntry, .setBodyShape = &Simulation3DProvider::setBodyShapeEntry, .getChildCount = &Simulation3DProvider::getChildCountEntry, .addChild = &Simulation3DProvider::addChildEntry, .removeChild = &Simulation3DProvider::removeChildEntry, .setChildTransform = &Simulation3DProvider::setChildTransformEntry, .addJoint = &Simulation3DProvider::addJointEntry, .destroyJoint = &Simulation3DProvider::destroyJointEntry, .isJointValid = &Simulation3DProvider::isJointValidEntry, .getJointType = &Simulation3DProvider::getJointTypeEntry, .getJointBodies = &Simulation3DProvider::getJointBodiesEntry, .isJointEnabled = &Simulation3DProvider::isJointEnabledEntry, .enableJoint = &Simulation3DProvider::enableJointEntry, .disableJoint = &Simulation3DProvider::disableJointEntry, .getJointPriority = &Simulation3DProvider::getJointPriorityEntry, .setJointPriority = &Simulation3DProvider::setJointPriorityEntry, .getJointLoad = &Simulation3DProvider::getJointLoadEntry, .getJointValue = &Simulation3DProvider::getJointValueEntry, .setJointValue = &Simulation3DProvider::setJointValueEntry, .setJointLimits = &Simulation3DProvider::setJointLimitsEntry, .getLimitSpring = &Simulation3DProvider::getLimitSpringEntry, .setLimitSpring = &Simulation3DProvider::setLimitSpringEntry, .getJointMotor = &Simulation3DProvider::getJointMotorEntry, .setJointMotor = &Simulation3DProvider::setJointMotorEntry, .getTargetRotation = &Simulation3DProvider::getTargetRotationEntry, .setTargetRotation = &Simulation3DProvider::setTargetRotationEntry, .getTargetAngularVelocity = &Simulation3DProvider::getTargetAngularVelocityEntry, .setTargetAngularVelocity = &Simulation3DProvider::setTargetAngularVelocityEntry, .getJointAxis = &Simulation3DProvider::getJointAxisEntry, .setJointAxis = &Simulation3DProvider::setJointAxisEntry, .createCharacter = &Simulation3DProvider::createCharacterEntry, .createRigidCharacter = &Simulation3DProvider::createRigidCharacterEntry, .createWheeledVehicle = &Simulation3DProvider::createWheeledVehicleEntry, .createTrackedVehicle = &Simulation3DProvider::createTrackedVehicleEntry, .addSoftBody = &Simulation3DProvider::addSoftBodyEntry, .destroySoftBody = &Simulation3DProvider::destroySoftBodyEntry, .isSoftBodyValid = &Simulation3DProvider::isSoftBodyValidEntry, .getSoftBodyBounds = &Simulation3DProvider::getSoftBodyBoundsEntry, .isSoftBodyAwake = &Simulation3DProvider::isSoftBodyAwakeEntry, .wakeSoftBody = &Simulation3DProvider::wakeSoftBodyEntry, .sleepSoftBody = &Simulation3DProvider::sleepSoftBodyEntry, .getSoftBodyIterations = &Simulation3DProvider::getSoftBodyIterationsEntry, .setSoftBodyIterations = &Simulation3DProvider::setSoftBodyIterationsEntry, .getSoftBodyValue = &Simulation3DProvider::getSoftBodyValueEntry, .setSoftBodyValue = &Simulation3DProvider::setSoftBodyValueEntry, .getSoftBodyFilter = &Simulation3DProvider::getSoftBodyFilterEntry, .setSoftBodyFilter = &Simulation3DProvider::setSoftBodyFilterEntry, .readSoftBodyVertices = &Simulation3DProvider::readSoftBodyVerticesEntry, .writeSoftBodyVelocities = &Simulation3DProvider::writeSoftBodyVelocitiesEntry, .isSoftBodyVertexPinned = &Simulation3DProvider::isSoftBodyVertexPinnedEntry, .pinSoftBodyVertex = &Simulation3DProvider::pinSoftBodyVertexEntry, .unpinSoftBodyVertex = &Simulation3DProvider::unpinSoftBodyVertexEntry, .moveSoftBodyVertex = &Simulation3DProvider::moveSoftBodyVertexEntry, .blowSoftBody = &Simulation3DProvider::blowSoftBodyEntry, .skinSoftBody = &Simulation3DProvider::skinSoftBodyEntry, .collectSoftBodies = &Simulation3DProvider::collectSoftBodiesEntry, .collectActiveBodies = &Simulation3DProvider::collectActiveBodiesEntry, .collectBodies = &Simulation3DProvider::collectBodiesEntry, .collectJoints = &Simulation3DProvider::collectJointsEntry, .getBounds = &Simulation3DProvider::getBoundsEntry, .castRay = &Simulation3DProvider::castRayEntry, .castRayAll = &Simulation3DProvider::castRayAllEntry, .castShape = &Simulation3DProvider::castShapeEntry, .castShapeAll = &Simulation3DProvider::castShapeAllEntry, .collideShape = &Simulation3DProvider::collideShapeEntry, .collideContacts = &Simulation3DProvider::collideContactsEntry, .queryPoint = &Simulation3DProvider::queryPointEntry, .querySphere = &Simulation3DProvider::querySphereEntry, .queryBox = &Simulation3DProvider::queryBoxEntry, .release = &Simulation3DProvider::releaseEntry};
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::setContactFilter), decltype(&Simulation3DProvider::setContactFilter)>; }) {
            made.setContactFilter = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::drawDebug), decltype(&Simulation3DProvider::drawDebug)>; }) {
            made.drawDebug = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::shiftOrigin), decltype(&Simulation3DProvider::shiftOrigin)>; }) {
            made.shiftOrigin = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::computeStateHash), decltype(&Simulation3DProvider::computeStateHash)>; }) {
            made.computeStateHash = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::saveState), decltype(&Simulation3DProvider::saveState)>; }) {
            made.saveState = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::restoreState), decltype(&Simulation3DProvider::restoreState)>; }) {
            made.restoreState = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::computeLayoutHash), decltype(&Simulation3DProvider::computeLayoutHash)>; }) {
            made.computeLayoutHash = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::getMotionQuality), decltype(&Simulation3DProvider::getMotionQuality)>; }) {
            made.getMotionQuality = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::setMotionQuality), decltype(&Simulation3DProvider::setMotionQuality)>; }) {
            made.setMotionQuality = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::getMotionLocks), decltype(&Simulation3DProvider::getMotionLocks)>; }) {
            made.getMotionLocks = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::setMotionLocks), decltype(&Simulation3DProvider::setMotionLocks)>; }) {
            made.setMotionLocks = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::getCombineRule), decltype(&Simulation3DProvider::getCombineRule)>; }) {
            made.getCombineRule = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::setCombineRule), decltype(&Simulation3DProvider::setCombineRule)>; }) {
            made.setCombineRule = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::getVelocityAt), decltype(&Simulation3DProvider::getVelocityAt)>; }) {
            made.getVelocityAt = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::getBodyInverseInertia), decltype(&Simulation3DProvider::getBodyInverseInertia)>; }) {
            made.getBodyInverseInertia = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::applyBuoyancy), decltype(&Simulation3DProvider::applyBuoyancy)>; }) {
            made.applyBuoyancy = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::takeBodyForces), decltype(&Simulation3DProvider::takeBodyForces)>; }) {
            made.takeBodyForces = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::addIgnoredPair), decltype(&Simulation3DProvider::addIgnoredPair)>; }) {
            made.addIgnoredPair = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::removeIgnoredPair), decltype(&Simulation3DProvider::removeIgnoredPair)>; }) {
            made.removeIgnoredPair = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::readJointRows), decltype(&Simulation3DProvider::readJointRows)>; }) {
            made.readJointRows = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::markJointSolved), decltype(&Simulation3DProvider::markJointSolved)>; }) {
            made.markJointSolved = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::getChildCount), decltype(&Simulation3DProvider::getChildCount)>; }) {
            made.getChildCount = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::addChild), decltype(&Simulation3DProvider::addChild)>; }) {
            made.addChild = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::removeChild), decltype(&Simulation3DProvider::removeChild)>; }) {
            made.removeChild = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::setChildTransform), decltype(&Simulation3DProvider::setChildTransform)>; }) {
            made.setChildTransform = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::addJoint), decltype(&Simulation3DProvider::addJoint)>; }) {
            made.addJoint = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::destroyJoint), decltype(&Simulation3DProvider::destroyJoint)>; }) {
            made.destroyJoint = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::isJointValid), decltype(&Simulation3DProvider::isJointValid)>; }) {
            made.isJointValid = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::getJointType), decltype(&Simulation3DProvider::getJointType)>; }) {
            made.getJointType = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::getJointBodies), decltype(&Simulation3DProvider::getJointBodies)>; }) {
            made.getJointBodies = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::isJointEnabled), decltype(&Simulation3DProvider::isJointEnabled)>; }) {
            made.isJointEnabled = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::enableJoint), decltype(&Simulation3DProvider::enableJoint)>; }) {
            made.enableJoint = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::disableJoint), decltype(&Simulation3DProvider::disableJoint)>; }) {
            made.disableJoint = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::getJointPriority), decltype(&Simulation3DProvider::getJointPriority)>; }) {
            made.getJointPriority = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::setJointPriority), decltype(&Simulation3DProvider::setJointPriority)>; }) {
            made.setJointPriority = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::getJointLoad), decltype(&Simulation3DProvider::getJointLoad)>; }) {
            made.getJointLoad = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::getJointValue), decltype(&Simulation3DProvider::getJointValue)>; }) {
            made.getJointValue = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::setJointValue), decltype(&Simulation3DProvider::setJointValue)>; }) {
            made.setJointValue = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::setJointLimits), decltype(&Simulation3DProvider::setJointLimits)>; }) {
            made.setJointLimits = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::getLimitSpring), decltype(&Simulation3DProvider::getLimitSpring)>; }) {
            made.getLimitSpring = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::setLimitSpring), decltype(&Simulation3DProvider::setLimitSpring)>; }) {
            made.setLimitSpring = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::getJointMotor), decltype(&Simulation3DProvider::getJointMotor)>; }) {
            made.getJointMotor = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::setJointMotor), decltype(&Simulation3DProvider::setJointMotor)>; }) {
            made.setJointMotor = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::getTargetRotation), decltype(&Simulation3DProvider::getTargetRotation)>; }) {
            made.getTargetRotation = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::setTargetRotation), decltype(&Simulation3DProvider::setTargetRotation)>; }) {
            made.setTargetRotation = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::getTargetAngularVelocity), decltype(&Simulation3DProvider::getTargetAngularVelocity)>; }) {
            made.getTargetAngularVelocity = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::setTargetAngularVelocity), decltype(&Simulation3DProvider::setTargetAngularVelocity)>; }) {
            made.setTargetAngularVelocity = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::getJointAxis), decltype(&Simulation3DProvider::getJointAxis)>; }) {
            made.getJointAxis = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::setJointAxis), decltype(&Simulation3DProvider::setJointAxis)>; }) {
            made.setJointAxis = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::createCharacter), decltype(&Simulation3DProvider::createCharacter)>; }) {
            made.createCharacter = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::createRigidCharacter), decltype(&Simulation3DProvider::createRigidCharacter)>; }) {
            made.createRigidCharacter = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::createWheeledVehicle), decltype(&Simulation3DProvider::createWheeledVehicle)>; }) {
            made.createWheeledVehicle = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::createTrackedVehicle), decltype(&Simulation3DProvider::createTrackedVehicle)>; }) {
            made.createTrackedVehicle = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::addSoftBody), decltype(&Simulation3DProvider::addSoftBody)>; }) {
            made.addSoftBody = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::destroySoftBody), decltype(&Simulation3DProvider::destroySoftBody)>; }) {
            made.destroySoftBody = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::isSoftBodyValid), decltype(&Simulation3DProvider::isSoftBodyValid)>; }) {
            made.isSoftBodyValid = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::getSoftBodyBounds), decltype(&Simulation3DProvider::getSoftBodyBounds)>; }) {
            made.getSoftBodyBounds = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::isSoftBodyAwake), decltype(&Simulation3DProvider::isSoftBodyAwake)>; }) {
            made.isSoftBodyAwake = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::wakeSoftBody), decltype(&Simulation3DProvider::wakeSoftBody)>; }) {
            made.wakeSoftBody = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::sleepSoftBody), decltype(&Simulation3DProvider::sleepSoftBody)>; }) {
            made.sleepSoftBody = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::getSoftBodyIterations), decltype(&Simulation3DProvider::getSoftBodyIterations)>; }) {
            made.getSoftBodyIterations = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::setSoftBodyIterations), decltype(&Simulation3DProvider::setSoftBodyIterations)>; }) {
            made.setSoftBodyIterations = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::getSoftBodyValue), decltype(&Simulation3DProvider::getSoftBodyValue)>; }) {
            made.getSoftBodyValue = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::setSoftBodyValue), decltype(&Simulation3DProvider::setSoftBodyValue)>; }) {
            made.setSoftBodyValue = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::getSoftBodyFilter), decltype(&Simulation3DProvider::getSoftBodyFilter)>; }) {
            made.getSoftBodyFilter = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::setSoftBodyFilter), decltype(&Simulation3DProvider::setSoftBodyFilter)>; }) {
            made.setSoftBodyFilter = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::readSoftBodyVertices), decltype(&Simulation3DProvider::readSoftBodyVertices)>; }) {
            made.readSoftBodyVertices = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::writeSoftBodyVelocities), decltype(&Simulation3DProvider::writeSoftBodyVelocities)>; }) {
            made.writeSoftBodyVelocities = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::isSoftBodyVertexPinned), decltype(&Simulation3DProvider::isSoftBodyVertexPinned)>; }) {
            made.isSoftBodyVertexPinned = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::pinSoftBodyVertex), decltype(&Simulation3DProvider::pinSoftBodyVertex)>; }) {
            made.pinSoftBodyVertex = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::unpinSoftBodyVertex), decltype(&Simulation3DProvider::unpinSoftBodyVertex)>; }) {
            made.unpinSoftBodyVertex = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::moveSoftBodyVertex), decltype(&Simulation3DProvider::moveSoftBodyVertex)>; }) {
            made.moveSoftBodyVertex = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::blowSoftBody), decltype(&Simulation3DProvider::blowSoftBody)>; }) {
            made.blowSoftBody = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::skinSoftBody), decltype(&Simulation3DProvider::skinSoftBody)>; }) {
            made.skinSoftBody = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::collectSoftBodies), decltype(&Simulation3DProvider::collectSoftBodies)>; }) {
            made.collectSoftBodies = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::collectJoints), decltype(&Simulation3DProvider::collectJoints)>; }) {
            made.collectJoints = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::castRay), decltype(&Simulation3DProvider::castRay)>; }) {
            made.castRay = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::castRayAll), decltype(&Simulation3DProvider::castRayAll)>; }) {
            made.castRayAll = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::castShape), decltype(&Simulation3DProvider::castShape)>; }) {
            made.castShape = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::castShapeAll), decltype(&Simulation3DProvider::castShapeAll)>; }) {
            made.castShapeAll = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::collideShape), decltype(&Simulation3DProvider::collideShape)>; }) {
            made.collideShape = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::collideContacts), decltype(&Simulation3DProvider::collideContacts)>; }) {
            made.collideContacts = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::queryPoint), decltype(&Simulation3DProvider::queryPoint)>; }) {
            made.queryPoint = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::querySphere), decltype(&Simulation3DProvider::querySphere)>; }) {
            made.querySphere = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::queryBox), decltype(&Simulation3DProvider::queryBox)>; }) {
            made.queryBox = nullptr;
        }
        return made;
    }

    template <typename Implementation> [[nodiscard]] static const HaylenPhysics3DSimulation3DTable& getTable() noexcept {
        static constexpr HaylenPhysics3DSimulation3DTable made = makeTable<Implementation>();
        return made;
    }

    const HaylenPhysics3DSimulation3DTable* table;
};

} // namespace haylen::physics3d
