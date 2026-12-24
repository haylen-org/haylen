#pragma once

#include <cstdint>
#include <memory>
#include <string_view>

#include "core/OwnedEntries.hpp"
#include "haylen/3d/graphics/Materials3DClient.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/Meshes3DClient.hpp"
#include "haylen/3d/graphics/Models3DClient.hpp"
#include "haylen/3d/terrain/Tileset3D.hpp"
#include "haylen/3d/terrain/Tilesets3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"

namespace haylen::core {
class Engine;
}

namespace haylen::terrain3d {

// The provider of `haylen.terrain3d.Tilesets3D`, which keeps the tilesets of plugins by their handles until they are released or their owners end and makes their tiles of the meshes, materials and models of plugins.
class Tilesets3DService final : public Tilesets3DProvider {
  public:
    // Takes the engine and the meshes, materials and models of plugins once the plugin starts.
    void start(core::Engine& owner, HaylenObject meshesObject, HaylenObject materialsObject, HaylenObject modelsObject) noexcept {
        engine = &owner;
        meshes = graphics3d::Meshes3DClient(meshesObject);
        materials = graphics3d::Materials3DClient(materialsObject);
        models = graphics3d::Models3DClient(modelsObject);
    }

    void stop() {
        tilesets.clear();
    }

    // Returns the tileset of a handle, and throws `core::ContractError` with `HAYLEN_RESULT_STALE` for one that was released or whose owner ended.
    [[nodiscard]] const std::shared_ptr<Tileset3D>& get(HaylenHandle tileset) const;

    // Hands a tileset out under a handle of its own.
    [[nodiscard]] HaylenHandle add(std::shared_ptr<Tileset3D> tileset, HaylenOwner owner);

    [[nodiscard]] Tilesets3DClient::Tile getDefaults() noexcept override;
    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Tilesets3DClient::Options& options) override;
    [[nodiscard]] Tilesets3DClient::Description describe(HaylenHandle tileset) override;
    [[nodiscard]] std::int32_t addTile(HaylenHandle tileset, const Tilesets3DClient::Tile& tile) override;
    void setTile(HaylenHandle tileset, std::int32_t number, const Tilesets3DClient::Tile& tile) override;
    void addModel(HaylenHandle tileset, HaylenHandle model, const Tilesets3DClient::Tile& values) override;
    [[nodiscard]] std::int32_t findTile(HaylenHandle tileset, std::string_view name) override;
    [[nodiscard]] std::string_view getTileName(HaylenHandle tileset, std::int32_t number) override;
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle tileset) override;
    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override;
    void release(HaylenHandle tileset) override;

  private:
    [[nodiscard]] Tileset3D::Tile toTile(const Tilesets3DClient::Tile& tile) const;

    // The triangles that a mesh keeps, or null for 0. Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for a mesh that keeps none.
    [[nodiscard]] std::shared_ptr<const graphics3d::MeshData3D> readTriangles(HaylenHandle mesh, std::string_view tile) const;

    // Throws `core::ContractError` with `HAYLEN_RESULT_NOT_FOUND` for a number without a tile.
    static void requireTile(const Tileset3D& tileset, std::int32_t number);

    core::Engine* engine = nullptr;
    graphics3d::Meshes3DClient meshes{};
    graphics3d::Materials3DClient materials{};
    graphics3d::Models3DClient models{};
    core::OwnedEntries<std::shared_ptr<Tileset3D>> tilesets{[](const std::shared_ptr<Tileset3D>&) {}};
};

} // namespace haylen::terrain3d
