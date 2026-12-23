#include "haylen/3d/terrain/TileMapBake3D.hpp"

#include <algorithm>
#include <span>
#include <stdexcept>
#include <utility>

#include "haylen/3d/terrain/Tileset3D.hpp"

namespace haylen::terrain3d {

TileMapBake3D::TileMapBake3D(const TileMap3D& map, const Options& settings) : options(settings) {
    if (options.pieceCells < 0) {
        throw std::invalid_argument("The pieces of a bake span 0 cells, for the whole map, or more.");
    }

    const Tileset3D& tileset = *map.getTileset();
    std::map<std::int32_t, std::size_t> used;
    for (const auto& [place, chunk] : map.getChunks()) {
        for (const TileMap3D::Entry& entry : map.getEntries(place)) {
            if (!tileset.getTile(entry.tile.tile).mesh.isValid()) {
                continue;
            }

            const auto [found, added] = used.try_emplace(entry.tile.tile, sources.size());
            if (added) {
                sources.push_back(makeSource(tileset, entry.tile.tile));
            }

            pieces[getPiecePlace(entry.cell)].push_back({.source = found->second, .placement = map.getPlacement(entry.cell, entry.tile.orientation)});
        }
    }
}

std::vector<TileMapBake3D::Piece> TileMapBake3D::run() const {
    std::vector<Piece> made;
    made.reserve(pieces.size());
    for (const auto& [place, cells] : pieces) {
        made.push_back(makePiece(cells));
    }

    return made;
}

// A mesh with a skin stands in its rest pose, as a tile draws it, so its copy leaves the joints behind.
TileMapBake3D::Source TileMapBake3D::makeSource(const Tileset3D& tileset, std::int32_t number) {
    const Tileset3D::Tile& tile = tileset.getTile(number);
    Source source{.mesh = tileset.getMeshData(number), .transform = tile.transform};
    if (!source.mesh->joints.empty()) {
        auto rigid = std::make_shared<graphics3d::MeshData3D>(*source.mesh);
        rigid->joints.clear();
        rigid->weights.clear();
        source.mesh = std::move(rigid);
    }

    std::uint32_t slots = 0;
    for (const graphics3d::MeshData3D::Submesh& submesh : source.mesh->getSubmeshes()) {
        slots = std::max(slots, submesh.material + 1);
    }

    // A slot past the last material takes the last one, as it does where the mesh draws.
    for (std::uint32_t slot = 0; slot < slots; ++slot) {
        source.materials.push_back(addMaterial(tile.materials[std::min<std::size_t>(slot, tile.materials.size() - 1)]));
    }

    return source;
}

std::uint32_t TileMapBake3D::addMaterial(const graphics3d::Material3D& material) {
    const auto found = std::ranges::find(materials, material);
    const auto place = static_cast<std::uint32_t>(found - materials.begin());
    if (found == materials.end()) {
        materials.push_back(material);
    }

    return place;
}

// Dividing rounds down, so the pieces of negative cells line up with the others.
TileMap3D::ChunkPlace TileMapBake3D::getPiecePlace(const spatial3d::Cell& cell) const noexcept {
    const int side = options.pieceCells;
    if (side == 0) {
        return {};
    }

    const auto divide = [side](int value) { return value >= 0 ? value / side : -1 - ((-1 - value) / side); };
    return {.z = divide(cell.z), .y = divide(cell.y), .x = divide(cell.x)};
}

TileMapBake3D::Piece TileMapBake3D::makePiece(std::span<const Placed> cells) const {
    std::vector<graphics3d::MeshTools3D::PlacedMesh> placed;
    std::vector<std::uint32_t> slots;
    placed.reserve(cells.size());
    for (const Placed& cell : cells) {
        const Source& source = sources[cell.source];
        placed.push_back({.mesh = source.mesh.get(), .transform = cell.placement * source.transform});
        slots.insert(slots.end(), source.materials.begin(), source.materials.end());
    }

    Piece piece{.mesh = graphics3d::MeshTools3D::merge(placed)};
    joinMaterials(piece, slots);
    if (options.lightmap) {
        graphics3d::MeshTools3D::Unwrapped unwrapped = graphics3d::MeshTools3D::unwrap(piece.mesh, *options.lightmap);
        piece.mesh = std::move(unwrapped.mesh);
        piece.lightmapWidth = unwrapped.width;
        piece.lightmapHeight = unwrapped.height;
    }

    return piece;
}

void TileMapBake3D::joinMaterials(Piece& piece, std::span<const std::uint32_t> slots) const {
    // The triangles of each material, by its place among the materials of the bake, in the order that the materials have there.
    std::map<std::uint32_t, std::vector<std::uint32_t>> triangles;
    for (const graphics3d::MeshData3D::Submesh& submesh : piece.mesh.submeshes) {
        const auto drawn = std::span(piece.mesh.indices).subspan(submesh.firstIndex, submesh.indexCount);
        std::vector<std::uint32_t>& list = triangles[slots[submesh.material]];
        list.insert(list.end(), drawn.begin(), drawn.end());
    }

    piece.mesh.indices.clear();
    piece.mesh.submeshes.clear();
    for (const auto& [material, list] : triangles) {
        const auto first = static_cast<std::uint32_t>(piece.mesh.indices.size());
        piece.mesh.submeshes.push_back({.firstIndex = first, .indexCount = static_cast<std::uint32_t>(list.size()), .material = static_cast<std::uint32_t>(piece.materials.size())});
        piece.mesh.indices.insert(piece.mesh.indices.end(), list.begin(), list.end());
        piece.materials.push_back(materials[material]);
    }
}

} // namespace haylen::terrain3d
