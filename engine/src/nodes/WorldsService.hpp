#pragma once

#include <cstdint>
#include <memory>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/OwnedEntries.hpp"
#include "haylen/nodes/World.hpp"
#include "haylen/nodes/WorldsClient.hpp"
#include "haylen/nodes/WorldsProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::nodes {

class NodesPlugin;

// The provider of `haylen.nodes.Worlds`, which keeps the worlds of plugins by their handles until they are released or their owners end: the ones that it made, which end with their handles, and the ones that a script or another plugin shares.
class WorldsService final : public WorldsProvider {
  public:
    explicit WorldsService(NodesPlugin& owner) noexcept : plugin(owner) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, and registers the type of the worlds, once the plugin starts.
    void start(core::Engine& owner);

    // Lets go of every world once the plugin stops.
    void stop() {
        entries.clear();
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const WorldsClient::Options& options) override;
    void release(HaylenHandle world) override;
    [[nodiscard]] std::uint64_t getTree(HaylenHandle world, std::uint32_t dimension) override;
    void pause(HaylenHandle world) override;
    void resume(HaylenHandle world) override;
    [[nodiscard]] bool isPaused(HaylenHandle world) override;
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle world) override;
    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override;

  private:
    // A world with whether it ends with its handle.
    struct Entry {
        std::shared_ptr<World> world;
        bool made = false;
    };

    // Returns the world of the handle. Throws `core::ContractError` with `HAYLEN_RESULT_STALE` for one that was released and for a world that is destroyed, such as the world of a scene that unloaded.
    [[nodiscard]] World& require(HaylenHandle world) const;

    // Pauses or resumes a world that the service made. Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for a shared one, which its owner pauses.
    void setPaused(HaylenHandle world, bool value);

    // Ends a world that the service made. The end of an owner cannot fail, so what a listener of its nodes throws becomes an error of the engine.
    void leave(const Entry& entry) const;

    NodesPlugin& plugin;
    core::Engine* engine = nullptr;
    std::uint32_t type = 0;
    core::OwnedEntries<Entry> entries{[this](const Entry& entry) { leave(entry); }};
};

} // namespace haylen::nodes
