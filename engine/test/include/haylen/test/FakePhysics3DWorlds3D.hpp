// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `6e6472d293231560d106fae6b9be6d993c5660f38583010f804e6548cc7e4298`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/Worlds3DProvider.hpp"
#include "haylen/core/ContractCallback.hpp"

namespace haylen::test {

// A fake of the service `haylen.physics3d.Worlds3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics3DWorlds3D final : public haylen::physics3d::Worlds3DProvider {
  public:
    struct Answers {
        std::function<void(HaylenSink worlds)> listWorlds;
        std::function<HaylenHandle(std::uint64_t tree)> getOfTree;
        std::function<haylen::math::Vec3(HaylenHandle world)> getGravity;
        std::function<void(HaylenHandle world, haylen::math::Vec3 gravity)> setGravity;
        std::function<void(HaylenHandle world, float deltaSeconds)> step;
        std::function<haylen::physics3d::Worlds3DClient::Hit(HaylenHandle world, const haylen::physics3d::Simulation3DClient::Ray& ray, const haylen::physics3d::Simulation3DClient::QueryFilter& filter)> raycast;
        std::function<haylen::physics3d::Worlds3DClient::Hit(HaylenHandle world, const haylen::physics3d::Simulation3DClient::Ray& ray, const haylen::physics3d::Simulation3DClient::QueryFilter& filter)> raycastAny;
        std::function<void(HaylenHandle world, const haylen::physics3d::Simulation3DClient::Ray& ray, const haylen::physics3d::Simulation3DClient::QueryFilter& filter, HaylenSink hits)> raycastAll;
        std::function<void(HaylenHandle world, varn_dataview* rays, const haylen::physics3d::Simulation3DClient::QueryFilter& filter, varn_dataview* hits, varn_dataview* bodies)> raycastBatch;
        std::function<haylen::physics3d::Worlds3DClient::Hit(HaylenHandle world, HaylenHandle shape, const haylen::physics3d::BodyTransform3D& start, haylen::math::Vec3 motion, const haylen::physics3d::Simulation3DClient::QueryFilter& filter)> castShape;
        std::function<haylen::physics3d::Worlds3DClient::Hit(HaylenHandle world, HaylenHandle shape, const haylen::physics3d::BodyTransform3D& start, haylen::math::Vec3 motion, const haylen::physics3d::Simulation3DClient::QueryFilter& filter)> castShapeAny;
        std::function<void(HaylenHandle world, HaylenHandle shape, const haylen::physics3d::BodyTransform3D& start, haylen::math::Vec3 motion, const haylen::physics3d::Simulation3DClient::QueryFilter& filter, HaylenSink hits)> castShapeAll;
        std::function<void(HaylenHandle world, HaylenHandle shape, const haylen::physics3d::BodyTransform3D& transform, const haylen::physics3d::Simulation3DClient::QueryFilter& filter, HaylenSink hits)> collideShape;
        std::function<void(HaylenHandle world, HaylenHandle shape, const haylen::physics3d::BodyTransform3D& transform, const haylen::physics3d::Simulation3DClient::QueryFilter& filter, HaylenSink bodies)> overlapShape;
        std::function<void(HaylenHandle world, haylen::math::Vec3 point, const haylen::physics3d::Simulation3DClient::QueryFilter& filter, HaylenSink bodies)> queryPoint;
        std::function<void(HaylenHandle world, haylen::math::Vec3 center, float radius, const haylen::physics3d::Simulation3DClient::QueryFilter& filter, HaylenSink bodies)> querySphere;
        std::function<void(HaylenHandle world, haylen::math::Box3D box, const haylen::physics3d::Simulation3DClient::QueryFilter& filter, HaylenSink bodies)> queryBox;
        std::function<void(HaylenHandle world, HaylenCallback heard, HaylenOwner owner)> listen;
        std::function<HaylenHandle(HaylenHandle world, haylen::physics3d::Worlds3DClient::StepPhase phase, haylen::physics3d::StepHook3DClient hook, HaylenOwner owner)> addStepHook;
        std::function<void(HaylenHandle hook)> removeStepHook;
        std::function<haylen::core::SnapshotPartClient(HaylenHandle world, HaylenOwner owner)> makeSnapshotPart;
        std::function<HaylenHandle(HaylenHandle world, haylen::physics3d::ContactFilter3DClient filter, HaylenOwner owner)> addContactFilter;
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

    [[nodiscard]] haylen::math::Vec3 getGravity(HaylenHandle world) override {
        calls.emplace_back("getGravity");
        if (answers.getGravity) {
            return answers.getGravity(world);
        }
        return {};
    }

    void setGravity(HaylenHandle world, haylen::math::Vec3 gravity) override {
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

    [[nodiscard]] haylen::physics3d::Worlds3DClient::Hit raycast(HaylenHandle world, const haylen::physics3d::Simulation3DClient::Ray& ray, const haylen::physics3d::Simulation3DClient::QueryFilter& filter) override {
        calls.emplace_back("raycast");
        if (answers.raycast) {
            return answers.raycast(world, ray, filter);
        }
        return {};
    }

    [[nodiscard]] haylen::physics3d::Worlds3DClient::Hit raycastAny(HaylenHandle world, const haylen::physics3d::Simulation3DClient::Ray& ray, const haylen::physics3d::Simulation3DClient::QueryFilter& filter) override {
        calls.emplace_back("raycastAny");
        if (answers.raycastAny) {
            return answers.raycastAny(world, ray, filter);
        }
        return {};
    }

    void raycastAll(HaylenHandle world, const haylen::physics3d::Simulation3DClient::Ray& ray, const haylen::physics3d::Simulation3DClient::QueryFilter& filter, HaylenSink hits) override {
        calls.emplace_back("raycastAll");
        if (answers.raycastAll) {
            answers.raycastAll(world, ray, filter, hits);
        }
    }

    void raycastBatch(HaylenHandle world, varn_dataview* rays, const haylen::physics3d::Simulation3DClient::QueryFilter& filter, varn_dataview* hits, varn_dataview* bodies) override {
        calls.emplace_back("raycastBatch");
        if (answers.raycastBatch) {
            answers.raycastBatch(world, rays, filter, hits, bodies);
        }
    }

    [[nodiscard]] haylen::physics3d::Worlds3DClient::Hit castShape(HaylenHandle world, HaylenHandle shape, const haylen::physics3d::BodyTransform3D& start, haylen::math::Vec3 motion, const haylen::physics3d::Simulation3DClient::QueryFilter& filter) override {
        calls.emplace_back("castShape");
        if (answers.castShape) {
            return answers.castShape(world, shape, start, motion, filter);
        }
        return {};
    }

    [[nodiscard]] haylen::physics3d::Worlds3DClient::Hit castShapeAny(HaylenHandle world, HaylenHandle shape, const haylen::physics3d::BodyTransform3D& start, haylen::math::Vec3 motion, const haylen::physics3d::Simulation3DClient::QueryFilter& filter) override {
        calls.emplace_back("castShapeAny");
        if (answers.castShapeAny) {
            return answers.castShapeAny(world, shape, start, motion, filter);
        }
        return {};
    }

    void castShapeAll(HaylenHandle world, HaylenHandle shape, const haylen::physics3d::BodyTransform3D& start, haylen::math::Vec3 motion, const haylen::physics3d::Simulation3DClient::QueryFilter& filter, HaylenSink hits) override {
        calls.emplace_back("castShapeAll");
        if (answers.castShapeAll) {
            answers.castShapeAll(world, shape, start, motion, filter, hits);
        }
    }

    void collideShape(HaylenHandle world, HaylenHandle shape, const haylen::physics3d::BodyTransform3D& transform, const haylen::physics3d::Simulation3DClient::QueryFilter& filter, HaylenSink hits) override {
        calls.emplace_back("collideShape");
        if (answers.collideShape) {
            answers.collideShape(world, shape, transform, filter, hits);
        }
    }

    void overlapShape(HaylenHandle world, HaylenHandle shape, const haylen::physics3d::BodyTransform3D& transform, const haylen::physics3d::Simulation3DClient::QueryFilter& filter, HaylenSink bodies) override {
        calls.emplace_back("overlapShape");
        if (answers.overlapShape) {
            answers.overlapShape(world, shape, transform, filter, bodies);
        }
    }

    void queryPoint(HaylenHandle world, haylen::math::Vec3 point, const haylen::physics3d::Simulation3DClient::QueryFilter& filter, HaylenSink bodies) override {
        calls.emplace_back("queryPoint");
        if (answers.queryPoint) {
            answers.queryPoint(world, point, filter, bodies);
        }
    }

    void querySphere(HaylenHandle world, haylen::math::Vec3 center, float radius, const haylen::physics3d::Simulation3DClient::QueryFilter& filter, HaylenSink bodies) override {
        calls.emplace_back("querySphere");
        if (answers.querySphere) {
            answers.querySphere(world, center, radius, filter, bodies);
        }
    }

    void queryBox(HaylenHandle world, haylen::math::Box3D box, const haylen::physics3d::Simulation3DClient::QueryFilter& filter, HaylenSink bodies) override {
        calls.emplace_back("queryBox");
        if (answers.queryBox) {
            answers.queryBox(world, box, filter, bodies);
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

    HaylenHandle addStepHook(HaylenHandle world, haylen::physics3d::Worlds3DClient::StepPhase phase, haylen::physics3d::StepHook3DClient hook, HaylenOwner owner) override {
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

    [[nodiscard]] haylen::core::SnapshotPartClient makeSnapshotPart(HaylenHandle world, HaylenOwner owner) override {
        calls.emplace_back("makeSnapshotPart");
        if (answers.makeSnapshotPart) {
            return answers.makeSnapshotPart(world, owner);
        }
        return {};
    }

    HaylenHandle addContactFilter(HaylenHandle world, haylen::physics3d::ContactFilter3DClient filter, HaylenOwner owner) override {
        calls.emplace_back("addContactFilter");
        if (answers.addContactFilter) {
            return answers.addContactFilter(world, filter, owner);
        }
        return haylen::physics3d::Worlds3DProvider::addContactFilter(world, filter, owner);
    }

    void removeContactFilter(HaylenHandle filter) override {
        calls.emplace_back("removeContactFilter");
        if (answers.removeContactFilter) {
            answers.removeContactFilter(filter);
            return;
        }
        haylen::physics3d::Worlds3DProvider::removeContactFilter(filter);
    }
};

} // namespace haylen::test
