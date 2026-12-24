#pragma once

#include <memory>

#include "haylen/3d/terrain/TileSource3D.hpp"
#include "haylen/3d/terrain/TileSource3DClient.hpp"
#include "haylen/core/PluginCalls.hpp"

namespace haylen::terrain3d {

// A source of tiles that a plugin adds through `haylen.terrain3d.TileSources3D`, which writes into the memory of the samples that the tile then takes.
class ContractTileSource3D final : public TileSource3D {
  public:
    explicit ContractTileSource3D(TileSource3DClient source) : client(source) {}

    void fill(TerrainTiles3D::Key key, Terrain3D& tile) override;

    // The calls of the workers inside the plugin, which its registry closes as the entry leaves.
    [[nodiscard]] const std::shared_ptr<core::PluginCalls>& getCalls() const noexcept {
        return calls;
    }

  private:
    TileSource3DClient client;
    std::shared_ptr<core::PluginCalls> calls = std::make_shared<core::PluginCalls>("The source of terrain tiles of a plugin");
};

} // namespace haylen::terrain3d
