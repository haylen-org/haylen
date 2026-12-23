#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/terrain/Tileset3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Mat4.hpp"

namespace haylen::core {
class JsonReader;
}

namespace haylen::terrain3d {

// Reads a tileset from a `.tileset3d` file: a JSON document that names a model, whose nodes are the tiles, and how each one collides and what walkers make of it. The model loads as an asset of its own before the tileset is made.
class TilesetFile3D final {
  public:
    // Throws `std::invalid_argument` with a sentence that names the file and the key for a value that does not suit it.
    [[nodiscard]] static TilesetFile3D read(std::span<const std::uint8_t> bytes, std::string_view path);

    [[nodiscard]] std::vector<assets::Manager::Dependency> getDependencies() const;

    // Makes the tileset on the frame thread from the models, which are loaded by then. Throws `std::invalid_argument` with a sentence that names the file for a node that no model has and for a tile that `Tileset3D::addTile` refuses.
    [[nodiscard]] std::shared_ptr<Tileset3D> create(assets::Manager& assets, std::string_view path) const;

  private:
    // The values of a tile, which take those of the file where a tile names none, with the nodes of its model that draw it, collide for it and carry walkers for it.
    struct Item {
        Tileset3D::Tile values{};
        std::string model{};
        std::string node{};
        std::string colliderNode{};
        std::string navigationNode{};
        std::optional<math::Mat4> transform{};
    };

    static constexpr std::array<std::string_view, 8> kKeys{"model", "collider", "friction", "restitution", "navigable", "area", "castsShadows", "tiles"};
    static constexpr std::array<std::string_view, 14> kTileKeys{"model", "collider", "friction", "restitution", "navigable", "area", "castsShadows", "name", "node", "colliderNode", "navigationNode", "position", "rotation", "scale"};

    // Every load of a model by a tileset keeps its triangles, which colliders and navigation read.
    [[nodiscard]] static core::Json getModelOptions();
    static void readValues(const core::JsonReader& reader, std::string_view path, Item& item);
    [[nodiscard]] static Item readItem(const core::JsonReader& reader, std::string_view path, const Item& shared);

    Item shared;
    std::optional<std::vector<Item>> items;
};

} // namespace haylen::terrain3d
