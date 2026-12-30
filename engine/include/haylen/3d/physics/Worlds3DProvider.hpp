// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `8b21414ef9c2453ad48db3de9f0f2fac4ffb1865dcb9f923923097a56d8fe376`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/physics/BodyTransform3D.hpp"
#include "haylen/3d/physics/ContactFilter3DClient.hpp"
#include "haylen/3d/physics/Simulation3DClient.hpp"
#include "haylen/3d/physics/StepHook3DClient.hpp"
#include "haylen/3d/physics/Worlds3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/SnapshotPartClient.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// The base of an implementation of `haylen.physics3d.Worlds3D`, whose object fills the table of the contract with the functions of the class.
class Worlds3DProvider {
  public:
    virtual ~Worlds3DProvider() = default;

    Worlds3DProvider(const Worlds3DProvider&) = delete;
    Worlds3DProvider& operator=(const Worlds3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Worlds3DClient getClient() noexcept {
        return Worlds3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Worlds3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Worlds3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Worlds3DClient getInner() const noexcept {
        return Worlds3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void listWorlds(HaylenSink worlds) noexcept = 0;
    [[nodiscard]] virtual HaylenHandle getOfTree(std::uint64_t tree) = 0;
    [[nodiscard]] virtual haylen::math::Vec3 getGravity(HaylenHandle world) = 0;
    virtual void setGravity(HaylenHandle world, haylen::math::Vec3 gravity) = 0;
    virtual void step(HaylenHandle world, float deltaSeconds) = 0;
    [[nodiscard]] virtual Worlds3DClient::Hit raycast(HaylenHandle world, const Simulation3DClient::Ray& ray, const Simulation3DClient::QueryFilter& filter) = 0;
    [[nodiscard]] virtual Worlds3DClient::Hit raycastAny(HaylenHandle world, const Simulation3DClient::Ray& ray, const Simulation3DClient::QueryFilter& filter) = 0;
    virtual void raycastAll(HaylenHandle world, const Simulation3DClient::Ray& ray, const Simulation3DClient::QueryFilter& filter, HaylenSink hits) = 0;
    virtual void raycastBatch(HaylenHandle world, varn_dataview* rays, const Simulation3DClient::QueryFilter& filter, varn_dataview* hits, varn_dataview* bodies) = 0;
    [[nodiscard]] virtual Worlds3DClient::Hit castShape(HaylenHandle world, HaylenHandle shape, const BodyTransform3D& start, haylen::math::Vec3 motion, const Simulation3DClient::QueryFilter& filter) = 0;
    [[nodiscard]] virtual Worlds3DClient::Hit castShapeAny(HaylenHandle world, HaylenHandle shape, const BodyTransform3D& start, haylen::math::Vec3 motion, const Simulation3DClient::QueryFilter& filter) = 0;
    virtual void castShapeAll(HaylenHandle world, HaylenHandle shape, const BodyTransform3D& start, haylen::math::Vec3 motion, const Simulation3DClient::QueryFilter& filter, HaylenSink hits) = 0;
    virtual void collideShape(HaylenHandle world, HaylenHandle shape, const BodyTransform3D& transform, const Simulation3DClient::QueryFilter& filter, HaylenSink hits) = 0;
    virtual void overlapShape(HaylenHandle world, HaylenHandle shape, const BodyTransform3D& transform, const Simulation3DClient::QueryFilter& filter, HaylenSink bodies) = 0;
    virtual void queryPoint(HaylenHandle world, haylen::math::Vec3 point, const Simulation3DClient::QueryFilter& filter, HaylenSink bodies) = 0;
    virtual void querySphere(HaylenHandle world, haylen::math::Vec3 center, float radius, const Simulation3DClient::QueryFilter& filter, HaylenSink bodies) = 0;
    virtual void queryBox(HaylenHandle world, haylen::math::Box3D box, const Simulation3DClient::QueryFilter& filter, HaylenSink bodies) = 0;
    virtual void listen(HaylenHandle world, HaylenCallback heard, HaylenOwner owner) = 0;
    virtual HaylenHandle addStepHook(HaylenHandle world, Worlds3DClient::StepPhase phase, StepHook3DClient hook, HaylenOwner owner) = 0;
    virtual void removeStepHook(HaylenHandle hook) = 0;
    [[nodiscard]] virtual haylen::core::SnapshotPartClient makeSnapshotPart(HaylenHandle world, HaylenOwner owner) = 0;
    virtual HaylenHandle addContactFilter(HaylenHandle world, ContactFilter3DClient filter, HaylenOwner owner) {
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
    Worlds3DProvider() = default;

  private:
    HaylenObject inner{};

    static void listWorldsEntry(void* self, HaylenSink worlds) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Worlds3DClient::kName, "listWorlds", {}}, [&]() noexcept { static_cast<Worlds3DProvider*>(self)->listWorlds(worlds); });
    }

    static HaylenResult getOfTreeEntry(void* self, uint64_t tree, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds3DClient::kName, "getOfTree", {}}, [&] { *result = static_cast<Worlds3DProvider*>(self)->getOfTree(tree); });
    }

    static HaylenResult getGravityEntry(void* self, HaylenHandle world, HaylenVec3* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds3DClient::kName, "getGravity", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<Worlds3DProvider*>(self)->getGravity(world)); });
    }

    static HaylenResult setGravityEntry(void* self, HaylenHandle world, HaylenVec3 gravity, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds3DClient::kName, "setGravity", {}}, [&] { static_cast<Worlds3DProvider*>(self)->setGravity(world, haylen::core::ContractValues::fromC(gravity)); });
    }

    static HaylenResult stepEntry(void* self, HaylenHandle world, float deltaSeconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds3DClient::kName, "step", {}}, [&] { static_cast<Worlds3DProvider*>(self)->step(world, deltaSeconds); });
    }

    static HaylenResult raycastEntry(void* self, HaylenHandle world, const HaylenPhysics3DSimulation3DRay* ray, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenPhysics3DWorlds3DHit* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds3DClient::kName, "raycast", {{ray == nullptr ? nullptr : &ray->header, HAYLEN_PHYSICS3D_SIMULATION3D_RAY_TYPE, "haylen.physics3d.Simulation3D.Ray"}, {filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS3D_SIMULATION3D_QUERY_FILTER_TYPE, "haylen.physics3d.Simulation3D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(ray->header.next, static_cast<Worlds3DProvider*>(self)->getKnownChains(), Worlds3DClient::kName, "raycast");
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Worlds3DProvider*>(self)->getKnownChains(), Worlds3DClient::kName, "raycast");
            *result = Worlds3DClient::Hit::toC(static_cast<Worlds3DProvider*>(self)->raycast(world, Simulation3DClient::Ray::fromC(*ray), Simulation3DClient::QueryFilter::fromC(*filter)));
        });
        // clang-format on
    }

    static HaylenResult raycastAnyEntry(void* self, HaylenHandle world, const HaylenPhysics3DSimulation3DRay* ray, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenPhysics3DWorlds3DHit* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds3DClient::kName, "raycastAny", {{ray == nullptr ? nullptr : &ray->header, HAYLEN_PHYSICS3D_SIMULATION3D_RAY_TYPE, "haylen.physics3d.Simulation3D.Ray"}, {filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS3D_SIMULATION3D_QUERY_FILTER_TYPE, "haylen.physics3d.Simulation3D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(ray->header.next, static_cast<Worlds3DProvider*>(self)->getKnownChains(), Worlds3DClient::kName, "raycastAny");
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Worlds3DProvider*>(self)->getKnownChains(), Worlds3DClient::kName, "raycastAny");
            *result = Worlds3DClient::Hit::toC(static_cast<Worlds3DProvider*>(self)->raycastAny(world, Simulation3DClient::Ray::fromC(*ray), Simulation3DClient::QueryFilter::fromC(*filter)));
        });
        // clang-format on
    }

    static HaylenResult raycastAllEntry(void* self, HaylenHandle world, const HaylenPhysics3DSimulation3DRay* ray, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenSink hits, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds3DClient::kName, "raycastAll", {{ray == nullptr ? nullptr : &ray->header, HAYLEN_PHYSICS3D_SIMULATION3D_RAY_TYPE, "haylen.physics3d.Simulation3D.Ray"}, {filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS3D_SIMULATION3D_QUERY_FILTER_TYPE, "haylen.physics3d.Simulation3D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(ray->header.next, static_cast<Worlds3DProvider*>(self)->getKnownChains(), Worlds3DClient::kName, "raycastAll");
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Worlds3DProvider*>(self)->getKnownChains(), Worlds3DClient::kName, "raycastAll");
            static_cast<Worlds3DProvider*>(self)->raycastAll(world, Simulation3DClient::Ray::fromC(*ray), Simulation3DClient::QueryFilter::fromC(*filter), hits);
        });
        // clang-format on
    }

    static HaylenResult raycastBatchEntry(void* self, HaylenHandle world, varn_dataview* rays, const HaylenPhysics3DSimulation3DQueryFilter* filter, varn_dataview* hits, varn_dataview* bodies, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds3DClient::kName, "raycastBatch", {{filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS3D_SIMULATION3D_QUERY_FILTER_TYPE, "haylen.physics3d.Simulation3D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Worlds3DProvider*>(self)->getKnownChains(), Worlds3DClient::kName, "raycastBatch");
            static_cast<Worlds3DProvider*>(self)->raycastBatch(world, rays, Simulation3DClient::QueryFilter::fromC(*filter), hits, bodies);
        });
        // clang-format on
    }

    static HaylenResult castShapeEntry(void* self, HaylenHandle world, HaylenHandle shape, const HaylenPhysics3DBodyTransform3D* start, HaylenVec3 motion, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenPhysics3DWorlds3DHit* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds3DClient::kName, "castShape", {{start == nullptr ? nullptr : &start->header, HAYLEN_PHYSICS3D_BODY_TRANSFORM3D_TYPE, "haylen.physics3d.BodyTransform3D"}, {filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS3D_SIMULATION3D_QUERY_FILTER_TYPE, "haylen.physics3d.Simulation3D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(start->header.next, static_cast<Worlds3DProvider*>(self)->getKnownChains(), Worlds3DClient::kName, "castShape");
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Worlds3DProvider*>(self)->getKnownChains(), Worlds3DClient::kName, "castShape");
            *result = Worlds3DClient::Hit::toC(static_cast<Worlds3DProvider*>(self)->castShape(world, shape, BodyTransform3D::fromC(*start), haylen::core::ContractValues::fromC(motion), Simulation3DClient::QueryFilter::fromC(*filter)));
        });
        // clang-format on
    }

    static HaylenResult castShapeAnyEntry(void* self, HaylenHandle world, HaylenHandle shape, const HaylenPhysics3DBodyTransform3D* start, HaylenVec3 motion, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenPhysics3DWorlds3DHit* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds3DClient::kName, "castShapeAny", {{start == nullptr ? nullptr : &start->header, HAYLEN_PHYSICS3D_BODY_TRANSFORM3D_TYPE, "haylen.physics3d.BodyTransform3D"}, {filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS3D_SIMULATION3D_QUERY_FILTER_TYPE, "haylen.physics3d.Simulation3D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(start->header.next, static_cast<Worlds3DProvider*>(self)->getKnownChains(), Worlds3DClient::kName, "castShapeAny");
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Worlds3DProvider*>(self)->getKnownChains(), Worlds3DClient::kName, "castShapeAny");
            *result = Worlds3DClient::Hit::toC(static_cast<Worlds3DProvider*>(self)->castShapeAny(world, shape, BodyTransform3D::fromC(*start), haylen::core::ContractValues::fromC(motion), Simulation3DClient::QueryFilter::fromC(*filter)));
        });
        // clang-format on
    }

    static HaylenResult castShapeAllEntry(void* self, HaylenHandle world, HaylenHandle shape, const HaylenPhysics3DBodyTransform3D* start, HaylenVec3 motion, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenSink hits, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds3DClient::kName, "castShapeAll", {{start == nullptr ? nullptr : &start->header, HAYLEN_PHYSICS3D_BODY_TRANSFORM3D_TYPE, "haylen.physics3d.BodyTransform3D"}, {filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS3D_SIMULATION3D_QUERY_FILTER_TYPE, "haylen.physics3d.Simulation3D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(start->header.next, static_cast<Worlds3DProvider*>(self)->getKnownChains(), Worlds3DClient::kName, "castShapeAll");
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Worlds3DProvider*>(self)->getKnownChains(), Worlds3DClient::kName, "castShapeAll");
            static_cast<Worlds3DProvider*>(self)->castShapeAll(world, shape, BodyTransform3D::fromC(*start), haylen::core::ContractValues::fromC(motion), Simulation3DClient::QueryFilter::fromC(*filter), hits);
        });
        // clang-format on
    }

    static HaylenResult collideShapeEntry(void* self, HaylenHandle world, HaylenHandle shape, const HaylenPhysics3DBodyTransform3D* transform, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenSink hits, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds3DClient::kName, "collideShape", {{transform == nullptr ? nullptr : &transform->header, HAYLEN_PHYSICS3D_BODY_TRANSFORM3D_TYPE, "haylen.physics3d.BodyTransform3D"}, {filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS3D_SIMULATION3D_QUERY_FILTER_TYPE, "haylen.physics3d.Simulation3D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(transform->header.next, static_cast<Worlds3DProvider*>(self)->getKnownChains(), Worlds3DClient::kName, "collideShape");
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Worlds3DProvider*>(self)->getKnownChains(), Worlds3DClient::kName, "collideShape");
            static_cast<Worlds3DProvider*>(self)->collideShape(world, shape, BodyTransform3D::fromC(*transform), Simulation3DClient::QueryFilter::fromC(*filter), hits);
        });
        // clang-format on
    }

    static HaylenResult overlapShapeEntry(void* self, HaylenHandle world, HaylenHandle shape, const HaylenPhysics3DBodyTransform3D* transform, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenSink bodies, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds3DClient::kName, "overlapShape", {{transform == nullptr ? nullptr : &transform->header, HAYLEN_PHYSICS3D_BODY_TRANSFORM3D_TYPE, "haylen.physics3d.BodyTransform3D"}, {filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS3D_SIMULATION3D_QUERY_FILTER_TYPE, "haylen.physics3d.Simulation3D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(transform->header.next, static_cast<Worlds3DProvider*>(self)->getKnownChains(), Worlds3DClient::kName, "overlapShape");
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Worlds3DProvider*>(self)->getKnownChains(), Worlds3DClient::kName, "overlapShape");
            static_cast<Worlds3DProvider*>(self)->overlapShape(world, shape, BodyTransform3D::fromC(*transform), Simulation3DClient::QueryFilter::fromC(*filter), bodies);
        });
        // clang-format on
    }

    static HaylenResult queryPointEntry(void* self, HaylenHandle world, HaylenVec3 point, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenSink bodies, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds3DClient::kName, "queryPoint", {{filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS3D_SIMULATION3D_QUERY_FILTER_TYPE, "haylen.physics3d.Simulation3D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Worlds3DProvider*>(self)->getKnownChains(), Worlds3DClient::kName, "queryPoint");
            static_cast<Worlds3DProvider*>(self)->queryPoint(world, haylen::core::ContractValues::fromC(point), Simulation3DClient::QueryFilter::fromC(*filter), bodies);
        });
        // clang-format on
    }

    static HaylenResult querySphereEntry(void* self, HaylenHandle world, HaylenVec3 center, float radius, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenSink bodies, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds3DClient::kName, "querySphere", {{filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS3D_SIMULATION3D_QUERY_FILTER_TYPE, "haylen.physics3d.Simulation3D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Worlds3DProvider*>(self)->getKnownChains(), Worlds3DClient::kName, "querySphere");
            static_cast<Worlds3DProvider*>(self)->querySphere(world, haylen::core::ContractValues::fromC(center), radius, Simulation3DClient::QueryFilter::fromC(*filter), bodies);
        });
        // clang-format on
    }

    static HaylenResult queryBoxEntry(void* self, HaylenHandle world, HaylenBox3D box, const HaylenPhysics3DSimulation3DQueryFilter* filter, HaylenSink bodies, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds3DClient::kName, "queryBox", {{filter == nullptr ? nullptr : &filter->header, HAYLEN_PHYSICS3D_SIMULATION3D_QUERY_FILTER_TYPE, "haylen.physics3d.Simulation3D.QueryFilter"}}}, [&] {
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Worlds3DProvider*>(self)->getKnownChains(), Worlds3DClient::kName, "queryBox");
            static_cast<Worlds3DProvider*>(self)->queryBox(world, haylen::core::ContractValues::fromC(box), Simulation3DClient::QueryFilter::fromC(*filter), bodies);
        });
        // clang-format on
    }

    static HaylenResult listenEntry(void* self, HaylenHandle world, HaylenCallback heard, HaylenOwner owner, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds3DClient::kName, "listen", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(heard);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<Worlds3DProvider*>(self)->listen(world, heard, owner);
        });
        // clang-format on
    }

    static HaylenResult addStepHookEntry(void* self, HaylenHandle world, uint32_t phase, HaylenObject hook, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds3DClient::kName, "addStepHook", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<StepHook3DClient>(hook, Worlds3DClient::kName, "addStepHook", "hook");
            *result = static_cast<Worlds3DProvider*>(self)->addStepHook(world, static_cast<Worlds3DClient::StepPhase>(phase), StepHook3DClient(hook), owner);
        });
        // clang-format on
    }

    static HaylenResult removeStepHookEntry(void* self, HaylenHandle hook, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds3DClient::kName, "removeStepHook", {}}, [&] { static_cast<Worlds3DProvider*>(self)->removeStepHook(hook); });
    }

    static HaylenResult makeSnapshotPartEntry(void* self, HaylenHandle world, HaylenOwner owner, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds3DClient::kName, "makeSnapshotPart", {}}, [&] { *result = static_cast<Worlds3DProvider*>(self)->makeSnapshotPart(world, owner).getObject(); });
    }

    static HaylenResult addContactFilterEntry(void* self, HaylenHandle world, HaylenObject filter, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds3DClient::kName, "addContactFilter", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<ContactFilter3DClient>(filter, Worlds3DClient::kName, "addContactFilter", "filter");
            *result = static_cast<Worlds3DProvider*>(self)->addContactFilter(world, ContactFilter3DClient(filter), owner);
        });
        // clang-format on
    }

    static HaylenResult removeContactFilterEntry(void* self, HaylenHandle filter, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Worlds3DClient::kName, "removeContactFilter", {}}, [&] { static_cast<Worlds3DProvider*>(self)->removeContactFilter(filter); });
    }

    [[nodiscard]] static const HaylenPhysics3DWorlds3DTable& getTable() noexcept {
        static constexpr HaylenPhysics3DWorlds3DTable table{.listWorlds = &Worlds3DProvider::listWorldsEntry, .getOfTree = &Worlds3DProvider::getOfTreeEntry, .getGravity = &Worlds3DProvider::getGravityEntry, .setGravity = &Worlds3DProvider::setGravityEntry, .step = &Worlds3DProvider::stepEntry, .raycast = &Worlds3DProvider::raycastEntry, .raycastAny = &Worlds3DProvider::raycastAnyEntry, .raycastAll = &Worlds3DProvider::raycastAllEntry, .raycastBatch = &Worlds3DProvider::raycastBatchEntry, .castShape = &Worlds3DProvider::castShapeEntry, .castShapeAny = &Worlds3DProvider::castShapeAnyEntry, .castShapeAll = &Worlds3DProvider::castShapeAllEntry, .collideShape = &Worlds3DProvider::collideShapeEntry, .overlapShape = &Worlds3DProvider::overlapShapeEntry, .queryPoint = &Worlds3DProvider::queryPointEntry, .querySphere = &Worlds3DProvider::querySphereEntry, .queryBox = &Worlds3DProvider::queryBoxEntry, .listen = &Worlds3DProvider::listenEntry, .addStepHook = &Worlds3DProvider::addStepHookEntry, .removeStepHook = &Worlds3DProvider::removeStepHookEntry, .makeSnapshotPart = &Worlds3DProvider::makeSnapshotPartEntry, .addContactFilter = &Worlds3DProvider::addContactFilterEntry, .removeContactFilter = &Worlds3DProvider::removeContactFilterEntry};
        return table;
    }
};

} // namespace haylen::physics3d
