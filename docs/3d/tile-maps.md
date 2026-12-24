# 🧱 Tile maps

This guide explains the tile maps of `haylen.terrain3d`: levels built out of a small library of meshes that snap into the cells of a 3D grid, such as a dungeon, a city block or the blocks that players place. It covers the library, the cells with their 24 orientations, how a node draws and collides with a map, edits while the app runs, paths for walkers and joining a finished map into a few meshes. The [reference](../lua-api/terrain3d.md#tilemap3d) lists every function and option.

## Which one to use

| Need | Use |
| --- | --- |
| Rooms, streets and blocks made of pieces that repeat | A tile map, as this guide explains |
| Hills and fields of heights, small or streamed in large squares | A [terrain](terrain.md), whose `TerrainTiles3D` are squares of ground and not pieces of a level |
| Caves and soft ground that players dig | A [voxel volume](procedural.md) |
| A layout that a computer makes from rules | [`procedural3d.waveFunctionCollapse`](../lua-api/procedural3d.md#procedural3dwavefunctioncollapseoptions), whose grid a tile map takes in one call |
| A flat map of pictures | [Tiled maps](../2d/tiled.md) |

## Tilesets

A tileset is the library of a map. Each of its tiles has a name and holds a mesh with its materials, how it collides, and what walkers make of it. The origin of a tile is the middle of the floor of its cell, so a wall of 3 meters fills a cell of 3 meters from its origin up.

An artist makes the tiles as the nodes of one glTF file, side by side so they are easy to see. The place of a node in that file does not matter, while its rotation and its scale do. A [`.tileset3d` file](../lua-api/terrain3d.md#tileset-files) beside the model says what the tiles are:

```json
{
    "model": "dungeon.glb",
    "collider": "mesh",
    "tiles": [
        {"name": "floor", "collider": "box", "friction": 0.8},
        {"name": "wall", "colliderNode": "wall-simple"},
        {"name": "water", "collider": "none", "area": "water"},
        {"name": "torch", "collider": "none", "navigable": false}
    ]
}
```

Without the list `tiles`, every node with a mesh becomes a tile, which suits a kit whose tiles all share the same values. Code builds a tileset too, with [`terrain3d.newTileset`](../lua-api/terrain3d.md#terrain3dnewtilesettiles).

Pick the simplest collider that feels right. A `box` is the cheapest and suits floors, blocks and straight walls. A `hull` wraps a column or a rock. A `mesh` takes the triangles as they are, for stairs, arches and flat tiles, which have neither a box nor a hull. A detailed tile gets a simpler mesh for its collider from another node of the model with `colliderNode`, and one for walkers with `navigationNode`.

## Cells and orientations

The cells of a map have one size, `cellSize`, whose three sides may differ. A cell is a vector of whole numbers, and the map grows in every direction, below zero too. Only the parts of the grid that hold tiles take memory.

A tile stands in its cell in one of 24 orientations, all the ways to turn a cube onto itself. Two values name one: `turns`, the quarter turns around the upright axis, counterclockwise seen from above, and `up`, the side of the cell that the top of the tile points at. Most tiles only turn. A pipe that runs along a wall or a floor that becomes a ceiling also tips over. The tile turns around the center of its cell, so in a cell with equal sides it always stays inside.

```lua
local assets = require('haylen.assets')
local terrain3d = require('haylen.terrain3d')

local room = terrain3d.newTileMap({tileset = assets.load('levels/dungeon.tileset3d'), cellSize = {2, 3, 2}})
room:fill({0, 0, 0}, {5, 0, 5}, 'floor')
for z = 0, 5 do
    room:setTile({0, 1, z}, 'wall', 1)
    room:setTile({5, 1, z}, 'wall', 3)
end
room:setTile({2, 2, 2}, 'floor', 0, 'down')
```

A tool that lets people turn a tile freely finds the nearest orientation with [`terrain3d.tileOrientation`](../lua-api/terrain3d.md#terrain3dtileorientationrotation-and-terrain3dtilerotationturns-up).

## Maps of nodes

The `tileMap3d` component shows a map at a node, turned and scaled with it. The map comes from a [`.tilemap3d` file](../lua-api/terrain3d.md#tile-map-files) that names its tileset, or from code. The component loads a copy of the map of the file. In development, a changed file changes that copy in place, unless the app edited it, which then stays as the app left it.

```lua
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')
local terrain3d = require('haylen.terrain3d')

function Scene:enter()
    local tree = nodes3d.tree(scene.world(self))
    local hall = tree:add({name = 'hall'}):addComponent('tileMap3d', {map = 'levels/hall.tilemap3d'})
    self.map = terrain3d.tileMap(hall)
end
```

The component draws all copies of a tile within 16 cells on a side at once, so a level of thousands of tiles costs a few draws, and it skips the parts that the camera does not see.

The tiles that have a collider collide in the physics world of the node, and a tile without one makes no body. In an app that [removes 3D physics](../core/plugins.md#optional-built-in-plugins), the map draws as before and collides with nothing. The tiles of each part of 16 cells that share a friction and a restitution are one static body, so a ball rolls over their joints without a bump. A contact therefore names the body of that part and not the tile. To learn which tile something hit, ask the map for the cell a little behind the point of the contact:

```lua
local hit = physicsWorld:raycast(ray)
if hit then
    local cell = map:cellAt(hit.point - hit.normal * 0.01)
    print(map:tileAt(cell))
end
```

The function [`terrain3d.bodies`](../lua-api/terrain3d.md#terrain3dbodiescomponent) lists the bodies, such as to give them a category. They come and go with the cells, so read the list again after an edit. Set `collider` to `false` for a map that only decorates.

## Editing while the app runs

An edit shows and collides from the next frame, and what rested on a tile that left wakes and falls. The function [`map:raycast`](../lua-api/terrain3d.md#mapraycastray) finds the cell under a pointer and the empty cell in front of it, which is all that a building game needs:

```lua
function Builder.place(map, camera, x, y, tile)
    local hit = map:raycast(camera:ray(x, y))
    if hit then
        map:setTile(hit.neighbor, tile)
    end
end
```

An edit builds only its own part of 16 cells again, so it costs the same in a small map and in a large one. Call `fill`, `setTiles` or `writeCells` for many cells at once. The function [`map:readCells`](../lua-api/terrain3d.md#mapreadcellsregion-and-mapwritecellsregion) keeps a box of cells, and `writeCells` puts it back, such as to undo an explosion or to paste a room somewhere else.

The function `map:save` returns the cells as a table of plain values, which fits a save of the game, and `map:restore` takes it back. The table names the tiles, so a save still loads after the tileset grew or changed its order.

## Paths for walkers

The function `map:addTo` hands the walkable tiles to the geometry that a [navigation mesh](navigation.md) bakes from, each with its area. A tile that is not navigable gives nothing, such as a torch, and one with the area `none` blocks the way, such as a roof.

```lua
local navigation3d = require('haylen.navigation3d')

local geometry = navigation3d.newSourceGeometry()
map:addTo(geometry)
```

## Joining a finished map

A map that no longer changes joins into a few meshes with [`map:bake`](../lua-api/terrain3d.md#mapbakeoptions-and-mapbakeasyncoptions). The tiles that share a material become one part of a mesh, whichever tile they come from. The option `pieceCells` cuts a large map, so a view still skips what it does not see, and `lightmap` gives every piece the texture coordinates of a [lightmap](meshes.md#baking-a-lightmap) of its own, whose image takes the `lightmapWidth` and `lightmapHeight` of the piece. In this example, `level` is a `tileMap3d` component and `map` the map that it shows:

```lua
local async = require('async')
local graphics3d = require('haylen.graphics3d')

async.spawn(function()
    local pieces = map:bakeAsync({pieceCells = 32, lightmap = {resolution = 1024}}):await()
    for index, piece in ipairs(pieces) do
        local node = level.node:add({name = 'piece-' .. index})
        graphics3d.setMesh(node:addComponent('mesh3d'), graphics3d.newMesh(piece.mesh), piece.materials)
    end
    level:set('visible', false)
end)
```

The pieces lie in the space of the map, so they stand right below the node of the map. Hide the component and leave it on, and its colliders stay. Each piece casts shadows or not as a whole, as its own component says, so the `castsShadows` of a single tile does not reach it.

To bake the light of the lamps and of the sky into a finished map, write the pieces into a GLB file and run `haylen app bake lightmaps`, as the [lightmaps guide](lightmaps.md#tile-maps-and-meshes-from-code) shows. The option `lightmap` is only for an app that computes the light itself.

## Tile maps of plugins

A plugin of any language that calls C makes, reads and changes tile maps through the services `haylen.terrain3d.Tilesets3D` and `haylen.terrain3d.TileMaps3D` of the [plugin contract](../tools/contract.md), such as a tool that digs, a generator of levels or a server that sends the blocks of the players. It makes a tileset of its [meshes, materials and models](rendering.md#scenes-of-plugins) and lays a map out of it, or takes the map of a `tileMap3d` component by the keys of the tree and the node. It copies the tiles of a region into data views and writes them back, and the component shows and collides with the change from the next frame.

This class of an engine part lays the floor of a room out of a slab, which it made with `keepData` for its collider, and gives it to a component:

```cpp
#include <array>
#include <cstdint>
#include <span>

#include "haylen/3d/terrain/TileMaps3DClient.hpp"
#include "haylen/3d/terrain/Tilesets3DClient.hpp"
#include "haylen/platform/DataViewsClient.hpp"

class RoomBuilder final {
  public:
    using Maps = haylen::terrain3d::TileMaps3DClient;
    using Tilesets = haylen::terrain3d::Tilesets3DClient;

    RoomBuilder(Tilesets kits, Maps value, haylen::platform::DataViewsClient memory, HaylenHandle slab, HaylenHandle stone, HaylenOwner owner) : maps(value), views(memory) {
        const std::array materials{stone};
        Tilesets::Tile floor = kits.getDefaults();
        floor.name = "floor";
        floor.mesh = slab;
        floor.materials = materials;
        floor.collider = Tilesets::Collider::Hull;
        const HaylenHandle tileset = kits.create(owner, {});
        number = kits.addTile(tileset, floor);
        map = maps.create(owner, {.tileset = tileset, .cellSize = {2.0F, 3.0F, 2.0F}});
    }

    void build(std::uint64_t tree, std::uint64_t node) {
        std::array<std::int32_t, kSide * kSide> tiles{};
        tiles.fill(number);
        varn_dataview* const laid = views.allocate(sizeof(tiles));
        views.write(laid, 0, std::as_bytes(std::span(tiles)));
        maps.writeCells(map, {.width = kSide, .height = 1, .depth = kSide}, {.tiles = laid});
        views.release(laid);
        maps.setOfComponent(map, tree, node);
    }

  private:
    static constexpr std::uint32_t kSide = 8;

    Maps maps;
    haylen::platform::DataViewsClient views;
    HaylenHandle map = 0;
    std::int32_t number = 0;
};
```

The function `raycast` finds the cell under a pointer and the empty cell in front of it. An importer adds an [asset type](../content/loading.md#objects-of-the-engine-from-a-plugin) with the value `TileMap3D` or `Tileset3D`, whose files then load as `tileMap3d` or `tileset3d`.

This class clears a cube around a cell of the map that a component holds and puts it back:

```cpp
#include <array>
#include <cstdint>
#include <span>

#include "haylen/3d/terrain/TileMaps3DClient.hpp"
#include "haylen/platform/DataViewsClient.hpp"

class Blast final {
  public:
    using Maps = haylen::terrain3d::TileMaps3DClient;

    Blast(Maps value, haylen::platform::DataViewsClient memory, std::uint64_t tree, std::uint64_t node, HaylenOwner owner) : maps(value), views(memory) {
        map = maps.getOfComponent(tree, node, owner);
        kept = {.tiles = views.allocate(kCells * sizeof(std::int32_t)), .orientations = views.allocate(kCells)};
        cleared = {.tiles = views.allocate(kCells * sizeof(std::int32_t))};
        std::array<std::int32_t, kCells> empty{};
        empty.fill(-1);
        views.write(cleared.tiles, 0, std::as_bytes(std::span(empty)));
    }

    void clear(std::int32_t x, std::int32_t y, std::int32_t z) {
        cube = {.x = x - 2, .y = y - 2, .z = z - 2, .width = kSide, .height = kSide, .depth = kSide};
        maps.readCells(map, cube, kept);
        maps.writeCells(map, cube, cleared);
    }

    void putBack() {
        maps.writeCells(map, cube, kept);
    }

    // Runs as the plugin stops, since the views have no owner.
    void stop() {
        views.release(kept.tiles);
        views.release(kept.orientations);
        views.release(cleared.tiles);
    }

  private:
    static constexpr std::uint32_t kSide = 5;
    static constexpr std::size_t kCells = kSide * kSide * kSide;

    Maps maps;
    haylen::platform::DataViewsClient views;
    HaylenHandle map = 0;
    Maps::Region cube{};
    Maps::Cells kept{};
    Maps::Cells cleared{};
};
```

The numbers of the cells follow the order of the tileset. The function `getTileset` gives the one of a map, whose `findTile` and `getTileName` turn names into numbers and back.

## From C++

The classes live in `haylen/3d/terrain/`: `Tileset3D`, `TileMap3D`, `TileOrientation3D` and `TileMapBake3D`. The component is of the type `terrain3d::Terrain3DPlugin::getTileMapType`, whose plugin gives it a map with `setTileMap`. The calls `TileMap3D::readCells` and `writeCells` copy the tiles of a region.

```cpp
#include "haylen/3d/terrain/TileMap3D.hpp"

const auto tileset = std::make_shared<haylen::terrain3d::Tileset3D>();
const std::int32_t water = tileset->addTile({.name = "water", .area = "water"});
haylen::terrain3d::TileMap3D map(tileset, {2.0F, 3.0F, 2.0F});
map.fill({0, 0, 0}, {5, 0, 5}, {.tile = water, .orientation = {.turns = 1}});
```
