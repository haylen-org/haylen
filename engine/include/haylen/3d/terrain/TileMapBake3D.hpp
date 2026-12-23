#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/3d/terrain/TileMap3D.hpp"

namespace haylen::terrain3d {

// Joins the tiles of a map into a few meshes, such as for a level that no longer changes and whose light a lightmap holds. It takes what it needs from the map as it is made, on the frame thread, and its work then runs on any thread.
class TileMapBake3D final {
  public:
    // How many cells each side of a piece spans, or 0 for one piece of the whole map, and the lightmap that each piece unwraps its second texture coordinates for, or none.
    struct Options {
        int pieceCells = 0;
        std::optional<graphics3d::MeshTools3D::UnwrapOptions> lightmap{};
    };

    // A part of the map as one mesh in the space of the map, with one submesh for each of its materials, and the size in texels of the image that its lightmap needs, 0 without one.
    struct Piece {
        graphics3d::MeshData3D mesh{};
        std::vector<graphics3d::Material3D> materials{};
        int lightmapWidth = 0;
        int lightmapHeight = 0;
    };

    // Throws `std::invalid_argument` for cells of a piece below 0 and for a tile of the map whose mesh keeps no triangles.
    TileMapBake3D(const TileMap3D& map, const Options& options);

    // Returns the pieces along `x` first, then along `y` and then along `z`, and none for a map without tiles that draw. Throws as `graphics3d::MeshTools3D::merge` and `unwrap` do, such as for a lightmap too small for a piece.
    [[nodiscard]] std::vector<Piece> run() const;

  private:
    // The mesh of a tile where the tile holds it, and the place of the material of each of its slots among the materials of the bake.
    struct Source {
        std::shared_ptr<const graphics3d::MeshData3D> mesh{};
        math::Mat4 transform{};
        std::vector<std::uint32_t> materials{};
    };

    // A cell that draws, by the place of its tile among the sources.
    struct Placed {
        std::size_t source = 0;
        math::Mat4 placement{};
    };

    [[nodiscard]] Source makeSource(const Tileset3D& tileset, std::int32_t number);
    [[nodiscard]] std::uint32_t addMaterial(const graphics3d::Material3D& material);
    [[nodiscard]] TileMap3D::ChunkPlace getPiecePlace(const spatial3d::Cell& cell) const noexcept;
    [[nodiscard]] Piece makePiece(std::span<const Placed> cells) const;

    // Gives the merged mesh one submesh for each material that the slots of its submeshes name, and puts those materials into the piece.
    void joinMaterials(Piece& piece, std::span<const std::uint32_t> slots) const;

    Options options;
    std::vector<Source> sources;
    std::vector<graphics3d::Material3D> materials;
    std::map<TileMap3D::ChunkPlace, std::vector<Placed>> pieces;
};

} // namespace haylen::terrain3d
