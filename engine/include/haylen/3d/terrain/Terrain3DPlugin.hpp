#pragma once

#include <memory>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/terrain/Terrain3D.hpp"
#include "haylen/3d/terrain/TerrainTiles3D.hpp"
#include "haylen/3d/terrain/TileMap3D.hpp"
#include "haylen/3d/terrain/TileSources3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::terrain3d {

class TerrainComponent3D;
class Terrains3DService;
class TileMapComponent3D;
class TileMaps3DService;
class TileSources3DService;
class Tilesets3DService;

// Brings terrains and tile maps to 3D nodes. It registers the `terrain3d` component type, which draws a terrain or the tiles of a large world in the render world of its tree at the detail that the views need and builds its colliders in the physics world of the tree, and the `terrain3d` asset type for the terrains of `.terrain3d` files. For the tiles of a grid it registers the `tileMap3d` component type, which draws and collides with a map, and the asset types `tileset3d` and `tileMap3d` for the files of tilesets and maps.
class Terrain3DPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.terrain3d.Terrain3D";

    // The name of the asset type and of the component type.
    static constexpr std::string_view kType = "terrain3d";

    // The name of the asset type and of the component type of tile maps, and of the asset type of their tilesets.
    static constexpr std::string_view kTileMapType = "tileMap3d";
    static constexpr std::string_view kTilesetType = "tileset3d";

    Terrain3DPlugin();
    ~Terrain3DPlugin() override;

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    // The `terrain3d` component type.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getTerrainType() const noexcept;

    // Gives a component the terrain or the tiles that it draws and collides with, in place of what it had and of the file that its property `terrain` names, or none, and moves them to the place of its node, which they follow. Saving leaves them out. The app goes on streaming the tiles and editing the ground, and the component shows every change. Throw `std::invalid_argument` for a component of another type and for a terrain or tiles that another component of the tree holds.
    void setTerrain(const nodes::Component& component, std::shared_ptr<Terrain3D> terrain) const;
    void setTiles(const nodes::Component& component, std::shared_ptr<TerrainTiles3D> tiles) const;

    // The ground of a component, or null for one that has none or the other kind.
    [[nodiscard]] std::shared_ptr<Terrain3D> getTerrain(const nodes::Component& component) const;
    [[nodiscard]] std::shared_ptr<TerrainTiles3D> getTiles(const nodes::Component& component) const;

    // The material that the chunks draw with, in place of the file that the property `material` names. A material of the terrain surface shader gives the look, and the component paints the weights of each tile on a copy of it that follows its changes. Throws `std::invalid_argument` for a component of another type and for an invalid material.
    void setMaterial(const nodes::Component& component, graphics3d::Material3D material) const;
    [[nodiscard]] graphics3d::Material3D getMaterial(const nodes::Component& component) const;

    // The sources of terrain tiles that the app and its plugins add by name, from which a `TerrainStream3D` loads the tiles of a large world.
    [[nodiscard]] TileSources3D& getTileSources() noexcept {
        return tileSources;
    }

    // The `tileMap3d` component type.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getTileMapType() const noexcept;

    // Gives a component the tile map that it draws and collides with, in place of the file that its property `map` names, or none, and keeps the transform of the map at its node. Saving leaves it out, and the component shows every change of its cells. Throw `std::invalid_argument` for a component of another type and for a map that another component of the tree holds. The function `getTileMap` returns null for a component without one.
    void setTileMap(const nodes::Component& component, std::shared_ptr<TileMap3D> map) const;
    [[nodiscard]] std::shared_ptr<TileMap3D> getTileMap(const nodes::Component& component) const;

    // The static bodies of the colliders of a `terrain3d` component, one for each tile, or of a `tileMap3d` component, one for each friction and restitution of each chunk, which are there from the next frame after the component asks for them, such as to give them a collision filter. The bodies of a tile map come and go with its cells.
    [[nodiscard]] std::vector<physics3d::Body3D> getBodies(const nodes::Component& component) const;

  private:
    // Throws `std::invalid_argument` unless the component is of the `terrain3d` type.
    void requireType(const nodes::Component& component) const;

    // Throws `std::invalid_argument` unless the component is of the `tileMap3d` type.
    void requireTileMapType(const nodes::Component& component) const;
    void addTileTypes(core::Engine& engine);

    std::shared_ptr<const TerrainComponent3D> terrains;
    std::shared_ptr<const TileMapComponent3D> maps;
    std::unique_ptr<Terrains3DService> terrainsService;
    TileSources3D tileSources;
    std::unique_ptr<TileSources3DService> tileSourcesService;
    std::unique_ptr<Tilesets3DService> tilesetsService;
    std::unique_ptr<TileMaps3DService> tileMapsService;
    HaylenObject graphicsObject{};
    HaylenObject meshesObject{};
    HaylenObject materialsObject{};
    HaylenObject modelsObject{};
    HaylenObject physicsObject{};
    HaylenObject nodesObject{};
};

} // namespace haylen::terrain3d
