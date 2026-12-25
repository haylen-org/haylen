// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `2f40e8cce78da73fb4c870a66b81a424b77d90fcb38de4e56b2d7b90e52fb60b`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/Simulation2DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.physics2d.Simulation2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics2DSimulation2D final : public haylen::physics2d::Simulation2DProvider {
  public:
    struct Answers {
        std::function<void(float deltaSeconds)> step;
        std::function<void(haylen::physics2d::Simulation2DClient::Event kind, HaylenSink contacts)> readEvents;
        std::function<void(HaylenSink breaks)> readJointBreaks;
        std::function<void(HaylenSink moves)> readMoves;
        std::function<void(haylen::physics2d::ContactFilter2DClient filter)> setContactFilter;
        std::function<void(const haylen::physics2d::Simulation2DClient::Settings& options)> configure;
        std::function<haylen::physics2d::Simulation2DClient::Settings()> getSettings;
        std::function<void()> wakeAll;
        std::function<haylen::physics2d::Simulation2DClient::Stats()> getStats;
        std::function<std::uint64_t()> getActiveBodyCount;
        std::function<void(haylen::debug::DebugDrawClient target)> drawDebug;
        std::function<std::uint64_t()> computeStateHash;
        std::function<void(HaylenSink bytes)> saveState;
        std::function<bool(std::span<const std::byte> state)> restoreState;
        std::function<std::uint64_t()> computeLayoutHash;
        std::function<HaylenHandle(const haylen::physics2d::Simulation2DClient::BodyOptions& options)> addBody;
        std::function<void(HaylenHandle body)> destroyBody;
        std::function<bool(HaylenHandle body)> isBodyValid;
        std::function<std::uint64_t(HaylenHandle body)> getBodySlot;
        std::function<haylen::physics2d::Simulation2DClient::BodyType(HaylenHandle body)> getBodyType;
        std::function<void(HaylenHandle body, haylen::physics2d::Simulation2DClient::BodyType value)> setBodyType;
        std::function<haylen::physics2d::Simulation2DClient::BodyTransform(HaylenHandle body)> getBodyTransform;
        std::function<void(HaylenHandle body, const haylen::physics2d::Simulation2DClient::BodyTransform& value)> setBodyTransform;
        std::function<void(HaylenHandle body, const haylen::physics2d::Simulation2DClient::BodyTransform& target, float seconds)> moveBody;
        std::function<haylen::math::Vec2(HaylenHandle body, haylen::physics2d::Simulation2DClient::BodyVector which)> getBodyVector;
        std::function<void(HaylenHandle body, haylen::math::Vec2 value)> setBodyLinearVelocity;
        std::function<float(HaylenHandle body, haylen::physics2d::Simulation2DClient::BodyValue which)> getBodyValue;
        std::function<void(HaylenHandle body, haylen::physics2d::Simulation2DClient::BodyValue which, float value)> setBodyValue;
        std::function<bool(HaylenHandle body, haylen::physics2d::Simulation2DClient::BodyFlag which)> hasBodyFlag;
        std::function<void(HaylenHandle body, haylen::physics2d::Simulation2DClient::BodyFlag which)> enableBodyFlag;
        std::function<void(HaylenHandle body, haylen::physics2d::Simulation2DClient::BodyFlag which)> disableBodyFlag;
        std::function<bool(HaylenHandle body)> hasFastRotation;
        std::function<haylen::physics2d::Simulation2DClient::MotionLocks(HaylenHandle body)> getMotionLocks;
        std::function<void(HaylenHandle body, const haylen::physics2d::Simulation2DClient::MotionLocks& value)> setMotionLocks;
        std::function<haylen::physics2d::Simulation2DClient::MassData(HaylenHandle body)> getMassData;
        std::function<void(HaylenHandle body, const haylen::physics2d::Simulation2DClient::MassData& value)> setMassData;
        std::function<void(HaylenHandle body)> resetMass;
        std::function<haylen::math::Vec2(HaylenHandle body, haylen::math::Vec2 point)> getVelocityAt;
        std::function<void(HaylenHandle body, const haylen::physics2d::Simulation2DClient::Push& push)> pushBody;
        std::function<void(HaylenHandle body, const haylen::physics2d::Simulation2DClient::Turn& turn)> turnBody;
        std::function<void(HaylenHandle body, float seconds)> setDroppingThrough;
        std::function<bool(HaylenHandle body)> isDroppingThrough;
        std::function<void(HaylenHandle body, const haylen::physics2d::Simulation2DClient::BodyShape& shape)> setBodyShape;
        std::function<void(HaylenHandle body, HaylenHandle compound)> addChild;
        std::function<void(HaylenHandle body, HaylenHandle compound, std::uint32_t index)> removeChild;
        std::function<void(HaylenHandle body, HaylenSink bodies)> collectOverlaps;
        std::function<haylen::math::Rect2D(HaylenHandle body)> getBodyBounds;
        std::function<void(HaylenHandle body, HaylenSink contacts)> readBodyContacts;
        std::function<bool(HaylenHandle body)> isTouching;
        std::function<void(HaylenHandle body, HaylenSink outlines)> readBodyOutlines;
        std::function<void(HaylenHandle body, haylen::physics2d::Simulation2DClient::Space space, HaylenSink parts)> readParts;
        std::function<void(haylen::math::Rect2D area, haylen::physics2d::Simulation2DClient::Space space, HaylenSink parts)> overlapParts;
        std::function<void(HaylenHandle part, const haylen::physics2d::Simulation2DClient::Wind& wind)> applyWind;
        std::function<haylen::physics2d::Simulation2DClient::ClosestPoint(HaylenHandle body, haylen::math::Vec2 point)> getClosestPoint;
        std::function<bool(std::span<const HaylenVec2> points)> isSolidPolygon;
        std::function<haylen::math::Vec2(HaylenHandle body, haylen::math::Vec2 local)> toWorldPoint;
        std::function<haylen::math::Vec2(HaylenHandle body, haylen::math::Vec2 point)> toLocalPoint;
        std::function<haylen::math::Vec2(HaylenHandle body, haylen::math::Vec2 local)> toWorldVector;
        std::function<HaylenHandle(const haylen::physics2d::Simulation2DClient::JointOptions& options)> addJoint;
        std::function<void(HaylenHandle joint)> destroyJoint;
        std::function<bool(HaylenHandle joint)> isJointValid;
        std::function<haylen::physics2d::Simulation2DClient::JointType(HaylenHandle joint)> getJointType;
        std::function<haylen::physics2d::Simulation2DClient::JointBodies(HaylenHandle joint)> getJointBodies;
        std::function<bool(HaylenHandle joint)> isJointEnabled;
        std::function<void(HaylenHandle joint)> enableJoint;
        std::function<void(HaylenHandle joint)> disableJoint;
        std::function<void(HaylenHandle body, HaylenSink joints)> collectBodyJoints;
        std::function<float(HaylenHandle joint, haylen::physics2d::Simulation2DClient::JointValue which)> getJointValue;
        std::function<void(HaylenHandle joint, haylen::physics2d::Simulation2DClient::JointValue which, float value)> setJointValue;
        std::function<haylen::math::Vec2(HaylenHandle joint, haylen::physics2d::Simulation2DClient::JointVector which)> getJointVector;
        std::function<void(HaylenHandle joint, haylen::physics2d::Simulation2DClient::JointVector which, haylen::math::Vec2 value)> setJointVector;
        std::function<haylen::physics2d::Simulation2DClient::Load(HaylenHandle joint)> getJointLoad;
        std::function<haylen::physics2d::Simulation2DClient::Spring(HaylenHandle joint)> getConstraintSpring;
        std::function<void(HaylenHandle joint, const haylen::physics2d::Simulation2DClient::Spring& value)> setConstraintSpring;
        std::function<haylen::physics2d::Simulation2DClient::Spring(HaylenHandle joint)> getJointSpring;
        std::function<void(HaylenHandle joint, const haylen::physics2d::Simulation2DClient::Spring& value)> setJointSpring;
        std::function<haylen::physics2d::Simulation2DClient::Motor(HaylenHandle joint)> getJointMotor;
        std::function<void(HaylenHandle joint, const haylen::physics2d::Simulation2DClient::Motor& value)> setJointMotor;
        std::function<void(HaylenHandle joint, float lower, float upper)> setJointLimits;
        std::function<haylen::physics2d::CharacterMotion2DClient(HaylenHandle body, const haylen::physics2d::Simulation2DClient::CharacterOptions& options)> createCharacter;
        std::function<haylen::physics2d::Simulation2DClient::Hit(const haylen::physics2d::Simulation2DClient::Ray& ray, haylen::physics2d::Simulation2DClient::Collect collect, const haylen::physics2d::Simulation2DClient::QueryFilter& filter)> castRay;
        std::function<void(const haylen::physics2d::Simulation2DClient::Ray& ray, const haylen::physics2d::Simulation2DClient::QueryFilter& filter, HaylenSink hits)> castRayAll;
        std::function<haylen::physics2d::Simulation2DClient::Hit(const haylen::physics2d::Simulation2DClient::ShapeCast& cast, haylen::physics2d::Simulation2DClient::Collect collect, const haylen::physics2d::Simulation2DClient::QueryFilter& filter)> castShape;
        std::function<void(const haylen::physics2d::Simulation2DClient::ShapeCast& cast, const haylen::physics2d::Simulation2DClient::QueryFilter& filter, HaylenSink hits)> castShapeAll;
        std::function<void(HaylenHandle shape, const haylen::physics2d::Simulation2DClient::BodyTransform& transform, const haylen::physics2d::Simulation2DClient::QueryFilter& filter, HaylenSink bodies)> overlapShape;
        std::function<void(haylen::math::Vec2 point, const haylen::physics2d::Simulation2DClient::QueryFilter& filter, HaylenSink bodies)> queryPoint;
        std::function<void(const haylen::physics2d::Simulation2DClient::Circle& circle, const haylen::physics2d::Simulation2DClient::QueryFilter& filter, HaylenSink bodies)> queryCircle;
        std::function<void(haylen::math::Rect2D area, const haylen::physics2d::Simulation2DClient::QueryFilter& filter, HaylenSink bodies)> queryRect;
        std::function<void(haylen::math::Vec2 point, float radius, const haylen::physics2d::Simulation2DClient::QueryFilter& filter, HaylenSink bodies)> pick;
        std::function<void(const haylen::physics2d::Simulation2DClient::Search& search, HaylenSink found)> findBodies;
        std::function<HaylenHandle(const haylen::physics2d::Simulation2DClient::Line& line)> castLine;
        std::function<std::uint32_t(HaylenHandle body)> getBodyCategory;
        std::function<void()> release;
    };

    FakePhysics2DSimulation2D() : Simulation2DProvider(this) {}

    Answers answers;
    std::vector<std::string_view> calls;

    void step(float deltaSeconds) noexcept override {
        calls.emplace_back("step");
        if (answers.step) {
            answers.step(deltaSeconds);
        }
    }

    void readEvents(haylen::physics2d::Simulation2DClient::Event kind, HaylenSink contacts) noexcept override {
        calls.emplace_back("readEvents");
        if (answers.readEvents) {
            answers.readEvents(kind, contacts);
        }
    }

    void readJointBreaks(HaylenSink breaks) noexcept override {
        calls.emplace_back("readJointBreaks");
        if (answers.readJointBreaks) {
            answers.readJointBreaks(breaks);
            return;
        }
        haylen::physics2d::Simulation2DProvider::readJointBreaks(breaks);
    }

    void readMoves(HaylenSink moves) noexcept override {
        calls.emplace_back("readMoves");
        if (answers.readMoves) {
            answers.readMoves(moves);
        }
    }

    void setContactFilter(haylen::physics2d::ContactFilter2DClient filter) override {
        calls.emplace_back("setContactFilter");
        if (answers.setContactFilter) {
            answers.setContactFilter(filter);
            return;
        }
        haylen::physics2d::Simulation2DProvider::setContactFilter(filter);
    }

    void configure(const haylen::physics2d::Simulation2DClient::Settings& options) override {
        calls.emplace_back("configure");
        if (answers.configure) {
            answers.configure(options);
        }
    }

    [[nodiscard]] haylen::physics2d::Simulation2DClient::Settings getSettings() noexcept override {
        calls.emplace_back("getSettings");
        if (answers.getSettings) {
            return answers.getSettings();
        }
        return {};
    }

    void wakeAll() override {
        calls.emplace_back("wakeAll");
        if (answers.wakeAll) {
            answers.wakeAll();
            return;
        }
        haylen::physics2d::Simulation2DProvider::wakeAll();
    }

    [[nodiscard]] haylen::physics2d::Simulation2DClient::Stats getStats() noexcept override {
        calls.emplace_back("getStats");
        if (answers.getStats) {
            return answers.getStats();
        }
        return {};
    }

    [[nodiscard]] std::uint64_t getActiveBodyCount() override {
        calls.emplace_back("getActiveBodyCount");
        if (answers.getActiveBodyCount) {
            return answers.getActiveBodyCount();
        }
        return haylen::physics2d::Simulation2DProvider::getActiveBodyCount();
    }

    void drawDebug(haylen::debug::DebugDrawClient target) override {
        calls.emplace_back("drawDebug");
        if (answers.drawDebug) {
            answers.drawDebug(target);
            return;
        }
        haylen::physics2d::Simulation2DProvider::drawDebug(target);
    }

    [[nodiscard]] std::uint64_t computeStateHash() override {
        calls.emplace_back("computeStateHash");
        if (answers.computeStateHash) {
            return answers.computeStateHash();
        }
        return haylen::physics2d::Simulation2DProvider::computeStateHash();
    }

    void saveState(HaylenSink bytes) override {
        calls.emplace_back("saveState");
        if (answers.saveState) {
            answers.saveState(bytes);
            return;
        }
        haylen::physics2d::Simulation2DProvider::saveState(bytes);
    }

    [[nodiscard]] bool restoreState(std::span<const std::byte> state) override {
        calls.emplace_back("restoreState");
        if (answers.restoreState) {
            return answers.restoreState(state);
        }
        return haylen::physics2d::Simulation2DProvider::restoreState(state);
    }

    [[nodiscard]] std::uint64_t computeLayoutHash() override {
        calls.emplace_back("computeLayoutHash");
        if (answers.computeLayoutHash) {
            return answers.computeLayoutHash();
        }
        return haylen::physics2d::Simulation2DProvider::computeLayoutHash();
    }

    [[nodiscard]] HaylenHandle addBody(const haylen::physics2d::Simulation2DClient::BodyOptions& options) override {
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

    [[nodiscard]] std::uint64_t getBodySlot(HaylenHandle body) noexcept override {
        calls.emplace_back("getBodySlot");
        if (answers.getBodySlot) {
            return answers.getBodySlot(body);
        }
        return {};
    }

    [[nodiscard]] haylen::physics2d::Simulation2DClient::BodyType getBodyType(HaylenHandle body) noexcept override {
        calls.emplace_back("getBodyType");
        if (answers.getBodyType) {
            return answers.getBodyType(body);
        }
        return {};
    }

    void setBodyType(HaylenHandle body, haylen::physics2d::Simulation2DClient::BodyType value) noexcept override {
        calls.emplace_back("setBodyType");
        if (answers.setBodyType) {
            answers.setBodyType(body, value);
        }
    }

    [[nodiscard]] haylen::physics2d::Simulation2DClient::BodyTransform getBodyTransform(HaylenHandle body) noexcept override {
        calls.emplace_back("getBodyTransform");
        if (answers.getBodyTransform) {
            return answers.getBodyTransform(body);
        }
        return {};
    }

    void setBodyTransform(HaylenHandle body, const haylen::physics2d::Simulation2DClient::BodyTransform& value) override {
        calls.emplace_back("setBodyTransform");
        if (answers.setBodyTransform) {
            answers.setBodyTransform(body, value);
        }
    }

    void moveBody(HaylenHandle body, const haylen::physics2d::Simulation2DClient::BodyTransform& target, float seconds) override {
        calls.emplace_back("moveBody");
        if (answers.moveBody) {
            answers.moveBody(body, target, seconds);
        }
    }

    [[nodiscard]] haylen::math::Vec2 getBodyVector(HaylenHandle body, haylen::physics2d::Simulation2DClient::BodyVector which) noexcept override {
        calls.emplace_back("getBodyVector");
        if (answers.getBodyVector) {
            return answers.getBodyVector(body, which);
        }
        return {};
    }

    void setBodyLinearVelocity(HaylenHandle body, haylen::math::Vec2 value) noexcept override {
        calls.emplace_back("setBodyLinearVelocity");
        if (answers.setBodyLinearVelocity) {
            answers.setBodyLinearVelocity(body, value);
        }
    }

    [[nodiscard]] float getBodyValue(HaylenHandle body, haylen::physics2d::Simulation2DClient::BodyValue which) noexcept override {
        calls.emplace_back("getBodyValue");
        if (answers.getBodyValue) {
            return answers.getBodyValue(body, which);
        }
        return {};
    }

    void setBodyValue(HaylenHandle body, haylen::physics2d::Simulation2DClient::BodyValue which, float value) noexcept override {
        calls.emplace_back("setBodyValue");
        if (answers.setBodyValue) {
            answers.setBodyValue(body, which, value);
        }
    }

    [[nodiscard]] bool hasBodyFlag(HaylenHandle body, haylen::physics2d::Simulation2DClient::BodyFlag which) noexcept override {
        calls.emplace_back("hasBodyFlag");
        if (answers.hasBodyFlag) {
            return answers.hasBodyFlag(body, which);
        }
        return {};
    }

    void enableBodyFlag(HaylenHandle body, haylen::physics2d::Simulation2DClient::BodyFlag which) noexcept override {
        calls.emplace_back("enableBodyFlag");
        if (answers.enableBodyFlag) {
            answers.enableBodyFlag(body, which);
        }
    }

    void disableBodyFlag(HaylenHandle body, haylen::physics2d::Simulation2DClient::BodyFlag which) noexcept override {
        calls.emplace_back("disableBodyFlag");
        if (answers.disableBodyFlag) {
            answers.disableBodyFlag(body, which);
        }
    }

    [[nodiscard]] bool hasFastRotation(HaylenHandle body) override {
        calls.emplace_back("hasFastRotation");
        if (answers.hasFastRotation) {
            return answers.hasFastRotation(body);
        }
        return haylen::physics2d::Simulation2DProvider::hasFastRotation(body);
    }

    [[nodiscard]] haylen::physics2d::Simulation2DClient::MotionLocks getMotionLocks(HaylenHandle body) noexcept override {
        calls.emplace_back("getMotionLocks");
        if (answers.getMotionLocks) {
            return answers.getMotionLocks(body);
        }
        return haylen::physics2d::Simulation2DProvider::getMotionLocks(body);
    }

    void setMotionLocks(HaylenHandle body, const haylen::physics2d::Simulation2DClient::MotionLocks& value) override {
        calls.emplace_back("setMotionLocks");
        if (answers.setMotionLocks) {
            answers.setMotionLocks(body, value);
            return;
        }
        haylen::physics2d::Simulation2DProvider::setMotionLocks(body, value);
    }

    [[nodiscard]] haylen::physics2d::Simulation2DClient::MassData getMassData(HaylenHandle body) noexcept override {
        calls.emplace_back("getMassData");
        if (answers.getMassData) {
            return answers.getMassData(body);
        }
        return {};
    }

    void setMassData(HaylenHandle body, const haylen::physics2d::Simulation2DClient::MassData& value) override {
        calls.emplace_back("setMassData");
        if (answers.setMassData) {
            answers.setMassData(body, value);
            return;
        }
        haylen::physics2d::Simulation2DProvider::setMassData(body, value);
    }

    void resetMass(HaylenHandle body) override {
        calls.emplace_back("resetMass");
        if (answers.resetMass) {
            answers.resetMass(body);
            return;
        }
        haylen::physics2d::Simulation2DProvider::resetMass(body);
    }

    [[nodiscard]] haylen::math::Vec2 getVelocityAt(HaylenHandle body, haylen::math::Vec2 point) override {
        calls.emplace_back("getVelocityAt");
        if (answers.getVelocityAt) {
            return answers.getVelocityAt(body, point);
        }
        return haylen::physics2d::Simulation2DProvider::getVelocityAt(body, point);
    }

    void pushBody(HaylenHandle body, const haylen::physics2d::Simulation2DClient::Push& push) override {
        calls.emplace_back("pushBody");
        if (answers.pushBody) {
            answers.pushBody(body, push);
        }
    }

    void turnBody(HaylenHandle body, const haylen::physics2d::Simulation2DClient::Turn& turn) override {
        calls.emplace_back("turnBody");
        if (answers.turnBody) {
            answers.turnBody(body, turn);
        }
    }

    void setDroppingThrough(HaylenHandle body, float seconds) override {
        calls.emplace_back("setDroppingThrough");
        if (answers.setDroppingThrough) {
            answers.setDroppingThrough(body, seconds);
            return;
        }
        haylen::physics2d::Simulation2DProvider::setDroppingThrough(body, seconds);
    }

    [[nodiscard]] bool isDroppingThrough(HaylenHandle body) noexcept override {
        calls.emplace_back("isDroppingThrough");
        if (answers.isDroppingThrough) {
            return answers.isDroppingThrough(body);
        }
        return haylen::physics2d::Simulation2DProvider::isDroppingThrough(body);
    }

    void setBodyShape(HaylenHandle body, const haylen::physics2d::Simulation2DClient::BodyShape& shape) override {
        calls.emplace_back("setBodyShape");
        if (answers.setBodyShape) {
            answers.setBodyShape(body, shape);
        }
    }

    void addChild(HaylenHandle body, HaylenHandle compound) override {
        calls.emplace_back("addChild");
        if (answers.addChild) {
            answers.addChild(body, compound);
            return;
        }
        haylen::physics2d::Simulation2DProvider::addChild(body, compound);
    }

    void removeChild(HaylenHandle body, HaylenHandle compound, std::uint32_t index) override {
        calls.emplace_back("removeChild");
        if (answers.removeChild) {
            answers.removeChild(body, compound, index);
            return;
        }
        haylen::physics2d::Simulation2DProvider::removeChild(body, compound, index);
    }

    void collectOverlaps(HaylenHandle body, HaylenSink bodies) override {
        calls.emplace_back("collectOverlaps");
        if (answers.collectOverlaps) {
            answers.collectOverlaps(body, bodies);
            return;
        }
        haylen::physics2d::Simulation2DProvider::collectOverlaps(body, bodies);
    }

    [[nodiscard]] haylen::math::Rect2D getBodyBounds(HaylenHandle body) noexcept override {
        calls.emplace_back("getBodyBounds");
        if (answers.getBodyBounds) {
            return answers.getBodyBounds(body);
        }
        return {};
    }

    void readBodyContacts(HaylenHandle body, HaylenSink contacts) override {
        calls.emplace_back("readBodyContacts");
        if (answers.readBodyContacts) {
            answers.readBodyContacts(body, contacts);
            return;
        }
        haylen::physics2d::Simulation2DProvider::readBodyContacts(body, contacts);
    }

    [[nodiscard]] bool isTouching(HaylenHandle body) override {
        calls.emplace_back("isTouching");
        if (answers.isTouching) {
            return answers.isTouching(body);
        }
        return haylen::physics2d::Simulation2DProvider::isTouching(body);
    }

    void readBodyOutlines(HaylenHandle body, HaylenSink outlines) override {
        calls.emplace_back("readBodyOutlines");
        if (answers.readBodyOutlines) {
            answers.readBodyOutlines(body, outlines);
            return;
        }
        haylen::physics2d::Simulation2DProvider::readBodyOutlines(body, outlines);
    }

    void readParts(HaylenHandle body, haylen::physics2d::Simulation2DClient::Space space, HaylenSink parts) override {
        calls.emplace_back("readParts");
        if (answers.readParts) {
            answers.readParts(body, space, parts);
            return;
        }
        haylen::physics2d::Simulation2DProvider::readParts(body, space, parts);
    }

    void overlapParts(haylen::math::Rect2D area, haylen::physics2d::Simulation2DClient::Space space, HaylenSink parts) override {
        calls.emplace_back("overlapParts");
        if (answers.overlapParts) {
            answers.overlapParts(area, space, parts);
            return;
        }
        haylen::physics2d::Simulation2DProvider::overlapParts(area, space, parts);
    }

    void applyWind(HaylenHandle part, const haylen::physics2d::Simulation2DClient::Wind& wind) override {
        calls.emplace_back("applyWind");
        if (answers.applyWind) {
            answers.applyWind(part, wind);
            return;
        }
        haylen::physics2d::Simulation2DProvider::applyWind(part, wind);
    }

    [[nodiscard]] haylen::physics2d::Simulation2DClient::ClosestPoint getClosestPoint(HaylenHandle body, haylen::math::Vec2 point) override {
        calls.emplace_back("getClosestPoint");
        if (answers.getClosestPoint) {
            return answers.getClosestPoint(body, point);
        }
        return haylen::physics2d::Simulation2DProvider::getClosestPoint(body, point);
    }

    [[nodiscard]] bool isSolidPolygon(std::span<const HaylenVec2> points) override {
        calls.emplace_back("isSolidPolygon");
        if (answers.isSolidPolygon) {
            return answers.isSolidPolygon(points);
        }
        return haylen::physics2d::Simulation2DProvider::isSolidPolygon(points);
    }

    [[nodiscard]] haylen::math::Vec2 toWorldPoint(HaylenHandle body, haylen::math::Vec2 local) override {
        calls.emplace_back("toWorldPoint");
        if (answers.toWorldPoint) {
            return answers.toWorldPoint(body, local);
        }
        return haylen::physics2d::Simulation2DProvider::toWorldPoint(body, local);
    }

    [[nodiscard]] haylen::math::Vec2 toLocalPoint(HaylenHandle body, haylen::math::Vec2 point) override {
        calls.emplace_back("toLocalPoint");
        if (answers.toLocalPoint) {
            return answers.toLocalPoint(body, point);
        }
        return haylen::physics2d::Simulation2DProvider::toLocalPoint(body, point);
    }

    [[nodiscard]] haylen::math::Vec2 toWorldVector(HaylenHandle body, haylen::math::Vec2 local) override {
        calls.emplace_back("toWorldVector");
        if (answers.toWorldVector) {
            return answers.toWorldVector(body, local);
        }
        return haylen::physics2d::Simulation2DProvider::toWorldVector(body, local);
    }

    [[nodiscard]] HaylenHandle addJoint(const haylen::physics2d::Simulation2DClient::JointOptions& options) override {
        calls.emplace_back("addJoint");
        if (answers.addJoint) {
            return answers.addJoint(options);
        }
        return haylen::physics2d::Simulation2DProvider::addJoint(options);
    }

    void destroyJoint(HaylenHandle joint) noexcept override {
        calls.emplace_back("destroyJoint");
        if (answers.destroyJoint) {
            answers.destroyJoint(joint);
            return;
        }
        haylen::physics2d::Simulation2DProvider::destroyJoint(joint);
    }

    [[nodiscard]] bool isJointValid(HaylenHandle joint) noexcept override {
        calls.emplace_back("isJointValid");
        if (answers.isJointValid) {
            return answers.isJointValid(joint);
        }
        return haylen::physics2d::Simulation2DProvider::isJointValid(joint);
    }

    [[nodiscard]] haylen::physics2d::Simulation2DClient::JointType getJointType(HaylenHandle joint) noexcept override {
        calls.emplace_back("getJointType");
        if (answers.getJointType) {
            return answers.getJointType(joint);
        }
        return haylen::physics2d::Simulation2DProvider::getJointType(joint);
    }

    [[nodiscard]] haylen::physics2d::Simulation2DClient::JointBodies getJointBodies(HaylenHandle joint) noexcept override {
        calls.emplace_back("getJointBodies");
        if (answers.getJointBodies) {
            return answers.getJointBodies(joint);
        }
        return haylen::physics2d::Simulation2DProvider::getJointBodies(joint);
    }

    [[nodiscard]] bool isJointEnabled(HaylenHandle joint) noexcept override {
        calls.emplace_back("isJointEnabled");
        if (answers.isJointEnabled) {
            return answers.isJointEnabled(joint);
        }
        return haylen::physics2d::Simulation2DProvider::isJointEnabled(joint);
    }

    void enableJoint(HaylenHandle joint) noexcept override {
        calls.emplace_back("enableJoint");
        if (answers.enableJoint) {
            answers.enableJoint(joint);
            return;
        }
        haylen::physics2d::Simulation2DProvider::enableJoint(joint);
    }

    void disableJoint(HaylenHandle joint) noexcept override {
        calls.emplace_back("disableJoint");
        if (answers.disableJoint) {
            answers.disableJoint(joint);
            return;
        }
        haylen::physics2d::Simulation2DProvider::disableJoint(joint);
    }

    void collectBodyJoints(HaylenHandle body, HaylenSink joints) noexcept override {
        calls.emplace_back("collectBodyJoints");
        if (answers.collectBodyJoints) {
            answers.collectBodyJoints(body, joints);
            return;
        }
        haylen::physics2d::Simulation2DProvider::collectBodyJoints(body, joints);
    }

    [[nodiscard]] float getJointValue(HaylenHandle joint, haylen::physics2d::Simulation2DClient::JointValue which) noexcept override {
        calls.emplace_back("getJointValue");
        if (answers.getJointValue) {
            return answers.getJointValue(joint, which);
        }
        return haylen::physics2d::Simulation2DProvider::getJointValue(joint, which);
    }

    void setJointValue(HaylenHandle joint, haylen::physics2d::Simulation2DClient::JointValue which, float value) noexcept override {
        calls.emplace_back("setJointValue");
        if (answers.setJointValue) {
            answers.setJointValue(joint, which, value);
            return;
        }
        haylen::physics2d::Simulation2DProvider::setJointValue(joint, which, value);
    }

    [[nodiscard]] haylen::math::Vec2 getJointVector(HaylenHandle joint, haylen::physics2d::Simulation2DClient::JointVector which) noexcept override {
        calls.emplace_back("getJointVector");
        if (answers.getJointVector) {
            return answers.getJointVector(joint, which);
        }
        return haylen::physics2d::Simulation2DProvider::getJointVector(joint, which);
    }

    void setJointVector(HaylenHandle joint, haylen::physics2d::Simulation2DClient::JointVector which, haylen::math::Vec2 value) noexcept override {
        calls.emplace_back("setJointVector");
        if (answers.setJointVector) {
            answers.setJointVector(joint, which, value);
            return;
        }
        haylen::physics2d::Simulation2DProvider::setJointVector(joint, which, value);
    }

    [[nodiscard]] haylen::physics2d::Simulation2DClient::Load getJointLoad(HaylenHandle joint) noexcept override {
        calls.emplace_back("getJointLoad");
        if (answers.getJointLoad) {
            return answers.getJointLoad(joint);
        }
        return haylen::physics2d::Simulation2DProvider::getJointLoad(joint);
    }

    [[nodiscard]] haylen::physics2d::Simulation2DClient::Spring getConstraintSpring(HaylenHandle joint) noexcept override {
        calls.emplace_back("getConstraintSpring");
        if (answers.getConstraintSpring) {
            return answers.getConstraintSpring(joint);
        }
        return haylen::physics2d::Simulation2DProvider::getConstraintSpring(joint);
    }

    void setConstraintSpring(HaylenHandle joint, const haylen::physics2d::Simulation2DClient::Spring& value) override {
        calls.emplace_back("setConstraintSpring");
        if (answers.setConstraintSpring) {
            answers.setConstraintSpring(joint, value);
            return;
        }
        haylen::physics2d::Simulation2DProvider::setConstraintSpring(joint, value);
    }

    [[nodiscard]] haylen::physics2d::Simulation2DClient::Spring getJointSpring(HaylenHandle joint) noexcept override {
        calls.emplace_back("getJointSpring");
        if (answers.getJointSpring) {
            return answers.getJointSpring(joint);
        }
        return haylen::physics2d::Simulation2DProvider::getJointSpring(joint);
    }

    void setJointSpring(HaylenHandle joint, const haylen::physics2d::Simulation2DClient::Spring& value) override {
        calls.emplace_back("setJointSpring");
        if (answers.setJointSpring) {
            answers.setJointSpring(joint, value);
            return;
        }
        haylen::physics2d::Simulation2DProvider::setJointSpring(joint, value);
    }

    [[nodiscard]] haylen::physics2d::Simulation2DClient::Motor getJointMotor(HaylenHandle joint) noexcept override {
        calls.emplace_back("getJointMotor");
        if (answers.getJointMotor) {
            return answers.getJointMotor(joint);
        }
        return haylen::physics2d::Simulation2DProvider::getJointMotor(joint);
    }

    void setJointMotor(HaylenHandle joint, const haylen::physics2d::Simulation2DClient::Motor& value) override {
        calls.emplace_back("setJointMotor");
        if (answers.setJointMotor) {
            answers.setJointMotor(joint, value);
            return;
        }
        haylen::physics2d::Simulation2DProvider::setJointMotor(joint, value);
    }

    void setJointLimits(HaylenHandle joint, float lower, float upper) noexcept override {
        calls.emplace_back("setJointLimits");
        if (answers.setJointLimits) {
            answers.setJointLimits(joint, lower, upper);
            return;
        }
        haylen::physics2d::Simulation2DProvider::setJointLimits(joint, lower, upper);
    }

    [[nodiscard]] haylen::physics2d::CharacterMotion2DClient createCharacter(HaylenHandle body, const haylen::physics2d::Simulation2DClient::CharacterOptions& options) override {
        calls.emplace_back("createCharacter");
        if (answers.createCharacter) {
            return answers.createCharacter(body, options);
        }
        return haylen::physics2d::Simulation2DProvider::createCharacter(body, options);
    }

    [[nodiscard]] haylen::physics2d::Simulation2DClient::Hit castRay(const haylen::physics2d::Simulation2DClient::Ray& ray, haylen::physics2d::Simulation2DClient::Collect collect, const haylen::physics2d::Simulation2DClient::QueryFilter& filter) override {
        calls.emplace_back("castRay");
        if (answers.castRay) {
            return answers.castRay(ray, collect, filter);
        }
        return haylen::physics2d::Simulation2DProvider::castRay(ray, collect, filter);
    }

    void castRayAll(const haylen::physics2d::Simulation2DClient::Ray& ray, const haylen::physics2d::Simulation2DClient::QueryFilter& filter, HaylenSink hits) override {
        calls.emplace_back("castRayAll");
        if (answers.castRayAll) {
            answers.castRayAll(ray, filter, hits);
            return;
        }
        haylen::physics2d::Simulation2DProvider::castRayAll(ray, filter, hits);
    }

    [[nodiscard]] haylen::physics2d::Simulation2DClient::Hit castShape(const haylen::physics2d::Simulation2DClient::ShapeCast& cast, haylen::physics2d::Simulation2DClient::Collect collect, const haylen::physics2d::Simulation2DClient::QueryFilter& filter) override {
        calls.emplace_back("castShape");
        if (answers.castShape) {
            return answers.castShape(cast, collect, filter);
        }
        return haylen::physics2d::Simulation2DProvider::castShape(cast, collect, filter);
    }

    void castShapeAll(const haylen::physics2d::Simulation2DClient::ShapeCast& cast, const haylen::physics2d::Simulation2DClient::QueryFilter& filter, HaylenSink hits) override {
        calls.emplace_back("castShapeAll");
        if (answers.castShapeAll) {
            answers.castShapeAll(cast, filter, hits);
            return;
        }
        haylen::physics2d::Simulation2DProvider::castShapeAll(cast, filter, hits);
    }

    void overlapShape(HaylenHandle shape, const haylen::physics2d::Simulation2DClient::BodyTransform& transform, const haylen::physics2d::Simulation2DClient::QueryFilter& filter, HaylenSink bodies) override {
        calls.emplace_back("overlapShape");
        if (answers.overlapShape) {
            answers.overlapShape(shape, transform, filter, bodies);
            return;
        }
        haylen::physics2d::Simulation2DProvider::overlapShape(shape, transform, filter, bodies);
    }

    void queryPoint(haylen::math::Vec2 point, const haylen::physics2d::Simulation2DClient::QueryFilter& filter, HaylenSink bodies) override {
        calls.emplace_back("queryPoint");
        if (answers.queryPoint) {
            answers.queryPoint(point, filter, bodies);
            return;
        }
        haylen::physics2d::Simulation2DProvider::queryPoint(point, filter, bodies);
    }

    void queryCircle(const haylen::physics2d::Simulation2DClient::Circle& circle, const haylen::physics2d::Simulation2DClient::QueryFilter& filter, HaylenSink bodies) override {
        calls.emplace_back("queryCircle");
        if (answers.queryCircle) {
            answers.queryCircle(circle, filter, bodies);
            return;
        }
        haylen::physics2d::Simulation2DProvider::queryCircle(circle, filter, bodies);
    }

    void queryRect(haylen::math::Rect2D area, const haylen::physics2d::Simulation2DClient::QueryFilter& filter, HaylenSink bodies) override {
        calls.emplace_back("queryRect");
        if (answers.queryRect) {
            answers.queryRect(area, filter, bodies);
            return;
        }
        haylen::physics2d::Simulation2DProvider::queryRect(area, filter, bodies);
    }

    void pick(haylen::math::Vec2 point, float radius, const haylen::physics2d::Simulation2DClient::QueryFilter& filter, HaylenSink bodies) override {
        calls.emplace_back("pick");
        if (answers.pick) {
            answers.pick(point, radius, filter, bodies);
            return;
        }
        haylen::physics2d::Simulation2DProvider::pick(point, radius, filter, bodies);
    }

    void findBodies(const haylen::physics2d::Simulation2DClient::Search& search, HaylenSink found) override {
        calls.emplace_back("findBodies");
        if (answers.findBodies) {
            answers.findBodies(search, found);
            return;
        }
        haylen::physics2d::Simulation2DProvider::findBodies(search, found);
    }

    [[nodiscard]] HaylenHandle castLine(const haylen::physics2d::Simulation2DClient::Line& line) override {
        calls.emplace_back("castLine");
        if (answers.castLine) {
            return answers.castLine(line);
        }
        return haylen::physics2d::Simulation2DProvider::castLine(line);
    }

    [[nodiscard]] std::uint32_t getBodyCategory(HaylenHandle body) noexcept override {
        calls.emplace_back("getBodyCategory");
        if (answers.getBodyCategory) {
            return answers.getBodyCategory(body);
        }
        return {};
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
