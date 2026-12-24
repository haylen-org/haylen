#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <vector>

#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/terrain/TileMap3D.hpp"
#include "haylen/math/Mat4.hpp"

namespace haylen::terrain3d {

// Draws a tile map in a render world: one batched instance for each tile of each chunk, so a view skips the chunks out of its sight and draws every copy of a tile in a chunk at once. A change of a cell makes the batches of its chunk again and leaves the others as they are.
class TileMapBatches3D final : public graphics3d::RenderWorld3D::Part {
  public:
    // How the component draws its map.
    struct Look {
        std::uint32_t layers = 0xFFFFFFFFU;
        bool castsShadows = true;
        bool visible = true;

        [[nodiscard]] bool operator==(const Look&) const noexcept = default;
    };

    // Takes the map to draw, or none, and how it draws.
    void setMap(std::shared_ptr<const TileMap3D> value);
    void setLook(const Look& value) noexcept {
        look = value;
    }

    void prepare(graphics3d::RenderWorld3D& world) override;
    [[nodiscard]] bool owns(graphics3d::MeshInstance3D instance) const noexcept override;
    void leave(graphics3d::RenderWorld3D& world) noexcept override;

  private:
    // The instances of the tiles of a chunk by the numbers of the tiles, and the revision of the chunk that they show.
    struct Group {
        std::map<std::int32_t, graphics3d::MeshInstance3D> instances{};
        std::uint64_t revision = 0;
    };

    void follow(graphics3d::RenderWorld3D& world);
    void build(graphics3d::RenderWorld3D& world, const TileMap3D::ChunkPlace& place, Group& group) const;

    std::shared_ptr<const TileMap3D> map;
    Look look{};
    std::map<TileMap3D::ChunkPlace, Group> groups;

    // What the instances in the world show.
    Look shownLook{};
    math::Mat4 shownTransform = math::Mat4::identity();
    std::uint64_t shownCells = 0;
    std::shared_ptr<const Tileset3D> shownTileset;
    std::uint64_t shownTiles = 0;
    bool stale = false;
};

} // namespace haylen::terrain3d
