// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `f94c0b2f33c28dcbcfb51a2eb82c28e3d242209bf10ff4f36ad7684432f7f744`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/2d/physics/CharacterMotion2DClient.hpp"
#include "haylen/2d/physics/ContactFilter2DClient.hpp"
#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// The base of an implementation of `haylen.physics2d.Simulation2D`, whose object fills the table of the contract with the functions of the class.
class Simulation2DProvider {
  public:
    virtual ~Simulation2DProvider() = default;

    Simulation2DProvider(const Simulation2DProvider&) = delete;
    Simulation2DProvider& operator=(const Simulation2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Simulation2DClient getClient() noexcept {
        return Simulation2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Simulation2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Simulation2DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void step(float deltaSeconds) noexcept = 0;
    virtual void readEvents(Simulation2DClient::Event kind, HaylenSink contacts) noexcept = 0;
    virtual void readJointBreaks(HaylenSink breaks) noexcept = 0;
    virtual void readMoves(HaylenSink moves) noexcept = 0;
    virtual void setContactFilter(ContactFilter2DClient filter) noexcept = 0;
    virtual void configure(const Simulation2DClient::Settings& options) = 0;
    [[nodiscard]] virtual Simulation2DClient::Settings getSettings() noexcept = 0;
    virtual void wakeAll() noexcept = 0;
    [[nodiscard]] virtual Simulation2DClient::Stats getStats() noexcept = 0;
    [[nodiscard]] virtual std::uint64_t getActiveBodyCount() noexcept = 0;
    virtual void drawDebug(haylen::debug::DebugDrawClient target) noexcept = 0;
    [[nodiscard]] virtual std::uint64_t computeStateHash() noexcept = 0;
    virtual void saveState(HaylenSink bytes) noexcept = 0;
    [[nodiscard]] virtual bool restoreState(std::span<const std::byte> state) noexcept = 0;
    [[nodiscard]] virtual std::uint64_t computeLayoutHash() noexcept = 0;
    [[nodiscard]] virtual HaylenHandle addBody(const Simulation2DClient::BodyOptions& options) = 0;
    virtual void destroyBody(HaylenHandle body) noexcept = 0;
    [[nodiscard]] virtual bool isBodyValid(HaylenHandle body) noexcept = 0;
    [[nodiscard]] virtual std::uint64_t getBodySlot(HaylenHandle body) noexcept = 0;
    [[nodiscard]] virtual Simulation2DClient::BodyType getBodyType(HaylenHandle body) noexcept = 0;
    virtual void setBodyType(HaylenHandle body, Simulation2DClient::BodyType value) noexcept = 0;
    [[nodiscard]] virtual Simulation2DClient::BodyTransform getBodyTransform(HaylenHandle body) noexcept = 0;
    virtual void setBodyTransform(HaylenHandle body, const Simulation2DClient::BodyTransform& value) = 0;
    virtual void moveBody(HaylenHandle body, const Simulation2DClient::BodyTransform& target, float seconds) = 0;
    [[nodiscard]] virtual haylen::math::Vec2 getBodyVector(HaylenHandle body, Simulation2DClient::BodyVector which) noexcept = 0;
    virtual void setBodyLinearVelocity(HaylenHandle body, haylen::math::Vec2 value) noexcept = 0;
    [[nodiscard]] virtual float getBodyValue(HaylenHandle body, Simulation2DClient::BodyValue which) noexcept = 0;
    virtual void setBodyValue(HaylenHandle body, Simulation2DClient::BodyValue which, float value) noexcept = 0;
    [[nodiscard]] virtual bool hasBodyFlag(HaylenHandle body, Simulation2DClient::BodyFlag which) noexcept = 0;
    virtual void enableBodyFlag(HaylenHandle body, Simulation2DClient::BodyFlag which) noexcept = 0;
    virtual void disableBodyFlag(HaylenHandle body, Simulation2DClient::BodyFlag which) noexcept = 0;
    [[nodiscard]] virtual bool hasFastRotation(HaylenHandle body) noexcept = 0;
    [[nodiscard]] virtual Simulation2DClient::MotionLocks getMotionLocks(HaylenHandle body) noexcept = 0;
    virtual void setMotionLocks(HaylenHandle body, const Simulation2DClient::MotionLocks& value) = 0;
    [[nodiscard]] virtual Simulation2DClient::MassData getMassData(HaylenHandle body) noexcept = 0;
    virtual void setMassData(HaylenHandle body, const Simulation2DClient::MassData& value) = 0;
    virtual void resetMass(HaylenHandle body) noexcept = 0;
    [[nodiscard]] virtual haylen::math::Vec2 getVelocityAt(HaylenHandle body, haylen::math::Vec2 point) noexcept = 0;
    virtual void pushBody(HaylenHandle body, const Simulation2DClient::Push& push) = 0;
    virtual void turnBody(HaylenHandle body, const Simulation2DClient::Turn& turn) = 0;
    virtual void setDroppingThrough(HaylenHandle body, float seconds) noexcept = 0;
    [[nodiscard]] virtual bool isDroppingThrough(HaylenHandle body) noexcept = 0;
    virtual void setBodyShape(HaylenHandle body, const Simulation2DClient::BodyShape& shape) = 0;
    virtual void addChild(HaylenHandle body, HaylenHandle compound) = 0;
    virtual void removeChild(HaylenHandle body, HaylenHandle compound, std::uint32_t index) noexcept = 0;
    virtual void collectOverlaps(HaylenHandle body, HaylenSink bodies) noexcept = 0;
    [[nodiscard]] virtual haylen::math::Rect2D getBodyBounds(HaylenHandle body) noexcept = 0;
    virtual void readBodyContacts(HaylenHandle body, HaylenSink contacts) noexcept = 0;
    [[nodiscard]] virtual bool isTouching(HaylenHandle body) noexcept = 0;
    virtual void readBodyOutlines(HaylenHandle body, HaylenSink outlines) noexcept = 0;
    virtual void readParts(HaylenHandle body, Simulation2DClient::Space space, HaylenSink parts) noexcept = 0;
    virtual void overlapParts(haylen::math::Rect2D area, Simulation2DClient::Space space, HaylenSink parts) noexcept = 0;
    virtual void applyWind(HaylenHandle part, const Simulation2DClient::Wind& wind) = 0;
    [[nodiscard]] virtual Simulation2DClient::ClosestPoint getClosestPoint(HaylenHandle body, haylen::math::Vec2 point) noexcept = 0;
    [[nodiscard]] virtual bool isSolidPolygon(std::span<const HaylenVec2> points) noexcept = 0;
    [[nodiscard]] virtual haylen::math::Vec2 toWorldPoint(HaylenHandle body, haylen::math::Vec2 local) noexcept = 0;
    [[nodiscard]] virtual haylen::math::Vec2 toLocalPoint(HaylenHandle body, haylen::math::Vec2 point) noexcept = 0;
    [[nodiscard]] virtual haylen::math::Vec2 toWorldVector(HaylenHandle body, haylen::math::Vec2 local) noexcept = 0;
    [[nodiscard]] virtual HaylenHandle addJoint(const Simulation2DClient::JointOptions& options) = 0;
    virtual void destroyJoint(HaylenHandle joint) noexcept = 0;
    [[nodiscard]] virtual bool isJointValid(HaylenHandle joint) noexcept = 0;
    [[nodiscard]] virtual Simulation2DClient::JointType getJointType(HaylenHandle joint) noexcept = 0;
    [[nodiscard]] virtual Simulation2DClient::JointBodies getJointBodies(HaylenHandle joint) noexcept = 0;
    virtual void collectBodyJoints(HaylenHandle body, HaylenSink joints) noexcept = 0;
    [[nodiscard]] virtual float getJointValue(HaylenHandle joint, Simulation2DClient::JointValue which) noexcept = 0;
    virtual void setJointValue(HaylenHandle joint, Simulation2DClient::JointValue which, float value) noexcept = 0;
    [[nodiscard]] virtual haylen::math::Vec2 getJointVector(HaylenHandle joint, Simulation2DClient::JointVector which) noexcept = 0;
    virtual void setJointVector(HaylenHandle joint, Simulation2DClient::JointVector which, haylen::math::Vec2 value) noexcept = 0;
    [[nodiscard]] virtual Simulation2DClient::Load getJointLoad(HaylenHandle joint) noexcept = 0;
    [[nodiscard]] virtual Simulation2DClient::Spring getConstraintSpring(HaylenHandle joint) noexcept = 0;
    virtual void setConstraintSpring(HaylenHandle joint, const Simulation2DClient::Spring& value) = 0;
    [[nodiscard]] virtual Simulation2DClient::Spring getJointSpring(HaylenHandle joint) noexcept = 0;
    virtual void setJointSpring(HaylenHandle joint, const Simulation2DClient::Spring& value) = 0;
    [[nodiscard]] virtual Simulation2DClient::Motor getJointMotor(HaylenHandle joint) noexcept = 0;
    virtual void setJointMotor(HaylenHandle joint, const Simulation2DClient::Motor& value) = 0;
    virtual void setJointLimits(HaylenHandle joint, float lower, float upper) noexcept = 0;
    [[nodiscard]] virtual CharacterMotion2DClient createCharacter(HaylenHandle body, const Simulation2DClient::CharacterOptions& options) = 0;
    [[nodiscard]] virtual Simulation2DClient::Hit castRay(const Simulation2DClient::Ray& ray, Simulation2DClient::Collect collect, const Simulation2DClient::QueryFilter& filter) = 0;
    virtual void castRayAll(const Simulation2DClient::Ray& ray, const Simulation2DClient::QueryFilter& filter, HaylenSink hits) = 0;
    [[nodiscard]] virtual Simulation2DClient::Hit castShape(const Simulation2DClient::ShapeCast& cast, Simulation2DClient::Collect collect, const Simulation2DClient::QueryFilter& filter) = 0;
    virtual void castShapeAll(const Simulation2DClient::ShapeCast& cast, const Simulation2DClient::QueryFilter& filter, HaylenSink hits) = 0;
    virtual void overlapShape(HaylenHandle shape, const Simulation2DClient::BodyTransform& transform, const Simulation2DClient::QueryFilter& filter, HaylenSink bodies) = 0;
    virtual void queryPoint(haylen::math::Vec2 point, const Simulation2DClient::QueryFilter& filter, HaylenSink bodies) = 0;
    virtual void queryCircle(const Simulation2DClient::Circle& circle, const Simulation2DClient::QueryFilter& filter, HaylenSink bodies) = 0;
    virtual void queryRect(haylen::math::Rect2D area, const Simulation2DClient::QueryFilter& filter, HaylenSink bodies) = 0;
    virtual void pick(haylen::math::Vec2 point, float radius, const Simulation2DClient::QueryFilter& filter, HaylenSink bodies) = 0;
    virtual void findBodies(const Simulation2DClient::Search& search, HaylenSink found) = 0;
    [[nodiscard]] virtual HaylenHandle castLine(const Simulation2DClient::Line& line) = 0;
    [[nodiscard]] virtual std::uint32_t getBodyCategory(HaylenHandle body) noexcept = 0;
    virtual void release() noexcept = 0;

  protected:
    Simulation2DProvider() = default;

  private:
    static void stepEntry(void* self, float deltaSeconds) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation2DProvider*>(self)->step(deltaSeconds); });
    }

    static void readEventsEntry(void* self, uint32_t kind, HaylenSink contacts) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation2DProvider*>(self)->readEvents(static_cast<Simulation2DClient::Event>(kind), contacts); });
    }

    static void readJointBreaksEntry(void* self, HaylenSink breaks) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation2DProvider*>(self)->readJointBreaks(breaks); });
    }

    static void readMovesEntry(void* self, HaylenSink moves) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation2DProvider*>(self)->readMoves(moves); });
    }

    static void setContactFilterEntry(void* self, HaylenObject filter) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation2DProvider*>(self)->setContactFilter(ContactFilter2DClient(filter)); });
    }

    static HaylenResult configureEntry(void* self, const HaylenPhysics2DSimulation2DSettings* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation2DClient::kName, "configure", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS2D_SIMULATION2D_SETTINGS_TYPE, "haylen.physics2d.Simulation2D.Settings"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "configure");
            static_cast<Simulation2DProvider*>(self)->configure(Simulation2DClient::Settings::fromC(*options));
        });
        // clang-format on
    }

    static void getSettingsEntry(void* self, HaylenPhysics2DSimulation2DSettings* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = Simulation2DClient::Settings::toC(static_cast<Simulation2DProvider*>(self)->getSettings()); });
    }

    static void wakeAllEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation2DProvider*>(self)->wakeAll(); });
    }

    static void getStatsEntry(void* self, HaylenPhysics2DSimulation2DStats* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = Simulation2DClient::Stats::toC(static_cast<Simulation2DProvider*>(self)->getStats()); });
    }

    static uint64_t getActiveBodyCountEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation2DProvider*>(self)->getActiveBodyCount(); });
    }

    static void drawDebugEntry(void* self, HaylenObject target) noexcept {
        // clang-format off
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Simulation2DClient::kName, "drawDebug", {}}, [&]() noexcept -> void {
            if (!haylen::core::ContractArguments::admit(target, Simulation2DClient::kName, "drawDebug", "target")) {
                return;
            }
            static_cast<Simulation2DProvider*>(self)->drawDebug(haylen::debug::DebugDrawClient(target));
        });
        // clang-format on
    }

    static uint64_t computeStateHashEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation2DProvider*>(self)->computeStateHash(); });
    }

    static void saveStateEntry(void* self, HaylenSink bytes) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation2DProvider*>(self)->saveState(bytes); });
    }

    static bool restoreStateEntry(void* self, HaylenBytes state) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation2DProvider*>(self)->restoreState(haylen::core::ContractValues::fromC(state)); });
    }

    static uint64_t computeLayoutHashEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation2DProvider*>(self)->computeLayoutHash(); });
    }

    static HaylenResult addBodyEntry(void* self, const HaylenPhysics2DSimulation2DBodyOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation2DClient::kName, "addBody", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS2D_SIMULATION2D_BODY_OPTIONS_TYPE, "haylen.physics2d.Simulation2D.BodyOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "addBody");
            *result = static_cast<Simulation2DProvider*>(self)->addBody(Simulation2DClient::BodyOptions::fromC(*options));
        });
        // clang-format on
    }

    static void destroyBodyEntry(void* self, HaylenHandle body) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation2DProvider*>(self)->destroyBody(body); });
    }

    static bool isBodyValidEntry(void* self, HaylenHandle body) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation2DProvider*>(self)->isBodyValid(body); });
    }

    static uint64_t getBodySlotEntry(void* self, HaylenHandle body) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation2DProvider*>(self)->getBodySlot(body); });
    }

    static uint32_t getBodyTypeEntry(void* self, HaylenHandle body) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<std::uint32_t>(static_cast<Simulation2DProvider*>(self)->getBodyType(body)); });
    }

    static void setBodyTypeEntry(void* self, HaylenHandle body, uint32_t value) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation2DProvider*>(self)->setBodyType(body, static_cast<Simulation2DClient::BodyType>(value)); });
    }

    static void getBodyTransformEntry(void* self, HaylenHandle body, HaylenPhysics2DSimulation2DBodyTransform* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = Simulation2DClient::BodyTransform::toC(static_cast<Simulation2DProvider*>(self)->getBodyTransform(body)); });
    }

    static HaylenResult setBodyTransformEntry(void* self, HaylenHandle body, const HaylenPhysics2DSimulation2DBodyTransform* value, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation2DClient::kName, "setBodyTransform", {{value == nullptr ? nullptr : &value->header, HAYLEN_PHYSICS2D_SIMULATION2D_BODY_TRANSFORM_TYPE, "haylen.physics2d.Simulation2D.BodyTransform"}}}, [&] {
            haylen::core::ContractChain::requireKnown(value->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "setBodyTransform");
            static_cast<Simulation2DProvider*>(self)->setBodyTransform(body, Simulation2DClient::BodyTransform::fromC(*value));
        });
        // clang-format on
    }

    static HaylenResult moveBodyEntry(void* self, HaylenHandle body, const HaylenPhysics2DSimulation2DBodyTransform* target, float seconds, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation2DClient::kName, "moveBody", {{target == nullptr ? nullptr : &target->header, HAYLEN_PHYSICS2D_SIMULATION2D_BODY_TRANSFORM_TYPE, "haylen.physics2d.Simulation2D.BodyTransform"}}}, [&] {
            haylen::core::ContractChain::requireKnown(target->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "moveBody");
            static_cast<Simulation2DProvider*>(self)->moveBody(body, Simulation2DClient::BodyTransform::fromC(*target), seconds);
        });
        // clang-format on
    }

    static HaylenVec2 getBodyVectorEntry(void* self, HaylenHandle body, uint32_t which) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return haylen::core::ContractValues::toC(static_cast<Simulation2DProvider*>(self)->getBodyVector(body, static_cast<Simulation2DClient::BodyVector>(which))); });
    }

    static void setBodyLinearVelocityEntry(void* self, HaylenHandle body, HaylenVec2 value) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation2DProvider*>(self)->setBodyLinearVelocity(body, haylen::core::ContractValues::fromC(value)); });
    }

    static float getBodyValueEntry(void* self, HaylenHandle body, uint32_t which) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation2DProvider*>(self)->getBodyValue(body, static_cast<Simulation2DClient::BodyValue>(which)); });
    }

    static void setBodyValueEntry(void* self, HaylenHandle body, uint32_t which, float value) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation2DProvider*>(self)->setBodyValue(body, static_cast<Simulation2DClient::BodyValue>(which), value); });
    }

    static bool hasBodyFlagEntry(void* self, HaylenHandle body, uint32_t which) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation2DProvider*>(self)->hasBodyFlag(body, static_cast<Simulation2DClient::BodyFlag>(which)); });
    }

    static void enableBodyFlagEntry(void* self, HaylenHandle body, uint32_t which) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation2DProvider*>(self)->enableBodyFlag(body, static_cast<Simulation2DClient::BodyFlag>(which)); });
    }

    static void disableBodyFlagEntry(void* self, HaylenHandle body, uint32_t which) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation2DProvider*>(self)->disableBodyFlag(body, static_cast<Simulation2DClient::BodyFlag>(which)); });
    }

    static bool hasFastRotationEntry(void* self, HaylenHandle body) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation2DProvider*>(self)->hasFastRotation(body); });
    }

    static void getMotionLocksEntry(void* self, HaylenHandle body, HaylenPhysics2DSimulation2DMotionLocks* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = Simulation2DClient::MotionLocks::toC(static_cast<Simulation2DProvider*>(self)->getMotionLocks(body)); });
    }

    static HaylenResult setMotionLocksEntry(void* self, HaylenHandle body, const HaylenPhysics2DSimulation2DMotionLocks* value, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation2DClient::kName, "setMotionLocks", {{value == nullptr ? nullptr : &value->header, HAYLEN_PHYSICS2D_SIMULATION2D_MOTION_LOCKS_TYPE, "haylen.physics2d.Simulation2D.MotionLocks"}}}, [&] {
            haylen::core::ContractChain::requireKnown(value->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "setMotionLocks");
            static_cast<Simulation2DProvider*>(self)->setMotionLocks(body, Simulation2DClient::MotionLocks::fromC(*value));
        });
        // clang-format on
    }

    static void getMassDataEntry(void* self, HaylenHandle body, HaylenPhysics2DSimulation2DMassData* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = Simulation2DClient::MassData::toC(static_cast<Simulation2DProvider*>(self)->getMassData(body)); });
    }

    static HaylenResult setMassDataEntry(void* self, HaylenHandle body, const HaylenPhysics2DSimulation2DMassData* value, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation2DClient::kName, "setMassData", {{value == nullptr ? nullptr : &value->header, HAYLEN_PHYSICS2D_SIMULATION2D_MASS_DATA_TYPE, "haylen.physics2d.Simulation2D.MassData"}}}, [&] {
            haylen::core::ContractChain::requireKnown(value->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "setMassData");
            static_cast<Simulation2DProvider*>(self)->setMassData(body, Simulation2DClient::MassData::fromC(*value));
        });
        // clang-format on
    }

    static void resetMassEntry(void* self, HaylenHandle body) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation2DProvider*>(self)->resetMass(body); });
    }

    static HaylenVec2 getVelocityAtEntry(void* self, HaylenHandle body, HaylenVec2 point) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return haylen::core::ContractValues::toC(static_cast<Simulation2DProvider*>(self)->getVelocityAt(body, haylen::core::ContractValues::fromC(point))); });
    }

    static HaylenResult pushBodyEntry(void* self, HaylenHandle body, const HaylenPhysics2DSimulation2DPush* push, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation2DClient::kName, "pushBody", {{push == nullptr ? nullptr : &push->header, HAYLEN_PHYSICS2D_SIMULATION2D_PUSH_TYPE, "haylen.physics2d.Simulation2D.Push"}}}, [&] {
            haylen::core::ContractChain::requireKnown(push->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "pushBody");
            static_cast<Simulation2DProvider*>(self)->pushBody(body, Simulation2DClient::Push::fromC(*push));
        });
        // clang-format on
    }

    static HaylenResult turnBodyEntry(void* self, HaylenHandle body, const HaylenPhysics2DSimulation2DTurn* turn, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation2DClient::kName, "turnBody", {{turn == nullptr ? nullptr : &turn->header, HAYLEN_PHYSICS2D_SIMULATION2D_TURN_TYPE, "haylen.physics2d.Simulation2D.Turn"}}}, [&] {
            haylen::core::ContractChain::requireKnown(turn->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "turnBody");
            static_cast<Simulation2DProvider*>(self)->turnBody(body, Simulation2DClient::Turn::fromC(*turn));
        });
        // clang-format on
    }

    static void setDroppingThroughEntry(void* self, HaylenHandle body, float seconds) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation2DProvider*>(self)->setDroppingThrough(body, seconds); });
    }

    static bool isDroppingThroughEntry(void* self, HaylenHandle body) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation2DProvider*>(self)->isDroppingThrough(body); });
    }

    static HaylenResult setBodyShapeEntry(void* self, HaylenHandle body, const HaylenPhysics2DSimulation2DBodyShape* shape, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation2DClient::kName, "setBodyShape", {{shape == nullptr ? nullptr : &shape->header, HAYLEN_PHYSICS2D_SIMULATION2D_BODY_SHAPE_TYPE, "haylen.physics2d.Simulation2D.BodyShape"}}}, [&] {
            haylen::core::ContractChain::requireKnown(shape->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "setBodyShape");
            static_cast<Simulation2DProvider*>(self)->setBodyShape(body, Simulation2DClient::BodyShape::fromC(*shape));
        });
        // clang-format on
    }

    static HaylenResult addChildEntry(void* self, HaylenHandle body, HaylenHandle compound, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<Simulation2DProvider*>(self)->addChild(body, compound); });
    }

    static void removeChildEntry(void* self, HaylenHandle body, HaylenHandle compound, uint32_t index) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation2DProvider*>(self)->removeChild(body, compound, index); });
    }

    static void collectOverlapsEntry(void* self, HaylenHandle body, HaylenSink bodies) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation2DProvider*>(self)->collectOverlaps(body, bodies); });
    }

    static HaylenRect getBodyBoundsEntry(void* self, HaylenHandle body) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return haylen::core::ContractValues::toC(static_cast<Simulation2DProvider*>(self)->getBodyBounds(body)); });
    }

    static void readBodyContactsEntry(void* self, HaylenHandle body, HaylenSink contacts) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation2DProvider*>(self)->readBodyContacts(body, contacts); });
    }

    static bool isTouchingEntry(void* self, HaylenHandle body) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation2DProvider*>(self)->isTouching(body); });
    }

    static void readBodyOutlinesEntry(void* self, HaylenHandle body, HaylenSink outlines) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation2DProvider*>(self)->readBodyOutlines(body, outlines); });
    }

    static void readPartsEntry(void* self, HaylenHandle body, uint32_t space, HaylenSink parts) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation2DProvider*>(self)->readParts(body, static_cast<Simulation2DClient::Space>(space), parts); });
    }

    static void overlapPartsEntry(void* self, HaylenRect area, uint32_t space, HaylenSink parts) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation2DProvider*>(self)->overlapParts(haylen::core::ContractValues::fromC(area), static_cast<Simulation2DClient::Space>(space), parts); });
    }

    static HaylenResult applyWindEntry(void* self, HaylenHandle part, const HaylenPhysics2DSimulation2DWind* wind, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation2DClient::kName, "applyWind", {{wind == nullptr ? nullptr : &wind->header, HAYLEN_PHYSICS2D_SIMULATION2D_WIND_TYPE, "haylen.physics2d.Simulation2D.Wind"}}}, [&] {
            haylen::core::ContractChain::requireKnown(wind->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "applyWind");
            static_cast<Simulation2DProvider*>(self)->applyWind(part, Simulation2DClient::Wind::fromC(*wind));
        });
        // clang-format on
    }

    static void getClosestPointEntry(void* self, HaylenHandle body, HaylenVec2 point, HaylenPhysics2DSimulation2DClosestPoint* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = Simulation2DClient::ClosestPoint::toC(static_cast<Simulation2DProvider*>(self)->getClosestPoint(body, haylen::core::ContractValues::fromC(point))); });
    }

    static bool isSolidPolygonEntry(void* self, const HaylenVec2* points, size_t pointsCount) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation2DProvider*>(self)->isSolidPolygon(pointsCount == 0 ? std::span<const HaylenVec2>() : std::span<const HaylenVec2>(points, pointsCount)); });
    }

    static HaylenVec2 toWorldPointEntry(void* self, HaylenHandle body, HaylenVec2 local) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return haylen::core::ContractValues::toC(static_cast<Simulation2DProvider*>(self)->toWorldPoint(body, haylen::core::ContractValues::fromC(local))); });
    }

    static HaylenVec2 toLocalPointEntry(void* self, HaylenHandle body, HaylenVec2 point) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return haylen::core::ContractValues::toC(static_cast<Simulation2DProvider*>(self)->toLocalPoint(body, haylen::core::ContractValues::fromC(point))); });
    }

    static HaylenVec2 toWorldVectorEntry(void* self, HaylenHandle body, HaylenVec2 local) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return haylen::core::ContractValues::toC(static_cast<Simulation2DProvider*>(self)->toWorldVector(body, haylen::core::ContractValues::fromC(local))); });
    }

    static HaylenResult addJointEntry(void* self, const HaylenPhysics2DSimulation2DJointOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation2DClient::kName, "addJoint", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_OPTIONS_TYPE, "haylen.physics2d.Simulation2D.JointOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "addJoint");
            *result = static_cast<Simulation2DProvider*>(self)->addJoint(Simulation2DClient::JointOptions::fromC(*options));
        });
        // clang-format on
    }

    static void destroyJointEntry(void* self, HaylenHandle joint) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation2DProvider*>(self)->destroyJoint(joint); });
    }

    static bool isJointValidEntry(void* self, HaylenHandle joint) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation2DProvider*>(self)->isJointValid(joint); });
    }

    static uint32_t getJointTypeEntry(void* self, HaylenHandle joint) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<std::uint32_t>(static_cast<Simulation2DProvider*>(self)->getJointType(joint)); });
    }

    static void getJointBodiesEntry(void* self, HaylenHandle joint, HaylenPhysics2DSimulation2DJointBodies* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = Simulation2DClient::JointBodies::toC(static_cast<Simulation2DProvider*>(self)->getJointBodies(joint)); });
    }

    static void collectBodyJointsEntry(void* self, HaylenHandle body, HaylenSink joints) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation2DProvider*>(self)->collectBodyJoints(body, joints); });
    }

    static float getJointValueEntry(void* self, HaylenHandle joint, uint32_t which) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation2DProvider*>(self)->getJointValue(joint, static_cast<Simulation2DClient::JointValue>(which)); });
    }

    static void setJointValueEntry(void* self, HaylenHandle joint, uint32_t which, float value) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation2DProvider*>(self)->setJointValue(joint, static_cast<Simulation2DClient::JointValue>(which), value); });
    }

    static HaylenVec2 getJointVectorEntry(void* self, HaylenHandle joint, uint32_t which) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return haylen::core::ContractValues::toC(static_cast<Simulation2DProvider*>(self)->getJointVector(joint, static_cast<Simulation2DClient::JointVector>(which))); });
    }

    static void setJointVectorEntry(void* self, HaylenHandle joint, uint32_t which, HaylenVec2 value) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation2DProvider*>(self)->setJointVector(joint, static_cast<Simulation2DClient::JointVector>(which), haylen::core::ContractValues::fromC(value)); });
    }

    static void getJointLoadEntry(void* self, HaylenHandle joint, HaylenPhysics2DSimulation2DLoad* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = Simulation2DClient::Load::toC(static_cast<Simulation2DProvider*>(self)->getJointLoad(joint)); });
    }

    static void getConstraintSpringEntry(void* self, HaylenHandle joint, HaylenPhysics2DSimulation2DSpring* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = Simulation2DClient::Spring::toC(static_cast<Simulation2DProvider*>(self)->getConstraintSpring(joint)); });
    }

    static HaylenResult setConstraintSpringEntry(void* self, HaylenHandle joint, const HaylenPhysics2DSimulation2DSpring* value, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation2DClient::kName, "setConstraintSpring", {{value == nullptr ? nullptr : &value->header, HAYLEN_PHYSICS2D_SIMULATION2D_SPRING_TYPE, "haylen.physics2d.Simulation2D.Spring"}}}, [&] {
            haylen::core::ContractChain::requireKnown(value->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "setConstraintSpring");
            static_cast<Simulation2DProvider*>(self)->setConstraintSpring(joint, Simulation2DClient::Spring::fromC(*value));
        });
        // clang-format on
    }

    static void getJointSpringEntry(void* self, HaylenHandle joint, HaylenPhysics2DSimulation2DSpring* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = Simulation2DClient::Spring::toC(static_cast<Simulation2DProvider*>(self)->getJointSpring(joint)); });
    }

    static HaylenResult setJointSpringEntry(void* self, HaylenHandle joint, const HaylenPhysics2DSimulation2DSpring* value, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation2DClient::kName, "setJointSpring", {{value == nullptr ? nullptr : &value->header, HAYLEN_PHYSICS2D_SIMULATION2D_SPRING_TYPE, "haylen.physics2d.Simulation2D.Spring"}}}, [&] {
            haylen::core::ContractChain::requireKnown(value->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "setJointSpring");
            static_cast<Simulation2DProvider*>(self)->setJointSpring(joint, Simulation2DClient::Spring::fromC(*value));
        });
        // clang-format on
    }

    static void getJointMotorEntry(void* self, HaylenHandle joint, HaylenPhysics2DSimulation2DMotor* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = Simulation2DClient::Motor::toC(static_cast<Simulation2DProvider*>(self)->getJointMotor(joint)); });
    }

    static HaylenResult setJointMotorEntry(void* self, HaylenHandle joint, const HaylenPhysics2DSimulation2DMotor* value, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation2DClient::kName, "setJointMotor", {{value == nullptr ? nullptr : &value->header, HAYLEN_PHYSICS2D_SIMULATION2D_MOTOR_TYPE, "haylen.physics2d.Simulation2D.Motor"}}}, [&] {
            haylen::core::ContractChain::requireKnown(value->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "setJointMotor");
            static_cast<Simulation2DProvider*>(self)->setJointMotor(joint, Simulation2DClient::Motor::fromC(*value));
        });
        // clang-format on
    }

    static void setJointLimitsEntry(void* self, HaylenHandle joint, float lower, float upper) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation2DProvider*>(self)->setJointLimits(joint, lower, upper); });
    }

    static HaylenResult createCharacterEntry(void* self, HaylenHandle body, const HaylenPhysics2DSimulation2DCharacterOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation2DClient::kName, "createCharacter", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS2D_SIMULATION2D_CHARACTER_OPTIONS_TYPE, "haylen.physics2d.Simulation2D.CharacterOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "createCharacter");
            *result = static_cast<Simulation2DProvider*>(self)->createCharacter(body, Simulation2DClient::CharacterOptions::fromC(*options)).getObject();
        });
        // clang-format on
    }

    static HaylenResult castRayEntry(void* self, const HaylenPhysics2DSimulation2DRay* ray, uint32_t collect, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenPhysics2DSimulation2DHit* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation2DClient::kName, "castRay", {{ray == nullptr ? nullptr : &ray->header, HAYLEN_PHYSICS2D_SIMULATION2D_RAY_TYPE, "haylen.physics2d.Simulation2D.Ray"}, {filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS2D_SIMULATION2D_QUERY_FILTER_TYPE, "haylen.physics2d.Simulation2D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(ray->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "castRay");
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "castRay");
            *result = Simulation2DClient::Hit::toC(static_cast<Simulation2DProvider*>(self)->castRay(Simulation2DClient::Ray::fromC(*ray), static_cast<Simulation2DClient::Collect>(collect), Simulation2DClient::QueryFilter::fromC(*filter)));
        });
        // clang-format on
    }

    static HaylenResult castRayAllEntry(void* self, const HaylenPhysics2DSimulation2DRay* ray, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenSink hits, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation2DClient::kName, "castRayAll", {{ray == nullptr ? nullptr : &ray->header, HAYLEN_PHYSICS2D_SIMULATION2D_RAY_TYPE, "haylen.physics2d.Simulation2D.Ray"}, {filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS2D_SIMULATION2D_QUERY_FILTER_TYPE, "haylen.physics2d.Simulation2D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(ray->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "castRayAll");
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "castRayAll");
            static_cast<Simulation2DProvider*>(self)->castRayAll(Simulation2DClient::Ray::fromC(*ray), Simulation2DClient::QueryFilter::fromC(*filter), hits);
        });
        // clang-format on
    }

    static HaylenResult castShapeEntry(void* self, const HaylenPhysics2DSimulation2DShapeCast* cast, uint32_t collect, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenPhysics2DSimulation2DHit* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation2DClient::kName, "castShape", {{cast == nullptr ? nullptr : &cast->header, HAYLEN_PHYSICS2D_SIMULATION2D_SHAPE_CAST_TYPE, "haylen.physics2d.Simulation2D.ShapeCast"}, {filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS2D_SIMULATION2D_QUERY_FILTER_TYPE, "haylen.physics2d.Simulation2D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(cast->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "castShape");
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "castShape");
            *result = Simulation2DClient::Hit::toC(static_cast<Simulation2DProvider*>(self)->castShape(Simulation2DClient::ShapeCast::fromC(*cast), static_cast<Simulation2DClient::Collect>(collect), Simulation2DClient::QueryFilter::fromC(*filter)));
        });
        // clang-format on
    }

    static HaylenResult castShapeAllEntry(void* self, const HaylenPhysics2DSimulation2DShapeCast* cast, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenSink hits, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation2DClient::kName, "castShapeAll", {{cast == nullptr ? nullptr : &cast->header, HAYLEN_PHYSICS2D_SIMULATION2D_SHAPE_CAST_TYPE, "haylen.physics2d.Simulation2D.ShapeCast"}, {filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS2D_SIMULATION2D_QUERY_FILTER_TYPE, "haylen.physics2d.Simulation2D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(cast->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "castShapeAll");
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "castShapeAll");
            static_cast<Simulation2DProvider*>(self)->castShapeAll(Simulation2DClient::ShapeCast::fromC(*cast), Simulation2DClient::QueryFilter::fromC(*filter), hits);
        });
        // clang-format on
    }

    static HaylenResult overlapShapeEntry(void* self, HaylenHandle shape, const HaylenPhysics2DSimulation2DBodyTransform* transform, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenSink bodies, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation2DClient::kName, "overlapShape", {{transform == nullptr ? nullptr : &transform->header, HAYLEN_PHYSICS2D_SIMULATION2D_BODY_TRANSFORM_TYPE, "haylen.physics2d.Simulation2D.BodyTransform"}, {filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS2D_SIMULATION2D_QUERY_FILTER_TYPE, "haylen.physics2d.Simulation2D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(transform->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "overlapShape");
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "overlapShape");
            static_cast<Simulation2DProvider*>(self)->overlapShape(shape, Simulation2DClient::BodyTransform::fromC(*transform), Simulation2DClient::QueryFilter::fromC(*filter), bodies);
        });
        // clang-format on
    }

    static HaylenResult queryPointEntry(void* self, HaylenVec2 point, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenSink bodies, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation2DClient::kName, "queryPoint", {{filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS2D_SIMULATION2D_QUERY_FILTER_TYPE, "haylen.physics2d.Simulation2D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "queryPoint");
            static_cast<Simulation2DProvider*>(self)->queryPoint(haylen::core::ContractValues::fromC(point), Simulation2DClient::QueryFilter::fromC(*filter), bodies);
        });
        // clang-format on
    }

    static HaylenResult queryCircleEntry(void* self, const HaylenPhysics2DSimulation2DCircle* circle, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenSink bodies, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation2DClient::kName, "queryCircle", {{circle == nullptr ? nullptr : &circle->header, HAYLEN_PHYSICS2D_SIMULATION2D_CIRCLE_TYPE, "haylen.physics2d.Simulation2D.Circle"}, {filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS2D_SIMULATION2D_QUERY_FILTER_TYPE, "haylen.physics2d.Simulation2D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(circle->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "queryCircle");
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "queryCircle");
            static_cast<Simulation2DProvider*>(self)->queryCircle(Simulation2DClient::Circle::fromC(*circle), Simulation2DClient::QueryFilter::fromC(*filter), bodies);
        });
        // clang-format on
    }

    static HaylenResult queryRectEntry(void* self, HaylenRect area, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenSink bodies, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation2DClient::kName, "queryRect", {{filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS2D_SIMULATION2D_QUERY_FILTER_TYPE, "haylen.physics2d.Simulation2D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "queryRect");
            static_cast<Simulation2DProvider*>(self)->queryRect(haylen::core::ContractValues::fromC(area), Simulation2DClient::QueryFilter::fromC(*filter), bodies);
        });
        // clang-format on
    }

    static HaylenResult pickEntry(void* self, HaylenVec2 point, float radius, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenSink bodies, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation2DClient::kName, "pick", {{filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS2D_SIMULATION2D_QUERY_FILTER_TYPE, "haylen.physics2d.Simulation2D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "pick");
            static_cast<Simulation2DProvider*>(self)->pick(haylen::core::ContractValues::fromC(point), radius, Simulation2DClient::QueryFilter::fromC(*filter), bodies);
        });
        // clang-format on
    }

    static HaylenResult findBodiesEntry(void* self, const HaylenPhysics2DSimulation2DSearch* search, HaylenSink found, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation2DClient::kName, "findBodies", {{search == nullptr ? nullptr : &search->header, HAYLEN_PHYSICS2D_SIMULATION2D_SEARCH_TYPE, "haylen.physics2d.Simulation2D.Search"}}}, [&] {
            haylen::core::ContractChain::requireKnown(search->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "findBodies");
            static_cast<Simulation2DProvider*>(self)->findBodies(Simulation2DClient::Search::fromC(*search), found);
        });
        // clang-format on
    }

    static HaylenResult castLineEntry(void* self, const HaylenPhysics2DSimulation2DLine* line, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, Simulation2DClient::kName, "castLine", {{line == nullptr ? nullptr : &line->header, HAYLEN_PHYSICS2D_SIMULATION2D_LINE_TYPE, "haylen.physics2d.Simulation2D.Line"}}}, [&] {
            haylen::core::ContractChain::requireKnown(line->header.next, static_cast<Simulation2DProvider*>(self)->getKnownChains(), Simulation2DClient::kName, "castLine");
            *result = static_cast<Simulation2DProvider*>(self)->castLine(Simulation2DClient::Line::fromC(*line));
        });
        // clang-format on
    }

    static uint32_t getBodyCategoryEntry(void* self, HaylenHandle body) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<Simulation2DProvider*>(self)->getBodyCategory(body); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<Simulation2DProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenPhysics2DSimulation2DTable& getTable() noexcept {
        static constexpr HaylenPhysics2DSimulation2DTable table{.step = &Simulation2DProvider::stepEntry, .readEvents = &Simulation2DProvider::readEventsEntry, .readJointBreaks = &Simulation2DProvider::readJointBreaksEntry, .readMoves = &Simulation2DProvider::readMovesEntry, .setContactFilter = &Simulation2DProvider::setContactFilterEntry, .configure = &Simulation2DProvider::configureEntry, .getSettings = &Simulation2DProvider::getSettingsEntry, .wakeAll = &Simulation2DProvider::wakeAllEntry, .getStats = &Simulation2DProvider::getStatsEntry, .getActiveBodyCount = &Simulation2DProvider::getActiveBodyCountEntry, .drawDebug = &Simulation2DProvider::drawDebugEntry, .computeStateHash = &Simulation2DProvider::computeStateHashEntry, .saveState = &Simulation2DProvider::saveStateEntry, .restoreState = &Simulation2DProvider::restoreStateEntry, .computeLayoutHash = &Simulation2DProvider::computeLayoutHashEntry, .addBody = &Simulation2DProvider::addBodyEntry, .destroyBody = &Simulation2DProvider::destroyBodyEntry, .isBodyValid = &Simulation2DProvider::isBodyValidEntry, .getBodySlot = &Simulation2DProvider::getBodySlotEntry, .getBodyType = &Simulation2DProvider::getBodyTypeEntry, .setBodyType = &Simulation2DProvider::setBodyTypeEntry, .getBodyTransform = &Simulation2DProvider::getBodyTransformEntry, .setBodyTransform = &Simulation2DProvider::setBodyTransformEntry, .moveBody = &Simulation2DProvider::moveBodyEntry, .getBodyVector = &Simulation2DProvider::getBodyVectorEntry, .setBodyLinearVelocity = &Simulation2DProvider::setBodyLinearVelocityEntry, .getBodyValue = &Simulation2DProvider::getBodyValueEntry, .setBodyValue = &Simulation2DProvider::setBodyValueEntry, .hasBodyFlag = &Simulation2DProvider::hasBodyFlagEntry, .enableBodyFlag = &Simulation2DProvider::enableBodyFlagEntry, .disableBodyFlag = &Simulation2DProvider::disableBodyFlagEntry, .hasFastRotation = &Simulation2DProvider::hasFastRotationEntry, .getMotionLocks = &Simulation2DProvider::getMotionLocksEntry, .setMotionLocks = &Simulation2DProvider::setMotionLocksEntry, .getMassData = &Simulation2DProvider::getMassDataEntry, .setMassData = &Simulation2DProvider::setMassDataEntry, .resetMass = &Simulation2DProvider::resetMassEntry, .getVelocityAt = &Simulation2DProvider::getVelocityAtEntry, .pushBody = &Simulation2DProvider::pushBodyEntry, .turnBody = &Simulation2DProvider::turnBodyEntry, .setDroppingThrough = &Simulation2DProvider::setDroppingThroughEntry, .isDroppingThrough = &Simulation2DProvider::isDroppingThroughEntry, .setBodyShape = &Simulation2DProvider::setBodyShapeEntry, .addChild = &Simulation2DProvider::addChildEntry, .removeChild = &Simulation2DProvider::removeChildEntry, .collectOverlaps = &Simulation2DProvider::collectOverlapsEntry, .getBodyBounds = &Simulation2DProvider::getBodyBoundsEntry, .readBodyContacts = &Simulation2DProvider::readBodyContactsEntry, .isTouching = &Simulation2DProvider::isTouchingEntry, .readBodyOutlines = &Simulation2DProvider::readBodyOutlinesEntry, .readParts = &Simulation2DProvider::readPartsEntry, .overlapParts = &Simulation2DProvider::overlapPartsEntry, .applyWind = &Simulation2DProvider::applyWindEntry, .getClosestPoint = &Simulation2DProvider::getClosestPointEntry, .isSolidPolygon = &Simulation2DProvider::isSolidPolygonEntry, .toWorldPoint = &Simulation2DProvider::toWorldPointEntry, .toLocalPoint = &Simulation2DProvider::toLocalPointEntry, .toWorldVector = &Simulation2DProvider::toWorldVectorEntry, .addJoint = &Simulation2DProvider::addJointEntry, .destroyJoint = &Simulation2DProvider::destroyJointEntry, .isJointValid = &Simulation2DProvider::isJointValidEntry, .getJointType = &Simulation2DProvider::getJointTypeEntry, .getJointBodies = &Simulation2DProvider::getJointBodiesEntry, .collectBodyJoints = &Simulation2DProvider::collectBodyJointsEntry, .getJointValue = &Simulation2DProvider::getJointValueEntry, .setJointValue = &Simulation2DProvider::setJointValueEntry, .getJointVector = &Simulation2DProvider::getJointVectorEntry, .setJointVector = &Simulation2DProvider::setJointVectorEntry, .getJointLoad = &Simulation2DProvider::getJointLoadEntry, .getConstraintSpring = &Simulation2DProvider::getConstraintSpringEntry, .setConstraintSpring = &Simulation2DProvider::setConstraintSpringEntry, .getJointSpring = &Simulation2DProvider::getJointSpringEntry, .setJointSpring = &Simulation2DProvider::setJointSpringEntry, .getJointMotor = &Simulation2DProvider::getJointMotorEntry, .setJointMotor = &Simulation2DProvider::setJointMotorEntry, .setJointLimits = &Simulation2DProvider::setJointLimitsEntry, .createCharacter = &Simulation2DProvider::createCharacterEntry, .castRay = &Simulation2DProvider::castRayEntry, .castRayAll = &Simulation2DProvider::castRayAllEntry, .castShape = &Simulation2DProvider::castShapeEntry, .castShapeAll = &Simulation2DProvider::castShapeAllEntry, .overlapShape = &Simulation2DProvider::overlapShapeEntry, .queryPoint = &Simulation2DProvider::queryPointEntry, .queryCircle = &Simulation2DProvider::queryCircleEntry, .queryRect = &Simulation2DProvider::queryRectEntry, .pick = &Simulation2DProvider::pickEntry, .findBodies = &Simulation2DProvider::findBodiesEntry, .castLine = &Simulation2DProvider::castLineEntry, .getBodyCategory = &Simulation2DProvider::getBodyCategoryEntry, .release = &Simulation2DProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::physics2d
