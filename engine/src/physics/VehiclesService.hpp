#pragma once

#include <algorithm>
#include <format>
#include <memory>
#include <utility>
#include <variant>
#include <vector>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "physics/HelperVariants.hpp"
#include "physics/OwnedHelpers.hpp"
#include "physics/WorldCalls.hpp"
#include "physics/WorldsService.hpp"

namespace haylen::physics {

// What the providers of the vehicles of both dimensions do alike: they keep the vehicles of plugins under their owners, list and find those of a world, whoever made them, by the bodies of their chassis, and hand them to scripts as objects. The types of the dimension are those of `WorldsService`, with its vehicles as a variant of pointers to their classes in the order of the kinds of the contract. The provider of the dimension reads the options of its vehicles and drives them.
template <typename Types> class VehiclesService : public Types::VehiclesProvider {
  public:
    using Client = typename Types::VehiclesClient;
    using World = typename Types::World;
    using Vehicle = typename Types::Vehicle;

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Destroys the vehicles of plugins once the plugin stops.
    void stop() {
        owned.clear();
        engine = nullptr;
    }

    void remove(HaylenHandle world, HaylenHandle vehicle) override {
        std::visit([](auto* removed) { removed->destroy(); }, require(world, vehicle));
    }

    void listVehicles(HaylenHandle world, HaylenSink vehicles) override {
        const std::shared_ptr<World> holder = worlds.require(world);
        std::vector<Vehicle> every;
        collect(*holder, every);
        for (const Vehicle& each : every) {
            if (isWhole(each)) {
                Types::Convert::write(vehicles, typename Client::VehicleEntry{.vehicle = getChassis(each), .kind = toKind(each)});
            }
        }
    }

    [[nodiscard]] typename Client::Kind getKind(HaylenHandle world, HaylenHandle vehicle) override {
        return toKind(require(world, vehicle));
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle world, HaylenHandle vehicle) override {
        return HelperVariants::toInstance(engine->getTypes(), require(world, vehicle));
    }

    [[nodiscard]] typename Client::VehicleOfWorld fromInstance(HaylenInstance instance) override {
        const std::optional<Vehicle> given = HelperVariants::fromInstance<Vehicle>(engine->getTypes(), instance);
        if (!given) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The object is no vehicle of {} physics.", Types::kDimension));
        }

        if (!isWhole(*given)) {
            throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The {} vehicle was destroyed.", Types::kDimension));
        }

        const HaylenHandle world = worlds.getHandle(std::visit([](const auto* asked) { return &asked->getWorld(); }, *given));
        if (world == 0) {
            throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The world of the {} vehicle is none of the physics plugin.", Types::kDimension));
        }

        return {.world = world, .vehicle = getChassis(*given)};
    }

  protected:
    explicit VehiclesService(WorldsService<Types>& made) noexcept : worlds(made) {}
    VehiclesService(const VehiclesService&) = delete;
    VehiclesService& operator=(const VehiclesService&) = delete;

    // Adds the vehicles that the world holds to the list, those of each kind in the order they were made.
    virtual void collect(const World& world, std::vector<Vehicle>& vehicles) const = 0;

    // Makes a vehicle of the kind in the world, keeps it under the owner and returns the body of its chassis.
    template <typename Kind> [[nodiscard]] HaylenHandle make(HaylenHandle world, HaylenOwner owner, typename Kind::Options options) {
        const std::shared_ptr<World> holder = worlds.require(world);
        const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
        const auto made = WorldCalls::run([&] { return std::make_shared<Kind>(*holder, std::move(options)); });
        const HaylenHandle chassis = made->getBody().getId();
        owned.keep(made, lifetime);
        return chassis;
    }

    // Returns a vehicle that lives. Throws as `WorldsService::require` does, and `core::ContractError` with `HAYLEN_RESULT_STALE` for a vehicle that is gone.
    [[nodiscard]] Vehicle require(HaylenHandle world, HaylenHandle vehicle) const {
        known.clear();
        collect(*worlds.require(world), known);
        const auto found = std::ranges::find_if(known, [vehicle](const Vehicle& each) { return isWhole(each) && getChassis(each) == vehicle; });
        if (found == known.end()) {
            throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The {} physics world {} holds no vehicle with the chassis {}. It was removed, its chassis is gone, or it belongs to another world.", Types::kDimension, world, vehicle));
        }

        return *found;
    }

    // Runs a call on the vehicle of either kind.
    template <typename Call> auto visit(HaylenHandle world, HaylenHandle vehicle, Call call) const {
        const Vehicle found = require(world, vehicle);
        return WorldCalls::run([&] { return std::visit(call, found); });
    }

    [[nodiscard]] core::Engine& getEngine() const noexcept {
        return *engine;
    }

    [[nodiscard]] WorldsService<Types>& getWorlds() const noexcept {
        return worlds;
    }

    [[nodiscard]] static HaylenHandle getChassis(const Vehicle& vehicle) {
        return std::visit([](const auto* asked) { return asked->getBody().getId(); }, vehicle);
    }

  private:
    // Whether the vehicle and its chassis live, which a call on the body may destroy alone.
    [[nodiscard]] static bool isWhole(const Vehicle& vehicle) {
        return std::visit([](const auto* asked) { return asked->isValid() && asked->getBody().isValid(); }, vehicle);
    }

    [[nodiscard]] static typename Client::Kind toKind(const Vehicle& vehicle) noexcept {
        return static_cast<typename Client::Kind>(vehicle.index());
    }

    WorldsService<Types>& worlds;
    core::Engine* engine = nullptr;
    OwnedHelpers owned;

    // The vehicles of the world of the last call, whose room the next call takes, so driving a vehicle in every step allocates nothing.
    mutable std::vector<Vehicle> known;
};

} // namespace haylen::physics
