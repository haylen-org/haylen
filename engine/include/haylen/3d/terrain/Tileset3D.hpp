#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::terrain3d {

// The library of tiles that tile maps lay out, such as the floors, walls and stairs of a dungeon: each one a mesh with its materials, how it collides and what walkers make of it. A tile keeps its number from 0 on, which the cells of `TileMap3D` and of `procedural3d::TileGrid3D` name, so a tile changes in place and none leaves, and every map of the tileset shows a change in its next frame.
class Tileset3D final : public std::enable_shared_from_this<Tileset3D> {
  public:
    static constexpr std::size_t kMaxTiles = 65535;

    // What a tile collides with: nothing, the box around its triangles, the convex hull of them or the triangles themselves.
    enum class Collider : std::uint8_t {
        None,
        Box,
        Hull,
        Mesh,
    };

    // A tile. Its space has the middle of the floor of its cell as the origin and `y` up, where the transform places the mesh, whose materials follow its material slots. A tile without a mesh draws nothing, such as an invisible wall. The meshes of the collider and of navigation lie in the space of the tile, and without them both take the triangles of the mesh of the tile, which keeps them when it is made with the option `keepData`. Walkers cross a navigable tile as its area, such as `road` or `water`, or stand before it with the area `none`, while one that is not navigable gives a navigation mesh nothing.
    struct Tile {
        std::string name{};
        graphics3d::Mesh3D mesh{};
        std::vector<graphics3d::Material3D> materials{};
        math::Mat4 transform = math::Mat4::identity();
        bool castsShadows = true;
        Collider collider = Collider::None;
        std::shared_ptr<const graphics3d::MeshData3D> colliderMesh{};
        float friction = physics3d::Body3D::kDefaultFriction;
        float restitution = 0.0F;
        bool navigable = true;
        std::shared_ptr<const graphics3d::MeshData3D> navigationMesh{};
        std::string area = "ground";
    };

    // Triangles in the space of a tile, three indices each, whose corners run counter-clockwise on their front.
    struct Surface {
        std::vector<math::Vec3> positions{};
        std::vector<std::uint32_t> indices{};
    };

    static void describe(core::TypeBuilder<Tileset3D>& type);

    // Adds a tile and returns its number. Throws `std::invalid_argument` for a name that is empty or taken, a mesh without materials or with an invalid one, a transform that is not finite or has no inverse, a friction or a restitution that is not a finite number of 0 or more, an empty area, a collider whose triangles nothing keeps, and past `kMaxTiles` tiles.
    std::int32_t addTile(Tile value);

    // Replaces a tile, which keeps its number. Throws as `addTile` and `getTile` do.
    void setTile(std::int32_t number, Tile value);

    // Adds a tile for each node of the model that draws a mesh, named after the node, with the rotation and the scale that the node has in the model and without its place, so an artist lays the tiles out side by side in one file. The other values come from the tile that the call hands over. Throws as `addTile` does, and adds no tile then.
    void addModel(const graphics3d::Model3D& model, const Tile& values);

    // The place of the first node of a name among those of a model. Throws `std::invalid_argument` for a name that no node has.
    [[nodiscard]] static std::size_t findNode(const graphics3d::Model3D& model, std::string_view name);

    // The tile that `addModel` makes of one node. Throws `std::invalid_argument` for a node that the model lacks or that draws no mesh.
    [[nodiscard]] static Tile makeTile(const graphics3d::Model3D& model, std::size_t node, Tile values);

    // The triangles of the mesh of a node of a model in the space of the tile that `makeTile` makes of it, such as the simple shape that a detailed wall collides with. Throws as `makeTile` does, and for a mesh that keeps no triangles.
    [[nodiscard]] static std::shared_ptr<const graphics3d::MeshData3D> makeMesh(const graphics3d::Model3D& model, std::size_t node);

    // Takes the tiles of another tileset by their names: a tile of a name that this one has changes in place, a new name adds a tile, and a tile whose name the other one lacks keeps its number and draws and collides with nothing.
    void assign(const Tileset3D& other);

    [[nodiscard]] std::size_t size() const noexcept {
        return tiles.size();
    }

    // Throws `std::out_of_range` for a number without a tile.
    [[nodiscard]] const Tile& getTile(std::int32_t number) const;

    // The number of the tile of a name, or nothing. The function `requireTile` throws `std::invalid_argument` for a name without a tile.
    [[nodiscard]] std::optional<std::int32_t> findTile(std::string_view name) const noexcept;
    [[nodiscard]] std::int32_t requireTile(std::string_view name) const;

    // Grows with every change of a tile.
    [[nodiscard]] std::uint64_t getRevision() const noexcept {
        return revision;
    }

    // The vertices and triangles that the mesh of a tile keeps. Throws `std::invalid_argument` with a sentence that says how to keep them for a mesh that does not.
    [[nodiscard]] std::shared_ptr<const graphics3d::MeshData3D> getMeshData(std::int32_t number) const;

    // The triangles that a tile collides with, empty for a tile without a collider and for a box, and those that walkers stand on or walk around, empty for a tile that is not navigable or has no mesh. The second throws as `getMeshData` does.
    [[nodiscard]] Surface getColliderSurface(std::int32_t number) const;
    [[nodiscard]] Surface getNavigationSurface(std::int32_t number) const;

    // The box around what a tile collides with, in the space of the tile, which is empty for a tile without a mesh.
    [[nodiscard]] math::Box3D getColliderBox(std::int32_t number) const;

  private:
    void check(const Tile& value, std::optional<std::int32_t> number) const;
    [[nodiscard]] static std::shared_ptr<const graphics3d::MeshData3D> findMeshData(const graphics3d::Mesh3D& mesh);
    [[nodiscard]] static Surface makeSurface(const graphics3d::MeshData3D& mesh, const math::Mat4& placement);

    // The rotation and the scale of a node in its model, and the place of its mesh among those of the model.
    [[nodiscard]] static math::Mat4 getPlacement(const graphics3d::Model3D& model, std::size_t node);
    [[nodiscard]] static std::size_t requireMesh(const graphics3d::Model3D& model, std::size_t node);

    std::vector<Tile> tiles;
    std::uint64_t revision = 1;
};

} // namespace haylen::terrain3d

namespace haylen::core {

template <> struct EnumNames<haylen::terrain3d::Tileset3D::Collider> : EnumTable<haylen::terrain3d::Tileset3D::Collider> {
    static constexpr std::array<Entry, 4> kNames{{{"none", Value::None}, {"box", Value::Box}, {"hull", Value::Hull}, {"mesh", Value::Mesh}}};
};

} // namespace haylen::core
