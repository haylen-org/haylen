#pragma once

#include <string_view>

#include "core/PluginEntries.hpp"
#include "haylen/3d/terrain/TileSource3DClient.hpp"
#include "haylen/3d/terrain/TileSources3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::terrain3d {

class TileSources3D;

// The provider of `haylen.terrain3d.TileSources3D`, which adds the sources of plugins to the sources of the app. A source that leaves takes no further call, and its removal returns once the calls of the workers inside it ended.
class TileSources3DService final : public TileSources3DProvider {
  public:
    explicit TileSources3DService(TileSources3D& known) noexcept : sources(known) {}

    // Takes the owners of the kernel once the engine starts the plugin.
    void start(core::LifetimesService& owners) noexcept {
        lifetimes = &owners;
    }

    // Removes the sources of plugins once the plugin stops.
    void stop() {
        entries.clear();
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, TileSource3DClient source, HaylenOwner owner) override;
    void remove(HaylenHandle source) override;

  private:
    TileSources3D& sources;
    core::LifetimesService* lifetimes = nullptr;
    core::PluginEntries entries;
};

} // namespace haylen::terrain3d
