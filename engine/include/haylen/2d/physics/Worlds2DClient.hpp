// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `71bc3789e7dd7e868cedab487a0f387deae6a90da9f62be06af044f5421f9ef7`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/2d/physics/ContactFilter2DClient.hpp"
#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/2d/physics/StepHook2DClient.hpp"
#include "haylen/2d/physics/WorldHelper2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics2D.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/SnapshotPartClient.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// The client of the service `haylen.physics2d.Worlds2D`, which calls the table of its provider. The 2D physics worlds that the plugin made for the worlds of nodes, as handles, with their gravity, the rays and shapes that ask what they hold, the events of their steps and the step hooks and helpers that plugins add to them. A step hook and a listener of `listen` run inside a step, where they may call every function of this service, of `Bodies2D`, of `Joints2D`, of `Characters2D`, of `Vehicles2D` and of `Ragdolls2D` on the world. While the backend itself advances the bodies, such as in a contact filter, those calls fail with `invalid`.
class Worlds2DClient final {
  public:
    // When a hook runs in a step.
    enum class StepPhase : std::uint32_t {
        Before,
        After,
    };

    // What happened in a step.
    enum class EventKind : std::uint32_t {
        ContactBegin,
        ContactPersist,
        ContactEnd,
        Hit,
        SensorBegin,
        SensorEnd,
        BodyWake,
        BodySleep,
        JointBreak,
    };

    // A world that lives.
    struct World {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_WORLDS2D_WORLD_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.Worlds2D.World";

        HaylenHandle world{};
        std::string_view backend{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DWorlds2DWorld toC(const World& value) noexcept {
            HaylenPhysics2DWorlds2DWorld result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.world = value.world;
            result.backend = haylen::core::ContractValues::toC(value.backend);
            return result;
        }
        [[nodiscard]] static World fromC(const HaylenPhysics2DWorlds2DWorld& value) noexcept {
            World result;
            result.world = value.world;
            result.backend = haylen::core::ContractValues::fromC(value.backend);
            result.next = value.header.next;
            return result;
        }
    };

    // Where a ray or a moving shape met the surface of a body.
    struct Hit {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_WORLDS2D_HIT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.Worlds2D.Hit";

        bool found{};
        HaylenHandle body{};
        bool hasShape{};
        std::uint32_t shape{};
        haylen::math::Vec2 point{};
        haylen::math::Vec2 normal{};
        float distance{};
        float fraction{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DWorlds2DHit toC(const Hit& value) noexcept {
            HaylenPhysics2DWorlds2DHit result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.found = value.found;
            result.body = value.body;
            result.hasShape = value.hasShape;
            result.shape = value.shape;
            result.point = haylen::core::ContractValues::toC(value.point);
            result.normal = haylen::core::ContractValues::toC(value.normal);
            result.distance = value.distance;
            result.fraction = value.fraction;
            return result;
        }
        [[nodiscard]] static Hit fromC(const HaylenPhysics2DWorlds2DHit& value) noexcept {
            Hit result;
            result.found = value.found;
            result.body = value.body;
            result.hasShape = value.hasShape;
            result.shape = value.shape;
            result.point = haylen::core::ContractValues::fromC(value.point);
            result.normal = haylen::core::ContractValues::fromC(value.normal);
            result.distance = value.distance;
            result.fraction = value.fraction;
            result.next = value.header.next;
            return result;
        }
    };

    // What two bodies, or a joint, did in a step.
    struct Event {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_WORLDS2D_EVENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.Worlds2D.Event";

        Worlds2DClient::EventKind kind{};
        HaylenHandle first{};
        HaylenHandle second{};
        bool hasFirstShape{};
        std::uint32_t firstShape{};
        bool hasSecondShape{};
        std::uint32_t secondShape{};
        haylen::math::Vec2 normal{};
        float speed{};
        std::span<const HaylenPhysics2DContactFilter2DContactPoint> points{};
        HaylenHandle joint{};
        Simulation2DClient::Load load{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DWorlds2DEvent toC(const Event& value) noexcept {
            HaylenPhysics2DWorlds2DEvent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.first = value.first;
            result.second = value.second;
            result.hasFirstShape = value.hasFirstShape;
            result.firstShape = value.firstShape;
            result.hasSecondShape = value.hasSecondShape;
            result.secondShape = value.secondShape;
            result.normal = haylen::core::ContractValues::toC(value.normal);
            result.speed = value.speed;
            result.points = value.points.data();
            result.pointsCount = value.points.size();
            result.joint = value.joint;
            result.load = Simulation2DClient::Load::toC(value.load);
            return result;
        }
        [[nodiscard]] static Event fromC(const HaylenPhysics2DWorlds2DEvent& value) noexcept {
            Event result;
            result.kind = static_cast<Worlds2DClient::EventKind>(value.kind);
            result.first = value.first;
            result.second = value.second;
            result.hasFirstShape = value.hasFirstShape;
            result.firstShape = value.firstShape;
            result.hasSecondShape = value.hasSecondShape;
            result.secondShape = value.secondShape;
            result.normal = haylen::core::ContractValues::fromC(value.normal);
            result.speed = value.speed;
            result.points = value.pointsCount == 0 ? std::span<const HaylenPhysics2DContactFilter2DContactPoint>() : std::span<const HaylenPhysics2DContactFilter2DContactPoint>(value.points, value.pointsCount);
            result.joint = value.joint;
            result.load = Simulation2DClient::Load::fromC(value.load);
            result.next = value.header.next;
            return result;
        }
    };

    // The events of one step of a world.
    struct StepEvents {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS2D_WORLDS2D_STEP_EVENTS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics2d.Worlds2D.StepEvents";

        HaylenHandle world{};
        std::span<const HaylenPhysics2DWorlds2DEvent> events{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics2DWorlds2DStepEvents toC(const StepEvents& value) noexcept {
            HaylenPhysics2DWorlds2DStepEvents result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.world = value.world;
            result.events = value.events.data();
            result.eventsCount = value.events.size();
            return result;
        }
        [[nodiscard]] static StepEvents fromC(const HaylenPhysics2DWorlds2DStepEvents& value) noexcept {
            StepEvents result;
            result.world = value.world;
            result.events = value.eventsCount == 0 ? std::span<const HaylenPhysics2DWorlds2DEvent>() : std::span<const HaylenPhysics2DWorlds2DEvent>(value.events, value.eventsCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.physics2d.Worlds2D";

    Worlds2DClient() = default;
    explicit Worlds2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics2DWorlds2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void listWorlds(HaylenSink worlds) const noexcept {
        table->listWorlds(self, worlds);
    }

    [[nodiscard]] HaylenHandle getOfTree(std::uint64_t tree) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getOfTree(self, tree, &result, failure.getError());
        failure.check(code, kName, "getOfTree");
        return result;
    }

    [[nodiscard]] haylen::math::Vec2 getGravity(HaylenHandle world) const {
        HaylenVec2 result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getGravity(self, world, &result, failure.getError());
        failure.check(code, kName, "getGravity");
        return haylen::core::ContractValues::fromC(result);
    }

    void setGravity(HaylenHandle world, haylen::math::Vec2 gravity) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setGravity(self, world, haylen::core::ContractValues::toC(gravity), failure.getError());
        failure.check(code, kName, "setGravity");
    }

    void step(HaylenHandle world, float deltaSeconds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->step(self, world, deltaSeconds, failure.getError());
        failure.check(code, kName, "step");
    }

    [[nodiscard]] Worlds2DClient::Hit raycast(HaylenHandle world, const Simulation2DClient::Ray& ray, const Simulation2DClient::QueryFilter& filter) const {
        const HaylenPhysics2DSimulation2DRay rayValue = Simulation2DClient::Ray::toC(ray);
        const HaylenPhysics2DSimulation2DQueryFilter filterValue = Simulation2DClient::QueryFilter::toC(filter);
        HaylenPhysics2DWorlds2DHit result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->raycast(self, world, &rayValue, &filterValue, &result, failure.getError());
        failure.check(code, kName, "raycast");
        return Worlds2DClient::Hit::fromC(result);
    }

    [[nodiscard]] Worlds2DClient::Hit raycastAny(HaylenHandle world, const Simulation2DClient::Ray& ray, const Simulation2DClient::QueryFilter& filter) const {
        const HaylenPhysics2DSimulation2DRay rayValue = Simulation2DClient::Ray::toC(ray);
        const HaylenPhysics2DSimulation2DQueryFilter filterValue = Simulation2DClient::QueryFilter::toC(filter);
        HaylenPhysics2DWorlds2DHit result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->raycastAny(self, world, &rayValue, &filterValue, &result, failure.getError());
        failure.check(code, kName, "raycastAny");
        return Worlds2DClient::Hit::fromC(result);
    }

    void raycastAll(HaylenHandle world, const Simulation2DClient::Ray& ray, const Simulation2DClient::QueryFilter& filter, HaylenSink hits) const {
        const HaylenPhysics2DSimulation2DRay rayValue = Simulation2DClient::Ray::toC(ray);
        const HaylenPhysics2DSimulation2DQueryFilter filterValue = Simulation2DClient::QueryFilter::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->raycastAll(self, world, &rayValue, &filterValue, hits, failure.getError());
        failure.check(code, kName, "raycastAll");
    }

    void raycastBatch(HaylenHandle world, varn_dataview* rays, const Simulation2DClient::QueryFilter& filter, varn_dataview* hits, varn_dataview* bodies) const {
        const HaylenPhysics2DSimulation2DQueryFilter filterValue = Simulation2DClient::QueryFilter::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->raycastBatch(self, world, rays, &filterValue, hits, bodies, failure.getError());
        failure.check(code, kName, "raycastBatch");
    }

    [[nodiscard]] Worlds2DClient::Hit castShape(HaylenHandle world, HaylenHandle shape, const Simulation2DClient::BodyTransform& start, haylen::math::Vec2 motion, const Simulation2DClient::QueryFilter& filter) const {
        const HaylenPhysics2DSimulation2DBodyTransform startValue = Simulation2DClient::BodyTransform::toC(start);
        const HaylenPhysics2DSimulation2DQueryFilter filterValue = Simulation2DClient::QueryFilter::toC(filter);
        HaylenPhysics2DWorlds2DHit result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->castShape(self, world, shape, &startValue, haylen::core::ContractValues::toC(motion), &filterValue, &result, failure.getError());
        failure.check(code, kName, "castShape");
        return Worlds2DClient::Hit::fromC(result);
    }

    [[nodiscard]] Worlds2DClient::Hit castShapeAny(HaylenHandle world, HaylenHandle shape, const Simulation2DClient::BodyTransform& start, haylen::math::Vec2 motion, const Simulation2DClient::QueryFilter& filter) const {
        const HaylenPhysics2DSimulation2DBodyTransform startValue = Simulation2DClient::BodyTransform::toC(start);
        const HaylenPhysics2DSimulation2DQueryFilter filterValue = Simulation2DClient::QueryFilter::toC(filter);
        HaylenPhysics2DWorlds2DHit result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->castShapeAny(self, world, shape, &startValue, haylen::core::ContractValues::toC(motion), &filterValue, &result, failure.getError());
        failure.check(code, kName, "castShapeAny");
        return Worlds2DClient::Hit::fromC(result);
    }

    void castShapeAll(HaylenHandle world, HaylenHandle shape, const Simulation2DClient::BodyTransform& start, haylen::math::Vec2 motion, const Simulation2DClient::QueryFilter& filter, HaylenSink hits) const {
        const HaylenPhysics2DSimulation2DBodyTransform startValue = Simulation2DClient::BodyTransform::toC(start);
        const HaylenPhysics2DSimulation2DQueryFilter filterValue = Simulation2DClient::QueryFilter::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->castShapeAll(self, world, shape, &startValue, haylen::core::ContractValues::toC(motion), &filterValue, hits, failure.getError());
        failure.check(code, kName, "castShapeAll");
    }

    void overlapShape(HaylenHandle world, HaylenHandle shape, const Simulation2DClient::BodyTransform& transform, const Simulation2DClient::QueryFilter& filter, HaylenSink bodies) const {
        const HaylenPhysics2DSimulation2DBodyTransform transformValue = Simulation2DClient::BodyTransform::toC(transform);
        const HaylenPhysics2DSimulation2DQueryFilter filterValue = Simulation2DClient::QueryFilter::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->overlapShape(self, world, shape, &transformValue, &filterValue, bodies, failure.getError());
        failure.check(code, kName, "overlapShape");
    }

    void queryPoint(HaylenHandle world, haylen::math::Vec2 point, const Simulation2DClient::QueryFilter& filter, HaylenSink bodies) const {
        const HaylenPhysics2DSimulation2DQueryFilter filterValue = Simulation2DClient::QueryFilter::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->queryPoint(self, world, haylen::core::ContractValues::toC(point), &filterValue, bodies, failure.getError());
        failure.check(code, kName, "queryPoint");
    }

    void queryCircle(HaylenHandle world, haylen::math::Vec2 center, float radius, const Simulation2DClient::QueryFilter& filter, HaylenSink bodies) const {
        const HaylenPhysics2DSimulation2DQueryFilter filterValue = Simulation2DClient::QueryFilter::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->queryCircle(self, world, haylen::core::ContractValues::toC(center), radius, &filterValue, bodies, failure.getError());
        failure.check(code, kName, "queryCircle");
    }

    void queryRect(HaylenHandle world, haylen::math::Rect2D area, const Simulation2DClient::QueryFilter& filter, HaylenSink bodies) const {
        const HaylenPhysics2DSimulation2DQueryFilter filterValue = Simulation2DClient::QueryFilter::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->queryRect(self, world, haylen::core::ContractValues::toC(area), &filterValue, bodies, failure.getError());
        failure.check(code, kName, "queryRect");
    }

    void pick(HaylenHandle world, haylen::math::Vec2 point, float radius, const Simulation2DClient::QueryFilter& filter, HaylenSink bodies) const {
        const HaylenPhysics2DSimulation2DQueryFilter filterValue = Simulation2DClient::QueryFilter::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->pick(self, world, haylen::core::ContractValues::toC(point), radius, &filterValue, bodies, failure.getError());
        failure.check(code, kName, "pick");
    }

    void listen(HaylenHandle world, HaylenCallback heard, HaylenOwner owner) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listen(self, world, heard, owner, failure.getError());
        failure.check(code, kName, "listen");
    }

    HaylenHandle addStepHook(HaylenHandle world, Worlds2DClient::StepPhase phase, StepHook2DClient hook, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addStepHook(self, world, static_cast<std::uint32_t>(phase), hook.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "addStepHook");
        return result;
    }

    void removeStepHook(HaylenHandle hook) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeStepHook(self, hook, failure.getError());
        failure.check(code, kName, "removeStepHook");
    }

    HaylenHandle addHelper(HaylenHandle world, WorldHelper2DClient helper, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addHelper(self, world, helper.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "addHelper");
        return result;
    }

    void removeHelper(HaylenHandle helper) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeHelper(self, helper, failure.getError());
        failure.check(code, kName, "removeHelper");
    }

    [[nodiscard]] haylen::core::SnapshotPartClient makeSnapshotPart(HaylenHandle world, HaylenOwner owner) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->makeSnapshotPart(self, world, owner, &result, failure.getError());
        failure.check(code, kName, "makeSnapshotPart");
        failure.requireWhole<haylen::core::SnapshotPartClient>(result, kName, "makeSnapshotPart");
        return haylen::core::SnapshotPartClient(result);
    }

    HaylenHandle addContactFilter(HaylenHandle world, ContactFilter2DClient filter, HaylenOwner owner) const {
        if (table->addContactFilter == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The physics of the app take no contact filter of a plugin.");
        }
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addContactFilter(self, world, filter.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "addContactFilter");
        return result;
    }

    void removeContactFilter(HaylenHandle filter) const {
        if (table->removeContactFilter == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The physics of the app take no contact filter of a plugin.");
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeContactFilter(self, filter, failure.getError());
        failure.check(code, kName, "removeContactFilter");
    }

  private:
    const HaylenPhysics2DWorlds2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics2d

namespace haylen::core {

template <> struct EnumNames<haylen::physics2d::Worlds2DClient::StepPhase> : EnumTable<haylen::physics2d::Worlds2DClient::StepPhase> {
    static constexpr std::array<Entry, 2> kNames{{{"before", Value::Before}, {"after", Value::After}}};
};

template <> struct EnumNames<haylen::physics2d::Worlds2DClient::EventKind> : EnumTable<haylen::physics2d::Worlds2DClient::EventKind> {
    static constexpr std::array<Entry, 9> kNames{{{"contactBegin", Value::ContactBegin}, {"contactPersist", Value::ContactPersist}, {"contactEnd", Value::ContactEnd}, {"hit", Value::Hit}, {"sensorBegin", Value::SensorBegin}, {"sensorEnd", Value::SensorEnd}, {"bodyWake", Value::BodyWake}, {"bodySleep", Value::BodySleep}, {"jointBreak", Value::JointBreak}}};
};

} // namespace haylen::core
