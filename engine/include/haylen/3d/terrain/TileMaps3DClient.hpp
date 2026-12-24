// The command "haylen engine contract" generates this file from `engine/contract/terrain3d.json`, and the digest of the rest of the file is `ac8826b97f23ce1673a67dd249bb48a7631c8a6d7ea94a45ba7dd5f1dda219e1`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenTerrain3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::terrain3d {

// The client of the service `haylen.terrain3d.TileMaps3D`, which calls the table of its provider. The maps of tiles of the `tileMap3d` components of nodes, such as the rooms of a dungeon or what players build out of blocks, whose cells plugins read and write. The component draws every change and collides with it from the next frame.
class TileMaps3DClient final {
  public:
    // A box of cells.
    struct Region {
        std::int32_t x{};
        std::int32_t y{};
        std::int32_t z{};
        std::uint32_t width{};
        std::uint32_t height{};
        std::uint32_t depth{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTerrain3DTileMaps3DRegion toC(const Region& value) noexcept {
            HaylenTerrain3DTileMaps3DRegion result{};
            result.header.type = HAYLEN_TERRAIN3D_TILE_MAPS3D_REGION_TYPE;
            result.header.next = value.next;
            result.x = value.x;
            result.y = value.y;
            result.z = value.z;
            result.width = value.width;
            result.height = value.height;
            result.depth = value.depth;
            return result;
        }
        [[nodiscard]] static Region fromC(const HaylenTerrain3DTileMaps3DRegion& value) noexcept {
            Region result;
            result.x = value.x;
            result.y = value.y;
            result.z = value.z;
            result.width = value.width;
            result.height = value.height;
            result.depth = value.depth;
            result.next = value.header.next;
            return result;
        }
    };

    // The tiles of a region, the cells along x next to each other, then the rows along y and then the layers along z.
    struct Cells {
        varn_dataview* tiles = nullptr;
        varn_dataview* orientations = nullptr;
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTerrain3DTileMaps3DCells toC(const Cells& value) noexcept {
            HaylenTerrain3DTileMaps3DCells result{};
            result.header.type = HAYLEN_TERRAIN3D_TILE_MAPS3D_CELLS_TYPE;
            result.header.next = value.next;
            result.tiles = value.tiles;
            result.orientations = value.orientations;
            return result;
        }
        [[nodiscard]] static Cells fromC(const HaylenTerrain3DTileMaps3DCells& value) noexcept {
            Cells result;
            result.tiles = value.tiles;
            result.orientations = value.orientations;
            result.next = value.header.next;
            return result;
        }
    };

    // What a map is now.
    struct Description {
        haylen::math::Vec3 cellSize{};
        std::uint32_t tileCount{};
        TileMaps3DClient::Region extent{};
        std::uint64_t revision{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTerrain3DTileMaps3DDescription toC(const Description& value) noexcept {
            HaylenTerrain3DTileMaps3DDescription result{};
            result.header.type = HAYLEN_TERRAIN3D_TILE_MAPS3D_DESCRIPTION_TYPE;
            result.header.next = value.next;
            result.cellSize = haylen::core::ContractValues::toC(value.cellSize);
            result.tileCount = value.tileCount;
            result.extent = TileMaps3DClient::Region::toC(value.extent);
            result.revision = value.revision;
            return result;
        }
        [[nodiscard]] static Description fromC(const HaylenTerrain3DTileMaps3DDescription& value) noexcept {
            Description result;
            result.cellSize = haylen::core::ContractValues::fromC(value.cellSize);
            result.tileCount = value.tileCount;
            result.extent = TileMaps3DClient::Region::fromC(value.extent);
            result.revision = value.revision;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.terrain3d.TileMaps3D";

    TileMaps3DClient() = default;
    explicit TileMaps3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenTerrain3DTileMaps3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle getOfComponent(std::uint64_t tree, std::uint64_t node, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getOfComponent(self, tree, node, owner, &result, failure.getError());
        failure.check(code, kName, "getOfComponent");
        return result;
    }

    [[nodiscard]] TileMaps3DClient::Description describe(HaylenHandle map) const {
        HaylenTerrain3DTileMaps3DDescription result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->describe(self, map, &result, failure.getError());
        failure.check(code, kName, "describe");
        return TileMaps3DClient::Description::fromC(result);
    }

    [[nodiscard]] std::int32_t findTile(HaylenHandle map, std::string_view name) const {
        int32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->findTile(self, map, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "findTile");
        return result;
    }

    void readCells(HaylenHandle map, const TileMaps3DClient::Region& region, const TileMaps3DClient::Cells& cells) const {
        const HaylenTerrain3DTileMaps3DRegion regionValue = TileMaps3DClient::Region::toC(region);
        const HaylenTerrain3DTileMaps3DCells cellsValue = TileMaps3DClient::Cells::toC(cells);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->readCells(self, map, &regionValue, &cellsValue, failure.getError());
        failure.check(code, kName, "readCells");
    }

    void writeCells(HaylenHandle map, const TileMaps3DClient::Region& region, const TileMaps3DClient::Cells& cells) const {
        const HaylenTerrain3DTileMaps3DRegion regionValue = TileMaps3DClient::Region::toC(region);
        const HaylenTerrain3DTileMaps3DCells cellsValue = TileMaps3DClient::Cells::toC(cells);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->writeCells(self, map, &regionValue, &cellsValue, failure.getError());
        failure.check(code, kName, "writeCells");
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle map) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, map, &result, failure.getError());
        failure.check(code, kName, "getInstance");
        return result;
    }

    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fromInstance(self, instance, owner, &result, failure.getError());
        failure.check(code, kName, "fromInstance");
        return result;
    }

    void release(HaylenHandle map) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, map, failure.getError());
        failure.check(code, kName, "release");
    }

  private:
    const HaylenTerrain3DTileMaps3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::terrain3d
