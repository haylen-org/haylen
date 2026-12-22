#pragma once

#include <cstdint>
#include <memory>
#include <string_view>

#include "haylen/3d/physics/StepHook3DClient.hpp"
#include "haylen/3d/physics/Worlds3DClient.hpp"
#include "haylen/3d/physics/Worlds3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/SlotMap.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::physics3d {

class World;

// The provider of `haylen.physics3d.Worlds3D`, which hands plugins the worlds that the plugin `haylen.physics3d` makes as handles and adds their step hooks to them. A hook leaves when it is removed, when its owner ends or when the service stops, and a world that ends runs no hook.
class Worlds3DService final : public Worlds3DProvider {
  public:
    Worlds3DService();
    ~Worlds3DService() override;

    Worlds3DService(const Worlds3DService&) = delete;
    Worlds3DService& operator=(const Worlds3DService&) = delete;

    // Takes the owners of the kernel, which turn the owners of hooks into their lifetimes, once the engine starts the plugin.
    void start(core::LifetimesService& owners) noexcept {
        lifetimes = &owners;
    }

    // Removes every hook and forgets the worlds once the plugin stops.
    void stop() noexcept;

    // Hands the world to plugins until it ends.
    void add(const std::shared_ptr<World>& world);

    // Destroys the worlds that the backend of the name simulates, such as a backend that leaves.
    void destroyWorlds(std::string_view backend);

    void listWorlds(HaylenSink sink) noexcept override;
    [[nodiscard]] HaylenHandle addStepHook(HaylenHandle world, Worlds3DClient::StepPhase phase, StepHook3DClient hook, HaylenOwner owner) override;
    void removeStepHook(HaylenHandle hook) override;

  private:
    struct Hook {
        std::weak_ptr<World> world;
        std::uint64_t id = 0;
        core::Connection ending;
    };

    // Returns a world that lives. Throws `core::ContractError` with `HAYLEN_RESULT_STALE` for a world that ended.
    [[nodiscard]] std::shared_ptr<World> require(HaylenHandle world) const;

    void dropHook(HaylenHandle hook) noexcept;
    static void endHook(Hook& hook) noexcept;

    core::LifetimesService* lifetimes = nullptr;
    core::SlotMap<std::weak_ptr<World>> worlds;
    core::SlotMap<Hook> hooks;
};

} // namespace haylen::physics3d
