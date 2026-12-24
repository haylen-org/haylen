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

namespace haylen::core {
class Engine;
}

namespace haylen::terrain3d {

class Terrain3DPlugin;

// The provider of `haylen.terrain3d.TileMaps3D`, which hands plugins the maps of the components of nodes by handles, each until it is released or its owner ends.
class TileMaps3DService final : public TileMaps3DProvider {
  public:
    explicit TileMaps3DService(const Terrain3DPlugin& terrainPlugin) noexcept : plugin(terrainPlugin) {}

    // Takes the engine once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    void stop() {
        maps.clear();
    }

    [[nodiscard]] HaylenHandle getOfComponent(std::uint64_t tree, std::uint64_t node, HaylenOwner owner) override;
    [[nodiscard]] TileMaps3DClient::Description describe(HaylenHandle map) override;
    [[nodiscard]] std::int32_t findTile(HaylenHandle map, std::string_view name) override;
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
    core::Engine* engine = nullptr;
    core::OwnedEntries<std::shared_ptr<TileMap3D>> maps{[](const std::shared_ptr<TileMap3D>&) {}};

    // The tiles of the last call, whose storage the next one reuses, so a plugin that reads or builds in every frame allocates nothing.
    std::vector<TileMap3D::Tile> held;
};

} // namespace haylen::terrain3d
