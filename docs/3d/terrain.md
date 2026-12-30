# ⛰️ Terrain

This guide explains the terrains of `haylen.terrain3d`: what a terrain holds, how a node draws it, how its level of detail draws far ground with few triangles and no cracks, how brushes edit it, how it becomes ground for physics and navigation, how density maps place grass and rocks, and how tiles stream a world too large for one terrain. The [reference](../lua-api/terrain3d.md) lists every function and option.

## What a terrain is

A terrain is a square grid of heights. Its `resolution` is the count of samples on each side, a power of two plus one, such as 257, and its `size` is the side in meters. The meters between two samples are the `spacing`, so a terrain of 257 samples over 512 meters has a sample every 2 meters. Every height is in meters above the `position` of the terrain, which is the corner of the smallest x and z.

Each square cell of the grid splits into two triangles along the diagonal from its corner of the smallest x and z. The height queries, the ray casts, the meshes, the physics shape and the navigation geometry all use these same triangles, so a character stands where the ground is drawn.

A height map from a tool usually comes as samples of 16 bits. The option `height` says how many meters the largest sample, 65535, reaches.

```lua
local assets = require('haylen.assets')
local terrain3d = require('haylen.terrain3d')

local valley = terrain3d.newTerrain({resolution = 513, size = 1024, height = 120, position = {-512, 0, -512}})
valley:setHeights(assets.bytes('terrain/valley.r16'))
print(valley:heightAt(0, 0))
```

## Terrains of nodes

The `terrain3d` component draws a terrain at a node of a scene. It picks the detail that each view needs, builds the meshes off the frame thread, hands them to the GPU within the upload budget of the frame and shows them together, so the ground never opens a gap. It also builds the colliders of the ground when its property `collider` is `true`. The app brings the shape of the ground, its paint and the tiles that load.

The terrain comes from a [`.terrain3d` file](../lua-api/terrain3d.md#terrain-files), a small JSON file that names the files of the heights, the holes, the paint and the density maps. The component loads a copy, so an edit of one ground leaves the others that use the file as they are. In development, a changed file changes that copy in place, unless the app edited it, which then stays as the app left it.

```lua
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')

function Scene:enter()
    nodes3d.tree(scene.world(self)):add({
        name = 'valley',
        position = {-512, 0, -512},
        components = {
            terrain3d = {terrain = 'world/valley.terrain3d', material = 'world/valley.material3d', layerTiles = {4, 8, 6}, collider = true},
        },
    })
end
```

Code gives the component a terrain, tiles or a material with [`terrain3d.setTerrain`, `terrain3d.setTiles` and `terrain3d.setMaterial`](../lua-api/terrain3d.md#terrains-of-nodes), and edits what it gave. A brush shows in the next frames, and the collider follows it and wakes the bodies that rest on the changed ground.

The first sample of the terrain, the one of the smallest x and z, lies at the world position of the node. The ground stays level and in meters, so the rotation and the scale of the node do nothing. The component follows the [origin of a large world](world-cells.md) by itself.

A material of the [terrain surface shader](#surfaces) shows the paint layers, whose look the properties of the component describe. Any other material covers the ground as it covers a mesh.

## Holes

A hole at a sample removes the triangles that touch it, from the queries, the meshes, physics and navigation alike, which opens the ground for caves and tunnels. A ray that falls into a hole goes on, and a height query there answers `nil`.

```lua
local terrain3d = require('haylen.terrain3d')

local hill = terrain3d.newTerrain({resolution = 65, size = 64, chunkCells = 8})
hill:applyBrush({kind = 'hole', center = {32, 0, 32}, radius = 3})
print(hill:heightAt(32, 32)) -- nil
```

## Level of detail

Drawing every cell of a large terrain wastes the GPU on ground far away. The level of detail splits the terrain into chunks, squares that each split into four smaller ones, which is called a quadtree. The smallest chunks, at level 0, take every sample, and each level above doubles the side of a chunk and takes every second sample, so every chunk has the same count of triangles. A chunk splits into four while the viewer is closer to it than `lodDistance` times its side, which gives small chunks near the viewer and large ones far away.

Where a small chunk meets a large one, the large chunk has half the vertices on that edge. The selection keeps chunks that touch within one level of each other, and marks in `stitches` the edges that meet a coarser chunk. The mesh of such an edge places its extra vertices on the straight line between the samples that the coarser chunk keeps, so the two chunks share the same edge and no crack opens between them. The field `finerEdges` marks the edges that meet a finer chunk in the same way.

A change of level moves the ground a little, since a large chunk has fewer samples. A [component](#terrains-of-nodes) with a material of the terrain surface shader hides it. The farther a vertex lies from the viewer, the more it travels to the surface of the next level, and it gets there before that level takes over, so nobody sees the change. Along an edge, both chunks take the shape of the coarser one. The nearest viewer of the frame counts, for every view, shadow and reflection alike, so all of them draw the same ground. Colliders, height queries and ray casts always use the finest samples.

This travel has limits:

- **Other materials.** A component with any other material changes its chunks at once, and so does an app that draws the chunks by itself. Both meet without cracks through `stitches`.
- **Small distances.** The travel needs room, which a `lodDistance` of about 1.6 or more gives. A smaller one shows a part of each change, and so do chunks taller than wide.
- **Motion vectors.** The motion that temporal effects read leaves the travel out, which is far below a pixel in one frame of a walk or a drive.
- **Many viewers.** The material holds 4 viewers of a frame. In a frame with more, the ground near the others takes the shape of the next coarser level.

The [component of a node](#terrains-of-nodes) draws the chunks by itself. An app that draws them in its own way picks them with `selectChunks`. Each chunk carries a `revision`, which is another number whenever anything that its mesh reads changed, such as after a brush, so the app keeps the mesh of each chunk and builds it again only then.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')
local nodes = require('haylen.nodes')
local terrain3d = require('haylen.terrain3d')

local ground = terrain3d.newTerrain({resolution = 257, size = 256, chunkCells = 32})
local nodesWorld = nodes.newWorld()
local world = graphics3d.renderWorld(nodesWorld)
local grass = graphics3d.newMaterial({baseColor = {r = 0.3, g = 0.5, b = 0.2, a = 1}})

local shown = {}
local function refresh(viewer)
    for _, instance in pairs(shown) do world:remove(instance) end
    shown = {}
    for _, chunk in ipairs(ground:selectChunks(viewer)) do
        local key = chunk.level .. ':' .. chunk.column .. ':' .. chunk.row
        shown[key] = world:add({mesh = ground:newChunkMesh(chunk), materials = {grass}, transform = m.compose(chunk.origin)})
    end
end

refresh({128, 20, 128})
```

## Brushes and undo

Brushes edit a terrain while the app runs, such as in a level editor or a game that digs. A brush acts on a circle of `radius` meters around its `center`, and its outer `falloff` share fades to nothing, so the edit blends into the ground around it. The kinds `raise` and `lower` move the ground by meters, `smooth` pulls each sample toward the mean of its neighbors, `flatten` pulls it toward a height, `paint` adds to a paint layer, `density` raises or lowers a density map, and `hole` and `fill` cut and close holes.

A brush with the option `undo = true` returns an edit that holds what the samples were before. Undoing an edit returns the edit that redoes it, so an editor keeps two stacks of edits. A brush without the option copies nothing, so a river that digs its bed in every frame leaves no garbage behind.

```lua
local terrain3d = require('haylen.terrain3d')

local island = terrain3d.newTerrain({resolution = 129, size = 128, chunkCells = 16})
local undoStack, redoStack = {}, {}
undoStack[#undoStack + 1] = island:applyBrush({kind = 'raise', center = {64, 0, 64}, radius = 12, strength = 3, undo = true})
undoStack[#undoStack + 1] = island:applyBrush({kind = 'smooth', center = {64, 0, 64}, radius = 14, strength = 0.5, undo = true})

redoStack[#redoStack + 1] = island:undo(table.remove(undoStack))
```

## Regions of samples

A tool that computes its own ground, such as erosion or a road that a car presses into the mud, reads and writes a block of samples at once. The method `terrain:readRegion` returns the samples of the block as an edit, whose heights come as a float buffer. The method `terrain:writeRegion` takes any of the four kinds, the `heights`, the `weights`, the `densityValues` and the `holes`, and leaves the ones that it lacks as they are. Only the chunks that hold the block build again.

```lua
local region = {column = 20, row = 30, columns = 16, rows = 4}
local heights = island:readRegion(region):heights()
for index = 1, #heights do
    heights[index] = heights[index] - 0.2
end

region.heights = heights
island:writeRegion(region)
```

With `undo = true`, a write returns the edit that puts the block back, as a brush does.

## Terrains of plugins

A plugin of any language that calls C makes, imports and digs terrains through the service `haylen.terrain3d.Terrains3D` of the [plugin contract](../tools/contract.md). It makes a terrain under an owner, or takes the one of the `terrain3d` component of a node, whose changes the component then shows. It copies the samples of a region between the terrain and data views, applies brushes, and answers the height, the normal and the hit of a ray.

This class of an engine part lets a river dig its bed. It keeps the view of a region, so it allocates nothing in a frame:

```cpp
#include <algorithm>
#include <array>
#include <cstdint>
#include <span>

#include "haylen/3d/terrain/Terrains3DClient.hpp"
#include "haylen/platform/DataViewsClient.hpp"

class RiverBed final {
  public:
    using Terrains = haylen::terrain3d::Terrains3DClient;

    RiverBed(Terrains value, haylen::platform::DataViewsClient memory, std::uint64_t tree, std::uint64_t node, HaylenOwner owner) : terrains(value), views(memory) {
        ground = terrains.getOfComponent(tree, node, owner);
        heights = views.allocate(kSide * kSide * sizeof(float));
    }

    // Lowers a block of samples by what the water carried away since the last frame.
    void erode(std::uint32_t column, std::uint32_t row, float meters) {
        const Terrains::Region region{.column = column, .row = row, .columns = kSide, .rows = kSide};
        terrains.readRegion(ground, region, {.heights = heights});
        const std::span<const std::byte> read = views.read(heights);
        std::ranges::transform(std::span(reinterpret_cast<const float*>(read.data()), kSide * kSide), lowered.begin(), [meters](float height) { return height - meters; });
        views.write(heights, 0, std::as_bytes(std::span(lowered)));
        terrains.writeRegion(ground, region, {.heights = heights}, {});
    }

    // Runs as the plugin stops, since the view has no owner.
    void stop() {
        views.release(heights);
    }

  private:
    static constexpr std::uint32_t kSide = 8;

    Terrains terrains;
    haylen::platform::DataViewsClient views;
    HaylenHandle ground = 0;
    varn_dataview* heights = nullptr;
    std::array<float, kSide * kSide> lowered{};
};
```

An editor hands `writeRegion` a second set of views, which receive what the region held, and writes them back to undo. An importer adds an [asset type](../content/loading.md#objects-of-the-engine-from-a-plugin) with the value `Terrain3D`, whose files then load as `terrain3d` for the property `terrain` of a component.

## Paint layers and density maps

Each sample keeps a weight for every paint layer, such as grass, rock, sand and snow, and the weights of a sample add up to 255. Painting one layer takes its share from the others, so the surface always shows one full mix. The terrain surface shader blends the textures of the layers by these weights.

An editor saves the paint, the density maps and the holes as bytes, with `terrain:weights()`, `terrain:densityValues()` and `terrain:holes()`, next to the heights of `terrain:heights()`.

Density maps say how much of something grows at each sample, from 0 to 255. A scatter reads one map and places instances in square cells aligned to the origin of the world, so a tile placed later agrees with its neighbors. Each cell draws its numbers from its own seed, so the same options place the same grass in any region, which lets an app scatter only the region around the viewer every few meters it moves. Steep slopes stay bare with `maxSlope`.

```lua
local terrain3d = require('haylen.terrain3d')

local meadow = terrain3d.newTerrain({resolution = 129, size = 128, chunkCells = 16, layers = 2, densityMaps = 1})
meadow:applyBrush({kind = 'paint', center = {40, 0, 40}, radius = 20, strength = 0.8, layer = 2})
meadow:applyBrush({kind = 'density', center = {40, 0, 40}, radius = 20, strength = 1, layer = 1})
local tufts = meadow:scatter({map = 1, spacing = 0.75, region = require('haylen.math').box3d({20, -10, 20}, {60, 10, 60}), maxSlope = 0.6})
print(#tufts / 8)
```

## Surfaces

The terrain surface shader of the engine, `graphics3d.surfaceShader('terrain')`, draws the chunks of a terrain with up to 16 paint layers, of which each point blends its 8 strongest ones, as the [surface shaders guide](surfaces.md) explains for every surface. A `TerrainSurface3D` keeps the weights of the layers on the GPU in one texture array, four paint layers in the channels of each of its layers, writes again only the chunks that a brush painted and gives a material the array, the area it covers and how each layer looks: the size of its tile in meters, its roughness, its metallic share and the strength of its normals. The colors and normals of the layers are two texture arrays that the app gives the material as `terrain_colors` and `terrain_normals`, one layer of each array for each paint layer, with the height of the layer in the alpha channel of its colors. A ground without relief leaves `terrain_normals` out, and a layer without relief takes a `normalStrength` of `0`. The shader then reads no normal there, while a texture of flat normals costs as many lookups as one with relief and shows nothing for them. The colors light the ground as the base color of a material does, whether their texture holds `'srgb'` values, the default, or `'linear'` ones, and `update` reads the color space of the texture each time.

The surface hides what gives a terrain away. Layers blend by their heights where they meet, so stones show through sand before the sand covers them, instead of a smooth fade. The option `blendDepth` sets how wide that blend is: `0` gives a hard edge, and a larger value lets more of both layers show together. Steep slopes from `slopeStart` to `slopeFinish` take their textures along the three axes of the world, so cliffs show no stretched texels. Far ground from `farStart` to `farFinish` meters takes tiles `farScale` times larger, so the repeats fade with the distance, and a `stochasticCell` above 0 shifts the tiles of every layer at random over their whole size, one shift for each corner of a grid of that many meters, so a texture repeated over a valley shows no pattern.

```lua
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')
local terrain3d = require('haylen.terrain3d')

-- One layer of the array for each paint layer, grass and then rock, each a color with its height in alpha.
local colors = graphics.newTexture(4, 4, {kind = 'array', layers = 2, dynamic = true, filter = 'linear'})
colors:update(string.rep(string.char(70, 120, 40, 60), 16), {layer = 0})
colors:update(string.rep(string.char(110, 105, 100, 200), 16), {layer = 1})

local ground = graphics3d.newMaterial({shader = graphics3d.surfaceShader('terrain')})
ground:set('terrain_colors', colors)
local surface = terrain3d.newSurface({layers = {{tile = 4}, {tile = 8, roughness = 0.7}}, stochasticCell = 6})

function Scene:update(dt)
    surface:update(meadow, ground)
end
```

The `terrain3d` component of a node keeps such a surface for each tile by itself, so an app gives it only the material with its texture arrays, and the look of the layers as its properties. The textures tile by the meters from the first sample of the terrain, which the meshes hold in `uv0`. So the pattern, with the shifts of the stochastic tiling, stays in its place on the ground when the terrain or the origin of the world moves.

## Physics and navigation

The property `collider` of the component of a node keeps the colliders of the ground by itself. In an app that [removes 3D physics](../core/plugins.md#optional-built-in-plugins), the ground draws as before and collides with nothing. An app without the component makes the body: a terrain becomes the heightfield shape of 3D physics with the same triangles and holes, for a static body. It also adds its triangles to the geometry that a navigation mesh bakes from, in an area of its own when the app wants a cost for walking on it.

```lua
local nodes = require('haylen.nodes')
local physics3d = require('haylen.physics3d')
local navigation3d = require('haylen.navigation3d')
local terrain3d = require('haylen.terrain3d')

local hills = terrain3d.newTerrain({resolution = 65, size = 64, chunkCells = 8})
local nodesWorld = nodes.newWorld()
local world = physics3d.world(nodesWorld)
world:addBody({type = 'static', shape = hills:newCollisionShape()})

local level = navigation3d.newSourceGeometry()
hills:addTo(level)
```

## Streaming large worlds

One terrain holds at most 2049 samples on a side. A larger world is a grid of tiles, each one a terrain of the same options, and `TerrainTiles3D` keeps only the tiles around the viewer. Every update lists the tiles to load, nearest first, and the tiles it let go. The app reads each tile wherever it keeps it, such as a file that it reads asynchronously, and places it once it is ready. A tile that the streaming let go while it loaded is no longer wanted, and the app checks `isWanted` before it places a tile.

Tiles side by side share the samples of their edges, and a tile takes the edge samples of the tiles already placed, so the ground never steps at a seam. The level of detail of the tiles picks their chunks together, so chunks of different tiles also meet without cracks.

```lua
local async = require('async')
local assets = require('haylen.assets')
local terrain3d = require('haylen.terrain3d')

local land = terrain3d.newTiles({tile = {resolution = 257, size = 256, height = 80}, loadRadius = 600, unloadRadius = 800})

local function stream(viewer)
    local changes = land:update(viewer)
    for _, key in ipairs(changes.wanted) do
        async.spawn(function()
            local bytes = assert(assets.bytesAsync('terrain/' .. key.column .. '-' .. key.row .. '.r16'):await())
            if land:isWanted(key.column, key.row) then
                local tile = land:newTile(key.column, key.row)
                tile:setHeights(bytes)
                land:place(key.column, key.row, tile)
            end
        end)
    end
end

stream({0, 0, 0})
```

The component of a node takes the grid with `terrain3d.setTiles(component, land)`, and draws and collides with the tiles as they come and go.

### Sources of tiles

A source brings the ground of a large world in a form of its own, such as the files of a survey, the format of a studio or a generator. Its name lets any app stream it. A stream asks the source for the tiles around the viewer, and the source fills them on the worker threads, so reading and computing them never holds up a frame. Lua never runs on those threads, so a plugin or C++ code brings the source and a script names it:

```lua
local land = terrain3d.newTiles({tile = {resolution = 257, size = 256, height = 80}, loadRadius = 600, unloadRadius = 800})
local stream = terrain3d.newStream(land, {source = 'ocean-kit.sea-floor', owner = self})
stream:on('failed', function(tile)
    print('No ground at ' .. tile.column .. ', ' .. tile.row .. '. ' .. tile.error)
end, {owner = self})

function Scene:update(dt)
    stream:update(self.boat.position)
end
```

The tile nearest to the viewer loads next, and the option `maxJobs` bounds how many load at once. A tile that the viewer left behind while it loaded is dropped. A tile that fails stays out until the viewer left it behind and comes back, while the others go on. When the plugin of the source goes away, the tiles that stand stay, and the others wait until a source of that name is there again.

A plugin of any language that calls C adds a source to the registry `haylen.terrain3d.TileSources3D` of the [plugin contract](../tools/contract.md). Its function `fill` takes the place of the tile, the options of its terrain and a view of each kind of sample, and writes the kinds that it has. This source of an engine part makes a sea floor out of waves:

```cpp
#include <cmath>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/3d/terrain/TileSource3DProvider.hpp"
#include "haylen/platform/DataViewsClient.hpp"

class SeaFloor final : public haylen::terrain3d::TileSource3DProvider {
  public:
    using Terrains = haylen::terrain3d::Terrains3DClient;

    explicit SeaFloor(haylen::platform::DataViewsClient memory) : views(memory) {}

    // Workers call it, several at once, so it keeps nothing of a tile.
    void fill(std::int32_t, std::int32_t, const Terrains::Options& tile, const Terrains::Samples& samples) override {
        const float spacing = tile.size / static_cast<float>(tile.resolution - 1);
        std::vector<float> heights;
        for (std::uint32_t row = 0; row < tile.resolution; ++row) {
            for (std::uint32_t column = 0; column < tile.resolution; ++column) {
                const float x = tile.position.x + static_cast<float>(column) * spacing;
                const float z = tile.position.z + static_cast<float>(row) * spacing;
                heights.push_back(-30.0F + 4.0F * std::sin(x * 0.02F) * std::cos(z * 0.015F));
            }
        }

        views.write(samples.heights, 0, std::as_bytes(std::span(heights)));
    }

  private:
    haylen::platform::DataViewsClient views;
};
```

The plugin adds it as it starts, with `sources.add("ocean-kit.sea-floor", seaFloor.getClient(), owner)`. The call that removes it, or the end of its owner, returns once no worker is inside it.

An app in C++ writes a `terrain3d::TileSource3D`, whose `fill` takes the terrain of the tile itself, and hands it to a `terrain3d::TerrainStream3D`, or adds it by name to `Terrain3DPlugin::getTileSources` for its scripts:

<!-- example
void example(haylen::core::Engine& engine, const std::shared_ptr<haylen::terrain3d::TerrainTiles3D>& land, haylen::math::Vec3 viewer)
-->
```cpp
#include "haylen/3d/terrain/TerrainStream3D.hpp"

class Plateaus final : public haylen::terrain3d::TileSource3D {
  public:
    void fill(haylen::terrain3d::TerrainTiles3D::Key key, haylen::terrain3d::Terrain3D& tile) override {
        const std::vector<float> heights(tile.getHeights().size(), static_cast<float>((key.column + key.row) % 3) * 5.0F);
        tile.setHeights(heights);
    }
};

const auto stream = std::make_unique<haylen::terrain3d::TerrainStream3D>(engine.getJobs(), land, std::make_shared<Plateaus>(), haylen::terrain3d::TerrainStream3D::Options{});
stream->update(viewer);
```

What stands on the ground, such as houses, props and bodies, streams as the [cells of a world](world-cells.md).

In a [large world](world-cells.md) whose origin moves, a grid without the component of a node moves with it through its `position`, and so does the `position` of a terrain that stands alone. The chunks that already draw are instances of the render world, which move by themselves.

```lua
local events = require('haylen.events')

events.on('originShifted', function(event)
    land.position = event.offset:rebase(land.position)
end, {owner = self})
```

## Costs

A height query or a normal reads three samples. A ray cast walks only the cells under the ray, and the selection of chunks visits the quadtree once and keeps its storage between calls in C++, so picking the same chunks again allocates nothing. Building the mesh of a chunk reads its samples once, and brushes update only the chunks that hold the samples they changed. The command `haylen engine bench --suite terrain3d` times each of these parts on a terrain of 1025 samples on a side, as the [benchmarks of the build guide](../tools/build.md#engine-bench) list.

From C++, `Terrain3D::readRegion` and `writeRegion` copy blocks of samples, and `applyBrush` and `writeRegion` take an edit to fill for a caller that undoes. The component is of the type `terrain3d::Terrain3DPlugin::getTerrainType`, whose plugin gives a component its terrain, tiles and material with `setTerrain`, `setTiles` and `setMaterial`. The other parts are `terrain3d::Terrain3D`, `terrain3d::TerrainLod3D`, `terrain3d::TerrainScatter3D`, `terrain3d::TerrainTiles3D` and `terrain3d::TerrainStream3D`.

```cpp
#include "haylen/3d/terrain/Terrain3D.hpp"
#include "haylen/3d/terrain/TerrainLod3D.hpp"

haylen::terrain3d::Terrain3D ground({.resolution = 257, .size = 256.0F});
const haylen::terrain3d::TerrainLod3D::Tile tiles[] = {{.terrain = &ground, .column = 0, .row = 0}};
haylen::terrain3d::TerrainLod3D lod;
for (const haylen::terrain3d::TerrainLod3D::Chunk& chunk : lod.select(tiles, {128.0F, 20.0F, 128.0F}, {})) {
    const haylen::graphics3d::MeshData3D mesh = haylen::terrain3d::TerrainLod3D::buildMesh(tiles, chunk);
}
```
