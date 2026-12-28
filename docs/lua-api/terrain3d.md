# 📖 `haylen.terrain3d`

The module `haylen.terrain3d` makes terrains of heights in meters, answers heights, normals and rays on them, edits them with brushes that can be undone, draws them at the nodes of a scene, picks the chunks that draw them for a viewer, turns them into the shapes of 3D physics and the geometry of navigation, places instances by density maps and streams the tiles of large worlds. It also builds levels out of tiles in the cells of a 3D grid. The [terrain guide](../3d/terrain.md) and the [guide of tile maps](../3d/tile-maps.md) explain how the parts fit together.

```lua
local terrain3d = require('haylen.terrain3d')
```

## Functions

The module has these functions. Each one is described in the section of what it makes.

| Function | Returns | Section |
| --- | --- | --- |
| [`terrain3d.newTerrain(options)`](#terrain3dnewterrainoptions) | A terrain | [Terrain3D](#terrain3d) |
| [`terrain3d.newTiles(options)`](#terrain3dnewtilesoptions) | The tiles of a large terrain | [TerrainTiles3D](#terraintiles3d) |
| [`terrain3d.newStream(tiles, options)`](#terrain3dnewstreamtiles-options) | A stream that loads the tiles from a source | [TerrainStream3D](#terrainstream3d) |
| [`terrain3d.newSurface(options)`](#terrain3dnewsurfaceoptions) | The surface that paints a terrain | [TerrainSurface3D](#terrainsurface3d) |
| [`terrain3d.setTerrain(component, terrain)`](#terrain3dsetterraincomponent-terrain) | Nothing | [Terrains of nodes](#terrains-of-nodes) |
| [`terrain3d.setTiles(component, tiles)`](#terrain3dsettilescomponent-tiles) | Nothing | [Terrains of nodes](#terrains-of-nodes) |
| [`terrain3d.setMaterial(component, material)`](#terrain3dsetmaterialcomponent-material) | Nothing | [Terrains of nodes](#terrains-of-nodes) |
| [`terrain3d.terrain(component)`](#terrain3dterraincomponent-and-terrain3dtilescomponent) | The terrain of a component, or `nil` | [Terrains of nodes](#terrains-of-nodes) |
| [`terrain3d.tiles(component)`](#terrain3dterraincomponent-and-terrain3dtilescomponent) | The tiles of a component, or `nil` | [Terrains of nodes](#terrains-of-nodes) |
| [`terrain3d.material(component)`](#terrain3dmaterialcomponent) | The material of a component | [Terrains of nodes](#terrains-of-nodes) |
| [`terrain3d.bodies(component)`](#terrain3dbodiescomponent) | The bodies of the colliders of a component | [Terrains of nodes](#terrains-of-nodes) |
| [`terrain3d.newTileset(tiles)`](#terrain3dnewtilesettiles) | A library of tiles | [Tileset3D](#tileset3d) |
| [`terrain3d.newTileMap(options)`](#terrain3dnewtilemapoptions) | A map of tiles | [TileMap3D](#tilemap3d) |
| [`terrain3d.tileOrientation(rotation)`](#terrain3dtileorientationrotation-and-terrain3dtilerotationturns-up) | The turns and the side of the nearest orientation | [TileMap3D](#tilemap3d) |
| [`terrain3d.tileRotation(turns, up)`](#terrain3dtileorientationrotation-and-terrain3dtilerotationturns-up) | The `Quat` of an orientation | [TileMap3D](#tilemap3d) |
| [`terrain3d.setTileMap(component, map)`](#terrain3dsettilemapcomponent-map-and-terrain3dtilemapcomponent) | Nothing | [Tile maps of nodes](#tile-maps-of-nodes) |
| [`terrain3d.tileMap(component)`](#terrain3dsettilemapcomponent-map-and-terrain3dtilemapcomponent) | The tile map of a component, or `nil` | [Tile maps of nodes](#tile-maps-of-nodes) |

## Terrain3D

A `Terrain3D` is a square grid of heights. Samples count from 0 along x and z, like the coordinates of a grid, and the height of a sample is in meters above the `position` of the terrain. Paint layers and density maps count from 1, like a Lua array.

### terrain3d.newTerrain(options)

Makes a flat terrain. The table `options` takes these keys:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `resolution` | integer | `257` | Samples along each side, a power of two plus one from 3 to 2049. |
| `size` | number | `256` | Meters from the first sample to the last on each side. |
| `height` | number | `64` | Meters that a sample of 16 bits of 65535 reaches. |
| `position` | `Vec3` | `{0, 0, 0}` | The sample of the smallest x and z. |
| `chunkCells` | integer | `32` | Cells along each side of the smallest chunk that draws, a power of two from 2 to 256 and at most the cells of a side. |
| `layers` | integer | `1` | Paint layers, from 1 to 16. |
| `densityMaps` | integer | `0` | Density maps, from 0 to 16. |

Options out of their ranges raise a sentence that names the option, such as `The resolution of a terrain must be a power of two plus one from 3 to 2049, such as 257, and 100 is not.`

```lua
local terrain3d = require('haylen.terrain3d')

local island = terrain3d.newTerrain({resolution = 129, size = 256, height = 40, position = {-128, 0, -128}, layers = 4, densityMaps = 2})
print(island.spacing) -- 2.0
```

### terrain:setHeights(heights, options)

Takes every height, row by row from the smallest z. The heights are a float buffer or a list of numbers in meters, or bytes, such as a string read from a file or a data view, of samples of 16 bits or of floats of 32 bits in the byte order of the device. The table `options` takes `format`, `uint16` by default or `float32`, which says what the bytes hold. A count that is not the square of the resolution raises `A terrain of resolution <resolution> takes <count> heights, but it was given <count>.`

```lua
local terrain3d = require('haylen.terrain3d')

local hill = terrain3d.newTerrain({resolution = 3, size = 2, height = 10, chunkCells = 2})
hill:setHeights(string.pack('<' .. string.rep('I2', 9), 0, 0, 0, 0, 65535, 0, 0, 0, 0))
print(hill:sample(1, 1)) -- 10.0
```

### terrain:heights()

Returns every height in meters in a new float buffer.

```lua
local terrain3d = require('haylen.terrain3d')

print(#terrain3d.newTerrain({resolution = 17, size = 16, chunkCells = 4}):heights()) -- 289
```

### terrain:setWeights(bytes), terrain:setDensityValues(bytes) and terrain:setHoles(bytes)

Take the paint, the density maps or the holes of the whole terrain at once, as bytes in a string or a data view, sample by sample and row by row from the smallest z. The methods `terrain:weights()`, `terrain:densityValues()` and `terrain:holes()` return the same bytes as a string, so an editor saves a terrain with four calls: these three and [`terrain:heights`](#terrainheights).

- The weights hold one byte for each paint layer of a sample, layer 1 first. The weights of a sample share out 255 as they stand to each other, and a sample whose weights are all 0 shows layer 1.
- The density values hold one byte for each density map of a sample, map 1 first.
- The holes hold one byte for each sample, 0 for ground and any other value for a hole.

Another count raises `The <values> of a terrain of resolution <resolution> with <count> paint layers and <count> density maps take <count> bytes, but it was given <count>.`

```lua
local terrain3d = require('haylen.terrain3d')

local options = {resolution = 17, size = 16, chunkCells = 4, layers = 2, densityMaps = 1}
local painted = terrain3d.newTerrain(options)
painted:applyBrush({kind = 'paint', center = {8, 0, 8}, radius = 3, strength = 1, layer = 2})
local copy = terrain3d.newTerrain(options)
copy:setWeights(painted:weights())
copy:setHoles(painted:holes())
print(copy:weight(2, 8, 8)) -- 255
```

### terrain:sample(column, row) and terrain:setSample(column, row, meters)

Read and write the height of one sample. A sample past the grid raises `A terrain of resolution <resolution> has samples from 0 to <last> on each side, so it has no sample at column <column> and row <row>.`

```lua
local terrain3d = require('haylen.terrain3d')

local field = terrain3d.newTerrain({resolution = 17, size = 16, chunkCells = 4})
field:setSample(8, 8, 3)
print(field:sample(8, 8)) -- 3.0
```

### terrain:setHole(column, row, hole) and terrain:isHole(column, row)

Cut a hole at a sample, or close it with `hole` set to `false`. The triangles with a hole at one of their corners are missing from the queries, the meshes, the physics shape and the navigation geometry.

```lua
local terrain3d = require('haylen.terrain3d')

local field = terrain3d.newTerrain({resolution = 17, size = 16, chunkCells = 4})
field:setHole(4, 4)
print(field:isHole(4, 4), field.holeCount) -- true 1
```

### terrain:heightAt(x, z) and terrain:normalAt(x, z)

Return the height and the normal of the surface at a point of x and z in meters, or `nil` outside the terrain or over a hole. Each cell splits into two triangles along the diagonal from its corner of the smallest x and z, the triangles of the physics shape.

```lua
local terrain3d = require('haylen.terrain3d')

local field = terrain3d.newTerrain({resolution = 17, size = 16, chunkCells = 4})
print(field:heightAt(3.5, 7), field:normalAt(3.5, 7)) -- 0.0 Vec3(0.0, 1.0, 0.0)
```

### terrain:raycast(ray)

Returns the first hit of the `Ray3D` on the terrain as `{point, normal, distance, fraction}`, or `nil`.

```lua
local m = require('haylen.math')
local terrain3d = require('haylen.terrain3d')

local field = terrain3d.newTerrain({resolution = 17, size = 16, chunkCells = 4})
print(field:raycast(m.ray3d({8, 10, 8}, {0, -1, 0})).distance) -- 10.0
```

### terrain:applyBrush(options)

Applies a brush. With `undo = true` it returns a `TerrainEdit3D` with what the samples held before, which [`terrain:undo`](#terrainundoedit) writes back, and otherwise nothing. The table `options` takes these keys:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `kind` | string | `raise` | `raise`, `lower`, `smooth`, `flatten`, `paint`, `density`, `hole` or `fill`. |
| `center` | `Vec3` | `{0, 0, 0}` | The middle of the brush, whose `x` and `z` it uses. |
| `radius` | number | `4` | Meters of the circle of the brush. |
| `strength` | number | `0.5` | Meters for `raise` and `lower`, a share from 0 to 1 for `smooth`, `flatten` and `paint` and from -1 to 1 for `density`, which lowers the map below 0. |
| `falloff` | number | `0.5` | The outer share of the radius that fades to nothing. |
| `target` | number | `0` | The height in the world that `flatten` moves toward. |
| `layer` | integer | `1` | The paint layer of `paint` or the density map of `density`. |
| `undo` | boolean | `false` | Whether the call returns the edit that undoes it, which copies the samples that the brush reaches. |

The weights of the paint layers of each sample add up to 255, so painting a layer takes its share from the others. The brushes `hole` and `fill` cut and close holes where at least half of the brush is left after its `falloff`, whatever its `strength`. A brush outside the terrain changes nothing, and its edit is empty. A brush for a layer that the terrain lacks raises `A brush paints one of the paint layers of the terrain, and this terrain has <count>.`

```lua
local terrain3d = require('haylen.terrain3d')

local field = terrain3d.newTerrain({resolution = 33, size = 32, chunkCells = 8, layers = 2})
local edit = field:applyBrush({kind = 'raise', center = {16, 0, 16}, radius = 3, strength = 1, falloff = 0, undo = true})
field:applyBrush({kind = 'paint', center = {16, 0, 16}, radius = 3, strength = 1, layer = 2})
print(field:sample(16, 16), edit.columns) -- 1.0 7
```

### terrain:readRegion(region)

Returns the samples of a block as a [`TerrainEdit3D`](#terrainedit3d). The table `region` takes the first sample `column` and `row`, counted from 0, and the count of samples `columns` and `rows`. A block that is empty or reaches past the terrain raises `A region of a terrain holds one sample at least and lies within its <count> samples on a side.`

```lua
local terrain3d = require('haylen.terrain3d')

local field = terrain3d.newTerrain({resolution = 33, size = 32, chunkCells = 8})
local block = field:readRegion({column = 4, row = 4, columns = 8, rows = 8})
print(#block:heights(), block.columns) -- 64 8
```

### terrain:writeRegion(options)

Writes the samples of a block. The table `options` takes these keys:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `column` and `row` | integer | `0` | The first sample of the block, counted from 0. |
| `columns` and `rows` | integer | required | The samples of the block on each side. |
| `heights` | [`FloatBuffer`](collections.md#floatbuffer) or list of numbers | none | The height of each sample in meters above the position of the terrain, row by row from the smallest z. |
| `weights` | bytes | none | One byte for each paint layer of a sample, as [`terrain:setWeights`](#terrainsetweightsbytes-terrainsetdensityvaluesbytes-and-terrainsetholesbytes) takes them. |
| `densityValues` | bytes | none | One byte for each density map of a sample. |
| `holes` | bytes | none | One byte for each sample, 0 for ground and any other value for a hole. |
| `undo` | boolean | `false` | Whether the call returns the `TerrainEdit3D` that undoes it, which copies the block. |

What the options leave out stays as it is. Every value is checked before a sample changes. A count that does not fit raises such as `The heights of this region of the terrain take 64 values, but it was given 60.`

```lua
local terrain3d = require('haylen.terrain3d')

local field = terrain3d.newTerrain({resolution = 33, size = 32, chunkCells = 8})
local edit = field:writeRegion({column = 4, row = 4, columns = 2, rows = 1, heights = {1.5, 2}, undo = true})
print(field:sample(5, 4)) -- 2.0
field:undo(edit)
print(field:sample(5, 4)) -- 0.0
```

### terrain:undo(edit)

Writes back the samples of an edit and returns the edit that undoes the undo. An edit of another terrain raises `The edit does not fit the samples, paint layers and density maps of this terrain. Undo an edit only on the terrain that made it.`

```lua
local terrain3d = require('haylen.terrain3d')

local field = terrain3d.newTerrain({resolution = 33, size = 32, chunkCells = 8})
local edit = field:applyBrush({kind = 'raise', center = {16, 0, 16}, strength = 2, undo = true})
local redo = field:undo(edit)
field:undo(redo)
print(field:sample(16, 16)) -- 2.0
```

### terrain:weight(layer, column, row), terrain:density(map, column, row) and terrain:setDensity(map, column, row, value)

Read the weight of a paint layer and read or write the value of a density map at a sample, whole numbers from 0 to 255.

```lua
local terrain3d = require('haylen.terrain3d')

local field = terrain3d.newTerrain({resolution = 17, size = 16, chunkCells = 4, layers = 2, densityMaps = 1})
field:setDensity(1, 4, 4, 200)
print(field:weight(1, 4, 4), field:density(1, 4, 4)) -- 255 200
```

### terrain:sampleDensity(map, x, z)

Returns the value of a density map at a point of x and z in meters, from 0 to 1 between its samples, and 0 outside the terrain.

```lua
local terrain3d = require('haylen.terrain3d')

local field = terrain3d.newTerrain({resolution = 17, size = 16, chunkCells = 4, densityMaps = 1})
field:setDensity(1, 4, 4, 255)
print(field:sampleDensity(1, 4, 4)) -- 1.0
```

### terrain:selectChunks(viewer, options)

Returns the chunks that draw the terrain for a viewer, a list of `{tile, level, column, row, stitches, finerEdges, bounds, revision, origin}`. Level 0 holds the smallest chunks. The `stitches` name the edges that meet a coarser chunk, 1 at the smallest x, 2 at the largest x, 4 at the smallest z and 8 at the largest z, the `finerEdges` name those that meet a finer one by the same numbers, the `bounds` are the box of the chunk, the `revision` is another number whenever anything that its mesh reads changed, the samples of the chunk, those one step around it or a tile beside it, so an app builds its mesh again only then, and the `origin` is where its mesh starts. The table `options` takes `lodDistance`, `2` by default: a chunk splits while the viewer is closer than that share of its side.

```lua
local terrain3d = require('haylen.terrain3d')

local field = terrain3d.newTerrain({resolution = 129, size = 128, chunkCells = 8})
local chunks = field:selectChunks({4, 10, 4}, {lodDistance = 2})
print(chunks[1].level >= 0) -- true
```

### terrain:newChunkMesh(chunk)

Builds the [`Mesh3D`](graphics3d.md#mesh3d) of a chunk on the GPU, with positions in meters from the `origin` of the chunk, normals, tangents, in `uv0` the meters of x and z from the first sample of the terrain, which stay as they are when it moves, and the place in the textures of the terrain in `uv1`. The odd vertices on a stitched edge lie on the line of the coarser chunk, so the chunks meet without cracks. A chunk that the terrain lacks raises `The terrain has no chunk of level <level> at column <column> and row <row>. Pass a chunk that "selectChunks" returned.`

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')
local nodes = require('haylen.nodes')
local terrain3d = require('haylen.terrain3d')

local field = terrain3d.newTerrain({resolution = 33, size = 32, chunkCells = 8})
local nodesWorld = nodes.newWorld()
local world = graphics3d.renderWorld(nodesWorld)
local ground = graphics3d.newMaterial({baseColor = {r = 0.35, g = 0.55, b = 0.25, a = 1}})
for _, chunk in ipairs(field:selectChunks({16, 8, 16})) do
    world:add({mesh = field:newChunkMesh(chunk), materials = {ground}, transform = m.compose(chunk.origin)})
end
```

### terrain:newCollisionShape(options)

Returns the heightfield [`CollisionShape3D`](physics3d.md#collisionshape3d) of the terrain, with its spacing, position and holes, for a static body. The shape belongs to the selected backend of 3D physics unless the `backend` of the table `options`, which is optional, names another.

```lua
local nodes = require('haylen.nodes')
local physics3d = require('haylen.physics3d')
local terrain3d = require('haylen.terrain3d')

local field = terrain3d.newTerrain({resolution = 33, size = 32, chunkCells = 8})
local nodesWorld = nodes.newWorld()
local world = physics3d.world(nodesWorld)
world:addBody({type = 'static', shape = field:newCollisionShape()})
```

### terrain:addTo(geometry, options)

Adds every triangle of the terrain to a [`SourceGeometry3D`](navigation3d.md#sourcegeometry3d) of a navigation mesh. The table `options` takes `area`, `ground` by default.

```lua
local navigation3d = require('haylen.navigation3d')
local terrain3d = require('haylen.terrain3d')

local field = terrain3d.newTerrain({resolution = 17, size = 16, chunkCells = 4})
local level = navigation3d.newSourceGeometry()
field:addTo(level, {area = 'grass'})
print(level.triangleCount) -- 512
```

### terrain:scatter(options)

Places instances by a density map and returns them in a float buffer, eight numbers for each: the position, the rotation as a quaternion `x`, `y`, `z`, `w` and the scale. The world splits into square cells, aligned to its origin so tiles agree, and each cell holds at most one instance at a random place, which stays where a draw falls under the density and the slope is gentle enough. The same options place the same instances on every platform. The table `options` takes these keys:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `map` | integer | `1` | The density map. |
| `spacing` | number | `1` | Meters of the side of a cell. |
| `seed` | integer | `1` | The seed of every cell. |
| `region` | `Box3D` | The whole terrain | The region on x and z. |
| `minScale` and `maxScale` | number | `1` | The range of the scale. |
| `maxSlope` | number | `math.pi / 2` | The steepest slope in radians. |
| `alignToNormal` | boolean | `false` | Whether an instance leans with the surface instead of standing up. |

A scatter of more than 16777216 cells raises `A scatter covers at most 16777216 cells. Scatter a smaller region or with a larger "spacing".`

```lua
local terrain3d = require('haylen.terrain3d')

local meadow = terrain3d.newTerrain({resolution = 33, size = 32, chunkCells = 8, densityMaps = 1})
meadow:applyBrush({kind = 'density', center = {16, 0, 16}, radius = 10, strength = 1})
local grass = meadow:scatter({map = 1, spacing = 0.5, seed = 4, minScale = 0.7, maxScale = 1.2})
print(#grass % 8) -- 0
```

### Terrain3D properties

| Property | Type | Access | Description |
| --- | --- | --- | --- |
| `resolution` | integer | read | Samples along each side. |
| `size` | number | read | Meters of each side. |
| `height` | number | read | Meters of a sample of 16 bits of 65535. |
| `position` | `Vec3` | read and write | The sample of the smallest x and z. Writing it moves the terrain and leaves its samples and the meshes of its chunks as they are, such as with the [origin of a large world](../3d/world-cells.md#what-the-app-moves-itself). |
| `spacing` | number | read | Meters between two samples. |
| `chunkCells` | integer | read | Cells of the side of the smallest chunk. |
| `layers` | integer | read | Paint layers. |
| `densityMaps` | integer | read | Density maps. |
| `bounds` | `Box3D` | read | The box around every sample. |
| `revision` | integer | read | Grows with every change of the heights, the holes, the paint and the density. |
| `holeCount` | integer | read | Samples that are holes. |
| `levelCount` | integer | read | Levels of chunks. |

```lua
local terrain3d = require('haylen.terrain3d')

local field = terrain3d.newTerrain({resolution = 33, size = 32, chunkCells = 8})
print(field.levelCount, field.bounds.max) -- 3 Vec3(32.0, 0.0, 32.0)
```

## Terrains of nodes

The `terrain3d` component of [3D nodes](nodes3d.md) draws a terrain at the place of its node, as the [terrain guide](../3d/terrain.md#terrains-of-nodes) explains. It picks the chunks for every view, builds their meshes off the frame thread and shows them once all of them are ready. Its terrain comes from the `.terrain3d` file that the property `terrain` names, or from code. The first sample of the terrain lies at the world position of the node, and the rotation and the scale of the node leave the terrain as it is. A component of another type raises `This call needs a component of the type "terrain3d".`

| Property | Type | Default | Description |
| --- | --- | --- | --- |
| `terrain` | string | `''` | The package path of a [`.terrain3d` file](#terrain-files). Every component edits a copy of its own. |
| `material` | string | `''` | The package path of a `.material3d` file. Without one, the terrain draws with a plain white material. |
| `lodDistance` | number | `2` | A chunk splits while a viewer is closer than that share of its side. |
| `layers` | integer | every layer | The layers of the render world that the terrain is in, for the cameras that show only some. |
| `castsShadows` | boolean | `true` | Whether the terrain casts shadows. |
| `visible` | boolean | `true` | Whether the terrain draws. |
| `blendDepth`, `slopeStart`, `slopeFinish`, `farStart`, `farFinish`, `farScale`, `stochasticCell` | number | as [`terrain3d.newSurface`](#terrain3dnewsurfaceoptions) | How a material of the terrain surface shader blends and tiles the paint layers. |
| `layerTiles`, `layerRoughness`, `layerMetallic`, `layerNormalStrength` | list of numbers | `{}` | The look of each paint layer in order, as the `layers` of [`terrain3d.newSurface`](#terrain3dnewsurfaceoptions). A layer past the end of a list takes the default. |
| `collider` | boolean | `false` | Whether the terrain collides in the physics world of its node. |
| `friction` and `restitution` | number | `0.6` and `0` | The friction and the bounce of the collider. |

```lua
local graphics3d = require('haylen.graphics3d')
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')
local terrain3d = require('haylen.terrain3d')

local tree = nodes3d.tree(nodes.newWorld())
local ground = tree:add({name = 'ground', position = {-64, 0, -64}}):addComponent('terrain3d', {collider = true})
local hills = terrain3d.newTerrain({resolution = 129, size = 128, chunkCells = 16})
terrain3d.setTerrain(ground, hills)
terrain3d.setMaterial(ground, graphics3d.newMaterial({baseColor = {r = 0.35, g = 0.55, b = 0.25, a = 1}}))
hills:applyBrush({kind = 'raise', center = {0, 0, 0}, radius = 30, strength = 12, falloff = 1})
```

### terrain3d.setTerrain(component, terrain)

Gives the component a terrain in place of the ground that it had, or takes it away with `nil`, and moves the terrain to its node. The app goes on editing the terrain, and the component shows and collides with every change. Saving the node leaves the terrain out. A terrain lies at the place of one node, so one that another component of the tree holds raises `Another "terrain3d" component holds this terrain. Give each component a terrain of its own, since it lies at the place of its node.`

### terrain3d.setTiles(component, tiles)

Gives the component the tiles of a large terrain in the same way. The first sample of the tile at column 0 and row 0 lies at the node, and the app goes on streaming the tiles with [`tiles:update`](#tilesupdateviewer).

### terrain3d.setMaterial(component, material)

Gives the component a material in place of the file of its property `material`. A material of the terrain surface shader gives the look of the layers, and the component paints the weights of each tile on a copy of it that follows its changes, so the app needs no `TerrainSurface3D`. The chunks then move to the shape of the next level before it shows, as the [guide](../3d/terrain.md#level-of-detail) explains, and `uv1` of their meshes carries that travel instead of the place in the textures, which the shader takes from the world.

### terrain3d.terrain(component) and terrain3d.tiles(component)

Return the terrain or the tiles that the component holds, or `nil`.

### terrain3d.material(component)

Returns the material that the component draws with.

### terrain3d.bodies(component)

Returns the list of the static [bodies](physics3d.md#body3d) of the colliders of a `terrain3d` component, one for each tile, or of a [`tileMap3d` component](#tile-maps-of-nodes), such as to give them a category. The list is empty until the frame after the component asks for a collider. A component of another type raises `The bodies of colliders belong to components of the types "terrain3d" and "tileMap3d".`

## Terrain files

A `.terrain3d` file is a JSON object that loads as the asset type `terrain3d`. The heights and the other values of the samples lie in files of their own, whose names are relative to the folder of the `.terrain3d` file.

| Key | Type | Default | Description |
| --- | --- | --- | --- |
| `resolution`, `size`, `height`, `chunkCells`, `layers`, `densityMaps` | number | as [`terrain3d.newTerrain`](#terrain3dnewterrainoptions) | The options of the terrain. |
| `heights` | string | none | The file of the heights. The terrain is flat without one. |
| `format` | string | `uint16` | What the file of the heights holds, `uint16` or `float32`, as [`terrain:setHeights`](#terrainsetheightsheights-options) takes them. |
| `holes`, `weights`, `densityValues` | string | none | The files of the bytes that [`terrain:setHoles`, `terrain:setWeights` and `terrain:setDensityValues`](#terrainsetweightsbytes-terrainsetdensityvaluesbytes-and-terrainsetholesbytes) take. |

```json
{"resolution": 513, "size": 1024, "height": 120, "layers": 4, "heights": "valley.r16", "weights": "valley.weights"}
```

Options and files that do not fit raise `The terrain "<path>" does not load. <reason>`

## TerrainEdit3D

A `TerrainEdit3D` holds the samples of a region: those that [`terrain:readRegion`](#terrainreadregionregion) read, or what a brush or a write found before it changed them. The method [`terrain:undo`](#terrainundoedit) writes them back.

### TerrainEdit3D properties

| Property | Type | Access | Description |
| --- | --- | --- | --- |
| `column` and `row` | integer | read | The first sample of the region of the edit. |
| `columns` and `rows` | integer | read | The samples of the region on each side, 0 for an empty edit. |

### edit:heights(), edit:weights(), edit:densityValues() and edit:holes()

Return the samples of the region, row by row from the smallest z, in the forms that [`terrain:writeRegion`](#terrainwriteregionoptions) takes: the heights in meters above the position of the terrain in a new float buffer, and the others as bytes in a string.

```lua
local terrain3d = require('haylen.terrain3d')

local field = terrain3d.newTerrain({resolution = 33, size = 32, chunkCells = 8})
print(field:applyBrush({center = {100, 0, 100}, undo = true}).columns) -- 0

local corner = field:readRegion({column = 0, row = 0, columns = 4, rows = 2})
print(#corner:heights()) -- 8
```

## TerrainTiles3D

A `TerrainTiles3D` is a large world of terrain tiles on a grid, which streams the tiles around a viewer. The tile at column 0 and row 0 lies at the `position` of the tile options, and each tile lies `size` meters from its neighbors.

### terrain3d.newTiles(options)

Makes the tiles. The table `options` takes `tile`, the [options of a terrain](#terrain3dnewterrainoptions) that every tile shares, `loadRadius`, `512` by default, within which a tile loads, and `unloadRadius`, `768` by default, past which it goes. An unload radius below the load radius raises `The "loadRadius" of terrain tiles is a finite number of meters from 0 on, and their "unloadRadius" is at least as large.`

```lua
local terrain3d = require('haylen.terrain3d')

local land = terrain3d.newTiles({tile = {resolution = 129, size = 128, height = 60}, loadRadius = 200, unloadRadius = 300})
print(land.tileCount) -- 0
```

### tiles:update(viewer)

Brings the tiles up to date with the viewer and returns `{wanted, released}`, lists of `{column, row}`. The wanted tiles come nearest first, and the streaming waits for each of them once. The released tiles are those it let go, placed or waited for.

```lua
local terrain3d = require('haylen.terrain3d')

local land = terrain3d.newTiles({tile = {resolution = 17, size = 16, chunkCells = 4}, loadRadius = 10, unloadRadius = 20})
print(#land:update({8, 0, 8}).wanted) -- 5
```

### tiles:newTile(column, row) and tiles:place(column, row, terrain)

Make the terrain of a tile with the options of its place, and place it once the app filled it, such as from a file that it read asynchronously. A tile takes the heights of the edges that it shares with the tiles already placed, so the tiles meet. A tile that the streaming does not wait for raises `The terrain tiles do not wait for the tile at column <column> and row <row>, which is placed or was let go while it loaded.`

```lua
local terrain3d = require('haylen.terrain3d')

local land = terrain3d.newTiles({tile = {resolution = 17, size = 16, chunkCells = 4}, loadRadius = 10, unloadRadius = 20})
for _, key in ipairs(land:update({8, 0, 8}).wanted) do
    local tile = land:newTile(key.column, key.row)
    tile:applyBrush({kind = 'raise', center = {key.column * 16 + 8, 0, key.row * 16 + 8}, radius = 6})
    land:place(key.column, key.row, tile)
end
print(land.tileCount) -- 5
```

### tiles:find(column, row) and tiles:isWanted(column, row)

Return the terrain of a placed tile, or `nil`, and whether the streaming waits for a tile.

```lua
local terrain3d = require('haylen.terrain3d')

local land = terrain3d.newTiles({tile = {resolution = 17, size = 16, chunkCells = 4}, loadRadius = 10, unloadRadius = 20})
land:update({8, 0, 8})
print(land:find(0, 0), land:isWanted(0, 0)) -- nil true
```

### tiles:heightAt(x, z), tiles:normalAt(x, z) and tiles:raycast(ray)

Answer as the methods of a terrain do, over every placed tile.

```lua
local m = require('haylen.math')
local terrain3d = require('haylen.terrain3d')

local land = terrain3d.newTiles({tile = {resolution = 17, size = 16, chunkCells = 4}, loadRadius = 10, unloadRadius = 20})
for _, key in ipairs(land:update({8, 0, 8}).wanted) do
    land:place(key.column, key.row, land:newTile(key.column, key.row))
end
print(land:heightAt(20, 4), land:raycast(m.ray3d({20, 5, 4}, {0, -1, 0})).distance) -- 0.0 5.0
```

### tiles:selectChunks(viewer, options) and tiles:newChunkMesh(chunk)

Pick the chunks of every placed tile together, so the chunks of tiles side by side also meet without cracks, and build the mesh of a chunk, as the methods of a terrain do. The `tile` of each chunk names the place of its tile.

```lua
local terrain3d = require('haylen.terrain3d')

local land = terrain3d.newTiles({tile = {resolution = 17, size = 16, chunkCells = 4}, loadRadius = 10, unloadRadius = 20})
for _, key in ipairs(land:update({8, 0, 8}).wanted) do
    land:place(key.column, key.row, land:newTile(key.column, key.row))
end
local chunks = land:selectChunks({8, 4, 8})
local mesh = land:newChunkMesh(chunks[1])
print(chunks[1].tile.column ~= nil, mesh.vertexCount) -- true 25
```

### TerrainTiles3D properties

| Property | Type | Access | Description |
| --- | --- | --- | --- |
| `position` | `Vec3` | read and write | The place of the tile at column 0 and row 0. Writing it moves the grid with its placed tiles, such as with the [origin of a large world](../3d/world-cells.md#what-the-app-moves-itself), and a tile that still loads takes its place as `tiles:place` gets it. |
| `tileCount` | integer | read | The placed tiles. |

```lua
local terrain3d = require('haylen.terrain3d')

local land = terrain3d.newTiles({tile = {resolution = 17, size = 16, chunkCells = 4}, loadRadius = 10, unloadRadius = 20})
print(land.tileCount) -- 0
```

## TerrainStream3D

A `TerrainStream3D` loads the tiles of a `TerrainTiles3D` around a viewer from a source, which a plugin or C++ code brings and which fills the tiles on the worker threads. The [terrain guide](../3d/terrain.md#sources-of-tiles) shows how to write one. For tiles that a script reads itself, use [`tiles:update`](#tilesupdateviewer) instead.

### terrain3d.newStream(tiles, options)

Returns a stream of the tiles, which it alone updates from then on. The table `options` takes these keys:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `source` | string | required | The name that the source was added under, such as `'ocean-kit.sea-floor'`. A name that no source has raises `No source of terrain tiles is named "<name>". Add the plugin that brings it to "plugins" in "haylen.json".` |
| `maxJobs` | integer | `4` | The most tiles that load at once, from 1 to 64. |
| `owner` | object | the default owner | The owner whose end destroys the stream. |

```lua
local terrain3d = require('haylen.terrain3d')

local land = terrain3d.newTiles({tile = {resolution = 257, size = 256}, loadRadius = 600, unloadRadius = 800})
local stream = terrain3d.newStream(land, {source = 'ocean-kit.sea-floor', owner = self})
```

### stream:update(viewer)

Lets go of the tiles far behind the viewer and starts to load those that it came near, the nearest first. Call it in every frame. An update that changes no tile costs next to nothing.

```lua
function Scene:update(dt)
    stream:update(self.boat.position)
end
```

### stream:on(event, listener, options)

Listens to what happens to the tiles and returns a `Connection`. The optional table `options` takes `owner`, which ends the listener with its owner. Without one, the listener takes the default owner.

```lua
stream:on('failed', function(tile)
    print(tile.column, tile.row, tile.error)
end, {owner = self})
```

### stream:destroy()

Ends the stream. The tiles that stand stay in the `TerrainTiles3D`, and those that load are dropped. The stream also ends with its owner.

```lua
stream:destroy()
```

### TerrainStream3D properties

| Property | Type | Access | Description |
| --- | --- | --- | --- |
| `destroyed` | boolean | read | Whether the stream ended. |
| `pendingCount` | integer | read | The tiles near the viewer that did not arrive yet, without those that failed. A loading screen waits until it is 0. |
| `tiles` | `TerrainTiles3D` | read | The tiles that the stream loads. |

### Events of the stream

The listener receives one table with the `column` and the `row` of the tile.

| Event | When |
| --- | --- |
| `failed` | The source did not fill the tile, for the reason in `error`. The log tells it too. The tile stays out until the viewer left it behind and comes back, and the other tiles go on. |
| `placed` | The ground of the tile stands. |
| `released` | The viewer left behind a tile that stood or failed. |

## TerrainSurface3D

A `TerrainSurface3D` paints a terrain with the terrain surface shader of [`graphics3d.surfaceShader('terrain')`](graphics3d.md#graphics3dsurfaceshadername), as the [terrain guide](../3d/terrain.md#surfaces) explains. It keeps the weights of up to 16 paint layers on the GPU, blends the 8 strongest ones at each point, and gives a material the uniforms of the surface, while the app gives the material the texture arrays `terrain_colors`, with the height of each layer in its alpha channel, and, for a ground with relief, `terrain_normals`.

### terrain3d.newSurface(options)

Returns a new surface. The table `options` is optional and takes these keys:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `layers` | list | one layer | The look of each paint layer in order, tables `{tile, roughness, metallic, normalStrength}`: the size of its tile in meters, `4` by default, its roughness, `1` by default, its metallic share, `0` by default, and the strength of its normals, `1` by default, where `0` keeps the ground as smooth as its shape and reads no normal, from 1 to 16 layers. |
| `blendDepth` | number | `0.1` | How wide layers blend where they meet. Each layer counts as its weight plus its height, the alpha of its texture from 0 to 1, times this value, and the layers within this value of the highest one show together. `0` gives a hard edge without heights. |
| `slopeStart`, `slopeFinish` | number | `0.6`, `0.9` | The slopes in radians where the textures along the axes of the world start and finish taking over. |
| `farStart`, `farFinish` | number | `30`, `120` | The meters along the camera where the far tiles start and finish taking over. |
| `farScale` | number | `4` | How many times larger the far tiles are, 1 or more. |
| `stochasticCell` | number | `0` | The meters of a cell of stochastic tiling, 0 without it. |

An unknown key raises `Unknown option "<key>".`, and values out of their ranges raise `A terrain surface describes from 1 to 16 paint layers.`, `A layer of a terrain surface needs a tile above 0 meters and a roughness, a metallic share and a normal strength from 0 to 1.`, `The numbers of a terrain surface must be finite.`, `The slopes of a terrain surface lie from 0 to a right angle in radians, with the finish above the start.` and `A terrain surface needs a blend depth of 0 or more, far distances of 0 or more with the finish at or above the start, a far scale of 1 or more and a stochastic cell of 0 or more.`

```lua
local terrain3d = require('haylen.terrain3d')

local surface = terrain3d.newSurface({layers = {{tile = 4}, {tile = 8, roughness = 0.7}}, stochasticCell = 6})
```

### surface:update(terrain, material)

Writes the weights of the chunks that a brush painted since the last update into a texture array, and every weight of another terrain, makes the array on the first update, and gives the material the array and the uniforms of the surface, with the color space of the texture that the material holds as `terrain_colors`. So a material that takes another texture needs an update after it. It allocates nothing once the array exists for a terrain of the same resolution and paint layers. A material of another shader raises `Only a material with the terrain surface shader of "graphics3d.surfaceShader" takes a terrain surface.`, and a terrain with another count of paint layers raises `The terrain has <count> paint layers, while its surface describes <count>. Give the surface a layer for each paint layer of the terrain.`

```lua
function Scene:update(dt)
    surface:update(meadow, ground)
end
```

### surface:setOptions(options)

Changes the options that the table names and keeps the others, with the checks of `newSurface`.

```lua
surface:setOptions({farScale = 6})
```

### TerrainSurface3D properties

| Property | Type | Access | Description |
| --- | --- | --- | --- |
| `weights` | `Texture` or `nil` | read | The texture array of the weights, with four paint layers in the channels of each of its layers, the paint layers 1 to 4 first, `nil` before the first update. |

```lua
print(terrain3d.newSurface().weights) -- nil
```

## Tileset3D

A `Tileset3D` is the library of tiles that tile maps lay out, as the [guide of tile maps](../3d/tile-maps.md#tilesets) explains. A tile keeps its number, which counts from 0, and has a name of its own, so a tile changes in place and none leaves. Two values of the same tileset are equal.

### terrain3d.newTileset(tiles)

Returns a tileset with the tiles of the optional list `tiles`, each a table of the options of [`tileset:addTile`](#tilesetaddtileoptions-and-tilesetsettiletile-options).

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local terrain3d = require('haylen.terrain3d')

local stone = graphics3d.newMaterial({baseColor = {r = 0.6, g = 0.6, b = 0.65, a = 1}})
local slab = graphics3d.newMesh(graphics3d.primitives.box({size = {2, 0.2, 2}}), {keepData = true})
local kit = terrain3d.newTileset({
    {name = 'floor', mesh = slab, materials = {stone}, transform = m.compose({0, 0.1, 0}), collider = 'box'},
})
print(kit.tileCount) -- 1
```

### tileset:addTile(options) and tileset:setTile(tile, options)

The first adds a tile and returns its number. The second replaces the tile of a number or a name, which keeps its number, and every map of the tileset shows it in its next frame. The space of a tile has its origin on the middle of the floor of the cell, with `y` up. The options are:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `name` | string | the `node` | The name of the tile, which no other tile of the tileset has. |
| `mesh` | `Mesh3D` | none | What the tile draws. A tile without a mesh draws nothing, such as an invisible wall. |
| `materials` | list of `Material3D` | none | The materials of the slots of the mesh. A mesh needs one or more. |
| `model` | `Model3D` | none | A model that gives the tile its mesh and its materials, in place of `mesh` and `materials`. |
| `node` | string | the `name` | The node of the model whose mesh the tile draws, with its rotation and its scale in the model and without its place there. |
| `transform` | `Mat4` | the identity | Where the mesh lies in the space of the tile. |
| `castsShadows` | boolean | `true` | Whether the tile casts shadows. |
| `collider` | string | `'none'` | What the tile collides with: `'none'`, `'box'` for the box around its triangles, `'hull'` for their convex hull and `'mesh'` for the triangles themselves. |
| `colliderMesh` | `MeshData3D` | none | Simpler triangles for the collider in the space of the tile, in place of those of the mesh. |
| `colliderNode` | string | none | The node of the model that gives those triangles. |
| `friction` and `restitution` | number | `0.6` and `0` | The friction and the bounce of the collider. |
| `navigable` | boolean | `true` | Whether the tile is part of the geometry of navigation. |
| `navigationMesh` | `MeshData3D` | none | Simpler triangles for navigation in the space of the tile. |
| `navigationNode` | string | none | The node of the model that gives those triangles. |
| `area` | string | `'ground'` | The [area](../3d/navigation.md) of the triangles for navigation, such as `'water'`, or `'none'` for a surface that nobody walks on. |

The tile copies the data of `colliderMesh` and `navigationMesh`. A collider of the kind `'hull'` or `'mesh'` and navigation read the triangles of the mesh of the tile, which keeps them when it is made, or its model is loaded, with the option `keepData`.

### tileset:addModel(model, values)

Adds a tile for each node of a [`Model3D`](graphics3d.md#model3d) that draws a mesh, named after the node, as if `addTile` took each of them. The optional table `values` holds what the tiles share: `castsShadows`, `collider`, `friction`, `restitution`, `navigable` and `area`. When one of the tiles does not fit, the call raises the error and adds none.

```lua
local assets = require('haylen.assets')
local terrain3d = require('haylen.terrain3d')

local kit = terrain3d.newTileset()
kit:addModel(assets.load('models/dungeon.glb', 'model3d', {keepData = true}), {collider = 'mesh', friction = 0.6})
```

### tileset:tile(tile)

Returns the tile of a number or a name as a table that `setTile` takes back, with the options above besides `model` and its nodes, whose meshes stand in `mesh`, `colliderMesh` and `navigationMesh`. A number without a tile raises `The tileset has <count> tiles, numbered from 0 on, so none has the number <number>.`

```lua
local terrain3d = require('haylen.terrain3d')

local kit = terrain3d.newTileset({{name = 'water', area = 'water'}})
local water = kit:tile('water')
water.navigable = false
kit:setTile('water', water)
```

### tileset:findTile(name)

Returns the number of the tile of a name, or `nil`.

### Tileset3D properties

| Property | Type | Access | Description |
| --- | --- | --- | --- |
| `tileCount` | integer | read | How many tiles the tileset has, at most 65535. |
| `revision` | integer | read | A number that grows with every change of a tile. |

## TileMap3D

A `TileMap3D` lays the tiles of a tileset out in the cells of a grid without bounds, as the [guide of tile maps](../3d/tile-maps.md) explains. A cell is a `Vec3` of whole numbers, which may be negative and lies at most 1048576 cells from the first one along each axis. The cell `{0, 0, 0}` has its lowest corner at the origin of the map. Two values of the same map are equal.

A tile goes by its number or its name, and `nil` or `-1` is an empty cell. How it stands takes two values: `turns`, the quarter turns around its own `y`, counterclockwise seen from above, `0` by default, and `up`, the side of the cell that its top points at, `'up'` by default or `'right'`, `'back'`, `'left'`, `'down'` or `'forward'`, which are the directions of `x`, `z`, `-x`, `-y` and `-z`. The four turns of the six sides are the 24 ways to turn a cube onto itself.

### terrain3d.newTileMap(options)

Returns an empty map. The table `options` takes these keys:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `tileset` | [`Tileset3D`](#tileset3d) | required | The tiles of the map. |
| `cellSize` | `Vec3` | `{1, 1, 1}` | The sides of a cell in meters. |
| `transform` | `Mat4` | the identity | Where the map lies in the world, which the component of the map keeps at its node. |

```lua
local terrain3d = require('haylen.terrain3d')

local kit = terrain3d.newTileset({{name = 'floor'}, {name = 'wall'}})
local room = terrain3d.newTileMap({tileset = kit, cellSize = {2, 3, 2}})
room:fill({0, 0, 0}, {4, 0, 4}, 'floor')
room:setTile({0, 1, 0}, 'wall', 1)
print(room.tileCount) -- 26
```

### terrain3d.tileOrientation(rotation) and terrain3d.tileRotation(turns, up)

The first returns the `turns` and the `up` of the orientation nearest to a `Quat`, such as that of a tile that a person turned by hand. The second returns the `Quat` of an orientation.

```lua
local m = require('haylen.math')
local terrain3d = require('haylen.terrain3d')

print(terrain3d.tileOrientation(m.fromAxisAngle(m.up(), 1.5))) -- 1 up
```

### map:setTile(cell, tile, turns, up) and map:fill(corner, opposite, tile, turns, up)

The first puts a tile into a cell, or empties the cell. The second does the same with every cell of the box between two corners, both of them included. A name that the tileset lacks raises `The tileset has no tile named "<name>".` A map holds at most 16384 chunks of 16 cells on a side, and a box that does not fit raises an error and changes nothing.

### map:tileAt(cell)

Returns the number of the tile of a cell, its `turns` and its `up`. An empty cell returns `-1`, `0` and `'up'`.

### map:setTiles(grid, corner)

Takes every cell of a [`TileGrid3D`](procedural3d.md#tilegrid3d), the empty ones too, with its first cell at `corner`, `{0, 0, 0}` by default. Each tile stands as `grid:matrices` places it.

```lua
local procedural3d = require('haylen.procedural3d')
local terrain3d = require('haylen.terrain3d')

local street = procedural3d.newTileGrid({width = 4, depth = 1})
street:setTile({0, 0, 0}, 0, 3)
local town = terrain3d.newTileMap({tileset = terrain3d.newTileset({{name = 'house'}})})
town:setTiles(street, {10, 0, -4})
print(town:tileAt({10, 0, -4})) -- 0 3 up
```

### map:readCells(region) and map:writeCells(region)

The first copies the tiles of a box of cells, and the second writes them, such as to keep a room before it changes and to put it back. The table `region` takes these keys, and `readCells` returns such a table with all of them:

| Key | Type | Default | Description |
| --- | --- | --- | --- |
| `corner` | `Vec3` | `{0, 0, 0}` | The cell of the box with the smallest `x`, `y` and `z`. |
| `width`, `height`, `depth` | integer | required | The cells along `x`, `y` and `z`, 4194304 in all at most. |
| `tiles` | list | required to write | The number or the name of the tile of each cell, or `-1` for an empty one, along `x` first, then along `y` and then along `z`. |
| `orientations` | list of integers | upright tiles | How each tile stands, from 0 to 23: the side that its top points at times 4, with 0 for `'right'`, 1 for `'up'`, 2 for `'back'`, 3 for `'left'`, 4 for `'down'` and 5 for `'forward'`, plus its `turns`. So `4` stands upright. |

A list of another length raises `A region of <count> cells of a tile map takes as many tiles, but it was given <count>.` An error changes no cell.

```lua
local terrain3d = require('haylen.terrain3d')

local map = terrain3d.newTileMap({tileset = terrain3d.newTileset({{name = 'stone'}, {name = 'stairs'}})})
map:fill({0, 0, 0}, {7, 3, 7}, 'stone')
local before = map:readCells({corner = {2, 0, 2}, width = 3, height = 4, depth = 3})
map:fill({2, 0, 2}, {4, 3, 4})
print(map.tileCount) -- 220
map:writeCells(before)
print(map.tileCount) -- 256
```

### map:clear()

Empties every cell.

### map:cellAt(point), map:centerOf(cell) and map:placement(cell, turns, up)

The first returns the cell around a point of the world. The second returns the center of a cell in the world. The third returns the `Mat4` that takes the space of a tile to the world when the tile stands in the cell, such as to show the tile that a person is about to place.

### map:raycast(ray)

Returns the first full cell that a `Ray3D` of the world enters, whatever the shape of its tile, or `nil`. The table has these fields:

| Field | Type | Description |
| --- | --- | --- |
| `cell` | `Vec3` | The cell that the ray enters. |
| `side` | string | The side of the cell that it enters through, as the map sees it. |
| `neighbor` | `Vec3` | The cell at that side, such as where the next block goes. |
| `point` and `normal` | `Vec3` | Where the ray enters and the normal of the side, in the world. |
| `distance` and `fraction` | number | How far along the ray, in meters and as a share of its length, which is 0 for a ray without end. |

```lua
local m = require('haylen.math')
local terrain3d = require('haylen.terrain3d')

local blocks = terrain3d.newTileMap({tileset = terrain3d.newTileset({{name = 'block'}})})
blocks:setTile({0, 0, 0}, 'block')
local hit = blocks:raycast(m.ray3d({0.5, 5, 0.5}, {0, -1, 0}))
blocks:setTile(hit.neighbor, 'block')
print(blocks:tileAt({0, 1, 0})) -- 0 0 up
```

A ray that starts inside a full cell hits it at the distance 0, through the side that it comes from. One that starts on a side of a full cell hits it when it heads into the cell and leaves it behind when it heads away.

### map:addTo(geometry)

Adds the triangles of every navigable tile to a [`SourceGeometry3D`](navigation3d.md#sourcegeometry3d) where they lie in the world, each with the area of its tile. A tile without triangles adds nothing.

### map:save() and map:restore(table)

The first returns the cells as a table of plain values, which the storage and the JSON of an app take, with the keys `cellSize`, `tiles` and `runs` of the [tile map files](#tile-map-files). The second takes such a table in place of every cell. The table names the tiles, so a map comes back over a tileset that lists them in another order. A table that does not fit raises an error that names the key and changes nothing.

### map:bake(options) and map:bakeAsync(options)

The first joins the tiles that draw into meshes and returns a list of pieces, each a table with `mesh`, a `MeshData3D` in the space of the map, `materials`, the materials of its submeshes, and `lightmapWidth` and `lightmapHeight`, the size in texels of the image that its lightmap needs, both `0` without one. The second returns a promise of the same list and does the work off the frame thread. Its options also take `owner` and `cancel`.

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `pieceCells` | integer | `0` | How many cells each side of a piece spans, or `0` for one piece of the whole map. |
| `lightmap` | table | none | Unwraps each piece for a lightmap of its own with the options `resolution`, `padding` and `density` of [`meshTools.unwrap`](graphics3d.md#mesh-tools). |

A tile whose mesh keeps no triangles raises `The mesh of the tile "<name>" keeps no triangles in memory. Make the mesh, or load its model, with the option "keepData".`

### TileMap3D properties

| Property | Type | Access | Description |
| --- | --- | --- | --- |
| `tileset` | [`Tileset3D`](#tileset3d) | read | The tiles of the map. |
| `cellSize` | `Vec3` | read | The sides of a cell in meters. |
| `transform` | `Mat4` | read and write | Where the map lies in the world. The component of the map writes it in every frame. |
| `tileCount` | integer | read | How many cells hold a tile. |
| `extent` | table or `nil` | read | The lowest and the highest cell of the box around the tiles, as `min` and `max`, or `nil` for an empty map. |
| `revision` | integer | read | A number that grows with every change of a cell. |

## Tile maps of nodes

The `tileMap3d` component of [3D nodes](nodes3d.md) draws a tile map at its node, with the rotation and the scale of the node, and collides with it, as the [guide of tile maps](../3d/tile-maps.md#maps-of-nodes) explains. Its map comes from the `.tilemap3d` file that the property `map` names, or from code. A component of another type raises `This call needs a component of the type "tileMap3d".`

| Property | Type | Default | Description |
| --- | --- | --- | --- |
| `map` | string | `''` | The package path of a [`.tilemap3d` file](#tile-map-files). Every component edits cells of its own over the one tileset of the file. |
| `layers` | integer | every layer | The layers of the render world that the map is in, for the cameras that show only some. |
| `castsShadows` | boolean | `true` | Whether the tiles that cast shadows do so in this map. |
| `visible` | boolean | `true` | Whether the map draws. |
| `collider` | boolean | `true` | Whether the tiles that have a collider collide in the physics world of the node. |

```lua
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')
local terrain3d = require('haylen.terrain3d')

local tree = nodes3d.tree(nodes.newWorld())
local level = tree:add({name = 'level'}):addComponent('tileMap3d')
terrain3d.setTileMap(level, terrain3d.newTileMap({tileset = terrain3d.newTileset({{name = 'floor'}})}))
terrain3d.tileMap(level):fill({0, 0, 0}, {9, 0, 9}, 'floor')
```

The function [`terrain3d.bodies`](#terrain3dbodiescomponent) returns the bodies of the colliders of the map, one for each pair of a friction and a restitution of each chunk of 16 cells on a side. They come and go as the cells change, so read the list again after an edit.

### terrain3d.setTileMap(component, map) and terrain3d.tileMap(component)

The first gives the component a map in place of the one that it had, or takes it away with `nil`, and moves the map to its node. The app goes on editing the map, and the component shows and collides with every change in its next frame. Saving the node leaves the map out. The second returns the map that the component holds, or `nil`. A map lies at the place of one node, so one that another component of the tree holds raises `Another "tileMap3d" component holds this map. Give each component a map of its own, since it lies at the place of its node.`

## Tileset files

A `.tileset3d` file is a JSON object that loads as the asset type `tileset3d`. The names of its models are relative to its folder.

| Key | Type | Default | Description |
| --- | --- | --- | --- |
| `model` | string | none | The glTF file whose nodes are the tiles. |
| `castsShadows`, `collider`, `friction`, `restitution`, `navigable`, `area` | as in [`tileset:addTile`](#tilesetaddtileoptions-and-tilesetsettiletile-options) | as there | What the tiles share. |
| `tiles` | list of objects | every node of the model that draws a mesh | The tiles, in the order of their numbers. |

A tile of the list `tiles` takes the keys above for itself, `name`, `node`, `colliderNode` and `navigationNode` as `addTile` does, and `position`, `rotation`, a quaternion `[x, y, z, w]`, and `scale`, which place its mesh in the space of the tile.

```json
{
    "model": "dungeon.glb",
    "collider": "mesh",
    "tiles": [
        {"name": "floor", "collider": "box"},
        {"name": "wall", "colliderNode": "wall-simple"},
        {"name": "torch", "collider": "none", "navigable": false, "position": [0, 1.5, 0]}
    ]
}
```

Files that do not fit raise `The tileset "<path>" does not load. <reason>` In development, a tileset that changed on disk changes in place, and every map that holds it shows the new tiles. A tile whose name left the file keeps its number and draws and collides with nothing.

## Tile map files

A `.tilemap3d` file is a JSON object that loads as the asset type `tileMap3d`. The function `map:save` writes all of its keys but `tileset`.

| Key | Type | Default | Description |
| --- | --- | --- | --- |
| `tileset` | string | required | The `.tileset3d` file of the map, relative to the folder of the map. |
| `cellSize` | list of 3 numbers | `[1, 1, 1]` | The sides of a cell in meters. |
| `tiles` | list of strings | `[]` | The names of the tiles that the cells hold. |
| `runs` | list of integers | `[]` | The cells as runs along `x` of six numbers each: `x`, `y` and `z` of the first cell, the count of its cells, the place of the tile in `tiles`, from 0, and the orientation, the place of `up` in the list `right`, `up`, `back`, `left`, `down`, `forward`, from 0, times four plus the `turns`. No two runs hold the same cell. |

```json
{"tileset": "dungeon.tileset3d", "cellSize": [2, 3, 2], "tiles": ["floor", "wall"], "runs": [0, 0, 0, 5, 0, 4, 0, 0, 1, 1, 1, 5]}
```

## Errors

| Message | Cause |
| --- | --- |
| `A terrain of resolution <resolution> takes <count> heights, but it was given <count>.` | Raised by `terrain:setHeights`, as its section explains. |
| `The <values> of a terrain of resolution <resolution> with <count> paint layers and <count> density maps take <count> bytes, but it was given <count>.` | Raised by `terrain:setWeights`, `terrain:setDensityValues` and `terrain:setHoles`, as their section explains. |
| `This call needs a component of the type "terrain3d".` | Raised by the functions of the terrains of nodes for a component of another type. |
| `Another "terrain3d" component holds this terrain. Give each component a terrain of its own, since it lies at the place of its node.` | Raised by `terrain3d.setTerrain` and `terrain3d.setTiles`. |
| `A terrain component needs a valid material.` | Raised by `terrain3d.setMaterial` for a material that the app destroyed. |
| `The property "lodDistance" of the "terrain3d" component must be a finite number above zero.` | Raised as a `terrain3d` component takes the value. |
| `The properties "friction" and "restitution" of the "terrain3d" component must be finite numbers from 0 on.` | Raised as a `terrain3d` component takes the value. |
| `The property "collider" of the "terrain3d" component needs 3D physics, which this app leaves out. Take "haylen.physics3d" off the list "engine.remove" of "haylen.json", or set "collider" to false.` | Raised by a component with a `collider` in a program without 3D physics. |
| `The terrain "<path>" does not load. <reason>` | Raised as a `.terrain3d` file loads whose options or files do not fit. |
| `A terrain of resolution <resolution> has samples from 0 to <last> on each side, so it has no sample at column <column> and row <row>.` | Raised by `terrain:sample`, as its section explains. |
| `A brush paints one of the paint layers of the terrain, and this terrain has <count>.` | Raised by `terrain:applyBrush`, as its section explains. |
| `The edit does not fit the samples, paint layers and density maps of this terrain. Undo an edit only on the terrain that made it.` | Raised by `terrain:undo`, as its section explains. |
| `The terrain has no chunk of level <level> at column <column> and row <row>. Pass a chunk that "selectChunks" returned.` | Raised by `terrain:newChunkMesh`, as its section explains. |
| `A scatter covers at most 16777216 cells. Scatter a smaller region or with a larger "spacing".` | Raised by `terrain:scatter`, as its section explains. |
| `The "loadRadius" of terrain tiles is a finite number of meters from 0 on, and their "unloadRadius" is at least as large.` | Raised by `terrain3d.newTiles`, as its section explains. |
| `The terrain tiles do not wait for the tile at column <column> and row <row>, which is placed or was let go while it loaded.` | Raised by `tiles:newTile`, as its section explains. |
| `Unknown option "<key>".` | Raised by `terrain3d.newSurface`, as its section explains. |
| `A terrain surface describes from 1 to 16 paint layers.` | Raised by `terrain3d.newSurface`, as its section explains. |
| `A layer of a terrain surface needs a tile above 0 meters and a roughness, a metallic share and a normal strength from 0 to 1.` | Raised by `terrain3d.newSurface`, as its section explains. |
| `The numbers of a terrain surface must be finite.` | Raised by `terrain3d.newSurface`, as its section explains. |
| `The slopes of a terrain surface lie from 0 to a right angle in radians, with the finish above the start.` | Raised by `terrain3d.newSurface`, as its section explains. |
| `A terrain surface needs a blend depth of 0 or more, far distances of 0 or more with the finish at or above the start, a far scale of 1 or more and a stochastic cell of 0 or more.` | Raised by `terrain3d.newSurface`, as its section explains. |
| `Only a material with the terrain surface shader of "graphics3d.surfaceShader" takes a terrain surface.` | Raised by `surface:update`, as its section explains. |
| `The terrain has <count> paint layers, while its surface describes <count>. Give the surface a layer for each paint layer of the terrain.` | Raised by `surface:update`, as its section explains. |
| `The "chunkCells" of a terrain must be a power of two from <least> to <most> and at most the <count> cells of its side.` | Raised by `terrain3d.newTerrain` for another `chunkCells`. |
| `The "size" and "height" of a terrain must be finite numbers of meters above zero, with a height of at most a million meters.` | Raised by `terrain3d.newTerrain` for a `size` or a `height` out of range. |
| `The "position" of a terrain must be a finite point.` | Raised for a `position` that is not finite. |
| `A terrain has from 1 to <limit> paint "layers" and from 0 to <limit> "densityMaps".` | Raised by `terrain3d.newTerrain` for another count of `layers` or `densityMaps`. |
| `Every height of a terrain must be a finite number of meters within a million meters of its position.` | Raised by the methods that set heights and by the brushes that raise them. |
| `Paint layers and density maps count from 1, so <index> names none.` | Raised for a layer or a density map below 1 or above the most that a terrain holds. |
| `The terrain has <count> <kind>s, and the <kind> asked for is not one of them.` | Raised for a paint layer or a density map that this terrain lacks. |
| `A value of a density map is a whole number from 0 to 255.` | Raised by the method that sets a density. |
| `A terrain brush takes a finite center, strength and target and a finite radius above zero.` | Raised by `terrain:applyBrush`. |
| `The "falloff" of a terrain brush is a share of its radius from 0 to 1.` | Raised by `terrain:applyBrush`. |
| `The strength of a terrain brush that raises or lowers is a number of meters from 0 on.` | Raised by `terrain:applyBrush` for a negative `strength`. |
| `The strength of a terrain brush that smooths or flattens is a share from 0 to 1.` | Raised by `terrain:applyBrush` for a `strength` out of range. |
| `The strength of a terrain brush that paints is a share from 0 to 1.` | Raised by `terrain:applyBrush` for a `strength` out of range. |
| `The strength of a terrain brush of density is a share from -1 to 1, which lowers the map below 0 and raises it above.` | Raised by `terrain:applyBrush` for a `strength` out of range. |
| `A brush of density changes one of the density maps of the terrain, and this terrain has <count>.` | Raised by `terrain:applyBrush` for a density map that the terrain lacks. |
| `The terrain has chunk levels from 0 to <last>, so it has no level <level>.` | Raised for a chunk of a level that the terrain lacks. |
| `Level <level> of the terrain has <count> chunks on each side, so it has no chunk at column <column> and row <row>.` | Raised for a chunk outside the terrain. |
| `The "stitches" of a terrain chunk are the edges that meet a coarser chunk, a whole number from 0 to 15.` | Raised by the functions that build a chunk with other `stitches`. |
| `The "lodDistance" of a terrain is a finite number above zero, the share of its side within which a chunk splits.` | Raised by the functions that select chunks. |
| `The level of detail of a terrain needs a viewer, and each viewer must be a finite point.` | Raised by the functions that select chunks. |
| `The tiles of a terrain share one resolution, size and "chunkCells", so their chunks meet.` | Raised by the level of detail of tiles whose terrains differ. |
| `Two tiles of a terrain lie at the same place of its grid.` | Raised by the level of detail of tiles. |
| `No tile lies at column <column> and row <row>, so it has no chunk to build.` | Raised by the function that builds the chunk of a tile that is not placed. |
| `A scatter reads one of the density maps of the terrain, and this terrain has <count>.` | Raised by `terrain:scatter` for a density map that the terrain lacks. |
| `The "spacing" of a scatter is a finite number of meters above zero.` | Raised by `terrain:scatter`. |
| `The "minScale" of a scatter is above zero and its "maxScale" a finite number from "minScale" on.` | Raised by `terrain:scatter`. |
| `The "maxSlope" of a scatter is a finite number of radians.` | Raised by `terrain:scatter`. |
| `The "region" of a scatter must be a finite box.` | Raised by `terrain:scatter`. |
| `The scatter placed more instances than a float buffer holds. Scatter a smaller region.` | Raised by `terrain:scatter` over a very large region with a small `spacing`. |
| `Terrain tiles keep at most <limit> tiles around the viewer, so the "unloadRadius" of tiles of <size> meters reaches too far.` | Raised by `terrain3d.newTiles`. |
| `The viewer of terrain tiles must be a finite point within 16777216 tiles of their position.` | Raised by `tiles:update`. |
| `A stream of terrain tiles needs its "source", the name of what fills the tiles, such as "ocean-kit.sea-floor".` | Raised by `terrain3d.newStream` without a `source`. |
| `No source of terrain tiles is named "<name>". Add the plugin that brings it to "plugins" in "haylen.json".` | Raised by `terrain3d.newStream`. |
| `The "maxJobs" of a stream of terrain tiles is from 1 to 64.` | Raised by `terrain3d.newStream`. |
| `The stream of terrain tiles was destroyed. Make a new one to load tiles again.` | Raised by `stream:update` after `stream:destroy` or the end of the owner. |
| `The terrain of a tile takes the options that the tiles give it.` | Raised when a tile gets a terrain of another size, resolution or place than the one that `tiles:newTile` makes for its column and row. |
| `A tile of a tileset needs a name.` | Raised by `tileset:addTile` and `tileset:setTile` for a tile without a name. |
| `The tileset already has a tile named "<name>".` | Raised by `tileset:addTile`, `tileset:setTile` and `tileset:addModel`. |
| `The tile "<name>" has a mesh, which needs one valid material or more.` | Raised for a tile with a mesh and no materials. |
| `The transform of the tile "<name>" flattens its mesh. Give it a scale other than 0 on every axis.` | Raised for a `transform` without an inverse. |
| `The friction and the restitution of the tile "<name>" must be finite numbers from 0 on.` | Raised for a tile whose `friction` or `restitution` is out of range. |
| `The tile "<name>" needs the name of an area, such as "ground", or "none" where nobody walks.` | Raised for a tile with an empty `area`. |
| `The tile "<name>" collides, but it has neither a mesh nor a mesh of its own for its collider.` | Raised for a tile with a `collider` and nothing to make it of. |
| `The tile "<name>" collides with the triangles of its mesh, which keeps none in memory. Make the mesh, or load its model, with the option "keepData", or collide with a box.` | Raised for a tile with the collider `'hull'` or `'mesh'`. |
| `The collider of the tile "<name>" does not build. <reason>` | Raised in the frame where a map with the tile first collides, such as for a flat tile with a box. |
| `A tileset holds at most 65535 tiles.` | Raised by `tileset:addTile`. |
| `The model "<path>" has no node named "<name>".` | Raised for a `node`, a `colliderNode` or a `navigationNode` that the model lacks. |
| `The node "<name>" of the model "<path>" draws no mesh, which a tile needs.` | Raised for a node without a mesh. |
| `The node "<name>" of the model "<path>" keeps no triangles in memory. Load the model with the option "keepData".` | Raised for a `colliderNode` or a `navigationNode`. |
| `A tile takes its mesh from "mesh" or from a node of "model", not from both.` | Raised by `tileset:addTile` and `tileset:setTile`. |
| `The options "node", "colliderNode" and "navigationNode" name nodes of the option "model", which the tile lacks.` | Raised by `tileset:addTile` and `tileset:setTile`. |
| `The tileset has no tile named "<name>".` | Raised by every call that takes a tile by its name. |
| `The tileset has <count> tiles, numbered from 0 on, so none has the number <number>.` | Raised by every call that takes a tile by its number. |
| `A tile map needs a tileset. Make one with "terrain3d.newTileset" or load a ".tileset3d" file.` | Raised by `terrain3d.newTileMap` without a `tileset`. |
| `The cells of a tile map need finite sides above zero.` | Raised for a `cellSize` out of range. |
| `The transform of a tile map must move, turn and scale it alone, without a projection.` | Raised for a `transform` that is not affine and finite. |
| `Cells, voxels and chunks are vectors of whole numbers from -1048576 to 1048576.` | Raised for a cell that is none. |
| `The cell (<x>, <y>, <z>) lies too far away. A tile map reaches 1048576 cells from the first one along each axis.` | Raised by `map:setTiles`, `map:readCells` and `map:writeCells` for cells past the last one. |
| `The box from the cell (<x>, <y>, <z>) to the cell (<x>, <y>, <z>) does not fit into the tile map, which holds at most 16384 chunks of 16 cells on a side.` | Raised by `map:fill`, `map:setTiles` and `map:writeCells`. |
| `A tile map holds at most 16384 chunks of 16 cells on a side. Split a world this large into several maps.` | Raised by `map:setTile` and `map:restore`. |
| `A region of a tile map holds from 1 to 4194304 cells, and one of <width> by <height> by <depth> does not.` | Raised by `map:readCells` and `map:writeCells`. |
| `A region of <count> cells of a tile map takes as many tiles, but it was given <count>.` | Raised by `map:writeCells`, as its section explains. |
| `A region of cells needs its "tiles", a list with the number or the name of the tile of each cell, or -1 for an empty one.` | Raised by `map:writeCells`. |
| `A region of cells needs an orientation for each of its <count> tiles, but it was given <count>.` | Raised by `map:writeCells`. |
| `The transform of the tile map flattens it, so no cell lies around a point.` | Raised by `map:cellAt`. |
| `The point (<x>, <y>, <z>) lies in no cell. A tile map reaches 1048576 cells from the first one along each axis.` | Raised by `map:cellAt`. |
| `A ray needs a finite origin, a finite direction with a length above 0 and a length of 0 or more.` | Raised by `map:raycast`. |
| `The orientation of a tile needs a rotation that is finite and has a length above 0.` | Raised by `terrain3d.tileOrientation`. |
| `The pieces of a bake span 0 cells, for the whole map, or more.` | Raised by `map:bake` and `map:bakeAsync` for a `pieceCells` below 0. |
| `The mesh of the tile "<name>" keeps no triangles in memory. Make the mesh, or load its model, with the option "keepData".` | Raised by `map:bake`, `map:bakeAsync` and `map:addTo`. |
| `This call needs a component of the type "tileMap3d".` | Raised by the functions of the tile maps of nodes for a component of another type. |
| `Another "tileMap3d" component holds this map. Give each component a map of its own, since it lies at the place of its node.` | Raised by `terrain3d.setTileMap`. |
| `The bodies of colliders belong to components of the types "terrain3d" and "tileMap3d".` | Raised by `terrain3d.bodies` for a component of another type. |
| `The tileset "<path>" does not load. <reason>` | Raised as a `.tileset3d` file loads whose tiles do not fit. |
