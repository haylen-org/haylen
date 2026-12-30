// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `87b424f5a99d6f40b4ad15a89c499aa5c15c295ddd3f731d0b031d8f916dc3f0`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/Worlds2DProvider.hpp"
#include "haylen/core/ContractCallback.hpp"

namespace haylen::test {

// A fake of the service `haylen.physics2d.Worlds2D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics2DWorlds2D final : public haylen::physics2d::Worlds2DProvider {
  public:
    struct Answers {
        std::function<void(HaylenSink worlds)> listWorlds;
        std::function<HaylenHandle(std::uint64_t tree)> getOfTree;
        std::function<haylen::math::Vec2(HaylenHandle world)> getGravity;
        std::function<void(HaylenHandle world, haylen::math::Vec2 gravity)> setGravity;
        std::function<void(HaylenHandle world, float deltaSeconds)> step;
        std::function<haylen::physics2d::Worlds2DClient::Hit(HaylenHandle world, const haylen::physics2d::Simulation2DClient::Ray& ray, const haylen::physics2d::Simulation2DClient::QueryFilter& filter)> raycast;
        std::function<haylen::physics2d::Worlds2DClient::Hit(HaylenHandle world, const haylen::physics2d::Simulation2DClient::Ray& ray, const haylen::physics2d::Simulation2DClient::QueryFilter& filter)> raycastAny;
        std::function<void(HaylenHandle world, const haylen::physics2d::Simulation2DClient::Ray& ray, const haylen::physics2d::Simulation2DClient::QueryFilter& filter, HaylenSink hits)> raycastAll;
        std::function<void(HaylenHandle world, varn_dataview* rays, const haylen::physics2d::Simulation2DClient::QueryFilter& filter, varn_dataview* hits, varn_dataview* bodies)> raycastBatch;
        std::function<haylen::physics2d::Worlds2DClient::Hit(HaylenHandle world, HaylenHandle shape, const haylen::physics2d::Simulation2DClient::BodyTransform& start, haylen::math::Vec2 motion, const haylen::physics2d::Simulation2DClient::QueryFilter& filter)> castShape;
        std::function<haylen::physics2d::Worlds2DClient::Hit(HaylenHandle world, HaylenHandle shape, const haylen::physics2d::Simulation2DClient::BodyTransform& start, haylen::math::Vec2 motion, const haylen::physics2d::Simulation2DClient::QueryFilter& filter)> castShapeAny;
        std::function<void(HaylenHandle world, HaylenHandle shape, const haylen::physics2d::Simulation2DClient::BodyTransform& start, haylen::math::Vec2 motion, const haylen::physics2d::Simulation2DClient::QueryFilter& filter, HaylenSink hits)> castShapeAll;
        std::function<void(HaylenHandle world, HaylenHandle shape, const haylen::physics2d::Simulation2DClient::BodyTransform& transform, const haylen::physics2d::Simulation2DClient::QueryFilter& filter, HaylenSink bodies)> overlapShape;
        std::function<void(HaylenHandle world, haylen::math::Vec2 point, const haylen::physics2d::Simulation2DClient::QueryFilter& filter, HaylenSink bodies)> queryPoint;
        std::function<void(HaylenHandle world, haylen::math::Vec2 center, float radius, const haylen::physics2d::Simulation2DClient::QueryFilter& filter, HaylenSink bodies)> queryCircle;
        std::function<void(HaylenHandle world, haylen::math::Rect2D area, const haylen::physics2d::Simulation2DClient::QueryFilter& filter, HaylenSink bodies)> queryRect;
        std::function<void(HaylenHandle world, haylen::math::Vec2 point, float radius, const haylen::physics2d::Simulation2DClient::QueryFilter& filter, HaylenSink bodies)> pick;
        std::function<void(HaylenHandle world, HaylenCallback heard, HaylenOwner owner)> listen;
        std::function<HaylenHandle(HaylenHandle world, haylen::physics2d::Worlds2DClient::StepPhase phase, haylen::physics2d::StepHook2DClient hook, HaylenOwner owner)> addStepHook;
        std::function<void(HaylenHandle hook)> removeStepHook;
        std::function<HaylenHandle(HaylenHandle world, haylen::physics2d::WorldHelper2DClient helper, HaylenOwner owner)> addHelper;
        std::function<void(HaylenHandle helper)> removeHelper;
        std::function<haylen::core::SnapshotPartClient(HaylenHandle world, HaylenOwner owner)> makeSnapshotPart;
        std::function<HaylenHandle(HaylenHandle world, haylen::physics2d::ContactFilter2DClient filter, HaylenOwner owner)> addContactFilter;
        std::function<void(HaylenHandle filter)> removeContactFilter;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void listWorlds(HaylenSink worlds) noexcept override {
        calls.emplace_back("listWorlds");
        if (answers.listWorlds) {
            answers.listWorlds(worlds);
        }
    }

    [[nodiscard]] HaylenHandle getOfTree(std::uint64_t tree) override {
        calls.emplace_back("getOfTree");
        if (answers.getOfTree) {
            return answers.getOfTree(tree);
        }
        return {};
    }

    [[nodiscard]] haylen::math::Vec2 getGravity(HaylenHandle world) override {
        calls.emplace_back("getGravity");
        if (answers.getGravity) {
            return answers.getGravity(world);
        }
        return {};
    }

    void setGravity(HaylenHandle world, haylen::math::Vec2 gravity) override {
        calls.emplace_back("setGravity");
        if (answers.setGravity) {
            answers.setGravity(world, gravity);
        }
    }

    void step(HaylenHandle world, float deltaSeconds) override {
        calls.emplace_back("step");
        if (answers.step) {
            answers.step(world, deltaSeconds);
        }
    }

    [[nodiscard]] haylen::physics2d::Worlds2DClient::Hit raycast(HaylenHandle world, const haylen::physics2d::Simulation2DClient::Ray& ray, const haylen::physics2d::Simulation2DClient::QueryFilter& filter) override {
        calls.emplace_back("raycast");
        if (answers.raycast) {
            return answers.raycast(world, ray, filter);
        }
        return {};
    }

    [[nodiscard]] haylen::physics2d::Worlds2DClient::Hit raycastAny(HaylenHandle world, const haylen::physics2d::Simulation2DClient::Ray& ray, const haylen::physics2d::Simulation2DClient::QueryFilter& filter) override {
        calls.emplace_back("raycastAny");
        if (answers.raycastAny) {
            return answers.raycastAny(world, ray, filter);
        }
        return {};
    }

    void raycastAll(HaylenHandle world, const haylen::physics2d::Simulation2DClient::Ray& ray, const haylen::physics2d::Simulation2DClient::QueryFilter& filter, HaylenSink hits) override {
        calls.emplace_back("raycastAll");
        if (answers.raycastAll) {
            answers.raycastAll(world, ray, filter, hits);
        }
    }

    void raycastBatch(HaylenHandle world, varn_dataview* rays, const haylen::physics2d::Simulation2DClient::QueryFilter& filter, varn_dataview* hits, varn_dataview* bodies) override {
        calls.emplace_back("raycastBatch");
        if (answers.raycastBatch) {
            answers.raycastBatch(world, rays, filter, hits, bodies);
        }
    }

    [[nodiscard]] haylen::physics2d::Worlds2DClient::Hit castShape(HaylenHandle world, HaylenHandle shape, const haylen::physics2d::Simulation2DClient::BodyTransform& start, haylen::math::Vec2 motion, const haylen::physics2d::Simulation2DClient::QueryFilter& filter) override {
        calls.emplace_back("castShape");
        if (answers.castShape) {
            return answers.castShape(world, shape, start, motion, filter);
        }
        return {};
    }

    [[nodiscard]] haylen::physics2d::Worlds2DClient::Hit castShapeAny(HaylenHandle world, HaylenHandle shape, const haylen::physics2d::Simulation2DClient::BodyTransform& start, haylen::math::Vec2 motion, const haylen::physics2d::Simulation2DClient::QueryFilter& filter) override {
        calls.emplace_back("castShapeAny");
        if (answers.castShapeAny) {
            return answers.castShapeAny(world, shape, start, motion, filter);
        }
        return {};
    }

    void castShapeAll(HaylenHandle world, HaylenHandle shape, const haylen::physics2d::Simulation2DClient::BodyTransform& start, haylen::math::Vec2 motion, const haylen::physics2d::Simulation2DClient::QueryFilter& filter, HaylenSink hits) override {
        calls.emplace_back("castShapeAll");
        if (answers.castShapeAll) {
            answers.castShapeAll(world, shape, start, motion, filter, hits);
        }
    }

    void overlapShape(HaylenHandle world, HaylenHandle shape, const haylen::physics2d::Simulation2DClient::BodyTransform& transform, const haylen::physics2d::Simulation2DClient::QueryFilter& filter, HaylenSink bodies) override {
        calls.emplace_back("overlapShape");
        if (answers.overlapShape) {
            answers.overlapShape(world, shape, transform, filter, bodies);
        }
    }

    void queryPoint(HaylenHandle world, haylen::math::Vec2 point, const haylen::physics2d::Simulation2DClient::QueryFilter& filter, HaylenSink bodies) override {
        calls.emplace_back("queryPoint");
        if (answers.queryPoint) {
            answers.queryPoint(world, point, filter, bodies);
        }
    }

    void queryCircle(HaylenHandle world, haylen::math::Vec2 center, float radius, const haylen::physics2d::Simulation2DClient::QueryFilter& filter, HaylenSink bodies) override {
        calls.emplace_back("queryCircle");
        if (answers.queryCircle) {
            answers.queryCircle(world, center, radius, filter, bodies);
        }
    }

    void queryRect(HaylenHandle world, haylen::math::Rect2D area, const haylen::physics2d::Simulation2DClient::QueryFilter& filter, HaylenSink bodies) override {
        calls.emplace_back("queryRect");
        if (answers.queryRect) {
            answers.queryRect(world, area, filter, bodies);
        }
    }

    void pick(HaylenHandle world, haylen::math::Vec2 point, float radius, const haylen::physics2d::Simulation2DClient::QueryFilter& filter, HaylenSink bodies) override {
        calls.emplace_back("pick");
        if (answers.pick) {
            answers.pick(world, point, radius, filter, bodies);
        }
    }

    void listen(HaylenHandle world, HaylenCallback heard, HaylenOwner owner) override {
        calls.emplace_back("listen");
        if (answers.listen) {
            answers.listen(world, heard, owner);
            return;
        }
        haylen::core::ContractCallback(heard).release();
    }

    HaylenHandle addStepHook(HaylenHandle world, haylen::physics2d::Worlds2DClient::StepPhase phase, haylen::physics2d::StepHook2DClient hook, HaylenOwner owner) override {
        calls.emplace_back("addStepHook");
        if (answers.addStepHook) {
            return answers.addStepHook(world, phase, hook, owner);
        }
        return {};
    }

    void removeStepHook(HaylenHandle hook) override {
        calls.emplace_back("removeStepHook");
        if (answers.removeStepHook) {
            answers.removeStepHook(hook);
        }
    }

    HaylenHandle addHelper(HaylenHandle world, haylen::physics2d::WorldHelper2DClient helper, HaylenOwner owner) override {
        calls.emplace_back("addHelper");
        if (answers.addHelper) {
            return answers.addHelper(world, helper, owner);
        }
        return {};
    }

    void removeHelper(HaylenHandle helper) override {
        calls.emplace_back("removeHelper");
        if (answers.removeHelper) {
            answers.removeHelper(helper);
        }
    }

    [[nodiscard]] haylen::core::SnapshotPartClient makeSnapshotPart(HaylenHandle world, HaylenOwner owner) override {
        calls.emplace_back("makeSnapshotPart");
        if (answers.makeSnapshotPart) {
            return answers.makeSnapshotPart(world, owner);
        }
        return {};
    }

    HaylenHandle addContactFilter(HaylenHandle world, haylen::physics2d::ContactFilter2DClient filter, HaylenOwner owner) override {
        calls.emplace_back("addContactFilter");
        if (answers.addContactFilter) {
            return answers.addContactFilter(world, filter, owner);
        }
        return haylen::physics2d::Worlds2DProvider::addContactFilter(world, filter, owner);
    }

    void removeContactFilter(HaylenHandle filter) override {
        calls.emplace_back("removeContactFilter");
        if (answers.removeContactFilter) {
            answers.removeContactFilter(filter);
            return;
        }
        haylen::physics2d::Worlds2DProvider::removeContactFilter(filter);
    }
};

} // namespace haylen::test
