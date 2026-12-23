# 📖 `haylen.terrain3d`

The module `haylen.terrain3d` makes terrains of heights in meters, answers heights, normals and rays on them, edits them with brushes that can be undone, draws them at the nodes of a scene, picks the chunks that draw them for a viewer, turns them into the shapes of 3D physics and the geometry of navigation, places instances by density maps and streams the tiles of large worlds. The [terrain guide](../3d/terrain.md) explains how the parts fit together.

```lua
local terrain3d = require('haylen.terrain3d')
```

## Functions

The module has these functions. Each one is described in the section of what it makes.

| Function | Returns | Section |
| --- | --- | --- |
| [`terrain3d.newTerrain(options)`](#terrain3dnewterrainoptions) | A terrain | [Terrain3D](#terrain3d) |
| [`terrain3d.newTiles(options)`](#terrain3dnewtilesoptions) | The tiles of a large terrain | [TerrainTiles3D](#terraintiles3d) |
| [`terrain3d.newSurface(options)`](#terrain3dnewsurfaceoptions) | The surface that paints a terrain | [TerrainSurface3D](#terrainsurface3d) |
| [`terrain3d.setTerrain(component, terrain)`](#terrain3dsetterraincomponent-terrain) | Nothing | [Terrains of nodes](#terrains-of-nodes) |
| [`terrain3d.setTiles(component, tiles)`](#terrain3dsettilescomponent-tiles) | Nothing | [Terrains of nodes](#terrains-of-nodes) |
| [`terrain3d.setMaterial(component, material)`](#terrain3dsetmaterialcomponent-material) | Nothing | [Terrains of nodes](#terrains-of-nodes) |
| [`terrain3d.terrain(component)`](#terrain3dterraincomponent-and-terrain3dtilescomponent) | The terrain of a component, or `nil` | [Terrains of nodes](#terrains-of-nodes) |
| [`terrain3d.tiles(component)`](#terrain3dterraincomponent-and-terrain3dtilescomponent) | The tiles of a component, or `nil` | [Terrains of nodes](#terrains-of-nodes) |
| [`terrain3d.material(component)`](#terrain3dmaterialcomponent) | The material of a component | [Terrains of nodes](#terrains-of-nodes) |
| [`terrain3d.bodies(component)`](#terrain3dbodiescomponent) | The bodies of the colliders of a component | [Terrains of nodes](#terrains-of-nodes) |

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

Applies a brush and returns a `TerrainEdit3D` with what the samples held before, which [`terrain:undo`](#terrainundoedit) writes back. The table `options` takes these keys:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `kind` | string | `raise` | `raise`, `lower`, `smooth`, `flatten`, `paint`, `density`, `hole` or `fill`. |
| `center` | `Vec3` | `{0, 0, 0}` | The middle of the brush, whose `x` and `z` it uses. |
| `radius` | number | `4` | Meters of the circle of the brush. |
| `strength` | number | `0.5` | Meters for `raise` and `lower`, a share from 0 to 1 for `smooth`, `flatten` and `paint` and from -1 to 1 for `density`, which lowers the map below 0. |
| `falloff` | number | `0.5` | The outer share of the radius that fades to nothing. |
| `target` | number | `0` | The height in the world that `flatten` moves toward. |
| `layer` | integer | `1` | The paint layer of `paint` or the density map of `density`. |

The weights of the paint layers of each sample add up to 255, so painting a layer takes its share from the others. The brushes `hole` and `fill` cut and close holes where the brush has at least half its strength. A brush outside the terrain changes nothing and returns an empty edit. A brush for a layer that the terrain lacks raises `A brush paints one of the paint layers of the terrain, and this terrain has <count>.`

```lua
local terrain3d = require('haylen.terrain3d')

local field = terrain3d.newTerrain({resolution = 33, size = 32, chunkCells = 8, layers = 2})
local edit = field:applyBrush({kind = 'raise', center = {16, 0, 16}, radius = 3, strength = 1, falloff = 0})
field:applyBrush({kind = 'paint', center = {16, 0, 16}, radius = 3, strength = 1, layer = 2})
print(field:sample(16, 16), edit.columns) -- 1.0 7
```

### terrain:undo(edit)

Writes back the samples of an edit and returns the edit that undoes the undo. An edit of another terrain raises `The edit does not fit the samples, paint layers and density maps of this terrain. Undo an edit only on the terrain that made it.`

```lua
local terrain3d = require('haylen.terrain3d')

local field = terrain3d.newTerrain({resolution = 33, size = 32, chunkCells = 8})
local edit = field:applyBrush({kind = 'raise', center = {16, 0, 16}, strength = 2})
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

A scatter of more than 16777216 cells raises `A scatter covers at most 16777216 cells, and this one covers <count>. Scatter a smaller region or with a larger "spacing".`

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
| `friction` and `restitution` | number | `0.2` and `0` | The friction and the bounce of the collider. |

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

Returns the list of the static [bodies](physics3d.md#body3d) of the colliders, one for each tile, such as to give them a category. The list is empty until the frame after the component asks for a collider.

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

A `TerrainEdit3D` holds what the samples of a region held before a brush changed them, which [`terrain:undo`](#terrainundoedit) writes back.

### TerrainEdit3D properties

| Property | Type | Access | Description |
| --- | --- | --- | --- |
| `column` and `row` | integer | read | The first sample of the region of the edit. |
| `columns` and `rows` | integer | read | The samples of the region on each side, 0 for an empty edit. |

```lua
local terrain3d = require('haylen.terrain3d')

local field = terrain3d.newTerrain({resolution = 33, size = 32, chunkCells = 8})
print(field:applyBrush({center = {100, 0, 100}}).columns) -- 0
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

## TerrainSurface3D

A `TerrainSurface3D` paints a terrain with the terrain surface shader of [`graphics3d.surfaceShader('terrain')`](graphics3d.md#graphics3dsurfaceshadername), as the [terrain guide](../3d/terrain.md#surfaces) explains. It keeps the weights of up to 8 paint layers on the GPU and gives a material the uniforms of the surface, while the app gives the material the texture arrays `terrain_colors`, with the height of each layer in its alpha channel, and `terrain_normals`.

### terrain3d.newSurface(options)

Returns a new surface. The table `options` is optional and takes these keys:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `layers` | list | one layer | The look of each paint layer in order, tables `{tile, roughness, metallic, normalStrength}`: the size of its tile in meters, `4` by default, its roughness, `1` by default, its metallic share, `0` by default, and the strength of its normals, `1` by default, from 1 to 8 layers. |
| `blendDepth` | number | `0.1` | The meters of height over which layers blend where they meet. |
| `slopeStart`, `slopeFinish` | number | `0.6`, `0.9` | The slopes in radians where the textures along the axes of the world start and finish taking over. |
| `farStart`, `farFinish` | number | `30`, `120` | The meters along the camera where the far tiles start and finish taking over. |
| `farScale` | number | `4` | How many times larger the far tiles are, 1 or more. |
| `stochasticCell` | number | `0` | The meters of a cell of stochastic tiling, 0 without it. |

An unknown key raises `Unknown option "<key>".`, and values out of their ranges raise `A terrain surface describes from 1 to 8 paint layers.`, `A layer of a terrain surface needs a tile above 0 meters and a roughness, a metallic share and a normal strength from 0 to 1.`, `The numbers of a terrain surface must be finite.`, `The slopes of a terrain surface lie from 0 to a right angle in radians, with the finish above the start.` and `A terrain surface needs a blend depth of 0 or more, far distances of 0 or more with the finish at or above the start, a far scale of 1 or more and a stochastic cell of 0 or more.`

```lua
local terrain3d = require('haylen.terrain3d')

local surface = terrain3d.newSurface({layers = {{tile = 4}, {tile = 8, roughness = 0.7}}, stochasticCell = 6})
```

### surface:update(terrain, material)

Writes the weights of the terrain into the images when the terrain changed since the last update or is another terrain, makes the images on the first update, and gives the material the images and the uniforms of the surface, with the color space of the texture that the material holds as `terrain_colors`. So a material that takes another texture needs an update after it. It allocates nothing once the images exist for a terrain of the same resolution. A material of another shader raises `Only a material with the terrain surface shader of "graphics3d.surfaceShader" takes a terrain surface.`, and a terrain with another count of paint layers raises `The terrain has <count> paint layers, while its surface describes <count>. Give the surface a layer for each paint layer of the terrain.`

```lua
function scene:update(dt)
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
| `lowWeights` | `Texture` or `nil` | read | The image of the weights of the layers 1 to 4, `nil` before the first update. |
| `highWeights` | `Texture` or `nil` | read | The image of the weights of the layers 5 to 8, `nil` before the first update. |

```lua
print(terrain3d.newSurface().lowWeights) -- nil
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
| `A scatter covers at most 16777216 cells, and this one covers <count>. Scatter a smaller region or with a larger "spacing".` | Raised by `terrain:scatter`, as its section explains. |
| `The "loadRadius" of terrain tiles is a finite number of meters from 0 on, and their "unloadRadius" is at least as large.` | Raised by `terrain3d.newTiles`, as its section explains. |
| `The terrain tiles do not wait for the tile at column <column> and row <row>, which is placed or was let go while it loaded.` | Raised by `tiles:newTile`, as its section explains. |
| `Unknown option "<key>".` | Raised by `terrain3d.newSurface`, as its section explains. |
| `A terrain surface describes from 1 to 8 paint layers.` | Raised by `terrain3d.newSurface`, as its section explains. |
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
| `The viewer of terrain tiles must be a finite point.` | Raised by `tiles:update`. |
| `The terrain of a tile takes the options that the tiles give it.` | Raised when a tile gets a terrain of another size, resolution or place than the one that `tiles:newTile` makes for its column and row. |
