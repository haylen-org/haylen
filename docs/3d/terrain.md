# ⛰️ Terrain

This guide explains the terrains of `haylen.terrain3d`: what a terrain holds, how its level of detail draws far ground with few triangles and no cracks, how brushes edit it, how it becomes ground for physics and navigation, how density maps place grass and rocks, and how tiles stream a world too large for one terrain. The [reference](../lua-api/terrain3d.md) lists every function and option.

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

## Holes

A hole at a sample removes the triangles that touch it, from the queries, the meshes, physics and navigation alike, which opens the ground for caves and tunnels. A ray that falls into a hole goes on, and a height query there answers `nil`.

```lua
local terrain3d = require('haylen.terrain3d')

local hill = terrain3d.newTerrain({resolution = 65, size = 64, chunkCells = 8})
hill:applyBrush({kind = 'hole', center = {32, 0, 32}, radius = 3})
print(hill:heightAt(32, 32)) -- nil
```

## Level of detail

Drawing every cell of a large terrain wastes the GPU on ground far away. The level of detail splits the terrain into a quadtree of chunks. The smallest chunks, at level 0, take every sample, and each level above doubles the side of a chunk and takes every second sample, so every chunk has the same count of triangles. A chunk splits into four while the viewer is closer to it than `lodDistance` times its side, which gives small chunks near the viewer and large ones far away.

Where a small chunk meets a large one, the large chunk has half the vertices on that edge. The selection keeps chunks that touch within one level of each other, and marks in `stitches` the edges that meet a coarser chunk. The mesh of such an edge places its extra vertices on the straight line between the samples that the coarser chunk keeps, so the two chunks share the same edge and no crack opens between them.

Each chunk carries a `revision`. An app keeps the mesh of each chunk and builds it again only when the revision grows, such as after a brush.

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

Every brush returns an edit that holds what the samples were before. Undoing an edit returns the edit that redoes it, so an editor keeps two stacks of edits.

```lua
local terrain3d = require('haylen.terrain3d')

local island = terrain3d.newTerrain({resolution = 129, size = 128, chunkCells = 16})
local undoStack, redoStack = {}, {}
undoStack[#undoStack + 1] = island:applyBrush({kind = 'raise', center = {64, 0, 64}, radius = 12, strength = 3})
undoStack[#undoStack + 1] = island:applyBrush({kind = 'smooth', center = {64, 0, 64}, radius = 14, strength = 0.5})

redoStack[#redoStack + 1] = island:undo(table.remove(undoStack))
```

## Paint layers and density maps

Each sample keeps a weight for every paint layer, such as grass, rock, sand and snow, and the weights of a sample add up to 255. Painting one layer takes its share from the others, so the surface always shows one full mix. The terrain surface shader blends the textures of the layers by these weights.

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

The terrain surface shader of the engine, `graphics3d.surfaceShader('terrain')`, draws the chunks of a terrain with up to 8 of its paint layers, as the [surface shaders guide](surfaces.md) explains for every surface. A `TerrainSurface3D` keeps the weights of the layers on the GPU in two images, four layers in each, writes them again only when the terrain changed and gives a material the images, the area they cover and how each layer looks: the size of its tile in meters, its roughness, its metallic share and the strength of its normals. The colors and normals of the layers are two texture arrays that the app gives the material as `terrain_colors` and `terrain_normals`, one layer of each array for each paint layer, with the height of the layer in the alpha channel of its colors. The colors light the ground as the base color of a material does, whether their texture holds `'srgb'` values, the default, or `'linear'` ones, and `update` reads the color space of the texture each time.

The surface hides what gives a terrain away. Layers blend by their heights where they meet, over `blendDepth` meters, so stones show through sand before the sand covers them, instead of a smooth fade. Steep slopes from `slopeStart` to `slopeFinish` take their textures along the three axes of the world, so cliffs show no stretched texels. Far ground from `farStart` to `farFinish` meters takes tiles `farScale` times larger, so the repeats fade with the distance, and a `stochasticCell` above 0 samples each tile at shifted places of a grid of that many meters, so a texture repeated over a valley shows no pattern.

```lua
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')
local terrain3d = require('haylen.terrain3d')

-- One layer of each array for each paint layer, grass and then rock, each a color with its height in alpha and a flat normal.
local colors = graphics.newTexture(4, 4, {kind = 'array', layers = 2, dynamic = true, filter = 'linear'})
local normals = graphics.newTexture(4, 4, {kind = 'array', layers = 2, dynamic = true, filter = 'linear', colorSpace = 'linear'})
colors:update(string.rep(string.char(70, 120, 40, 60), 16), {layer = 0})
colors:update(string.rep(string.char(110, 105, 100, 200), 16), {layer = 1})
for layer = 0, 1 do
    normals:update(string.rep(string.char(128, 128, 255, 255), 16), {layer = layer})
end

local ground = graphics3d.newMaterial({shader = graphics3d.surfaceShader('terrain')})
ground:set('terrain_colors', colors)
ground:set('terrain_normals', normals)
local surface = terrain3d.newSurface({layers = {{tile = 4}, {tile = 8, roughness = 0.7}}, stochasticCell = 6})

function scene:update(dt)
    surface:update(meadow, ground)
end
```

## Physics and navigation

A terrain becomes the heightfield shape of 3D physics with the same triangles and holes, for a static body. It also adds its triangles to the geometry that a navigation mesh bakes from, in an area of its own when the app wants a cost for walking on it.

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

What stands on the ground, such as houses, props and bodies, streams as the [cells of a world](world-cells.md).

In a [large world](world-cells.md) whose origin moves, the grid moves with it through its `position`, and so does the `position` of a terrain that stands alone. The chunks that already draw are instances of the render world, which move by themselves.

```lua
events.on('originShifted', function(event)
    land.position = event.offset:rebase(land.position)
end, {owner = self})
```

## Costs

A height query or a normal reads three samples. A ray cast walks only the cells under the ray, and the selection of chunks visits the quadtree once and keeps its storage between calls in C++, so picking the same chunks again allocates nothing. Building the mesh of a chunk reads its samples once, and brushes update only the chunks that hold the samples they changed. The command `haylen engine bench --suite terrain` times each of these parts on a terrain of 1025 samples on a side, as the [benchmarks of the build guide](../tools/build.md#engine-bench) list.

From C++, the same parts are `terrain3d::Terrain3D`, `terrain3d::TerrainLod3D`, `terrain3d::TerrainScatter3D` and `terrain3d::TerrainTiles3D`.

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
