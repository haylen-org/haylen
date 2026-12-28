// The command "haylen engine contract" generates this file from `engine/contract/terrain3d.json`, and the digest of the rest of the file is `aa007a17c7e3f02b1ebb1df0c78324dd83927cdaa2f2b43d16437d2c69e79d11`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenTerrain3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::terrain3d {

// The client of the service `haylen.terrain3d.TileMaps3D`, which calls the table of its provider. The maps of tiles of plugins, such as the rooms of a dungeon or what players build out of blocks, each kept until it is released or its owner ends. The `tileMap3d` component of a node draws a map and collides with it, and shows every change of its cells from the next frame. An asset type with the value `TileMap3D` hands one out as the asset `tileMap3d` of a file of its own format.
class TileMaps3DClient final {
  public:
    // How `create` makes a map.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_TERRAIN3D_TILE_MAPS3D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.terrain3d.TileMaps3D.Options";

        HaylenHandle tileset{};
        haylen::math::Vec3 cellSize{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTerrain3DTileMaps3DOptions toC(const Options& value) noexcept {
            HaylenTerrain3DTileMaps3DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.tileset = value.tileset;
            result.cellSize = haylen::core::ContractValues::toC(value.cellSize);
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenTerrain3DTileMaps3DOptions& value) noexcept {
            Options result;
            result.tileset = value.tileset;
            result.cellSize = haylen::core::ContractValues::fromC(value.cellSize);
            result.next = value.header.next;
            return result;
        }
    };

    // A box of cells.
    struct Region {
        static constexpr std::uint64_t kType = HAYLEN_TERRAIN3D_TILE_MAPS3D_REGION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.terrain3d.TileMaps3D.Region";

        std::int32_t x{};
        std::int32_t y{};
        std::int32_t z{};
        std::uint32_t width{};
        std::uint32_t height{};
        std::uint32_t depth{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTerrain3DTileMaps3DRegion toC(const Region& value) noexcept {
            HaylenTerrain3DTileMaps3DRegion result{};
            result.header.type = kType;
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
        static constexpr std::uint64_t kType = HAYLEN_TERRAIN3D_TILE_MAPS3D_CELLS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.terrain3d.TileMaps3D.Cells";

        varn_dataview* tiles = nullptr;
        varn_dataview* orientations = nullptr;
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTerrain3DTileMaps3DCells toC(const Cells& value) noexcept {
            HaylenTerrain3DTileMaps3DCells result{};
            result.header.type = kType;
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
        static constexpr std::uint64_t kType = HAYLEN_TERRAIN3D_TILE_MAPS3D_DESCRIPTION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.terrain3d.TileMaps3D.Description";

        haylen::math::Vec3 cellSize{};
        TileMaps3DClient::Region extent{};
        std::uint64_t revision{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTerrain3DTileMaps3DDescription toC(const Description& value) noexcept {
            HaylenTerrain3DTileMaps3DDescription result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.cellSize = haylen::core::ContractValues::toC(value.cellSize);
            result.extent = TileMaps3DClient::Region::toC(value.extent);
            result.revision = value.revision;
            return result;
        }
        [[nodiscard]] static Description fromC(const HaylenTerrain3DTileMaps3DDescription& value) noexcept {
            Description result;
            result.cellSize = haylen::core::ContractValues::fromC(value.cellSize);
            result.extent = TileMaps3DClient::Region::fromC(value.extent);
            result.revision = value.revision;
            result.next = value.header.next;
            return result;
        }
    };

    // The first cell with a tile that a ray enters, whatever the shape of the tile.
    struct Hit {
        static constexpr std::uint64_t kType = HAYLEN_TERRAIN3D_TILE_MAPS3D_HIT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.terrain3d.TileMaps3D.Hit";

        bool hit{};
        std::int32_t x{};
        std::int32_t y{};
        std::int32_t z{};
        std::int32_t neighborX{};
        std::int32_t neighborY{};
        std::int32_t neighborZ{};
        haylen::math::Vec3 point{};
        haylen::math::Vec3 normal{};
        float distance{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTerrain3DTileMaps3DHit toC(const Hit& value) noexcept {
            HaylenTerrain3DTileMaps3DHit result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.hit = value.hit;
            result.x = value.x;
            result.y = value.y;
            result.z = value.z;
            result.neighborX = value.neighborX;
            result.neighborY = value.neighborY;
            result.neighborZ = value.neighborZ;
            result.point = haylen::core::ContractValues::toC(value.point);
            result.normal = haylen::core::ContractValues::toC(value.normal);
            result.distance = value.distance;
            return result;
        }
        [[nodiscard]] static Hit fromC(const HaylenTerrain3DTileMaps3DHit& value) noexcept {
            Hit result;
            result.hit = value.hit;
            result.x = value.x;
            result.y = value.y;
            result.z = value.z;
            result.neighborX = value.neighborX;
            result.neighborY = value.neighborY;
            result.neighborZ = value.neighborZ;
            result.point = haylen::core::ContractValues::fromC(value.point);
            result.normal = haylen::core::ContractValues::fromC(value.normal);
            result.distance = value.distance;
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

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const TileMaps3DClient::Options& options) const {
        const HaylenTerrain3DTileMaps3DOptions optionsValue = TileMaps3DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void setOfComponent(HaylenHandle map, std::uint64_t tree, std::uint64_t node) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setOfComponent(self, map, tree, node, failure.getError());
        failure.check(code, kName, "setOfComponent");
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

    [[nodiscard]] HaylenHandle getTileset(HaylenHandle map, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getTileset(self, map, owner, &result, failure.getError());
        failure.check(code, kName, "getTileset");
        return result;
    }

    [[nodiscard]] TileMaps3DClient::Hit raycast(HaylenHandle map, haylen::math::Vec3 origin, haylen::math::Vec3 direction, float maxDistance) const {
        HaylenTerrain3DTileMaps3DHit result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->raycast(self, map, haylen::core::ContractValues::toC(origin), haylen::core::ContractValues::toC(direction), maxDistance, &result, failure.getError());
        failure.check(code, kName, "raycast");
        return TileMaps3DClient::Hit::fromC(result);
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
