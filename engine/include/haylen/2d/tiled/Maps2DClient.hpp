// The command "haylen engine contract" generates this file from `engine/contract/tiled.json`, and the digest of the rest of the file is `ad306f761027329ad9b92252af5c79cb414d2c5f977c4228859149273434aeec`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenTiled.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::tiled {

// The client of the service `haylen.tiled.Maps2D`, which calls the table of its provider. The maps that plugins hold, each one an asset of the type `tiled` that the cache shares with every other load of its file and that stays loaded until it is released or its owner ends.
class Maps2DClient final {
  public:
    // The size of a map.
    struct Info {
        static constexpr std::uint64_t kType = HAYLEN_TILED_MAPS2D_INFO_TYPE;
        static constexpr std::string_view kTypeName = "haylen.tiled.Maps2D.Info";

        std::int32_t columns{};
        std::int32_t rows{};
        haylen::math::Vec2 tileSize{};
        bool infinite{};
        std::uint64_t revision{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTiledMaps2DInfo toC(const Info& value) noexcept {
            HaylenTiledMaps2DInfo result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.columns = value.columns;
            result.rows = value.rows;
            result.tileSize = haylen::core::ContractValues::toC(value.tileSize);
            result.infinite = value.infinite;
            result.revision = value.revision;
            return result;
        }
        [[nodiscard]] static Info fromC(const HaylenTiledMaps2DInfo& value) noexcept {
            Info result;
            result.columns = value.columns;
            result.rows = value.rows;
            result.tileSize = haylen::core::ContractValues::fromC(value.tileSize);
            result.infinite = value.infinite;
            result.revision = value.revision;
            result.next = value.header.next;
            return result;
        }
    };

    // A cell of the grid of a map.
    struct Cell {
        static constexpr std::uint64_t kType = HAYLEN_TILED_MAPS2D_CELL_TYPE;
        static constexpr std::string_view kTypeName = "haylen.tiled.Maps2D.Cell";

        std::int32_t column{};
        std::int32_t row{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTiledMaps2DCell toC(const Cell& value) noexcept {
            HaylenTiledMaps2DCell result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.column = value.column;
            result.row = value.row;
            return result;
        }
        [[nodiscard]] static Cell fromC(const HaylenTiledMaps2DCell& value) noexcept {
            Cell result;
            result.column = value.column;
            result.row = value.row;
            result.next = value.header.next;
            return result;
        }
    };

    // An object of an object layer, with its template merged in.
    struct Object {
        static constexpr std::uint64_t kType = HAYLEN_TILED_MAPS2D_OBJECT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.tiled.Maps2D.Object";

        std::uint32_t id{};
        std::string_view name{};
        std::string_view type{};
        haylen::math::Vec2 position{};
        haylen::math::Vec2 size{};
        float rotation{};
        std::uint32_t gid{};
        bool visible{};
        haylen::core::Variant properties{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTiledMaps2DObject toC(const Object& value) {
            HaylenTiledMaps2DObject result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.id = value.id;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.type = haylen::core::ContractValues::toC(value.type);
            result.position = haylen::core::ContractValues::toC(value.position);
            result.size = haylen::core::ContractValues::toC(value.size);
            result.rotation = value.rotation;
            result.gid = value.gid;
            result.visible = value.visible;
            result.properties = haylen::core::ContractValues::toC(value.properties);
            return result;
        }
        [[nodiscard]] static Object fromC(const HaylenTiledMaps2DObject& value) {
            Object result;
            result.id = value.id;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.type = haylen::core::ContractValues::fromC(value.type);
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.size = haylen::core::ContractValues::fromC(value.size);
            result.rotation = value.rotation;
            result.gid = value.gid;
            result.visible = value.visible;
            result.properties = haylen::core::ContractValues::fromC(value.properties);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.tiled.Maps2D";

    Maps2DClient() = default;
    explicit Maps2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenTiledMaps2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle load(std::string_view path, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->load(self, haylen::core::ContractValues::toC(path), owner, &result, failure.getError());
        failure.check(code, kName, "load");
        return result;
    }

    void release(HaylenHandle map) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, map, failure.getError());
        failure.check(code, kName, "release");
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle map) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, map, &result, failure.getError());
        failure.check(code, kName, "getInstance");
        return result;
    }

    [[nodiscard]] Maps2DClient::Info getInfo(HaylenHandle map) const {
        HaylenTiledMaps2DInfo result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInfo(self, map, &result, failure.getError());
        failure.check(code, kName, "getInfo");
        return Maps2DClient::Info::fromC(result);
    }

    [[nodiscard]] std::uint32_t getTile(HaylenHandle map, std::string_view layer, std::int32_t column, std::int32_t row) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getTile(self, map, haylen::core::ContractValues::toC(layer), column, row, &result, failure.getError());
        failure.check(code, kName, "getTile");
        return result;
    }

    void setTile(HaylenHandle map, std::string_view layer, std::int32_t column, std::int32_t row, std::uint32_t gid) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setTile(self, map, haylen::core::ContractValues::toC(layer), column, row, gid, failure.getError());
        failure.check(code, kName, "setTile");
    }

    void getObjects(HaylenHandle map, std::string_view layer, HaylenSink objects) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getObjects(self, map, haylen::core::ContractValues::toC(layer), objects, failure.getError());
        failure.check(code, kName, "getObjects");
    }

    [[nodiscard]] haylen::core::Variant getProperty(HaylenHandle map, std::string_view name) const {
        HaylenVariant result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getProperty(self, map, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "getProperty");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] haylen::math::Vec2 cellToWorld(HaylenHandle map, std::int32_t column, std::int32_t row) const {
        HaylenVec2 result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->cellToWorld(self, map, column, row, &result, failure.getError());
        failure.check(code, kName, "cellToWorld");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] Maps2DClient::Cell worldToCell(HaylenHandle map, haylen::math::Vec2 position) const {
        HaylenTiledMaps2DCell result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->worldToCell(self, map, haylen::core::ContractValues::toC(position), &result, failure.getError());
        failure.check(code, kName, "worldToCell");
        return Maps2DClient::Cell::fromC(result);
    }

  private:
    const HaylenTiledMaps2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::tiled
