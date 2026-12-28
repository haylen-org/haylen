// The command "haylen engine contract" generates this file from `engine/contract/terrain3d.json`, and the digest of the rest of the file is `1e942671b39ad8669290dba610cf09f2cf998aa0725620123b5000f288a9afc0`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenTerrain3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Mat4.hpp"

namespace haylen::terrain3d {

// The client of the service `haylen.terrain3d.Tilesets3D`, which calls the table of its provider. The tilesets of plugins, the libraries of tiles that tile maps lay out: each tile a mesh with its materials, how it collides and what walkers make of it. A tile keeps its number, which counts from 0, so it changes in place and none leaves, and every map of the tileset shows a change in its next frame. An asset type with the value `Tileset3D` hands one out as the asset `tileset3d` of a file of its own format.
class Tilesets3DClient final {
  public:
    // What a tile collides with.
    enum class Collider : std::uint32_t {
        None,
        Box,
        Hull,
        Mesh,
    };

    // A tile. Its space has the middle of the floor of its cell as the origin and y up. The tileset keeps the meshes and the materials after their handles are released.
    struct Tile {
        static constexpr std::uint64_t kType = HAYLEN_TERRAIN3D_TILESETS3D_TILE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.terrain3d.Tilesets3D.Tile";

        std::string_view name{};
        HaylenHandle mesh{};
        std::span<const HaylenHandle> materials{};
        haylen::math::Mat4 transform{};
        bool castsShadows{};
        Tilesets3DClient::Collider collider{};
        HaylenHandle colliderMesh{};
        float friction{};
        float restitution{};
        bool navigable{};
        HaylenHandle navigationMesh{};
        std::string_view area{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTerrain3DTilesets3DTile toC(const Tile& value) noexcept {
            HaylenTerrain3DTilesets3DTile result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.mesh = value.mesh;
            result.materials = value.materials.data();
            result.materialsCount = value.materials.size();
            result.transform = haylen::core::ContractValues::toC(value.transform);
            result.castsShadows = value.castsShadows;
            result.collider = static_cast<std::uint32_t>(value.collider);
            result.colliderMesh = value.colliderMesh;
            result.friction = value.friction;
            result.restitution = value.restitution;
            result.navigable = value.navigable;
            result.navigationMesh = value.navigationMesh;
            result.area = haylen::core::ContractValues::toC(value.area);
            return result;
        }
        [[nodiscard]] static Tile fromC(const HaylenTerrain3DTilesets3DTile& value) noexcept {
            Tile result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.mesh = value.mesh;
            result.materials = value.materialsCount == 0 ? std::span<const HaylenHandle>() : std::span<const HaylenHandle>(value.materials, value.materialsCount);
            result.transform = haylen::core::ContractValues::fromC(value.transform);
            result.castsShadows = value.castsShadows;
            result.collider = static_cast<Tilesets3DClient::Collider>(value.collider);
            result.colliderMesh = value.colliderMesh;
            result.friction = value.friction;
            result.restitution = value.restitution;
            result.navigable = value.navigable;
            result.navigationMesh = value.navigationMesh;
            result.area = haylen::core::ContractValues::fromC(value.area);
            result.next = value.header.next;
            return result;
        }
    };

    // What a tileset starts with.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_TERRAIN3D_TILESETS3D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.terrain3d.Tilesets3D.Options";

        std::span<const HaylenTerrain3DTilesets3DTile> tiles{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTerrain3DTilesets3DOptions toC(const Options& value) noexcept {
            HaylenTerrain3DTilesets3DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.tiles = value.tiles.data();
            result.tilesCount = value.tiles.size();
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenTerrain3DTilesets3DOptions& value) noexcept {
            Options result;
            result.tiles = value.tilesCount == 0 ? std::span<const HaylenTerrain3DTilesets3DTile>() : std::span<const HaylenTerrain3DTilesets3DTile>(value.tiles, value.tilesCount);
            result.next = value.header.next;
            return result;
        }
    };

    // What a tileset is now.
    struct Description {
        static constexpr std::uint64_t kType = HAYLEN_TERRAIN3D_TILESETS3D_DESCRIPTION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.terrain3d.Tilesets3D.Description";

        std::uint32_t tileCount{};
        std::uint64_t revision{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTerrain3DTilesets3DDescription toC(const Description& value) noexcept {
            HaylenTerrain3DTilesets3DDescription result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.tileCount = value.tileCount;
            result.revision = value.revision;
            return result;
        }
        [[nodiscard]] static Description fromC(const HaylenTerrain3DTilesets3DDescription& value) noexcept {
            Description result;
            result.tileCount = value.tileCount;
            result.revision = value.revision;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.terrain3d.Tilesets3D";

    Tilesets3DClient() = default;
    explicit Tilesets3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenTerrain3DTilesets3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] Tilesets3DClient::Tile getDefaults() const noexcept {
        HaylenTerrain3DTilesets3DTile result{};
        table->getDefaults(self, &result);
        return Tilesets3DClient::Tile::fromC(result);
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Tilesets3DClient::Options& options) const {
        const HaylenTerrain3DTilesets3DOptions optionsValue = Tilesets3DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    [[nodiscard]] Tilesets3DClient::Description describe(HaylenHandle tileset) const {
        HaylenTerrain3DTilesets3DDescription result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->describe(self, tileset, &result, failure.getError());
        failure.check(code, kName, "describe");
        return Tilesets3DClient::Description::fromC(result);
    }

    [[nodiscard]] std::int32_t addTile(HaylenHandle tileset, const Tilesets3DClient::Tile& tile) const {
        const HaylenTerrain3DTilesets3DTile tileValue = Tilesets3DClient::Tile::toC(tile);
        int32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addTile(self, tileset, &tileValue, &result, failure.getError());
        failure.check(code, kName, "addTile");
        return result;
    }

    void setTile(HaylenHandle tileset, std::int32_t number, const Tilesets3DClient::Tile& tile) const {
        const HaylenTerrain3DTilesets3DTile tileValue = Tilesets3DClient::Tile::toC(tile);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setTile(self, tileset, number, &tileValue, failure.getError());
        failure.check(code, kName, "setTile");
    }

    void addModel(HaylenHandle tileset, HaylenHandle model, const Tilesets3DClient::Tile& values) const {
        const HaylenTerrain3DTilesets3DTile valuesValue = Tilesets3DClient::Tile::toC(values);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addModel(self, tileset, model, &valuesValue, failure.getError());
        failure.check(code, kName, "addModel");
    }

    [[nodiscard]] std::int32_t findTile(HaylenHandle tileset, std::string_view name) const {
        int32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->findTile(self, tileset, haylen::core::ContractValues::toC(name), &result, failure.getError());
        failure.check(code, kName, "findTile");
        return result;
    }

    [[nodiscard]] std::string_view getTileName(HaylenHandle tileset, std::int32_t number) const {
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getTileName(self, tileset, number, &result, failure.getError());
        failure.check(code, kName, "getTileName");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle tileset) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, tileset, &result, failure.getError());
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

    void release(HaylenHandle tileset) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, tileset, failure.getError());
        failure.check(code, kName, "release");
    }

  private:
    const HaylenTerrain3DTilesets3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::terrain3d

namespace haylen::core {

template <> struct EnumNames<haylen::terrain3d::Tilesets3DClient::Collider> : EnumTable<haylen::terrain3d::Tilesets3DClient::Collider> {
    static constexpr std::array<Entry, 4> kNames{{{"none", Value::None}, {"box", Value::Box}, {"hull", Value::Hull}, {"mesh", Value::Mesh}}};
};

} // namespace haylen::core
