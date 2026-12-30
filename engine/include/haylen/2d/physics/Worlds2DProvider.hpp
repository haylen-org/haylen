// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `0357bea4e56754e43c4ac10d79d9473c54a3c120ae50c7ebbe26d1489b9acca3`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/2d/physics/ContactFilter2DClient.hpp"
#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/2d/physics/StepHook2DClient.hpp"
#include "haylen/2d/physics/WorldHelper2DClient.hpp"
#include "haylen/2d/physics/Worlds2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/SnapshotPartClient.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// The base of an implementation of `haylen.physics2d.Worlds2D`, whose object fills the table of the contract with the functions of the class.
class Worlds2DProvider {
  public:
    virtual ~Worlds2DProvider() = default;

    Worlds2DProvider(const Worlds2DProvider&) = delete;
    Worlds2DProvider& operator=(const Worlds2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Worlds2DClient getClient() noexcept {
        return Worlds2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Worlds2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Worlds2DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Worlds2DClient getInner() const noexcept {
        return Worlds2DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void listWorlds(HaylenSink worlds) noexcept = 0;
    [[nodiscard]] virtual HaylenHandle getOfTree(std::uint64_t tree) = 0;
    [[nodiscard]] virtual haylen::math::Vec2 getGravity(HaylenHandle world) = 0;
    virtual void setGravity(HaylenHandle world, haylen::math::Vec2 gravity) = 0;
    virtual void step(HaylenHandle world, float deltaSeconds) = 0;
    [[nodiscard]] virtual Worlds2DClient::Hit raycast(HaylenHandle world, const Simulation2DClient::Ray& ray, const Simulation2DClient::QueryFilter& filter) = 0;
    [[nodiscard]] virtual Worlds2DClient::Hit raycastAny(HaylenHandle world, const Simulation2DClient::Ray& ray, const Simulation2DClient::QueryFilter& filter) = 0;
    virtual void raycastAll(HaylenHandle world, const Simulation2DClient::Ray& ray, const Simulation2DClient::QueryFilter& filter, HaylenSink hits) = 0;
    virtual void raycastBatch(HaylenHandle world, varn_dataview* rays, const Simulation2DClient::QueryFilter& filter, varn_dataview* hits, varn_dataview* bodies) = 0;
    [[nodiscard]] virtual Worlds2DClient::Hit castShape(HaylenHandle world, HaylenHandle shape, const Simulation2DClient::BodyTransform& start, haylen::math::Vec2 motion, const Simulation2DClient::QueryFilter& filter) = 0;
    [[nodiscard]] virtual Worlds2DClient::Hit castShapeAny(HaylenHandle world, HaylenHandle shape, const Simulation2DClient::BodyTransform& start, haylen::math::Vec2 motion, const Simulation2DClient::QueryFilter& filter) = 0;
    virtual void castShapeAll(HaylenHandle world, HaylenHandle shape, const Simulation2DClient::BodyTransform& start, haylen::math::Vec2 motion, const Simulation2DClient::QueryFilter& filter, HaylenSink hits) = 0;
    virtual void overlapShape(HaylenHandle world, HaylenHandle shape, const Simulation2DClient::BodyTransform& transform, const Simulation2DClient::QueryFilter& filter, HaylenSink bodies) = 0;
    virtual void queryPoint(HaylenHandle world, haylen::math::Vec2 point, const Simulation2DClient::QueryFilter& filter, HaylenSink bodies) = 0;
    virtual void queryCircle(HaylenHandle world, haylen::math::Vec2 center, float radius, const Simulation2DClient::QueryFilter& filter, HaylenSink bodies) = 0;
    virtual void queryRect(HaylenHandle world, haylen::math::Rect2D area, const Simulation2DClient::QueryFilter& filter, HaylenSink bodies) = 0;
    virtual void pick(HaylenHandle world, haylen::math::Vec2 point, float radius, const Simulation2DClient::QueryFilter& filter, HaylenSink bodies) = 0;
    virtual void listen(HaylenHandle world, HaylenCallback heard, HaylenOwner owner) = 0;
    virtual HaylenHandle addStepHook(HaylenHandle world, Worlds2DClient::StepPhase phase, StepHook2DClient hook, HaylenOwner owner) = 0;
    virtual void removeStepHook(HaylenHandle hook) = 0;
    virtual HaylenHandle addHelper(HaylenHandle world, WorldHelper2DClient helper, HaylenOwner owner) = 0;
    virtual void removeHelper(HaylenHandle helper) = 0;
    [[nodiscard]] virtual haylen::core::SnapshotPartClient makeSnapshotPart(HaylenHandle world, HaylenOwner owner) = 0;
    virtual HaylenHandle addContactFilter(HaylenHandle world, ContactFilter2DClient filter, HaylenOwner owner) {
        if (inner.table != nullptr) {
            return getInner().addContactFilter(world, filter, owner);
        }
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The physics of the app take no contact filter of a plugin.");
    }
    virtual void removeContactFilter(HaylenHandle filter) {
        if (inner.table != nullptr) {
            getInner().removeContactFilter(filter);
            return;
        }
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The physics of the app take no contact filter of a plugin.");
    }

  protected:
    Worlds2DProvider() = default;

  private:
    HaylenObject inner{};

    static void listWorldsEntry(void* self, HaylenSink worlds) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Worlds2DClient::kName, "listWorlds", {}}, [&]() noexcept { static_cast<Worlds2DProvider*>(self)->listWorlds(worlds); });
    }

    static HaylenResult getOfTreeEntry(void* self, uint64_t tree, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds2DClient::kName, "getOfTree", {}}, [&] { *result = static_cast<Worlds2DProvider*>(self)->getOfTree(tree); });
    }

    static HaylenResult getGravityEntry(void* self, HaylenHandle world, HaylenVec2* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds2DClient::kName, "getGravity", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<Worlds2DProvider*>(self)->getGravity(world)); });
    }

    static HaylenResult setGravityEntry(void* self, HaylenHandle world, HaylenVec2 gravity, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds2DClient::kName, "setGravity", {}}, [&] { static_cast<Worlds2DProvider*>(self)->setGravity(world, haylen::core::ContractValues::fromC(gravity)); });
    }

    static HaylenResult stepEntry(void* self, HaylenHandle world, float deltaSeconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds2DClient::kName, "step", {}}, [&] { static_cast<Worlds2DProvider*>(self)->step(world, deltaSeconds); });
    }

    static HaylenResult raycastEntry(void* self, HaylenHandle world, const HaylenPhysics2DSimulation2DRay* ray, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenPhysics2DWorlds2DHit* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds2DClient::kName, "raycast", {{ray == nullptr ? nullptr : &ray->header, HAYLEN_PHYSICS2D_SIMULATION2D_RAY_TYPE, "haylen.physics2d.Simulation2D.Ray"}, {filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS2D_SIMULATION2D_QUERY_FILTER_TYPE, "haylen.physics2d.Simulation2D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(ray->header.next, static_cast<Worlds2DProvider*>(self)->getKnownChains(), Worlds2DClient::kName, "raycast");
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Worlds2DProvider*>(self)->getKnownChains(), Worlds2DClient::kName, "raycast");
            *result = Worlds2DClient::Hit::toC(static_cast<Worlds2DProvider*>(self)->raycast(world, Simulation2DClient::Ray::fromC(*ray), Simulation2DClient::QueryFilter::fromC(*filter)));
        });
        // clang-format on
    }

    static HaylenResult raycastAnyEntry(void* self, HaylenHandle world, const HaylenPhysics2DSimulation2DRay* ray, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenPhysics2DWorlds2DHit* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds2DClient::kName, "raycastAny", {{ray == nullptr ? nullptr : &ray->header, HAYLEN_PHYSICS2D_SIMULATION2D_RAY_TYPE, "haylen.physics2d.Simulation2D.Ray"}, {filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS2D_SIMULATION2D_QUERY_FILTER_TYPE, "haylen.physics2d.Simulation2D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(ray->header.next, static_cast<Worlds2DProvider*>(self)->getKnownChains(), Worlds2DClient::kName, "raycastAny");
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Worlds2DProvider*>(self)->getKnownChains(), Worlds2DClient::kName, "raycastAny");
            *result = Worlds2DClient::Hit::toC(static_cast<Worlds2DProvider*>(self)->raycastAny(world, Simulation2DClient::Ray::fromC(*ray), Simulation2DClient::QueryFilter::fromC(*filter)));
        });
        // clang-format on
    }

    static HaylenResult raycastAllEntry(void* self, HaylenHandle world, const HaylenPhysics2DSimulation2DRay* ray, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenSink hits, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds2DClient::kName, "raycastAll", {{ray == nullptr ? nullptr : &ray->header, HAYLEN_PHYSICS2D_SIMULATION2D_RAY_TYPE, "haylen.physics2d.Simulation2D.Ray"}, {filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS2D_SIMULATION2D_QUERY_FILTER_TYPE, "haylen.physics2d.Simulation2D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(ray->header.next, static_cast<Worlds2DProvider*>(self)->getKnownChains(), Worlds2DClient::kName, "raycastAll");
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Worlds2DProvider*>(self)->getKnownChains(), Worlds2DClient::kName, "raycastAll");
            static_cast<Worlds2DProvider*>(self)->raycastAll(world, Simulation2DClient::Ray::fromC(*ray), Simulation2DClient::QueryFilter::fromC(*filter), hits);
        });
        // clang-format on
    }

    static HaylenResult raycastBatchEntry(void* self, HaylenHandle world, varn_dataview* rays, const HaylenPhysics2DSimulation2DQueryFilter* filter, varn_dataview* hits, varn_dataview* bodies, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds2DClient::kName, "raycastBatch", {{filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS2D_SIMULATION2D_QUERY_FILTER_TYPE, "haylen.physics2d.Simulation2D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Worlds2DProvider*>(self)->getKnownChains(), Worlds2DClient::kName, "raycastBatch");
            static_cast<Worlds2DProvider*>(self)->raycastBatch(world, rays, Simulation2DClient::QueryFilter::fromC(*filter), hits, bodies);
        });
        // clang-format on
    }

    static HaylenResult castShapeEntry(void* self, HaylenHandle world, HaylenHandle shape, const HaylenPhysics2DSimulation2DBodyTransform* start, HaylenVec2 motion, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenPhysics2DWorlds2DHit* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds2DClient::kName, "castShape", {{start == nullptr ? nullptr : &start->header, HAYLEN_PHYSICS2D_SIMULATION2D_BODY_TRANSFORM_TYPE, "haylen.physics2d.Simulation2D.BodyTransform"}, {filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS2D_SIMULATION2D_QUERY_FILTER_TYPE, "haylen.physics2d.Simulation2D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(start->header.next, static_cast<Worlds2DProvider*>(self)->getKnownChains(), Worlds2DClient::kName, "castShape");
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Worlds2DProvider*>(self)->getKnownChains(), Worlds2DClient::kName, "castShape");
            *result = Worlds2DClient::Hit::toC(static_cast<Worlds2DProvider*>(self)->castShape(world, shape, Simulation2DClient::BodyTransform::fromC(*start), haylen::core::ContractValues::fromC(motion), Simulation2DClient::QueryFilter::fromC(*filter)));
        });
        // clang-format on
    }

    static HaylenResult castShapeAnyEntry(void* self, HaylenHandle world, HaylenHandle shape, const HaylenPhysics2DSimulation2DBodyTransform* start, HaylenVec2 motion, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenPhysics2DWorlds2DHit* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds2DClient::kName, "castShapeAny", {{start == nullptr ? nullptr : &start->header, HAYLEN_PHYSICS2D_SIMULATION2D_BODY_TRANSFORM_TYPE, "haylen.physics2d.Simulation2D.BodyTransform"}, {filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS2D_SIMULATION2D_QUERY_FILTER_TYPE, "haylen.physics2d.Simulation2D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(start->header.next, static_cast<Worlds2DProvider*>(self)->getKnownChains(), Worlds2DClient::kName, "castShapeAny");
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Worlds2DProvider*>(self)->getKnownChains(), Worlds2DClient::kName, "castShapeAny");
            *result = Worlds2DClient::Hit::toC(static_cast<Worlds2DProvider*>(self)->castShapeAny(world, shape, Simulation2DClient::BodyTransform::fromC(*start), haylen::core::ContractValues::fromC(motion), Simulation2DClient::QueryFilter::fromC(*filter)));
        });
        // clang-format on
    }

    static HaylenResult castShapeAllEntry(void* self, HaylenHandle world, HaylenHandle shape, const HaylenPhysics2DSimulation2DBodyTransform* start, HaylenVec2 motion, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenSink hits, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds2DClient::kName, "castShapeAll", {{start == nullptr ? nullptr : &start->header, HAYLEN_PHYSICS2D_SIMULATION2D_BODY_TRANSFORM_TYPE, "haylen.physics2d.Simulation2D.BodyTransform"}, {filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS2D_SIMULATION2D_QUERY_FILTER_TYPE, "haylen.physics2d.Simulation2D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(start->header.next, static_cast<Worlds2DProvider*>(self)->getKnownChains(), Worlds2DClient::kName, "castShapeAll");
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Worlds2DProvider*>(self)->getKnownChains(), Worlds2DClient::kName, "castShapeAll");
            static_cast<Worlds2DProvider*>(self)->castShapeAll(world, shape, Simulation2DClient::BodyTransform::fromC(*start), haylen::core::ContractValues::fromC(motion), Simulation2DClient::QueryFilter::fromC(*filter), hits);
        });
        // clang-format on
    }

    static HaylenResult overlapShapeEntry(void* self, HaylenHandle world, HaylenHandle shape, const HaylenPhysics2DSimulation2DBodyTransform* transform, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenSink bodies, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds2DClient::kName, "overlapShape", {{transform == nullptr ? nullptr : &transform->header, HAYLEN_PHYSICS2D_SIMULATION2D_BODY_TRANSFORM_TYPE, "haylen.physics2d.Simulation2D.BodyTransform"}, {filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS2D_SIMULATION2D_QUERY_FILTER_TYPE, "haylen.physics2d.Simulation2D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(transform->header.next, static_cast<Worlds2DProvider*>(self)->getKnownChains(), Worlds2DClient::kName, "overlapShape");
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Worlds2DProvider*>(self)->getKnownChains(), Worlds2DClient::kName, "overlapShape");
            static_cast<Worlds2DProvider*>(self)->overlapShape(world, shape, Simulation2DClient::BodyTransform::fromC(*transform), Simulation2DClient::QueryFilter::fromC(*filter), bodies);
        });
        // clang-format on
    }

    static HaylenResult queryPointEntry(void* self, HaylenHandle world, HaylenVec2 point, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenSink bodies, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds2DClient::kName, "queryPoint", {{filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS2D_SIMULATION2D_QUERY_FILTER_TYPE, "haylen.physics2d.Simulation2D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Worlds2DProvider*>(self)->getKnownChains(), Worlds2DClient::kName, "queryPoint");
            static_cast<Worlds2DProvider*>(self)->queryPoint(world, haylen::core::ContractValues::fromC(point), Simulation2DClient::QueryFilter::fromC(*filter), bodies);
        });
        // clang-format on
    }

    static HaylenResult queryCircleEntry(void* self, HaylenHandle world, HaylenVec2 center, float radius, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenSink bodies, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds2DClient::kName, "queryCircle", {{filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS2D_SIMULATION2D_QUERY_FILTER_TYPE, "haylen.physics2d.Simulation2D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Worlds2DProvider*>(self)->getKnownChains(), Worlds2DClient::kName, "queryCircle");
            static_cast<Worlds2DProvider*>(self)->queryCircle(world, haylen::core::ContractValues::fromC(center), radius, Simulation2DClient::QueryFilter::fromC(*filter), bodies);
        });
        // clang-format on
    }

    static HaylenResult queryRectEntry(void* self, HaylenHandle world, HaylenRect area, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenSink bodies, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds2DClient::kName, "queryRect", {{filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS2D_SIMULATION2D_QUERY_FILTER_TYPE, "haylen.physics2d.Simulation2D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Worlds2DProvider*>(self)->getKnownChains(), Worlds2DClient::kName, "queryRect");
            static_cast<Worlds2DProvider*>(self)->queryRect(world, haylen::core::ContractValues::fromC(area), Simulation2DClient::QueryFilter::fromC(*filter), bodies);
        });
        // clang-format on
    }

    static HaylenResult pickEntry(void* self, HaylenHandle world, HaylenVec2 point, float radius, const HaylenPhysics2DSimulation2DQueryFilter* filter, HaylenSink bodies, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds2DClient::kName, "pick", {{filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS2D_SIMULATION2D_QUERY_FILTER_TYPE, "haylen.physics2d.Simulation2D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Worlds2DProvider*>(self)->getKnownChains(), Worlds2DClient::kName, "pick");
            static_cast<Worlds2DProvider*>(self)->pick(world, haylen::core::ContractValues::fromC(point), radius, Simulation2DClient::QueryFilter::fromC(*filter), bodies);
        });
        // clang-format on
    }

    static HaylenResult listenEntry(void* self, HaylenHandle world, HaylenCallback heard, HaylenOwner owner, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds2DClient::kName, "listen", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(heard);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<Worlds2DProvider*>(self)->listen(world, heard, owner);
        });
        // clang-format on
    }

    static HaylenResult addStepHookEntry(void* self, HaylenHandle world, uint32_t phase, HaylenObject hook, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds2DClient::kName, "addStepHook", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<StepHook2DClient>(hook, Worlds2DClient::kName, "addStepHook", "hook");
            *result = static_cast<Worlds2DProvider*>(self)->addStepHook(world, static_cast<Worlds2DClient::StepPhase>(phase), StepHook2DClient(hook), owner);
        });
        // clang-format on
    }

    static HaylenResult removeStepHookEntry(void* self, HaylenHandle hook, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds2DClient::kName, "removeStepHook", {}}, [&] { static_cast<Worlds2DProvider*>(self)->removeStepHook(hook); });
    }

    static HaylenResult addHelperEntry(void* self, HaylenHandle world, HaylenObject helper, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds2DClient::kName, "addHelper", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<WorldHelper2DClient>(helper, Worlds2DClient::kName, "addHelper", "helper");
            *result = static_cast<Worlds2DProvider*>(self)->addHelper(world, WorldHelper2DClient(helper), owner);
        });
        // clang-format on
    }

    static HaylenResult removeHelperEntry(void* self, HaylenHandle helper, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds2DClient::kName, "removeHelper", {}}, [&] { static_cast<Worlds2DProvider*>(self)->removeHelper(helper); });
    }

    static HaylenResult makeSnapshotPartEntry(void* self, HaylenHandle world, HaylenOwner owner, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds2DClient::kName, "makeSnapshotPart", {}}, [&] { *result = static_cast<Worlds2DProvider*>(self)->makeSnapshotPart(world, owner).getObject(); });
    }

    static HaylenResult addContactFilterEntry(void* self, HaylenHandle world, HaylenObject filter, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds2DClient::kName, "addContactFilter", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<ContactFilter2DClient>(filter, Worlds2DClient::kName, "addContactFilter", "filter");
            *result = static_cast<Worlds2DProvider*>(self)->addContactFilter(world, ContactFilter2DClient(filter), owner);
        });
        // clang-format on
    }

    static HaylenResult removeContactFilterEntry(void* self, HaylenHandle filter, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds2DClient::kName, "removeContactFilter", {}}, [&] { static_cast<Worlds2DProvider*>(self)->removeContactFilter(filter); });
    }

    [[nodiscard]] static const HaylenPhysics2DWorlds2DTable& getTable() noexcept {
        static constexpr HaylenPhysics2DWorlds2DTable table{.listWorlds = &Worlds2DProvider::listWorldsEntry, .getOfTree = &Worlds2DProvider::getOfTreeEntry, .getGravity = &Worlds2DProvider::getGravityEntry, .setGravity = &Worlds2DProvider::setGravityEntry, .step = &Worlds2DProvider::stepEntry, .raycast = &Worlds2DProvider::raycastEntry, .raycastAny = &Worlds2DProvider::raycastAnyEntry, .raycastAll = &Worlds2DProvider::raycastAllEntry, .raycastBatch = &Worlds2DProvider::raycastBatchEntry, .castShape = &Worlds2DProvider::castShapeEntry, .castShapeAny = &Worlds2DProvider::castShapeAnyEntry, .castShapeAll = &Worlds2DProvider::castShapeAllEntry, .overlapShape = &Worlds2DProvider::overlapShapeEntry, .queryPoint = &Worlds2DProvider::queryPointEntry, .queryCircle = &Worlds2DProvider::queryCircleEntry, .queryRect = &Worlds2DProvider::queryRectEntry, .pick = &Worlds2DProvider::pickEntry, .listen = &Worlds2DProvider::listenEntry, .addStepHook = &Worlds2DProvider::addStepHookEntry, .removeStepHook = &Worlds2DProvider::removeStepHookEntry, .addHelper = &Worlds2DProvider::addHelperEntry, .removeHelper = &Worlds2DProvider::removeHelperEntry, .makeSnapshotPart = &Worlds2DProvider::makeSnapshotPartEntry, .addContactFilter = &Worlds2DProvider::addContactFilterEntry, .removeContactFilter = &Worlds2DProvider::removeContactFilterEntry};
        return table;
    }
};

} // namespace haylen::physics2d
