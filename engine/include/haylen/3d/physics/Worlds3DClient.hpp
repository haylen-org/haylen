// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `b56c46670384cd8e719dfc9b23247e67a52bf69b3240840fa5aed231f67d08e2`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/physics/BodyTransform3D.hpp"
#include "haylen/3d/physics/ContactFilter3DClient.hpp"
#include "haylen/3d/physics/Simulation3DClient.hpp"
#include "haylen/3d/physics/StepHook3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPhysics3D.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/SnapshotPartClient.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// The client of the service `haylen.physics3d.Worlds3D`, which calls the table of its provider. The 3D physics worlds that the plugin made for the worlds of nodes, as handles, with their gravity, the rays and shapes that ask what they hold, the events of their steps and the step hooks that plugins add to them. A step hook and a listener of `listen` run inside a step, where they may call every function of this service, of `Bodies3D`, of `Joints3D`, of `Characters3D`, of `Vehicles3D` and of `Ragdolls3D` on the world. While the backend itself advances the bodies, such as in a contact filter, those calls fail with `invalid`.
class Worlds3DClient final {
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
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_WORLDS3D_WORLD_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Worlds3D.World";

        HaylenHandle world{};
        std::string_view backend{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DWorlds3DWorld toC(const World& value) noexcept {
            HaylenPhysics3DWorlds3DWorld result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.world = value.world;
            result.backend = haylen::core::ContractValues::toC(value.backend);
            return result;
        }
        [[nodiscard]] static World fromC(const HaylenPhysics3DWorlds3DWorld& value) noexcept {
            World result;
            result.world = value.world;
            result.backend = haylen::core::ContractValues::fromC(value.backend);
            result.next = value.header.next;
            return result;
        }
    };

    // Where a ray or a moving shape met the surface of a body.
    struct Hit {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_WORLDS3D_HIT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Worlds3D.Hit";

        bool found{};
        HaylenHandle body{};
        bool hasShape{};
        std::uint32_t shape{};
        haylen::math::Vec3 point{};
        haylen::math::Vec3 normal{};
        float distance{};
        float fraction{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DWorlds3DHit toC(const Hit& value) noexcept {
            HaylenPhysics3DWorlds3DHit result{};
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
        [[nodiscard]] static Hit fromC(const HaylenPhysics3DWorlds3DHit& value) noexcept {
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

    // Where a shape that stands still overlaps a body.
    struct ShapeHit {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_WORLDS3D_SHAPE_HIT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Worlds3D.ShapeHit";

        HaylenHandle body{};
        bool hasShape{};
        std::uint32_t shape{};
        haylen::math::Vec3 point{};
        haylen::math::Vec3 normal{};
        float depth{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DWorlds3DShapeHit toC(const ShapeHit& value) noexcept {
            HaylenPhysics3DWorlds3DShapeHit result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.body = value.body;
            result.hasShape = value.hasShape;
            result.shape = value.shape;
            result.point = haylen::core::ContractValues::toC(value.point);
            result.normal = haylen::core::ContractValues::toC(value.normal);
            result.depth = value.depth;
            return result;
        }
        [[nodiscard]] static ShapeHit fromC(const HaylenPhysics3DWorlds3DShapeHit& value) noexcept {
            ShapeHit result;
            result.body = value.body;
            result.hasShape = value.hasShape;
            result.shape = value.shape;
            result.point = haylen::core::ContractValues::fromC(value.point);
            result.normal = haylen::core::ContractValues::fromC(value.normal);
            result.depth = value.depth;
            result.next = value.header.next;
            return result;
        }
    };

    // What two bodies, one body or a joint did in a step.
    struct Event {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_WORLDS3D_EVENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Worlds3D.Event";

        Worlds3DClient::EventKind kind{};
        HaylenHandle first{};
        HaylenHandle second{};
        haylen::math::Vec3 normal{};
        float speed{};
        float tangentImpulse{};
        std::span<const HaylenPhysics3DContactFilter3DContactPoint> points{};
        HaylenHandle joint{};
        Simulation3DClient::Load load{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DWorlds3DEvent toC(const Event& value) noexcept {
            HaylenPhysics3DWorlds3DEvent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.first = value.first;
            result.second = value.second;
            result.normal = haylen::core::ContractValues::toC(value.normal);
            result.speed = value.speed;
            result.tangentImpulse = value.tangentImpulse;
            result.points = value.points.data();
            result.pointsCount = value.points.size();
            result.joint = value.joint;
            result.load = Simulation3DClient::Load::toC(value.load);
            return result;
        }
        [[nodiscard]] static Event fromC(const HaylenPhysics3DWorlds3DEvent& value) noexcept {
            Event result;
            result.kind = static_cast<Worlds3DClient::EventKind>(value.kind);
            result.first = value.first;
            result.second = value.second;
            result.normal = haylen::core::ContractValues::fromC(value.normal);
            result.speed = value.speed;
            result.tangentImpulse = value.tangentImpulse;
            result.points = value.pointsCount == 0 ? std::span<const HaylenPhysics3DContactFilter3DContactPoint>() : std::span<const HaylenPhysics3DContactFilter3DContactPoint>(value.points, value.pointsCount);
            result.joint = value.joint;
            result.load = Simulation3DClient::Load::fromC(value.load);
            result.next = value.header.next;
            return result;
        }
    };

    // The events of one step of a world.
    struct StepEvents {
        static constexpr std::uint64_t kType = HAYLEN_PHYSICS3D_WORLDS3D_STEP_EVENTS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.physics3d.Worlds3D.StepEvents";

        HaylenHandle world{};
        std::span<const HaylenPhysics3DWorlds3DEvent> events{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPhysics3DWorlds3DStepEvents toC(const StepEvents& value) noexcept {
            HaylenPhysics3DWorlds3DStepEvents result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.world = value.world;
            result.events = value.events.data();
            result.eventsCount = value.events.size();
            return result;
        }
        [[nodiscard]] static StepEvents fromC(const HaylenPhysics3DWorlds3DStepEvents& value) noexcept {
            StepEvents result;
            result.world = value.world;
            result.events = value.eventsCount == 0 ? std::span<const HaylenPhysics3DWorlds3DEvent>() : std::span<const HaylenPhysics3DWorlds3DEvent>(value.events, value.eventsCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.physics3d.Worlds3D";

    Worlds3DClient() = default;
    explicit Worlds3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenPhysics3DWorlds3DTable*>(object.table)), self(object.self) {}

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

    [[nodiscard]] haylen::math::Vec3 getGravity(HaylenHandle world) const {
        HaylenVec3 result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getGravity(self, world, &result, failure.getError());
        failure.check(code, kName, "getGravity");
        return haylen::core::ContractValues::fromC(result);
    }

    void setGravity(HaylenHandle world, haylen::math::Vec3 gravity) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setGravity(self, world, haylen::core::ContractValues::toC(gravity), failure.getError());
        failure.check(code, kName, "setGravity");
    }

    void step(HaylenHandle world, float deltaSeconds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->step(self, world, deltaSeconds, failure.getError());
        failure.check(code, kName, "step");
    }

    [[nodiscard]] Worlds3DClient::Hit raycast(HaylenHandle world, const Simulation3DClient::Ray& ray, const Simulation3DClient::QueryFilter& filter) const {
        const HaylenPhysics3DSimulation3DRay rayValue = Simulation3DClient::Ray::toC(ray);
        const HaylenPhysics3DSimulation3DQueryFilter filterValue = Simulation3DClient::QueryFilter::toC(filter);
        HaylenPhysics3DWorlds3DHit result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->raycast(self, world, &rayValue, &filterValue, &result, failure.getError());
        failure.check(code, kName, "raycast");
        return Worlds3DClient::Hit::fromC(result);
    }

    [[nodiscard]] Worlds3DClient::Hit raycastAny(HaylenHandle world, const Simulation3DClient::Ray& ray, const Simulation3DClient::QueryFilter& filter) const {
        const HaylenPhysics3DSimulation3DRay rayValue = Simulation3DClient::Ray::toC(ray);
        const HaylenPhysics3DSimulation3DQueryFilter filterValue = Simulation3DClient::QueryFilter::toC(filter);
        HaylenPhysics3DWorlds3DHit result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->raycastAny(self, world, &rayValue, &filterValue, &result, failure.getError());
        failure.check(code, kName, "raycastAny");
        return Worlds3DClient::Hit::fromC(result);
    }

    void raycastAll(HaylenHandle world, const Simulation3DClient::Ray& ray, const Simulation3DClient::QueryFilter& filter, HaylenSink hits) const {
        const HaylenPhysics3DSimulation3DRay rayValue = Simulation3DClient::Ray::toC(ray);
        const HaylenPhysics3DSimulation3DQueryFilter filterValue = Simulation3DClient::QueryFilter::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->raycastAll(self, world, &rayValue, &filterValue, hits, failure.getError());
        failure.check(code, kName, "raycastAll");
    }

    void raycastBatch(HaylenHandle world, varn_dataview* rays, const Simulation3DClient::QueryFilter& filter, varn_dataview* hits, varn_dataview* bodies) const {
        const HaylenPhysics3DSimulation3DQueryFilter filterValue = Simulation3DClient::QueryFilter::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->raycastBatch(self, world, rays, &filterValue, hits, bodies, failure.getError());
        failure.check(code, kName, "raycastBatch");
    }

    [[nodiscard]] Worlds3DClient::Hit castShape(HaylenHandle world, HaylenHandle shape, const BodyTransform3D& start, haylen::math::Vec3 motion, const Simulation3DClient::QueryFilter& filter) const {
        const HaylenPhysics3DBodyTransform3D startValue = BodyTransform3D::toC(start);
        const HaylenPhysics3DSimulation3DQueryFilter filterValue = Simulation3DClient::QueryFilter::toC(filter);
        HaylenPhysics3DWorlds3DHit result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->castShape(self, world, shape, &startValue, haylen::core::ContractValues::toC(motion), &filterValue, &result, failure.getError());
        failure.check(code, kName, "castShape");
        return Worlds3DClient::Hit::fromC(result);
    }

    [[nodiscard]] Worlds3DClient::Hit castShapeAny(HaylenHandle world, HaylenHandle shape, const BodyTransform3D& start, haylen::math::Vec3 motion, const Simulation3DClient::QueryFilter& filter) const {
        const HaylenPhysics3DBodyTransform3D startValue = BodyTransform3D::toC(start);
        const HaylenPhysics3DSimulation3DQueryFilter filterValue = Simulation3DClient::QueryFilter::toC(filter);
        HaylenPhysics3DWorlds3DHit result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->castShapeAny(self, world, shape, &startValue, haylen::core::ContractValues::toC(motion), &filterValue, &result, failure.getError());
        failure.check(code, kName, "castShapeAny");
        return Worlds3DClient::Hit::fromC(result);
    }

    void castShapeAll(HaylenHandle world, HaylenHandle shape, const BodyTransform3D& start, haylen::math::Vec3 motion, const Simulation3DClient::QueryFilter& filter, HaylenSink hits) const {
        const HaylenPhysics3DBodyTransform3D startValue = BodyTransform3D::toC(start);
        const HaylenPhysics3DSimulation3DQueryFilter filterValue = Simulation3DClient::QueryFilter::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->castShapeAll(self, world, shape, &startValue, haylen::core::ContractValues::toC(motion), &filterValue, hits, failure.getError());
        failure.check(code, kName, "castShapeAll");
    }

    void collideShape(HaylenHandle world, HaylenHandle shape, const BodyTransform3D& transform, const Simulation3DClient::QueryFilter& filter, HaylenSink hits) const {
        const HaylenPhysics3DBodyTransform3D transformValue = BodyTransform3D::toC(transform);
        const HaylenPhysics3DSimulation3DQueryFilter filterValue = Simulation3DClient::QueryFilter::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->collideShape(self, world, shape, &transformValue, &filterValue, hits, failure.getError());
        failure.check(code, kName, "collideShape");
    }

    void overlapShape(HaylenHandle world, HaylenHandle shape, const BodyTransform3D& transform, const Simulation3DClient::QueryFilter& filter, HaylenSink bodies) const {
        const HaylenPhysics3DBodyTransform3D transformValue = BodyTransform3D::toC(transform);
        const HaylenPhysics3DSimulation3DQueryFilter filterValue = Simulation3DClient::QueryFilter::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->overlapShape(self, world, shape, &transformValue, &filterValue, bodies, failure.getError());
        failure.check(code, kName, "overlapShape");
    }

    void queryPoint(HaylenHandle world, haylen::math::Vec3 point, const Simulation3DClient::QueryFilter& filter, HaylenSink bodies) const {
        const HaylenPhysics3DSimulation3DQueryFilter filterValue = Simulation3DClient::QueryFilter::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->queryPoint(self, world, haylen::core::ContractValues::toC(point), &filterValue, bodies, failure.getError());
        failure.check(code, kName, "queryPoint");
    }

    void querySphere(HaylenHandle world, haylen::math::Vec3 center, float radius, const Simulation3DClient::QueryFilter& filter, HaylenSink bodies) const {
        const HaylenPhysics3DSimulation3DQueryFilter filterValue = Simulation3DClient::QueryFilter::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->querySphere(self, world, haylen::core::ContractValues::toC(center), radius, &filterValue, bodies, failure.getError());
        failure.check(code, kName, "querySphere");
    }

    void queryBox(HaylenHandle world, haylen::math::Box3D box, const Simulation3DClient::QueryFilter& filter, HaylenSink bodies) const {
        const HaylenPhysics3DSimulation3DQueryFilter filterValue = Simulation3DClient::QueryFilter::toC(filter);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->queryBox(self, world, haylen::core::ContractValues::toC(box), &filterValue, bodies, failure.getError());
        failure.check(code, kName, "queryBox");
    }

    void listen(HaylenHandle world, HaylenCallback heard, HaylenOwner owner) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listen(self, world, heard, owner, failure.getError());
        failure.check(code, kName, "listen");
    }

    HaylenHandle addStepHook(HaylenHandle world, Worlds3DClient::StepPhase phase, StepHook3DClient hook, HaylenOwner owner) const {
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

    [[nodiscard]] haylen::core::SnapshotPartClient makeSnapshotPart(HaylenHandle world, HaylenOwner owner) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->makeSnapshotPart(self, world, owner, &result, failure.getError());
        failure.check(code, kName, "makeSnapshotPart");
        failure.requireWhole<haylen::core::SnapshotPartClient>(result, kName, "makeSnapshotPart");
        return haylen::core::SnapshotPartClient(result);
    }

    HaylenHandle addContactFilter(HaylenHandle world, ContactFilter3DClient filter, HaylenOwner owner) const {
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
    const HaylenPhysics3DWorlds3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::physics3d

namespace haylen::core {

template <> struct EnumNames<haylen::physics3d::Worlds3DClient::StepPhase> : EnumTable<haylen::physics3d::Worlds3DClient::StepPhase> {
    static constexpr std::array<Entry, 2> kNames{{{"before", Value::Before}, {"after", Value::After}}};
};

template <> struct EnumNames<haylen::physics3d::Worlds3DClient::EventKind> : EnumTable<haylen::physics3d::Worlds3DClient::EventKind> {
    static constexpr std::array<Entry, 9> kNames{{{"contactBegin", Value::ContactBegin}, {"contactPersist", Value::ContactPersist}, {"contactEnd", Value::ContactEnd}, {"hit", Value::Hit}, {"sensorBegin", Value::SensorBegin}, {"sensorEnd", Value::SensorEnd}, {"bodyWake", Value::BodyWake}, {"bodySleep", Value::BodySleep}, {"jointBreak", Value::JointBreak}}};
};

} // namespace haylen::core
