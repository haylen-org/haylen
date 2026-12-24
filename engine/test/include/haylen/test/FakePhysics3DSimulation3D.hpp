// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `723372bdb65bded2ac8f712c22c4fee55c5b1ea2fbcafed8d0547533531443d8`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/Simulation3DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.physics3d.Simulation3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics3DSimulation3D final : public haylen::physics3d::Simulation3DProvider {
  public:
    struct Answers {
        std::function<haylen::physics3d::Simulation3DClient::StepReport(float deltaSeconds)> step;
        std::function<void(HaylenSink events)> readEvents;
        std::function<void(haylen::physics3d::ContactFilter3DClient filter)> setContactFilter;
        std::function<void(const haylen::physics3d::Simulation3DClient::Settings& options)> configure;
        std::function<haylen::physics3d::Simulation3DClient::Stats()> getStats;
        std::function<void(haylen::debug::DebugDrawClient target)> drawDebug;
        std::function<void(haylen::math::Vec3 offset)> shiftOrigin;
        std::function<std::uint64_t()> computeStateHash;
        std::function<void(HaylenSink bytes)> saveState;
        std::function<bool(std::span<const std::byte> state)> restoreState;
        std::function<std::uint64_t()> computeLayoutHash;
        std::function<HaylenHandle(const haylen::physics3d::Simulation3DClient::BodyOptions& options)> addBody;
        std::function<void(HaylenHandle body)> destroyBody;
        std::function<bool(HaylenHandle body)> isBodyValid;
        std::function<haylen::physics3d::Simulation3DClient::BodyOwner(HaylenHandle body)> getBodyOwner;
        std::function<void(HaylenHandle body, haylen::physics3d::Simulation3DClient::BodyOwner value)> setBodyOwner;
        std::function<std::uint64_t(HaylenHandle body)> getBodySlot;
        std::function<haylen::physics3d::Simulation3DClient::BodyType(HaylenHandle body)> getBodyType;
        std::function<void(HaylenHandle body, haylen::physics3d::Simulation3DClient::BodyType value)> setBodyType;
        std::function<haylen::physics3d::Simulation3DClient::MotionQuality(HaylenHandle body)> getMotionQuality;
        std::function<void(HaylenHandle body, haylen::physics3d::Simulation3DClient::MotionQuality value)> setMotionQuality;
        std::function<haylen::physics3d::Simulation3DClient::MotionLocks(HaylenHandle body)> getMotionLocks;
        std::function<void(HaylenHandle body, const haylen::physics3d::Simulation3DClient::MotionLocks& value)> setMotionLocks;
        std::function<haylen::physics3d::BodyTransform3D(HaylenHandle body)> getBodyTransform;
        std::function<void(HaylenHandle body, const haylen::physics3d::BodyTransform3D& value)> setBodyTransform;
        std::function<void(HaylenHandle body, const haylen::physics3d::BodyTransform3D& target, float seconds)> moveBody;
        std::function<void(std::span<const HaylenHandle> bodies, varn_dataview* values)> readBodyTransforms;
        std::function<void(std::span<const HaylenHandle> bodies, varn_dataview* values)> writeBodyTransforms;
        std::function<haylen::math::Vec3(HaylenHandle body, haylen::physics3d::Simulation3DClient::BodyVector which)> getBodyVector;
        std::function<void(HaylenHandle body, haylen::physics3d::Simulation3DClient::BodyVector which, haylen::math::Vec3 value)> setBodyVector;
        std::function<float(HaylenHandle body, haylen::physics3d::Simulation3DClient::BodyValue which)> getBodyValue;
        std::function<void(HaylenHandle body, haylen::physics3d::Simulation3DClient::BodyValue which, float value)> setBodyValue;
        std::function<bool(HaylenHandle body, haylen::physics3d::Simulation3DClient::BodyFlag which)> hasBodyFlag;
        std::function<void(HaylenHandle body, haylen::physics3d::Simulation3DClient::BodyFlag which)> enableBodyFlag;
        std::function<void(HaylenHandle body, haylen::physics3d::Simulation3DClient::BodyFlag which)> disableBodyFlag;
        std::function<haylen::physics3d::Simulation3DClient::CombineRule(HaylenHandle body, haylen::physics3d::Simulation3DClient::BodyMaterial which)> getCombineRule;
        std::function<void(HaylenHandle body, haylen::physics3d::Simulation3DClient::BodyMaterial which, haylen::physics3d::Simulation3DClient::CombineRule value)> setCombineRule;
        std::function<void(HaylenHandle body)> resetMass;
        std::function<haylen::math::Vec3(HaylenHandle body, haylen::math::Vec3 point)> getVelocityAt;
        std::function<haylen::math::Mat3(HaylenHandle body)> getBodyInverseInertia;
        std::function<void(HaylenHandle body, const haylen::physics3d::Simulation3DClient::Push& push)> pushBody;
        std::function<haylen::math::Box3D(HaylenHandle body)> getBodyBounds;
        std::function<bool(HaylenHandle body, const haylen::physics3d::Simulation3DClient::Water& water)> applyBuoyancy;
        std::function<haylen::physics3d::Simulation3DClient::Forces(HaylenHandle body)> takeBodyForces;
        std::function<void(HaylenHandle first, HaylenHandle second)> addIgnoredPair;
        std::function<void(HaylenHandle first, HaylenHandle second)> removeIgnoredPair;
        std::function<void(HaylenHandle body, HaylenSink rows)> readJointRows;
        std::function<void(HaylenHandle joint, const haylen::physics3d::Simulation3DClient::Forces& load)> markJointSolved;
        std::function<haylen::physics3d::Simulation3DClient::Events(HaylenHandle body)> getBodyEvents;
        std::function<void(HaylenHandle body, const haylen::physics3d::Simulation3DClient::Events& value)> setBodyEvents;
        std::function<haylen::physics3d::Simulation3DClient::Filter(HaylenHandle body)> getBodyFilter;
        std::function<void(HaylenHandle body, const haylen::physics3d::Simulation3DClient::Filter& value)> setBodyFilter;
        std::function<haylen::physics3d::Shape3DClient(HaylenHandle body)> getBodyShape;
        std::function<void(HaylenHandle body, haylen::physics3d::Shape3DClient shape, const haylen::physics3d::Simulation3DClient::ShapeChange& change)> setBodyShape;
        std::function<std::uint64_t(HaylenHandle body)> getChildCount;
        std::function<std::uint64_t(HaylenHandle body, const haylen::physics3d::ShapeChild3D& child)> addChild;
        std::function<void(HaylenHandle body, std::uint64_t index)> removeChild;
        std::function<void(HaylenHandle body, std::uint64_t index, const haylen::physics3d::BodyTransform3D& value)> setChildTransform;
        std::function<HaylenHandle(const haylen::physics3d::Simulation3DClient::JointOptions& options)> addJoint;
        std::function<void(HaylenHandle joint)> destroyJoint;
        std::function<bool(HaylenHandle joint)> isJointValid;
        std::function<haylen::physics3d::Simulation3DClient::JointType(HaylenHandle joint)> getJointType;
        std::function<haylen::physics3d::Simulation3DClient::JointBodies(HaylenHandle joint)> getJointBodies;
        std::function<bool(HaylenHandle joint)> isJointEnabled;
        std::function<void(HaylenHandle joint)> enableJoint;
        std::function<void(HaylenHandle joint)> disableJoint;
        std::function<std::int32_t(HaylenHandle joint)> getJointPriority;
        std::function<void(HaylenHandle joint, std::int32_t value)> setJointPriority;
        std::function<haylen::physics3d::Simulation3DClient::Load(HaylenHandle joint)> getJointLoad;
        std::function<float(HaylenHandle joint, haylen::physics3d::Simulation3DClient::JointValue which)> getJointValue;
        std::function<void(HaylenHandle joint, haylen::physics3d::Simulation3DClient::JointValue which, float value)> setJointValue;
        std::function<void(HaylenHandle joint, float lower, float upper)> setJointLimits;
        std::function<haylen::physics3d::Simulation3DClient::Spring(HaylenHandle joint)> getLimitSpring;
        std::function<void(HaylenHandle joint, const haylen::physics3d::Simulation3DClient::Spring& value)> setLimitSpring;
        std::function<haylen::physics3d::Simulation3DClient::Motor(HaylenHandle joint, haylen::physics3d::Simulation3DClient::MotorSlot slot)> getJointMotor;
        std::function<void(HaylenHandle joint, haylen::physics3d::Simulation3DClient::MotorSlot slot, const haylen::physics3d::Simulation3DClient::Motor& value)> setJointMotor;
        std::function<haylen::math::Quat(HaylenHandle joint)> getTargetRotation;
        std::function<void(HaylenHandle joint, haylen::math::Quat value)> setTargetRotation;
        std::function<haylen::math::Vec3(HaylenHandle joint)> getTargetAngularVelocity;
        std::function<void(HaylenHandle joint, haylen::math::Vec3 value)> setTargetAngularVelocity;
        std::function<haylen::physics3d::Simulation3DClient::AxisSettings(HaylenHandle joint, haylen::physics3d::Simulation3DClient::JointAxis axis)> getJointAxis;
        std::function<void(HaylenHandle joint, haylen::physics3d::Simulation3DClient::JointAxis axis, const haylen::physics3d::Simulation3DClient::AxisSettings& value)> setJointAxis;
        std::function<haylen::physics3d::CharacterMotion3DClient(const haylen::physics3d::CharacterMotion3DClient::Options& options)> createCharacter;
        std::function<haylen::physics3d::RigidCharacterMotion3DClient(const haylen::physics3d::RigidCharacterMotion3DClient::Options& options)> createRigidCharacter;
        std::function<haylen::physics3d::WheeledVehicleMotion3DClient(HaylenHandle chassis, const haylen::physics3d::WheeledVehicleMotion3DClient::Options& options)> createWheeledVehicle;
        std::function<haylen::physics3d::TrackedVehicleMotion3DClient(HaylenHandle chassis, const haylen::physics3d::TrackedVehicleMotion3DClient::Options& options)> createTrackedVehicle;
        std::function<HaylenHandle(const haylen::physics3d::Simulation3DClient::SoftBodyOptions& options)> addSoftBody;
        std::function<void(HaylenHandle softBody)> destroySoftBody;
        std::function<bool(HaylenHandle softBody)> isSoftBodyValid;
        std::function<haylen::math::Box3D(HaylenHandle softBody)> getSoftBodyBounds;
        std::function<bool(HaylenHandle softBody)> isSoftBodyAwake;
        std::function<void(HaylenHandle softBody)> wakeSoftBody;
        std::function<void(HaylenHandle softBody)> sleepSoftBody;
        std::function<std::int32_t(HaylenHandle softBody)> getSoftBodyIterations;
        std::function<void(HaylenHandle softBody, std::int32_t value)> setSoftBodyIterations;
        std::function<float(HaylenHandle softBody, haylen::physics3d::Simulation3DClient::SoftBodyValue which)> getSoftBodyValue;
        std::function<void(HaylenHandle softBody, haylen::physics3d::Simulation3DClient::SoftBodyValue which, float value)> setSoftBodyValue;
        std::function<haylen::physics3d::Simulation3DClient::Filter(HaylenHandle softBody)> getSoftBodyFilter;
        std::function<void(HaylenHandle softBody, const haylen::physics3d::Simulation3DClient::Filter& value)> setSoftBodyFilter;
        std::function<void(HaylenHandle softBody, haylen::physics3d::Simulation3DClient::VertexData which, varn_dataview* values)> readSoftBodyVertices;
        std::function<void(HaylenHandle softBody, varn_dataview* values)> writeSoftBodyVelocities;
        std::function<bool(HaylenHandle softBody, std::uint32_t vertex)> isSoftBodyVertexPinned;
        std::function<void(HaylenHandle softBody, std::uint32_t vertex)> pinSoftBodyVertex;
        std::function<void(HaylenHandle softBody, std::uint32_t vertex)> unpinSoftBodyVertex;
        std::function<void(HaylenHandle softBody, std::uint32_t vertex, haylen::math::Vec3 target, float seconds)> moveSoftBodyVertex;
        std::function<void(HaylenHandle softBody, const haylen::physics3d::Simulation3DClient::Air& air)> blowSoftBody;
        std::function<void(HaylenHandle softBody, const haylen::physics3d::Simulation3DClient::Skin& skin)> skinSoftBody;
        std::function<void(haylen::math::Box3D box, std::uint32_t mask, HaylenSink softBodies)> collectSoftBodies;
        std::function<void(HaylenSink bodies)> collectActiveBodies;
        std::function<void(HaylenSink bodies)> collectBodies;
        std::function<void(HaylenSink joints)> collectJoints;
        std::function<haylen::math::Box3D()> getBounds;
        std::function<haylen::physics3d::Simulation3DClient::Hit(const haylen::physics3d::Simulation3DClient::Ray& ray, haylen::physics3d::Simulation3DClient::Collect collect, const haylen::physics3d::Simulation3DClient::QueryFilter& filter)> castRay;
        std::function<void(const haylen::physics3d::Simulation3DClient::Ray& ray, const haylen::physics3d::Simulation3DClient::QueryFilter& filter, HaylenSink hits)> castRayAll;
        std::function<haylen::physics3d::Simulation3DClient::Hit(const haylen::physics3d::Simulation3DClient::ShapeCast& cast, haylen::physics3d::Simulation3DClient::Collect collect, const haylen::physics3d::Simulation3DClient::QueryFilter& filter)> castShape;
        std::function<void(const haylen::physics3d::Simulation3DClient::ShapeCast& cast, const haylen::physics3d::Simulation3DClient::QueryFilter& filter, HaylenSink hits)> castShapeAll;
        std::function<void(const haylen::physics3d::Simulation3DClient::PlacedShape& placed, const haylen::physics3d::Simulation3DClient::QueryFilter& filter, HaylenSink hits)> collideShape;
        std::function<void(const haylen::physics3d::Simulation3DClient::PlacedShape& placed, const haylen::physics3d::Simulation3DClient::QueryFilter& filter, HaylenSink hits)> collideContacts;
        std::function<void(haylen::math::Vec3 point, const haylen::physics3d::Simulation3DClient::QueryFilter& filter, HaylenSink bodies)> queryPoint;
        std::function<void(const haylen::physics3d::Simulation3DClient::Sphere& sphere, const haylen::physics3d::Simulation3DClient::QueryFilter& filter, HaylenSink bodies)> querySphere;
        std::function<void(haylen::math::Box3D box, const haylen::physics3d::Simulation3DClient::QueryFilter& filter, HaylenSink bodies)> queryBox;
        std::function<void()> release;
    };

    FakePhysics3DSimulation3D() : Simulation3DProvider(this) {}

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::physics3d::Simulation3DClient::StepReport step(float deltaSeconds) noexcept override {
        calls.emplace_back("step");
        if (answers.step) {
            return answers.step(deltaSeconds);
        }
        return {};
    }

    void readEvents(HaylenSink events) noexcept override {
        calls.emplace_back("readEvents");
        if (answers.readEvents) {
            answers.readEvents(events);
        }
    }

    void setContactFilter(haylen::physics3d::ContactFilter3DClient filter) override {
        calls.emplace_back("setContactFilter");
        if (answers.setContactFilter) {
            answers.setContactFilter(filter);
            return;
        }
        haylen::physics3d::Simulation3DProvider::setContactFilter(filter);
    }

    void configure(const haylen::physics3d::Simulation3DClient::Settings& options) override {
        calls.emplace_back("configure");
        if (answers.configure) {
            answers.configure(options);
        }
    }

    [[nodiscard]] haylen::physics3d::Simulation3DClient::Stats getStats() noexcept override {
        calls.emplace_back("getStats");
        if (answers.getStats) {
            return answers.getStats();
        }
        return {};
    }

    void drawDebug(haylen::debug::DebugDrawClient target) override {
        calls.emplace_back("drawDebug");
        if (answers.drawDebug) {
            answers.drawDebug(target);
            return;
        }
        haylen::physics3d::Simulation3DProvider::drawDebug(target);
    }

    void shiftOrigin(haylen::math::Vec3 offset) override {
        calls.emplace_back("shiftOrigin");
        if (answers.shiftOrigin) {
            answers.shiftOrigin(offset);
            return;
        }
        haylen::physics3d::Simulation3DProvider::shiftOrigin(offset);
    }

    [[nodiscard]] std::uint64_t computeStateHash() override {
        calls.emplace_back("computeStateHash");
        if (answers.computeStateHash) {
            return answers.computeStateHash();
        }
        return haylen::physics3d::Simulation3DProvider::computeStateHash();
    }

    void saveState(HaylenSink bytes) override {
        calls.emplace_back("saveState");
        if (answers.saveState) {
            answers.saveState(bytes);
            return;
        }
        haylen::physics3d::Simulation3DProvider::saveState(bytes);
    }

    [[nodiscard]] bool restoreState(std::span<const std::byte> state) override {
        calls.emplace_back("restoreState");
        if (answers.restoreState) {
            return answers.restoreState(state);
        }
        return haylen::physics3d::Simulation3DProvider::restoreState(state);
    }

    [[nodiscard]] std::uint64_t computeLayoutHash() override {
        calls.emplace_back("computeLayoutHash");
        if (answers.computeLayoutHash) {
            return answers.computeLayoutHash();
        }
        return haylen::physics3d::Simulation3DProvider::computeLayoutHash();
    }

    [[nodiscard]] HaylenHandle addBody(const haylen::physics3d::Simulation3DClient::BodyOptions& options) override {
        calls.emplace_back("addBody");
        if (answers.addBody) {
            return answers.addBody(options);
        }
        return {};
    }

    void destroyBody(HaylenHandle body) noexcept override {
        calls.emplace_back("destroyBody");
        if (answers.destroyBody) {
            answers.destroyBody(body);
        }
    }

    [[nodiscard]] bool isBodyValid(HaylenHandle body) noexcept override {
        calls.emplace_back("isBodyValid");
        if (answers.isBodyValid) {
            return answers.isBodyValid(body);
        }
        return {};
    }

    [[nodiscard]] haylen::physics3d::Simulation3DClient::BodyOwner getBodyOwner(HaylenHandle body) noexcept override {
        calls.emplace_back("getBodyOwner");
        if (answers.getBodyOwner) {
            return answers.getBodyOwner(body);
        }
        return {};
    }

    void setBodyOwner(HaylenHandle body, haylen::physics3d::Simulation3DClient::BodyOwner value) noexcept override {
        calls.emplace_back("setBodyOwner");
        if (answers.setBodyOwner) {
            answers.setBodyOwner(body, value);
        }
    }

    [[nodiscard]] std::uint64_t getBodySlot(HaylenHandle body) noexcept override {
        calls.emplace_back("getBodySlot");
        if (answers.getBodySlot) {
            return answers.getBodySlot(body);
        }
        return {};
    }

    [[nodiscard]] haylen::physics3d::Simulation3DClient::BodyType getBodyType(HaylenHandle body) noexcept override {
        calls.emplace_back("getBodyType");
        if (answers.getBodyType) {
            return answers.getBodyType(body);
        }
        return {};
    }

    void setBodyType(HaylenHandle body, haylen::physics3d::Simulation3DClient::BodyType value) noexcept override {
        calls.emplace_back("setBodyType");
        if (answers.setBodyType) {
            answers.setBodyType(body, value);
        }
    }

    [[nodiscard]] haylen::physics3d::Simulation3DClient::MotionQuality getMotionQuality(HaylenHandle body) noexcept override {
        calls.emplace_back("getMotionQuality");
        if (answers.getMotionQuality) {
            return answers.getMotionQuality(body);
        }
        return haylen::physics3d::Simulation3DProvider::getMotionQuality(body);
    }

    void setMotionQuality(HaylenHandle body, haylen::physics3d::Simulation3DClient::MotionQuality value) override {
        calls.emplace_back("setMotionQuality");
        if (answers.setMotionQuality) {
            answers.setMotionQuality(body, value);
            return;
        }
        haylen::physics3d::Simulation3DProvider::setMotionQuality(body, value);
    }

    [[nodiscard]] haylen::physics3d::Simulation3DClient::MotionLocks getMotionLocks(HaylenHandle body) noexcept override {
        calls.emplace_back("getMotionLocks");
        if (answers.getMotionLocks) {
            return answers.getMotionLocks(body);
        }
        return haylen::physics3d::Simulation3DProvider::getMotionLocks(body);
    }

    void setMotionLocks(HaylenHandle body, const haylen::physics3d::Simulation3DClient::MotionLocks& value) override {
        calls.emplace_back("setMotionLocks");
        if (answers.setMotionLocks) {
            answers.setMotionLocks(body, value);
            return;
        }
        haylen::physics3d::Simulation3DProvider::setMotionLocks(body, value);
    }

    [[nodiscard]] haylen::physics3d::BodyTransform3D getBodyTransform(HaylenHandle body) noexcept override {
        calls.emplace_back("getBodyTransform");
        if (answers.getBodyTransform) {
            return answers.getBodyTransform(body);
        }
        return {};
    }

    void setBodyTransform(HaylenHandle body, const haylen::physics3d::BodyTransform3D& value) override {
        calls.emplace_back("setBodyTransform");
        if (answers.setBodyTransform) {
            answers.setBodyTransform(body, value);
        }
    }

    void moveBody(HaylenHandle body, const haylen::physics3d::BodyTransform3D& target, float seconds) override {
        calls.emplace_back("moveBody");
        if (answers.moveBody) {
            answers.moveBody(body, target, seconds);
        }
    }

    void readBodyTransforms(std::span<const HaylenHandle> bodies, varn_dataview* values) noexcept override {
        calls.emplace_back("readBodyTransforms");
        if (answers.readBodyTransforms) {
            answers.readBodyTransforms(bodies, values);
        }
    }

    void writeBodyTransforms(std::span<const HaylenHandle> bodies, varn_dataview* values) noexcept override {
        calls.emplace_back("writeBodyTransforms");
        if (answers.writeBodyTransforms) {
            answers.writeBodyTransforms(bodies, values);
        }
    }

    [[nodiscard]] haylen::math::Vec3 getBodyVector(HaylenHandle body, haylen::physics3d::Simulation3DClient::BodyVector which) noexcept override {
        calls.emplace_back("getBodyVector");
        if (answers.getBodyVector) {
            return answers.getBodyVector(body, which);
        }
        return {};
    }

    void setBodyVector(HaylenHandle body, haylen::physics3d::Simulation3DClient::BodyVector which, haylen::math::Vec3 value) noexcept override {
        calls.emplace_back("setBodyVector");
        if (answers.setBodyVector) {
            answers.setBodyVector(body, which, value);
        }
    }

    [[nodiscard]] float getBodyValue(HaylenHandle body, haylen::physics3d::Simulation3DClient::BodyValue which) noexcept override {
        calls.emplace_back("getBodyValue");
        if (answers.getBodyValue) {
            return answers.getBodyValue(body, which);
        }
        return {};
    }

    void setBodyValue(HaylenHandle body, haylen::physics3d::Simulation3DClient::BodyValue which, float value) noexcept override {
        calls.emplace_back("setBodyValue");
        if (answers.setBodyValue) {
            answers.setBodyValue(body, which, value);
        }
    }

    [[nodiscard]] bool hasBodyFlag(HaylenHandle body, haylen::physics3d::Simulation3DClient::BodyFlag which) noexcept override {
        calls.emplace_back("hasBodyFlag");
        if (answers.hasBodyFlag) {
            return answers.hasBodyFlag(body, which);
        }
        return {};
    }

    void enableBodyFlag(HaylenHandle body, haylen::physics3d::Simulation3DClient::BodyFlag which) noexcept override {
        calls.emplace_back("enableBodyFlag");
        if (answers.enableBodyFlag) {
            answers.enableBodyFlag(body, which);
        }
    }

    void disableBodyFlag(HaylenHandle body, haylen::physics3d::Simulation3DClient::BodyFlag which) noexcept override {
        calls.emplace_back("disableBodyFlag");
        if (answers.disableBodyFlag) {
            answers.disableBodyFlag(body, which);
        }
    }

    [[nodiscard]] haylen::physics3d::Simulation3DClient::CombineRule getCombineRule(HaylenHandle body, haylen::physics3d::Simulation3DClient::BodyMaterial which) noexcept override {
        calls.emplace_back("getCombineRule");
        if (answers.getCombineRule) {
            return answers.getCombineRule(body, which);
        }
        return haylen::physics3d::Simulation3DProvider::getCombineRule(body, which);
    }

    void setCombineRule(HaylenHandle body, haylen::physics3d::Simulation3DClient::BodyMaterial which, haylen::physics3d::Simulation3DClient::CombineRule value) override {
        calls.emplace_back("setCombineRule");
        if (answers.setCombineRule) {
            answers.setCombineRule(body, which, value);
            return;
        }
        haylen::physics3d::Simulation3DProvider::setCombineRule(body, which, value);
    }

    void resetMass(HaylenHandle body) noexcept override {
        calls.emplace_back("resetMass");
        if (answers.resetMass) {
            answers.resetMass(body);
        }
    }

    [[nodiscard]] haylen::math::Vec3 getVelocityAt(HaylenHandle body, haylen::math::Vec3 point) override {
        calls.emplace_back("getVelocityAt");
        if (answers.getVelocityAt) {
            return answers.getVelocityAt(body, point);
        }
        return haylen::physics3d::Simulation3DProvider::getVelocityAt(body, point);
    }

    [[nodiscard]] haylen::math::Mat3 getBodyInverseInertia(HaylenHandle body) override {
        calls.emplace_back("getBodyInverseInertia");
        if (answers.getBodyInverseInertia) {
            return answers.getBodyInverseInertia(body);
        }
        return haylen::physics3d::Simulation3DProvider::getBodyInverseInertia(body);
    }

    void pushBody(HaylenHandle body, const haylen::physics3d::Simulation3DClient::Push& push) override {
        calls.emplace_back("pushBody");
        if (answers.pushBody) {
            answers.pushBody(body, push);
        }
    }

    [[nodiscard]] haylen::math::Box3D getBodyBounds(HaylenHandle body) noexcept override {
        calls.emplace_back("getBodyBounds");
        if (answers.getBodyBounds) {
            return answers.getBodyBounds(body);
        }
        return {};
    }

    [[nodiscard]] bool applyBuoyancy(HaylenHandle body, const haylen::physics3d::Simulation3DClient::Water& water) override {
        calls.emplace_back("applyBuoyancy");
        if (answers.applyBuoyancy) {
            return answers.applyBuoyancy(body, water);
        }
        return haylen::physics3d::Simulation3DProvider::applyBuoyancy(body, water);
    }

    [[nodiscard]] haylen::physics3d::Simulation3DClient::Forces takeBodyForces(HaylenHandle body) override {
        calls.emplace_back("takeBodyForces");
        if (answers.takeBodyForces) {
            return answers.takeBodyForces(body);
        }
        return haylen::physics3d::Simulation3DProvider::takeBodyForces(body);
    }

    void addIgnoredPair(HaylenHandle first, HaylenHandle second) override {
        calls.emplace_back("addIgnoredPair");
        if (answers.addIgnoredPair) {
            answers.addIgnoredPair(first, second);
            return;
        }
        haylen::physics3d::Simulation3DProvider::addIgnoredPair(first, second);
    }

    void removeIgnoredPair(HaylenHandle first, HaylenHandle second) noexcept override {
        calls.emplace_back("removeIgnoredPair");
        if (answers.removeIgnoredPair) {
            answers.removeIgnoredPair(first, second);
            return;
        }
        haylen::physics3d::Simulation3DProvider::removeIgnoredPair(first, second);
    }

    void readJointRows(HaylenHandle body, HaylenSink rows) override {
        calls.emplace_back("readJointRows");
        if (answers.readJointRows) {
            answers.readJointRows(body, rows);
            return;
        }
        haylen::physics3d::Simulation3DProvider::readJointRows(body, rows);
    }

    void markJointSolved(HaylenHandle joint, const haylen::physics3d::Simulation3DClient::Forces& load) override {
        calls.emplace_back("markJointSolved");
        if (answers.markJointSolved) {
            answers.markJointSolved(joint, load);
            return;
        }
        haylen::physics3d::Simulation3DProvider::markJointSolved(joint, load);
    }

    [[nodiscard]] haylen::physics3d::Simulation3DClient::Events getBodyEvents(HaylenHandle body) noexcept override {
        calls.emplace_back("getBodyEvents");
        if (answers.getBodyEvents) {
            return answers.getBodyEvents(body);
        }
        return {};
    }

    void setBodyEvents(HaylenHandle body, const haylen::physics3d::Simulation3DClient::Events& value) override {
        calls.emplace_back("setBodyEvents");
        if (answers.setBodyEvents) {
            answers.setBodyEvents(body, value);
        }
    }

    [[nodiscard]] haylen::physics3d::Simulation3DClient::Filter getBodyFilter(HaylenHandle body) noexcept override {
        calls.emplace_back("getBodyFilter");
        if (answers.getBodyFilter) {
            return answers.getBodyFilter(body);
        }
        return {};
    }

    void setBodyFilter(HaylenHandle body, const haylen::physics3d::Simulation3DClient::Filter& value) override {
        calls.emplace_back("setBodyFilter");
        if (answers.setBodyFilter) {
            answers.setBodyFilter(body, value);
        }
    }

    [[nodiscard]] haylen::physics3d::Shape3DClient getBodyShape(HaylenHandle body) override {
        calls.emplace_back("getBodyShape");
        if (answers.getBodyShape) {
            return answers.getBodyShape(body);
        }
        return {};
    }

    void setBodyShape(HaylenHandle body, haylen::physics3d::Shape3DClient shape, const haylen::physics3d::Simulation3DClient::ShapeChange& change) override {
        calls.emplace_back("setBodyShape");
        if (answers.setBodyShape) {
            answers.setBodyShape(body, shape, change);
        }
    }

    [[nodiscard]] std::uint64_t getChildCount(HaylenHandle body) noexcept override {
        calls.emplace_back("getChildCount");
        if (answers.getChildCount) {
            return answers.getChildCount(body);
        }
        return haylen::physics3d::Simulation3DProvider::getChildCount(body);
    }

    [[nodiscard]] std::uint64_t addChild(HaylenHandle body, const haylen::physics3d::ShapeChild3D& child) override {
        calls.emplace_back("addChild");
        if (answers.addChild) {
            return answers.addChild(body, child);
        }
        return haylen::physics3d::Simulation3DProvider::addChild(body, child);
    }

    void removeChild(HaylenHandle body, std::uint64_t index) override {
        calls.emplace_back("removeChild");
        if (answers.removeChild) {
            answers.removeChild(body, index);
            return;
        }
        haylen::physics3d::Simulation3DProvider::removeChild(body, index);
    }

    void setChildTransform(HaylenHandle body, std::uint64_t index, const haylen::physics3d::BodyTransform3D& value) override {
        calls.emplace_back("setChildTransform");
        if (answers.setChildTransform) {
            answers.setChildTransform(body, index, value);
            return;
        }
        haylen::physics3d::Simulation3DProvider::setChildTransform(body, index, value);
    }

    [[nodiscard]] HaylenHandle addJoint(const haylen::physics3d::Simulation3DClient::JointOptions& options) override {
        calls.emplace_back("addJoint");
        if (answers.addJoint) {
            return answers.addJoint(options);
        }
        return haylen::physics3d::Simulation3DProvider::addJoint(options);
    }

    void destroyJoint(HaylenHandle joint) noexcept override {
        calls.emplace_back("destroyJoint");
        if (answers.destroyJoint) {
            answers.destroyJoint(joint);
            return;
        }
        haylen::physics3d::Simulation3DProvider::destroyJoint(joint);
    }

    [[nodiscard]] bool isJointValid(HaylenHandle joint) noexcept override {
        calls.emplace_back("isJointValid");
        if (answers.isJointValid) {
            return answers.isJointValid(joint);
        }
        return haylen::physics3d::Simulation3DProvider::isJointValid(joint);
    }

    [[nodiscard]] haylen::physics3d::Simulation3DClient::JointType getJointType(HaylenHandle joint) noexcept override {
        calls.emplace_back("getJointType");
        if (answers.getJointType) {
            return answers.getJointType(joint);
        }
        return haylen::physics3d::Simulation3DProvider::getJointType(joint);
    }

    [[nodiscard]] haylen::physics3d::Simulation3DClient::JointBodies getJointBodies(HaylenHandle joint) noexcept override {
        calls.emplace_back("getJointBodies");
        if (answers.getJointBodies) {
            return answers.getJointBodies(joint);
        }
        return haylen::physics3d::Simulation3DProvider::getJointBodies(joint);
    }

    [[nodiscard]] bool isJointEnabled(HaylenHandle joint) noexcept override {
        calls.emplace_back("isJointEnabled");
        if (answers.isJointEnabled) {
            return answers.isJointEnabled(joint);
        }
        return haylen::physics3d::Simulation3DProvider::isJointEnabled(joint);
    }

    void enableJoint(HaylenHandle joint) noexcept override {
        calls.emplace_back("enableJoint");
        if (answers.enableJoint) {
            answers.enableJoint(joint);
            return;
        }
        haylen::physics3d::Simulation3DProvider::enableJoint(joint);
    }

    void disableJoint(HaylenHandle joint) noexcept override {
        calls.emplace_back("disableJoint");
        if (answers.disableJoint) {
            answers.disableJoint(joint);
            return;
        }
        haylen::physics3d::Simulation3DProvider::disableJoint(joint);
    }

    [[nodiscard]] std::int32_t getJointPriority(HaylenHandle joint) noexcept override {
        calls.emplace_back("getJointPriority");
        if (answers.getJointPriority) {
            return answers.getJointPriority(joint);
        }
        return haylen::physics3d::Simulation3DProvider::getJointPriority(joint);
    }

    void setJointPriority(HaylenHandle joint, std::int32_t value) noexcept override {
        calls.emplace_back("setJointPriority");
        if (answers.setJointPriority) {
            answers.setJointPriority(joint, value);
            return;
        }
        haylen::physics3d::Simulation3DProvider::setJointPriority(joint, value);
    }

    [[nodiscard]] haylen::physics3d::Simulation3DClient::Load getJointLoad(HaylenHandle joint) noexcept override {
        calls.emplace_back("getJointLoad");
        if (answers.getJointLoad) {
            return answers.getJointLoad(joint);
        }
        return haylen::physics3d::Simulation3DProvider::getJointLoad(joint);
    }

    [[nodiscard]] float getJointValue(HaylenHandle joint, haylen::physics3d::Simulation3DClient::JointValue which) noexcept override {
        calls.emplace_back("getJointValue");
        if (answers.getJointValue) {
            return answers.getJointValue(joint, which);
        }
        return haylen::physics3d::Simulation3DProvider::getJointValue(joint, which);
    }

    void setJointValue(HaylenHandle joint, haylen::physics3d::Simulation3DClient::JointValue which, float value) noexcept override {
        calls.emplace_back("setJointValue");
        if (answers.setJointValue) {
            answers.setJointValue(joint, which, value);
            return;
        }
        haylen::physics3d::Simulation3DProvider::setJointValue(joint, which, value);
    }

    void setJointLimits(HaylenHandle joint, float lower, float upper) noexcept override {
        calls.emplace_back("setJointLimits");
        if (answers.setJointLimits) {
            answers.setJointLimits(joint, lower, upper);
            return;
        }
        haylen::physics3d::Simulation3DProvider::setJointLimits(joint, lower, upper);
    }

    [[nodiscard]] haylen::physics3d::Simulation3DClient::Spring getLimitSpring(HaylenHandle joint) noexcept override {
        calls.emplace_back("getLimitSpring");
        if (answers.getLimitSpring) {
            return answers.getLimitSpring(joint);
        }
        return haylen::physics3d::Simulation3DProvider::getLimitSpring(joint);
    }

    void setLimitSpring(HaylenHandle joint, const haylen::physics3d::Simulation3DClient::Spring& value) override {
        calls.emplace_back("setLimitSpring");
        if (answers.setLimitSpring) {
            answers.setLimitSpring(joint, value);
            return;
        }
        haylen::physics3d::Simulation3DProvider::setLimitSpring(joint, value);
    }

    [[nodiscard]] haylen::physics3d::Simulation3DClient::Motor getJointMotor(HaylenHandle joint, haylen::physics3d::Simulation3DClient::MotorSlot slot) noexcept override {
        calls.emplace_back("getJointMotor");
        if (answers.getJointMotor) {
            return answers.getJointMotor(joint, slot);
        }
        return haylen::physics3d::Simulation3DProvider::getJointMotor(joint, slot);
    }

    void setJointMotor(HaylenHandle joint, haylen::physics3d::Simulation3DClient::MotorSlot slot, const haylen::physics3d::Simulation3DClient::Motor& value) override {
        calls.emplace_back("setJointMotor");
        if (answers.setJointMotor) {
            answers.setJointMotor(joint, slot, value);
            return;
        }
        haylen::physics3d::Simulation3DProvider::setJointMotor(joint, slot, value);
    }

    [[nodiscard]] haylen::math::Quat getTargetRotation(HaylenHandle joint) override {
        calls.emplace_back("getTargetRotation");
        if (answers.getTargetRotation) {
            return answers.getTargetRotation(joint);
        }
        return haylen::physics3d::Simulation3DProvider::getTargetRotation(joint);
    }

    void setTargetRotation(HaylenHandle joint, haylen::math::Quat value) override {
        calls.emplace_back("setTargetRotation");
        if (answers.setTargetRotation) {
            answers.setTargetRotation(joint, value);
            return;
        }
        haylen::physics3d::Simulation3DProvider::setTargetRotation(joint, value);
    }

    [[nodiscard]] haylen::math::Vec3 getTargetAngularVelocity(HaylenHandle joint) override {
        calls.emplace_back("getTargetAngularVelocity");
        if (answers.getTargetAngularVelocity) {
            return answers.getTargetAngularVelocity(joint);
        }
        return haylen::physics3d::Simulation3DProvider::getTargetAngularVelocity(joint);
    }

    void setTargetAngularVelocity(HaylenHandle joint, haylen::math::Vec3 value) override {
        calls.emplace_back("setTargetAngularVelocity");
        if (answers.setTargetAngularVelocity) {
            answers.setTargetAngularVelocity(joint, value);
            return;
        }
        haylen::physics3d::Simulation3DProvider::setTargetAngularVelocity(joint, value);
    }

    [[nodiscard]] haylen::physics3d::Simulation3DClient::AxisSettings getJointAxis(HaylenHandle joint, haylen::physics3d::Simulation3DClient::JointAxis axis) override {
        calls.emplace_back("getJointAxis");
        if (answers.getJointAxis) {
            return answers.getJointAxis(joint, axis);
        }
        return haylen::physics3d::Simulation3DProvider::getJointAxis(joint, axis);
    }

    void setJointAxis(HaylenHandle joint, haylen::physics3d::Simulation3DClient::JointAxis axis, const haylen::physics3d::Simulation3DClient::AxisSettings& value) override {
        calls.emplace_back("setJointAxis");
        if (answers.setJointAxis) {
            answers.setJointAxis(joint, axis, value);
            return;
        }
        haylen::physics3d::Simulation3DProvider::setJointAxis(joint, axis, value);
    }

    [[nodiscard]] haylen::physics3d::CharacterMotion3DClient createCharacter(const haylen::physics3d::CharacterMotion3DClient::Options& options) override {
        calls.emplace_back("createCharacter");
        if (answers.createCharacter) {
            return answers.createCharacter(options);
        }
        return haylen::physics3d::Simulation3DProvider::createCharacter(options);
    }

    [[nodiscard]] haylen::physics3d::RigidCharacterMotion3DClient createRigidCharacter(const haylen::physics3d::RigidCharacterMotion3DClient::Options& options) override {
        calls.emplace_back("createRigidCharacter");
        if (answers.createRigidCharacter) {
            return answers.createRigidCharacter(options);
        }
        return haylen::physics3d::Simulation3DProvider::createRigidCharacter(options);
    }

    [[nodiscard]] haylen::physics3d::WheeledVehicleMotion3DClient createWheeledVehicle(HaylenHandle chassis, const haylen::physics3d::WheeledVehicleMotion3DClient::Options& options) override {
        calls.emplace_back("createWheeledVehicle");
        if (answers.createWheeledVehicle) {
            return answers.createWheeledVehicle(chassis, options);
        }
        return haylen::physics3d::Simulation3DProvider::createWheeledVehicle(chassis, options);
    }

    [[nodiscard]] haylen::physics3d::TrackedVehicleMotion3DClient createTrackedVehicle(HaylenHandle chassis, const haylen::physics3d::TrackedVehicleMotion3DClient::Options& options) override {
        calls.emplace_back("createTrackedVehicle");
        if (answers.createTrackedVehicle) {
            return answers.createTrackedVehicle(chassis, options);
        }
        return haylen::physics3d::Simulation3DProvider::createTrackedVehicle(chassis, options);
    }

    [[nodiscard]] HaylenHandle addSoftBody(const haylen::physics3d::Simulation3DClient::SoftBodyOptions& options) override {
        calls.emplace_back("addSoftBody");
        if (answers.addSoftBody) {
            return answers.addSoftBody(options);
        }
        return haylen::physics3d::Simulation3DProvider::addSoftBody(options);
    }

    void destroySoftBody(HaylenHandle softBody) noexcept override {
        calls.emplace_back("destroySoftBody");
        if (answers.destroySoftBody) {
            answers.destroySoftBody(softBody);
            return;
        }
        haylen::physics3d::Simulation3DProvider::destroySoftBody(softBody);
    }

    [[nodiscard]] bool isSoftBodyValid(HaylenHandle softBody) noexcept override {
        calls.emplace_back("isSoftBodyValid");
        if (answers.isSoftBodyValid) {
            return answers.isSoftBodyValid(softBody);
        }
        return haylen::physics3d::Simulation3DProvider::isSoftBodyValid(softBody);
    }

    [[nodiscard]] haylen::math::Box3D getSoftBodyBounds(HaylenHandle softBody) noexcept override {
        calls.emplace_back("getSoftBodyBounds");
        if (answers.getSoftBodyBounds) {
            return answers.getSoftBodyBounds(softBody);
        }
        return haylen::physics3d::Simulation3DProvider::getSoftBodyBounds(softBody);
    }

    [[nodiscard]] bool isSoftBodyAwake(HaylenHandle softBody) noexcept override {
        calls.emplace_back("isSoftBodyAwake");
        if (answers.isSoftBodyAwake) {
            return answers.isSoftBodyAwake(softBody);
        }
        return haylen::physics3d::Simulation3DProvider::isSoftBodyAwake(softBody);
    }

    void wakeSoftBody(HaylenHandle softBody) noexcept override {
        calls.emplace_back("wakeSoftBody");
        if (answers.wakeSoftBody) {
            answers.wakeSoftBody(softBody);
            return;
        }
        haylen::physics3d::Simulation3DProvider::wakeSoftBody(softBody);
    }

    void sleepSoftBody(HaylenHandle softBody) noexcept override {
        calls.emplace_back("sleepSoftBody");
        if (answers.sleepSoftBody) {
            answers.sleepSoftBody(softBody);
            return;
        }
        haylen::physics3d::Simulation3DProvider::sleepSoftBody(softBody);
    }

    [[nodiscard]] std::int32_t getSoftBodyIterations(HaylenHandle softBody) noexcept override {
        calls.emplace_back("getSoftBodyIterations");
        if (answers.getSoftBodyIterations) {
            return answers.getSoftBodyIterations(softBody);
        }
        return haylen::physics3d::Simulation3DProvider::getSoftBodyIterations(softBody);
    }

    void setSoftBodyIterations(HaylenHandle softBody, std::int32_t value) noexcept override {
        calls.emplace_back("setSoftBodyIterations");
        if (answers.setSoftBodyIterations) {
            answers.setSoftBodyIterations(softBody, value);
            return;
        }
        haylen::physics3d::Simulation3DProvider::setSoftBodyIterations(softBody, value);
    }

    [[nodiscard]] float getSoftBodyValue(HaylenHandle softBody, haylen::physics3d::Simulation3DClient::SoftBodyValue which) noexcept override {
        calls.emplace_back("getSoftBodyValue");
        if (answers.getSoftBodyValue) {
            return answers.getSoftBodyValue(softBody, which);
        }
        return haylen::physics3d::Simulation3DProvider::getSoftBodyValue(softBody, which);
    }

    void setSoftBodyValue(HaylenHandle softBody, haylen::physics3d::Simulation3DClient::SoftBodyValue which, float value) noexcept override {
        calls.emplace_back("setSoftBodyValue");
        if (answers.setSoftBodyValue) {
            answers.setSoftBodyValue(softBody, which, value);
            return;
        }
        haylen::physics3d::Simulation3DProvider::setSoftBodyValue(softBody, which, value);
    }

    [[nodiscard]] haylen::physics3d::Simulation3DClient::Filter getSoftBodyFilter(HaylenHandle softBody) noexcept override {
        calls.emplace_back("getSoftBodyFilter");
        if (answers.getSoftBodyFilter) {
            return answers.getSoftBodyFilter(softBody);
        }
        return haylen::physics3d::Simulation3DProvider::getSoftBodyFilter(softBody);
    }

    void setSoftBodyFilter(HaylenHandle softBody, const haylen::physics3d::Simulation3DClient::Filter& value) override {
        calls.emplace_back("setSoftBodyFilter");
        if (answers.setSoftBodyFilter) {
            answers.setSoftBodyFilter(softBody, value);
            return;
        }
        haylen::physics3d::Simulation3DProvider::setSoftBodyFilter(softBody, value);
    }

    void readSoftBodyVertices(HaylenHandle softBody, haylen::physics3d::Simulation3DClient::VertexData which, varn_dataview* values) noexcept override {
        calls.emplace_back("readSoftBodyVertices");
        if (answers.readSoftBodyVertices) {
            answers.readSoftBodyVertices(softBody, which, values);
            return;
        }
        haylen::physics3d::Simulation3DProvider::readSoftBodyVertices(softBody, which, values);
    }

    void writeSoftBodyVelocities(HaylenHandle softBody, varn_dataview* values) noexcept override {
        calls.emplace_back("writeSoftBodyVelocities");
        if (answers.writeSoftBodyVelocities) {
            answers.writeSoftBodyVelocities(softBody, values);
            return;
        }
        haylen::physics3d::Simulation3DProvider::writeSoftBodyVelocities(softBody, values);
    }

    [[nodiscard]] bool isSoftBodyVertexPinned(HaylenHandle softBody, std::uint32_t vertex) noexcept override {
        calls.emplace_back("isSoftBodyVertexPinned");
        if (answers.isSoftBodyVertexPinned) {
            return answers.isSoftBodyVertexPinned(softBody, vertex);
        }
        return haylen::physics3d::Simulation3DProvider::isSoftBodyVertexPinned(softBody, vertex);
    }

    void pinSoftBodyVertex(HaylenHandle softBody, std::uint32_t vertex) noexcept override {
        calls.emplace_back("pinSoftBodyVertex");
        if (answers.pinSoftBodyVertex) {
            answers.pinSoftBodyVertex(softBody, vertex);
            return;
        }
        haylen::physics3d::Simulation3DProvider::pinSoftBodyVertex(softBody, vertex);
    }

    void unpinSoftBodyVertex(HaylenHandle softBody, std::uint32_t vertex) noexcept override {
        calls.emplace_back("unpinSoftBodyVertex");
        if (answers.unpinSoftBodyVertex) {
            answers.unpinSoftBodyVertex(softBody, vertex);
            return;
        }
        haylen::physics3d::Simulation3DProvider::unpinSoftBodyVertex(softBody, vertex);
    }

    void moveSoftBodyVertex(HaylenHandle softBody, std::uint32_t vertex, haylen::math::Vec3 target, float seconds) noexcept override {
        calls.emplace_back("moveSoftBodyVertex");
        if (answers.moveSoftBodyVertex) {
            answers.moveSoftBodyVertex(softBody, vertex, target, seconds);
            return;
        }
        haylen::physics3d::Simulation3DProvider::moveSoftBodyVertex(softBody, vertex, target, seconds);
    }

    void blowSoftBody(HaylenHandle softBody, const haylen::physics3d::Simulation3DClient::Air& air) override {
        calls.emplace_back("blowSoftBody");
        if (answers.blowSoftBody) {
            answers.blowSoftBody(softBody, air);
            return;
        }
        haylen::physics3d::Simulation3DProvider::blowSoftBody(softBody, air);
    }

    void skinSoftBody(HaylenHandle softBody, const haylen::physics3d::Simulation3DClient::Skin& skin) override {
        calls.emplace_back("skinSoftBody");
        if (answers.skinSoftBody) {
            answers.skinSoftBody(softBody, skin);
            return;
        }
        haylen::physics3d::Simulation3DProvider::skinSoftBody(softBody, skin);
    }

    void collectSoftBodies(haylen::math::Box3D box, std::uint32_t mask, HaylenSink softBodies) noexcept override {
        calls.emplace_back("collectSoftBodies");
        if (answers.collectSoftBodies) {
            answers.collectSoftBodies(box, mask, softBodies);
            return;
        }
        haylen::physics3d::Simulation3DProvider::collectSoftBodies(box, mask, softBodies);
    }

    void collectActiveBodies(HaylenSink bodies) noexcept override {
        calls.emplace_back("collectActiveBodies");
        if (answers.collectActiveBodies) {
            answers.collectActiveBodies(bodies);
        }
    }

    void collectBodies(HaylenSink bodies) noexcept override {
        calls.emplace_back("collectBodies");
        if (answers.collectBodies) {
            answers.collectBodies(bodies);
        }
    }

    void collectJoints(HaylenSink joints) noexcept override {
        calls.emplace_back("collectJoints");
        if (answers.collectJoints) {
            answers.collectJoints(joints);
            return;
        }
        haylen::physics3d::Simulation3DProvider::collectJoints(joints);
    }

    [[nodiscard]] haylen::math::Box3D getBounds() noexcept override {
        calls.emplace_back("getBounds");
        if (answers.getBounds) {
            return answers.getBounds();
        }
        return {};
    }

    [[nodiscard]] haylen::physics3d::Simulation3DClient::Hit castRay(const haylen::physics3d::Simulation3DClient::Ray& ray, haylen::physics3d::Simulation3DClient::Collect collect, const haylen::physics3d::Simulation3DClient::QueryFilter& filter) override {
        calls.emplace_back("castRay");
        if (answers.castRay) {
            return answers.castRay(ray, collect, filter);
        }
        return haylen::physics3d::Simulation3DProvider::castRay(ray, collect, filter);
    }

    void castRayAll(const haylen::physics3d::Simulation3DClient::Ray& ray, const haylen::physics3d::Simulation3DClient::QueryFilter& filter, HaylenSink hits) override {
        calls.emplace_back("castRayAll");
        if (answers.castRayAll) {
            answers.castRayAll(ray, filter, hits);
            return;
        }
        haylen::physics3d::Simulation3DProvider::castRayAll(ray, filter, hits);
    }

    [[nodiscard]] haylen::physics3d::Simulation3DClient::Hit castShape(const haylen::physics3d::Simulation3DClient::ShapeCast& cast, haylen::physics3d::Simulation3DClient::Collect collect, const haylen::physics3d::Simulation3DClient::QueryFilter& filter) override {
        calls.emplace_back("castShape");
        if (answers.castShape) {
            return answers.castShape(cast, collect, filter);
        }
        return haylen::physics3d::Simulation3DProvider::castShape(cast, collect, filter);
    }

    void castShapeAll(const haylen::physics3d::Simulation3DClient::ShapeCast& cast, const haylen::physics3d::Simulation3DClient::QueryFilter& filter, HaylenSink hits) override {
        calls.emplace_back("castShapeAll");
        if (answers.castShapeAll) {
            answers.castShapeAll(cast, filter, hits);
            return;
        }
        haylen::physics3d::Simulation3DProvider::castShapeAll(cast, filter, hits);
    }

    void collideShape(const haylen::physics3d::Simulation3DClient::PlacedShape& placed, const haylen::physics3d::Simulation3DClient::QueryFilter& filter, HaylenSink hits) override {
        calls.emplace_back("collideShape");
        if (answers.collideShape) {
            answers.collideShape(placed, filter, hits);
            return;
        }
        haylen::physics3d::Simulation3DProvider::collideShape(placed, filter, hits);
    }

    void collideContacts(const haylen::physics3d::Simulation3DClient::PlacedShape& placed, const haylen::physics3d::Simulation3DClient::QueryFilter& filter, HaylenSink hits) override {
        calls.emplace_back("collideContacts");
        if (answers.collideContacts) {
            answers.collideContacts(placed, filter, hits);
            return;
        }
        haylen::physics3d::Simulation3DProvider::collideContacts(placed, filter, hits);
    }

    void queryPoint(haylen::math::Vec3 point, const haylen::physics3d::Simulation3DClient::QueryFilter& filter, HaylenSink bodies) override {
        calls.emplace_back("queryPoint");
        if (answers.queryPoint) {
            answers.queryPoint(point, filter, bodies);
            return;
        }
        haylen::physics3d::Simulation3DProvider::queryPoint(point, filter, bodies);
    }

    void querySphere(const haylen::physics3d::Simulation3DClient::Sphere& sphere, const haylen::physics3d::Simulation3DClient::QueryFilter& filter, HaylenSink bodies) override {
        calls.emplace_back("querySphere");
        if (answers.querySphere) {
            answers.querySphere(sphere, filter, bodies);
            return;
        }
        haylen::physics3d::Simulation3DProvider::querySphere(sphere, filter, bodies);
    }

    void queryBox(haylen::math::Box3D box, const haylen::physics3d::Simulation3DClient::QueryFilter& filter, HaylenSink bodies) override {
        calls.emplace_back("queryBox");
        if (answers.queryBox) {
            answers.queryBox(box, filter, bodies);
            return;
        }
        haylen::physics3d::Simulation3DProvider::queryBox(box, filter, bodies);
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
