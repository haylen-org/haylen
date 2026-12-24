#pragma once

#include <memory>
#include <string_view>
#include <unordered_map>

#include "haylen/2d/physics/StepHook2DClient.hpp"
#include "haylen/2d/physics/WorldHelper2DClient.hpp"
#include "haylen/2d/physics/Worlds2DClient.hpp"
#include "haylen/2d/physics/Worlds2DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/ContractRegistry.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/SlotMap.hpp"

namespace haylen::physics2d {

class ContractWorldHelper2D;
class World2D;

// The provider of `haylen.physics2d.Worlds2D`, which hands plugins the worlds that the plugin `haylen.physics2d` makes as handles and adds their step hooks and helpers to them. A hook or a helper leaves when it is removed, when its owner ends or when the service stops, and a world that ends runs no hook and reads no helper.
class Worlds2DService final : public Worlds2DProvider {
  public:
    Worlds2DService();
    ~Worlds2DService() override;

    Worlds2DService(const Worlds2DService&) = delete;
    Worlds2DService& operator=(const Worlds2DService&) = delete;

    // Takes the owners that the hooks and the helpers are added under, once the engine starts the plugin.
    void start(core::LifetimesClient lifetimes);

    // Removes every hook and helper and forgets the worlds once the plugin stops.
    void stop() noexcept;

    // Hands the world to plugins until it ends.
    void add(const std::shared_ptr<World2D>& world);

    // Destroys the worlds that the backend of the name simulates, such as a backend that leaves.
    void destroyWorlds(std::string_view backend);

    void listWorlds(HaylenSink worlds) noexcept override;
    [[nodiscard]] HaylenHandle addStepHook(HaylenHandle world, Worlds2DClient::StepPhase phase, StepHook2DClient hook, HaylenOwner owner) override;
    void removeStepHook(HaylenHandle hook) override;
    [[nodiscard]] HaylenHandle addHelper(HaylenHandle world, WorldHelper2DClient helper, HaylenOwner owner) override;
    void removeHelper(HaylenHandle helper) override;

  private:
    struct Helper {
        std::weak_ptr<World2D> world;
        std::unique_ptr<ContractWorldHelper2D> helper;
    };

    // Returns a world that lives. Throws `core::ContractError` with `HAYLEN_RESULT_STALE` for a world that ended.
    [[nodiscard]] std::shared_ptr<World2D> require(HaylenHandle world) const;

    void dropHook(HaylenHandle hook) noexcept;
    void dropHelper(HaylenHandle helper) noexcept;

    core::SlotMap<std::weak_ptr<World2D>> worlds;
    std::unique_ptr<core::ContractRegistry<StepHook2DClient>> hookEntries;
    std::unique_ptr<core::ContractRegistry<WorldHelper2DClient>> helperEntries;
    std::unordered_map<HaylenHandle, core::Connection> hooks;
    std::unordered_map<HaylenHandle, Helper> helpers;
};

} // namespace haylen::physics2d
