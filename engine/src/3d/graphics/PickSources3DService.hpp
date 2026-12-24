#pragma once

#include <string_view>

#include "core/OwnedEntries.hpp"
#include "haylen/3d/graphics/PickSource3DClient.hpp"
#include "haylen/3d/graphics/PickSources3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics3d {

class Renderer3D;
class RenderWorlds3DService;

// The provider of `haylen.graphics3d.PickSources3D`, which adds the sources of picks of plugins to the 3D renderer under their names until they are removed or their owners end.
class PickSources3DService final : public PickSources3DProvider {
  public:
    PickSources3DService(Renderer3D& target, const RenderWorlds3DService& shown) noexcept : renderer(target), worlds(shown) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Lets go of every source once the plugin stops, before its renderer stops.
    void stop() {
        sources.clear();
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, PickSource3DClient source, HaylenOwner owner) override;
    void remove(HaylenHandle source) override;

  private:
    static void leave(const core::Connection& entry);

    Renderer3D& renderer;
    const RenderWorlds3DService& worlds;
    core::Engine* engine = nullptr;
    core::OwnedEntries<core::Connection> sources{&PickSources3DService::leave};
};

} // namespace haylen::graphics3d
