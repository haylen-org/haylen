#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractViews.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/HeldCallback.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/OwnedEntries.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/core/SlotMap.hpp"
#include "haylen/core/SnapshotPartClient.hpp"
#include "haylen/core/StateParts.hpp"
#include "physics/ContactFilterListener.hpp"
#include "physics/StepLog.hpp"
#include "physics/WorldCalls.hpp"

namespace haylen::physics {

// What the providers of the worlds of both dimensions do alike: they hand plugins the worlds that the plugin of physics makes as handles, answer rays and shapes, tell the events of each step in one list, run the step hooks of plugins and ask their contact filters. The types of the dimension are its `Provider` and `Client`, the classes of its worlds and bodies, the structs that they cross the contract as, and the conversions between both. The provider of the dimension finds the world of a tree and the shapes, and answers the queries of areas, whose shapes only it has.
template <typename Types> class WorldsService : public Types::Provider {
  public:
    using Client = typename Types::Client;
    using World = typename Types::World;
    using Body = typename Types::Body;
    using Shape = typename Types::Shape;
    using Vector = typename Types::Vector;
    using Place = typename Types::Place;
    using Ray = typename Types::Ray;
    using QueryFilter = typename Types::QueryFilter;
    using Hit = typename Client::Hit;

    ~WorldsService() override {
        stop();
    }

    // Takes the engine, whose worlds of nodes hold the physics worlds and whose kernel turns the owners of the contract into lifetimes, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Removes every hook and filter and forgets the worlds once the plugin stops.
    void stop() noexcept {
        hooks.clear();
        filters.clear();
        parts.clear();
        worlds.clear();
        engine = nullptr;
    }

    // Hands the world to plugins until it ends.
    void add(const std::shared_ptr<World>& world) {
        worlds.removeIf([](const std::weak_ptr<World>& known) { return known.expired(); });
        static_cast<void>(worlds.add(world));
    }

    // Destroys the worlds that the backend of the name simulates, such as a backend that leaves.
    void destroyWorlds(std::string_view backend) {
        // clang-format off
        forEachLive([backend](HaylenHandle, World& world) {
            if (world.getBackendName() == backend) {
                world.destroy();
            }
        });
        // clang-format on
    }

    // Returns the handle of a world that the plugin made, or 0 for another one and for one that ended.
    [[nodiscard]] HaylenHandle getHandle(const World* world) const {
        HaylenHandle found = 0;
        // clang-format off
        forEachLive([&found, world](HaylenHandle handle, const World& known) {
            if (&known == world) {
                found = handle;
            }
        });
        // clang-format on
        return found;
    }

    // Returns a world that lives and that takes calls. Throws `core::ContractError` with `HAYLEN_RESULT_STALE` for a world that ended, and with `HAYLEN_RESULT_INVALID` while its backend advances the bodies, such as inside a contact filter.
    [[nodiscard]] std::shared_ptr<World> require(HaylenHandle world) const {
        const std::weak_ptr<World>* known = worlds.find(world);
        std::shared_ptr<World> found = known == nullptr ? nullptr : known->lock();
        if (found == nullptr || found->isDestroyed()) {
            throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The {} physics world {} ended, or the plugin never made it.", Types::kDimension, world));
        }

        if (found->isAdvancing()) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The {} physics world {} moves its bodies now, so it takes no call. Ask it and push its bodies from a step hook, which runs before or after they move.", Types::kDimension, world));
        }

        return found;
    }

    void listWorlds(HaylenSink sink) noexcept override {
        forEachLive([sink](HaylenHandle handle, const World& world) { Types::Convert::write(sink, typename Client::World{.world = handle, .backend = world.getBackendName()}); });
    }

    [[nodiscard]] HaylenHandle getOfTree(std::uint64_t tree) override {
        const std::shared_ptr<World> world = getWorldOfTree(tree);
        return getHandle(world.get());
    }

    [[nodiscard]] Vector getGravity(HaylenHandle world) override {
        return require(world)->getGravity();
    }

    void setGravity(HaylenHandle world, Vector gravity) override {
        const std::shared_ptr<World> found = require(world);
        WorldCalls::run([&] { found->setGravity(gravity); });
    }

    void step(HaylenHandle world, float deltaSeconds) override {
        const std::shared_ptr<World> found = require(world);
        WorldCalls::run([&] { found->step(deltaSeconds); });
    }

    [[nodiscard]] Hit raycast(HaylenHandle world, const Ray& ray, const QueryFilter& filter) override {
        const std::shared_ptr<World> found = require(world);
        return WorldCalls::run([&] { return toHit(found->raycast(Types::Convert::fromContract(ray), resolve(*found, filter))); });
    }

    [[nodiscard]] Hit raycastAny(HaylenHandle world, const Ray& ray, const QueryFilter& filter) override {
        const std::shared_ptr<World> found = require(world);
        return WorldCalls::run([&] { return toHit(found->raycastAny(Types::Convert::fromContract(ray), resolve(*found, filter))); });
    }

    void raycastAll(HaylenHandle world, const Ray& ray, const QueryFilter& filter, HaylenSink sink) override {
        const std::shared_ptr<World> found = require(world);
        collectHits(sink, [&](std::vector<typename Types::EngineHit>& list) { found->raycastAll(Types::Convert::fromContract(ray), list, resolve(*found, filter)); });
    }

    void raycastBatch(HaylenHandle world, varn_dataview* rays, const QueryFilter& filter, varn_dataview* results, varn_dataview* bodies) override {
        const std::shared_ptr<World> found = require(world);
        const std::span<const float> sources = core::ContractViews::getFloats(rays, "The list of rays");
        const std::span<float> targets = core::ContractViews::getFloats(results, "The list of the hits of rays");
        if (sources.size() % Types::RayBatch::kRayFloats != 0) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A batch of {} rays takes {} floats for each ray, and the view of {} floats holds no whole number of them.", Types::kDimension, Types::RayBatch::kRayFloats, sources.size()));
        }

        const std::size_t count = sources.size() / Types::RayBatch::kRayFloats;
        const std::span<std::uint8_t> ids = bodies == nullptr ? std::span<std::uint8_t>() : core::ContractViews::getBytes(bodies, "The list of the bodies that rays hit");
        if (bodies != nullptr && ids.size() < count * sizeof(HaylenHandle)) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The bodies of {} rays need a view of {} bytes, eight for each ray, while it holds {}.", count, count * sizeof(HaylenHandle), ids.size()));
        }

        // clang-format off
        WorldCalls::run([&] {
            batch.resize(count);
            batch.writeRays(sources);
            found->raycastBatch(batch, resolve(*found, filter));
            batch.readHits(targets);
        });
        // clang-format on
        for (std::size_t index = 0; index < count && !ids.empty(); ++index) {
            const auto& hit = batch.getHit(index);
            const HaylenHandle body = hit ? hit->body.getId() : 0;
            std::memcpy(ids.data() + index * sizeof body, &body, sizeof body);
        }
    }

    [[nodiscard]] Hit castShape(HaylenHandle world, HaylenHandle shape, const Place& start, Vector motion, const QueryFilter& filter) override {
        const std::shared_ptr<World> found = require(world);
        const std::shared_ptr<const Shape> cast = requireShape(shape);
        return WorldCalls::run([&] { return toHit(found->castShape(*cast, Types::Convert::fromContract(start), motion, resolve(*found, filter))); });
    }

    [[nodiscard]] Hit castShapeAny(HaylenHandle world, HaylenHandle shape, const Place& start, Vector motion, const QueryFilter& filter) override {
        const std::shared_ptr<World> found = require(world);
        const std::shared_ptr<const Shape> cast = requireShape(shape);
        return WorldCalls::run([&] { return toHit(found->castShapeAny(*cast, Types::Convert::fromContract(start), motion, resolve(*found, filter))); });
    }

    void castShapeAll(HaylenHandle world, HaylenHandle shape, const Place& start, Vector motion, const QueryFilter& filter, HaylenSink sink) override {
        const std::shared_ptr<World> found = require(world);
        const std::shared_ptr<const Shape> cast = requireShape(shape);
        collectHits(sink, [&](std::vector<typename Types::EngineHit>& list) { found->castShapeAll(*cast, Types::Convert::fromContract(start), motion, list, resolve(*found, filter)); });
    }

    void overlapShape(HaylenHandle world, HaylenHandle shape, const Place& transform, const QueryFilter& filter, HaylenSink bodies) override {
        const std::shared_ptr<const Shape> standing = requireShape(shape);
        query(world, filter, bodies, [&](World& asked, std::vector<Body>& found, const auto& resolved) { asked.overlapShape(*standing, Types::Convert::fromContract(transform), found, resolved); });
    }

    void queryPoint(HaylenHandle world, Vector point, const QueryFilter& filter, HaylenSink bodies) override {
        query(world, filter, bodies, [point](World& asked, std::vector<Body>& found, const auto& resolved) { asked.queryPoint(point, found, resolved); });
    }

    // The listener hears the events in a hook after the step, on the thread that steps the world, and a failure of the plugin fails the step, as a hook of the engine does.
    void listen(HaylenHandle world, HaylenCallback heard, HaylenOwner owner) override {
        core::ContractCallback callback(heard);
        if (!callback.isPresent()) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, "A listener of the steps of a physics world needs a callback.");
        }

        const std::shared_ptr<World> found = require(world);
        const core::Lifetime lifetime = core::Owners(engine->getKernel()).toLifetime(owner);
        const auto held = std::make_shared<core::HeldCallback>(lifetime, std::move(callback));
        auto told = std::make_shared<StepLog<Types>>();
        // clang-format off
        found->addStepHook(World::StepPhase::After, [held, told, world, stepped = found.get()](float) {
            told->read(*stepped);
            if (told->isEmpty()) {
                return;
            }

            // The struct of C borrows the events, which the log keeps until the next step.
            const auto events = Client::StepEvents::toC({.world = world, .events = told->getEvents()});
            held->invoke(events.header);
        }, lifetime);
        // clang-format on
    }

    // The hook runs on the thread that steps the world, and a failure of the plugin fails the step, as a hook of the engine does.
    HaylenHandle addStepHook(HaylenHandle world, typename Client::StepPhase phase, typename Types::StepHook hook, HaylenOwner owner) override {
        const auto when = core::ContractEnums::convert<typename World::StepPhase>(phase, "phase of a step hook");
        const std::shared_ptr<World> found = require(world);
        const core::Lifetime lifetime = core::Owners(engine->getKernel()).toLifetime(owner);
        return hooks.add(found->addStepHook(when, [hook, world](float deltaSeconds) { hook.run(world, deltaSeconds); }), lifetime);
    }

    void removeStepHook(HaylenHandle hook) override {
        hooks.remove(hook, std::format("The step hook {}", hook));
    }

    // The filter joins the contact listeners of the world, which ask it on the threads of the step.
    HaylenHandle addContactFilter(HaylenHandle world, typename Types::ContactFilter filter, HaylenOwner owner) override {
        const std::shared_ptr<World> found = require(world);
        const core::Lifetime lifetime = core::Owners(engine->getKernel()).toLifetime(owner);
        auto listener = std::make_shared<ContactFilterListener<Types>>(filter);
        WorldCalls::run([&] { found->addContactListener(*listener); });
        return filters.add({.world = found, .listener = std::move(listener)}, lifetime);
    }

    // The threads of a step may be inside the filter, so it stays until the bodies moved.
    void removeContactFilter(HaylenHandle filter) override {
        const Filter* leaving = filters.find(filter);
        const std::shared_ptr<World> world = leaving == nullptr ? nullptr : leaving->world.lock();
        if (world != nullptr && world->isAdvancing()) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The contact filter {} cannot leave while its world moves the bodies. Remove it from a step hook, or after the step.", filter));
        }

        filters.remove(filter, std::format("The contact filter {}", filter));
    }

    [[nodiscard]] core::SnapshotPartClient makeSnapshotPart(HaylenHandle world, HaylenOwner owner) override {
        return parts.watch(require(world), core::Owners(engine->getKernel()).toLifetime(owner));
    }

  protected:
    WorldsService() = default;
    WorldsService(const WorldsService&) = delete;
    WorldsService& operator=(const WorldsService&) = delete;

    // Returns the physics world of the world of nodes that holds the tree, which the plugin makes the first time. Throws `core::ContractError` with `HAYLEN_RESULT_NOT_FOUND` for a key of no tree of the dimension.
    [[nodiscard]] virtual std::shared_ptr<World> getWorldOfTree(std::uint64_t tree) = 0;

    // Returns a shape. Throws `core::ContractError` with `HAYLEN_RESULT_STALE` for one that was released.
    [[nodiscard]] virtual std::shared_ptr<const Shape> requireShape(HaylenHandle shape) const = 0;

    [[nodiscard]] core::Engine& getEngine() const noexcept {
        return *engine;
    }

    // Returns the filter of the engine, whose list of bodies lives until the next query.
    [[nodiscard]] typename Types::EngineFilter resolve(World& world, const QueryFilter& filter) {
        ignored.clear();
        for (const HaylenHandle body : filter.ignored) {
            ignored.push_back(Types::toBody(world, body));
        }

        return {.mask = filter.mask, .sensors = filter.sensors, .ignore = ignored};
    }

    // Runs a query that fills a list of bodies and writes them into the sink, whose plugin may ask the world again for each one, so the list stays out of the reach of the next query until then.
    template <typename Query> void query(HaylenHandle world, const QueryFilter& filter, HaylenSink sink, Query run) {
        const std::shared_ptr<World> asked = require(world);
        std::vector<Body> found = std::exchange(foundBodies, {});
        WorldCalls::run([&] { run(*asked, found, resolve(*asked, filter)); });
        for (const Body& body : found) {
            Types::Convert::write(sink, typename Types::BodyEntry{.body = body.getId()});
        }

        foundBodies = std::move(found);
    }

  private:
    // A contact filter of a plugin with the world that asks it.
    struct Filter {
        std::weak_ptr<World> world;
        std::shared_ptr<ContactFilterListener<Types>> listener;
    };

    template <typename Found> [[nodiscard]] static Hit toHit(const std::optional<Found>& found) {
        return found ? toHit(*found) : Hit{};
    }

    template <typename Found> [[nodiscard]] static Hit toHit(const Found& found) {
        return {.found = true, .body = found.body.getId(), .hasShape = found.shape.has_value(), .shape = found.shape.value_or(0), .point = found.hit.point, .normal = found.hit.normal, .distance = found.hit.distance, .fraction = found.hit.fraction};
    }

    // Runs a cast that fills a list of hits and writes them into the sink, as `query` does for bodies.
    template <typename Cast> void collectHits(HaylenSink sink, Cast run) {
        std::vector<typename Types::EngineHit> found = std::exchange(foundHits, {});
        WorldCalls::run([&] { run(found); });
        for (const auto& hit : found) {
            Types::Convert::write(sink, toHit(hit));
        }

        foundHits = std::move(found);
    }

    template <typename Visit> void forEachLive(Visit visit) const {
        // clang-format off
        worlds.forEach([&visit](HaylenHandle handle, const std::weak_ptr<World>& known) {
            const std::shared_ptr<World> world = known.lock();
            if (world != nullptr && !world->isDestroyed()) {
                visit(handle, *world);
            }
        });
        // clang-format on
    }

    static void leaveSteps(const core::Connection& hook) {
        core::Connection leaving = hook;
        leaving.disconnect();
    }

    static void leaveContacts(const Filter& filter) {
        if (const std::shared_ptr<World> world = filter.world.lock()) {
            world->removeContactListener(*filter.listener);
        }
    }

    core::Engine* engine = nullptr;
    core::SlotMap<std::weak_ptr<World>> worlds;
    core::OwnedEntries<core::Connection> hooks{&leaveSteps};
    core::OwnedEntries<Filter> filters{&leaveContacts};
    core::StateParts<World> parts{"physics world"};

    // The lists of a query, which the next one reuses, so a query of many bodies allocates nothing once they grew.
    std::vector<typename Types::EngineHit> foundHits;
    std::vector<Body> foundBodies;
    std::vector<Body> ignored;
    typename Types::RayBatch batch;
};

} // namespace haylen::physics
