#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "core/OwnedEntries.hpp"
#include "haylen/3d/terrain/TileMap3D.hpp"
#include "haylen/3d/terrain/TileMaps3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::terrain3d {

class Terrain3DPlugin;
class Tilesets3DService;

// The provider of `haylen.terrain3d.TileMaps3D`, which keeps the maps of plugins by their handles until they are released or their owners end and gives them to the components of nodes.
class TileMaps3DService final : public TileMaps3DProvider {
  public:
    TileMaps3DService(const Terrain3DPlugin& terrainPlugin, Tilesets3DService& knownTilesets) noexcept : plugin(terrainPlugin), tilesets(knownTilesets) {}

    // Takes the engine once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    void stop() {
        maps.clear();
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const TileMaps3DClient::Options& options) override;
    void setOfComponent(HaylenHandle map, std::uint64_t tree, std::uint64_t node) override;
    [[nodiscard]] HaylenHandle getOfComponent(std::uint64_t tree, std::uint64_t node, HaylenOwner owner) override;
    [[nodiscard]] TileMaps3DClient::Description describe(HaylenHandle map) override;
    [[nodiscard]] HaylenHandle getTileset(HaylenHandle map, HaylenOwner owner) override;
    [[nodiscard]] TileMaps3DClient::Hit raycast(HaylenHandle map, math::Vec3 origin, math::Vec3 direction, float maxDistance) override;
    void readCells(HaylenHandle map, const TileMaps3DClient::Region& region, const TileMaps3DClient::Cells& cells) override;
    void writeCells(HaylenHandle map, const TileMaps3DClient::Region& region, const TileMaps3DClient::Cells& cells) override;
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle map) override;
    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override;
    void release(HaylenHandle map) override;

  private:
    // The memory of the views of a call, an empty list for orientations that it leaves out.
    struct Views {
        std::span<std::int32_t> tiles{};
        std::span<std::uint8_t> orientations{};
    };

    [[nodiscard]] HaylenHandle add(std::shared_ptr<TileMap3D> map, HaylenOwner owner);
    [[nodiscard]] const std::shared_ptr<TileMap3D>& find(HaylenHandle map) const;

    // The region with the numbers that a map takes, whose bounds the map checks.
    [[nodiscard]] static TileMap3D::Region toRegion(const TileMaps3DClient::Region& region) noexcept;

    // Reads the views of the tiles of a region, whose cells a read counts. Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for a view of another size than its kind takes.
    [[nodiscard]] static Views readViews(const TileMaps3DClient::Cells& cells, std::optional<std::size_t> count);
    static void checkSize(std::size_t given, std::size_t expected, std::string_view what);

    const Terrain3DPlugin& plugin;
    Tilesets3DService& tilesets;
    core::Engine* engine = nullptr;
    core::OwnedEntries<std::shared_ptr<TileMap3D>> maps{[](const std::shared_ptr<TileMap3D>&) {}};

    // The tiles of the last call, whose storage the next one reuses, so a plugin that reads or builds in every frame allocates nothing.
    std::vector<TileMap3D::Tile> held;
};

} // namespace haylen::terrain3d
