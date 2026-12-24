# 📖 `haylen.procedural3d`

The module `haylen.procedural3d` makes 3D content from a few options and a seed: solids of any form that players dig and paint, worlds of blocks, ground that rain and slides wear, things spread over a surface, trees that grow, buildings of tiles that fit together, cities of streets and houses, balls that melt into each other, meshes that cut and join each other, textures of noise that repeat, and the meshes that draw them. The same options give the same content to the bit on every platform. Every distance and size is in meters. The [procedural guide](../3d/procedural.md) explains which generator suits which content and how the results reach the renderer, the physics and the navigation.

```lua
local procedural3d = require('haylen.procedural3d')
```

## Functions

The module has these functions. Each one is described in the section of what it makes.

| Function | Returns | Section |
| --- | --- | --- |
| [`procedural3d.buildingMesh(plan, options)`](#procedural3dbuildingmeshplan-options) | The mesh of a building over a floor plan | [Buildings](#buildings) |
| [`procedural3d.buildingMeshAsync(plan, options)`](#procedural3dbuildingmeshasyncplan-options) | A promise of the same mesh | [Buildings](#buildings) |
| [`procedural3d.cityLayout(options)`](#procedural3dcitylayoutoptions) | The streets, blocks and lots of a city | [CityLayout3D](#citylayout3d) |
| [`procedural3d.cityLayoutAsync(options)`](#procedural3dcitylayoutasyncoptions) | A promise of the same city | [CityLayout3D](#citylayout3d) |
| [`procedural3d.combine(first, second, options)`](#procedural3dcombinefirst-second-options) | The joined, cut or shared mesh of two meshes, or `nil` | [Combining meshes](#combining-meshes) |
| [`procedural3d.combineAsync(first, second, options)`](#procedural3dcombineasyncfirst-second-options) | A promise of the same mesh, or of `nil` | [Combining meshes](#combining-meshes) |
| [`procedural3d.erode(ground)`](#procedural3derodeground) | Worn heights with their marks | [Erosion](#erosion) |
| [`procedural3d.erodeAsync(ground)`](#procedural3derodeasyncground) | A promise of the same heights | [Erosion](#erosion) |
| [`procedural3d.lSystem(options)`](#procedural3dlsystemoptions) | A plant that rules grow | [TreeSkeleton3D](#treeskeleton3d) |
| [`procedural3d.lSystemAsync(options)`](#procedural3dlsystemasyncoptions) | A promise of the same plant | [TreeSkeleton3D](#treeskeleton3d) |
| [`procedural3d.metaballs(balls, options)`](#procedural3dmetaballsballs-options) | The mesh of balls that melt into each other, or `nil` | [Metaballs](#metaballs) |
| [`procedural3d.metaballsAsync(balls, options)`](#procedural3dmetaballsasyncballs-options) | A promise of the same mesh, or of `nil` | [Metaballs](#metaballs) |
| [`procedural3d.newDistanceField(options)`](#procedural3dnewdistancefieldoptions) | A solid on a grid of samples | [DistanceField3D](#distancefield3d) |
| [`procedural3d.newDistanceFieldAsync(options)`](#procedural3dnewdistancefieldasyncoptions) | A promise of the same solid | [DistanceField3D](#distancefield3d) |
| [`procedural3d.newMetaballMesh(options)`](#procedural3dnewmetaballmeshoptions) | A mesh of balls that move in every frame | [MetaballMesh3D](#metaballmesh3d) |
| [`procedural3d.newTexturePattern(options)`](#procedural3dnewtexturepatternoptions) | The pattern of a texture from numbers of the app | [TexturePattern3D](#texturepattern3d) |
| [`procedural3d.newTileGrid(options)`](#procedural3dnewtilegridoptions) | A box of cells with tiles | [TileGrid3D](#tilegrid3d) |
| [`procedural3d.newTreeSkeleton(options)`](#procedural3dnewtreeskeletonoptions) | The wood of a tree from its points | [TreeSkeleton3D](#treeskeleton3d) |
| [`procedural3d.newVoxelVolume(options)`](#procedural3dnewvoxelvolumeoptions) | A world of blocks | [VoxelVolume3D](#voxelvolume3d) |
| [`procedural3d.scatter(options)`](#procedural3dscatteroptions) | The places of things on a surface, in batches | [Scattering](#scattering) |
| [`procedural3d.scatterAsync(options)`](#procedural3dscatterasyncoptions) | A promise of the same batches | [Scattering](#scattering) |
| [`procedural3d.spaceColonization(options)`](#procedural3dspacecolonizationoptions) | A tree that grows into the room of its crown | [TreeSkeleton3D](#treeskeleton3d) |
| [`procedural3d.spaceColonizationAsync(options)`](#procedural3dspacecolonizationasyncoptions) | A promise of the same tree | [TreeSkeleton3D](#treeskeleton3d) |
| [`procedural3d.surface(field, options)`](#procedural3dsurfacefield-options) | The mesh of the surface of a solid | [Surfaces](#surfaces) |
| [`procedural3d.surfaceAsync(field, options)`](#procedural3dsurfaceasyncfield-options) | A promise of the same mesh | [Surfaces](#surfaces) |
| [`procedural3d.texturePattern(options)`](#procedural3dtexturepatternoptions) | The pattern of a texture that repeats without a seam | [TexturePattern3D](#texturepattern3d) |
| [`procedural3d.texturePatternAsync(options)`](#procedural3dtexturepatternasyncoptions) | A promise of the same pattern | [TexturePattern3D](#texturepattern3d) |
| [`procedural3d.voxelMesh(volume, chunk, options)`](#procedural3dvoxelmeshvolume-chunk-options) | The mesh of a chunk of blocks | [Meshes of blocks](#meshes-of-blocks) |
| [`procedural3d.voxelMeshAsync(volume, chunk, options)`](#procedural3dvoxelmeshasyncvolume-chunk-options) | A promise of the same mesh | [Meshes of blocks](#meshes-of-blocks) |
| [`procedural3d.waveFunctionCollapse(options)`](#procedural3dwavefunctioncollapseoptions) | A grid whose tiles fit together, or `nil` | [Wave Function Collapse](#wave-function-collapse) |
| [`procedural3d.waveFunctionCollapseAsync(options)`](#procedural3dwavefunctioncollapseasyncoptions) | A promise of the same grid, or of `nil` | [Wave Function Collapse](#wave-function-collapse) |
| [`procedural3d.waveFunctionCollapseRules(options)`](#procedural3dwavefunctioncollapserulesoptions) | The rules of a set of tiles | [WaveFunctionCollapseRules3D](#wavefunctioncollapserules3d) |

### Promises

Functions whose names end in `Async` take the same options and return a promise at once. The work runs on the worker threads of the engine, and the promise resolves on a later frame. Wait for it with `:await()` inside a coroutine that `async.spawn` starts. Their options also take two keys of the call:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

A promise that is given up rejects with the code `cancelled`, which never stops the app. An unknown option or a value of the wrong type raises at once, in the call, and a failure of the generator itself rejects the promise with the message that the other version raises. An asynchronous generator works on a copy of the `random` field, so the generator that the app passed does not advance, and several calls that run at once each take a `seed` or a `Random` of their own.

Large work takes seconds on a desktop processor, and a phone takes several times longer, so use the `Async` version of everything that an app makes while it plays.

## DistanceField3D

A `DistanceField3D` is a solid on a grid of samples, each of which holds its distance to the surface, below zero inside the solid. Edits join shapes to the solid, cut them out of it or paint it.

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `width`, `height`, `depth` | integer | read | The samples along `x`, `y` and `z`. |
| `spacing` | number | read | The meters between two samples. |
| `origin` | `Vec3` | read | The place of the first sample. |
| `band` | number | read | The farthest distance that a sample keeps. |
| `bounds` | `Box3D` | read | The box from the first sample to the last. |
| `revision` | integer | read | A number that grows with every change of the samples, so code that keeps something made of the field knows when to make it again. |

### procedural3d.newDistanceField(options)

Makes a field without a solid and applies the `edits` to it in order. The table `options` takes these keys:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `width`, `height`, `depth` | integer | `33` | Samples along `x`, `y` and `z`, at least 2 each and up to 33554432 together. |
| `spacing` | number | `0.25` | Meters between two samples. |
| `origin` | `Vec3` | `{0, 0, 0}` | The place of the first sample. |
| `band` | number | four spacings | The farthest distance that a sample keeps, at least two spacings. An edit touches only the samples this near to its shape. |
| `mesh` | [MeshBvh](spatial3d.md) | none | The closed mesh whose inside starts the solid, as [`field:addMesh`](#fieldaddmeshmesh) adds it, before the `edits`. |
| `edits` | list of tables | `{}` | The [edits](#fieldapplyedit) that make the solid. |

```lua
local procedural3d = require('haylen.procedural3d')

local planet = procedural3d.newDistanceField({width = 65, height = 65, depth = 65, spacing = 0.5, origin = {-16, -16, -16}, edits = {
    {shape = 'sphere', radius = 12, relief = {seed = 3, frequency = 0.1, amplitude = 2}},
}})
print(planet.bounds.max.x, planet.band) -- 16.0 2.0
```

### procedural3d.newDistanceFieldAsync(options)

Makes the field with its edits on a worker thread, as [`procedural3d.newDistanceField`](#procedural3dnewdistancefieldoptions) does, and resolves with it.

```lua
local async = require('async')
local procedural3d = require('haylen.procedural3d')

async.spawn(function()
    local cave = procedural3d.newDistanceFieldAsync({width = 129, height = 65, depth = 129, edits = {
        {shape = 'noise', level = 0, relief = {seed = 9, frequency = 0.15, amplitude = 2}},
    }}):await()
    print(cave.width) -- 129
end)
```

### field:apply(edit)

Applies one edit. Returns the `Box3D` around the cells whose surface may have changed, inside the bounds of the field, or `nil` when the edit changed nothing. The table `edit` takes these keys:

| Key | Type | Default | Description |
| --- | --- | --- | --- |
| `operation` | string | `'add'` | What the shape does: `'add'` joins it to the solid, `'subtract'` cuts it out, `'intersect'` keeps only what both share and `'paint'` changes only the colors. |
| `shape` | string | `'sphere'` | The form: `'sphere'`, `'box'`, `'capsule'`, `'cylinder'`, `'torus'`, `'plane'` or `'noise'`. |
| `center` | `Vec3` | `{0, 0, 0}` | The place of the center of the shape. |
| `rotation` | `Quat` | none | The turn of the shape around its center, of any length above 0. |
| `size` | `Vec3` | `{1, 1, 1}` | The size of a box. |
| `rounding` | number | `0` | Meters that the edges of a box round inside it, up to half of its smallest size. |
| `radius` | number | `0.5` | The radius of a sphere, a capsule or a cylinder, or of the ring of a torus. |
| `height` | number | `1` | The height along `y` of a cylinder or of a capsule with its caps, at least two radii for a capsule. |
| `tube` | number | `0.1` | The radius of the tube of a torus, whose ring lies around `y`. |
| `level` | number | `0` | How high the noise of the shape `'noise'` must rise to be solid, from `-1` to `1`. |
| `relief` | table | none | Noise that moves the surface of the shape, which the shape `'noise'` needs. |
| `blend` | number | `0` | Meters over which the seam between the solid and the shape rounds, up to the band. |
| `color` | `Color` | none | The linear color that paints the solid where the shape forms its surface, which the operation `'paint'` needs. A solid that no edit painted has no colors, and white where no edit painted it. |

The shape `'plane'` is the half space under a plane through the center whose normal is `y`, turned by the rotation. The table `relief` takes these keys:

| Key | Type | Default | Description |
| --- | --- | --- | --- |
| `seed` | integer | `0` | The seed of the noise. |
| `frequency` | number | `0.1` | Waves in each meter. |
| `amplitude` | number | `1` | The most meters that the surface moves out or in. |
| `basis`, `fractal`, `octaves`, `lacunarity`, `gain`, `pingPongStrength` | | | The options of [`noise:fractal`](math.md#noisefractalx-y-z-w-options), with their defaults. The `gain` is at least 0. |

```lua
local m = require('haylen.math')
local procedural3d = require('haylen.procedural3d')

local ground = procedural3d.newDistanceField({width = 41, height = 21, depth = 41, origin = {-5, -2.5, -5}})
ground:apply({shape = 'plane', relief = {seed = 5, frequency = 0.2, amplitude = 0.6}, color = m.color('#FF7BC74D'):linear()})
local changed = ground:apply({operation = 'subtract', shape = 'sphere', radius = 1, blend = 0.3})
print(changed:contains({0, 0, 0})) -- true
```

### field:addMesh(mesh)

Joins the inside of a closed mesh, a [`MeshBvh3D`](spatial3d.md) in the space of the field, to the solid, and returns the box around the cells whose surface may have changed, or `nil` when it changed nothing. The closed parts of a mesh may overlap, such as an arm pushed into a body, and join into one solid, where the surfaces hidden inside still count as the nearest ones. A mesh with holes has no inside, so its solid is wrong near them. A field with many samples takes its mesh in the options of [`procedural3d.newDistanceFieldAsync`](#procedural3dnewdistancefieldasyncoptions), which works on a worker thread.

```lua
local physics3d = require('haylen.physics3d')
local procedural3d = require('haylen.procedural3d')
local spatial3d = require('haylen.spatial3d')

local crate = spatial3d.newMeshBvh(physics3d.newBox({1, 1, 1}):triangles())
local solid = procedural3d.newDistanceField({origin = {-4, -4, -4}})
solid:addMesh(crate)
print(solid:distanceAt({0, 0, 0}) < 0) -- true
```

### field:raycast(ray)

Returns the first place where the `Ray3D` `ray` enters the solid as a table with the `point`, the `normal` of the surface, the `distance` from the origin of the ray and its `fraction` of the length of the ray, or `nil`. A ray that starts inside the solid leaves it first. The ray looks at two places in each spacing, so it may miss a part thinner than half a spacing.

```lua
local m = require('haylen.math')
local procedural3d = require('haylen.procedural3d')

local ball = procedural3d.newDistanceField({origin = {-4, -4, -4}, edits = {{radius = 2}}})
local hit = ball:raycast(m.ray3d({0, 10, 0}, {0, -1, 0}))
print(hit.distance) -- 8.0
```

### field:distanceAt(point)

Returns the distance to the surface at a place, blended between the samples around it, below zero inside the solid, or `nil` outside the field. Distances past the band read as the band.

```lua
local procedural3d = require('haylen.procedural3d')

local ball = procedural3d.newDistanceField({origin = {-4, -4, -4}, edits = {{radius = 2}}})
print(ball:distanceAt({2.5, 0, 0}), ball:distanceAt({9, 0, 0})) -- 0.5 nil
```

### field:normalAt(point)

Returns the direction out of the solid at a place as a `Vec3` of length 1, or a zero vector where the samples around the place all hold the band. A place outside the field takes the direction of the nearest place in it, and a place that is not finite gives a zero vector.

### field:fill(callback)

Replaces every sample with what `callback(x, y, z)` returns for its place, the distance to the surface in meters, below zero inside the solid. The function runs once for each sample on the frame thread, so a large field takes its distances from edits or from [`field:setValues`](#fieldvalues-and-fieldsetvaluesdistances) instead. The colors stay.

```lua
local procedural3d = require('haylen.procedural3d')

local waves = procedural3d.newDistanceField({width = 33, height = 17, depth = 33})
waves:fill(function(x, y, z)
    return y - 2 - math.sin(x) * math.sin(z) * 0.5
end)
```

### field:values() and field:setValues(distances)

The method `values` returns every distance in a new float buffer, the samples along `x` next to each other, then the rows along `y` and then the layers along `z`. The method `setValues` takes them back in the same order, from a float buffer or a list of numbers, such as to save a solid that a player changed.

```lua
local procedural3d = require('haylen.procedural3d')

local first = procedural3d.newDistanceField({edits = {{center = {4, 4, 4}, radius = 2}}})
local second = procedural3d.newDistanceField()
second:setValues(first:values())
print(second:distanceAt({4, 4, 4}) < 0) -- true
```

### field:colors() and field:setColors(colors)

The method `colors` returns the paint of the solid in a new float buffer, the linear red, green, blue and alpha of each sample in the order of [`field:values`](#fieldvalues-and-fieldsetvaluesdistances), or `nil` for a solid that no edit painted. The method `setColors` takes them back, from a float buffer or a list of numbers, and `nil` takes the paint off. The distances hold no paint, so save both for a solid that a player painted.

```lua
local m = require('haylen.math')
local procedural3d = require('haylen.procedural3d')

local first = procedural3d.newDistanceField({edits = {{center = {4, 4, 4}, radius = 2, color = m.color('#FF7BC74D'):linear()}}})
local second = procedural3d.newDistanceField()
second:setValues(first:values())
second:setColors(first:colors())
print(procedural3d.surface(second):has('color')) -- true
```

### field:copy()

Returns a new field with the same samples and colors.

```lua
local procedural3d = require('haylen.procedural3d')

local before = procedural3d.newDistanceField({edits = {{center = {4, 4, 4}, radius = 2}}})
local after = before:copy()
after:apply({operation = 'subtract', center = {4, 4, 4}, radius = 1})
print(before:distanceAt({4, 4, 4}) < 0, after:distanceAt({4, 4, 4}) > 0) -- true true
```

## Surfaces

### procedural3d.surface(field, options)

Returns the surface of the solid of a [`DistanceField3D`](#distancefield3d) as a [`MeshData3D`](graphics3d.md#meshdata3d) with smooth normals, and with vertex colors once an edit painted the solid, or `nil` where no surface crosses the region. The meshes of regions side by side meet without a crack, and so do those of two fields that [overlap by two cells](../3d/procedural.md#worlds-larger-than-one-field). The table `options` takes these keys:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `method` | string | `'surfaceNets'` | `'surfaceNets'` gives one vertex in each cell, for even triangles and soft edges, and `'marchingCubes'` gives vertices on the lines between the samples, which keep every detail. |
| `region` | `Box3D` | the field | The cells whose centers the box holds. |
| `level` | number | `0` | The distance at which the surface lies, so a level above zero grows the solid by as many meters. |

```lua
local graphics3d = require('haylen.graphics3d')
local procedural3d = require('haylen.procedural3d')

local ball = procedural3d.newDistanceField({origin = {-4, -4, -4}, edits = {{radius = 2}}})
local mesh = graphics3d.newMesh(procedural3d.surface(ball, {method = 'marchingCubes'}))
```

### procedural3d.surfaceAsync(field, options)

Builds the surface on a worker thread, as [`procedural3d.surface`](#procedural3dsurfacefield-options) does, and resolves with the mesh or `nil`. The job works on a copy of the samples of its region, so edits after the call do not reach it.

```lua
local async = require('async')
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local procedural3d = require('haylen.procedural3d')

local ball = procedural3d.newDistanceField({origin = {-4, -4, -4}, edits = {{radius = 2}}})
async.spawn(function()
    local upper = procedural3d.surfaceAsync(ball, {region = m.box3d({-4, 0, -4}, {4, 4, 4})}):await()
    local mesh = graphics3d.newMesh(upper)
end)
```

## VoxelVolume3D

A `VoxelVolume3D` is a world of blocks. Every voxel holds the number of its block, from 1 to 65535, and 0 is air. Voxels and chunks are `Vec3` values of whole numbers, which may be below zero. The voxels count up to 1048576 from the first one along each axis, and one call fills up to 67108864 of them.

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `voxelSize` | number | read | The meters of each side of a voxel. |
| `chunkSize` | integer | read | The voxels along each side of a chunk. |
| `origin` | `Vec3` | read | The place of the lowest corner of the voxel `{0, 0, 0}`. |

### procedural3d.newVoxelVolume(options)

Makes a world of air. The table `options` takes these keys:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `voxelSize` | number | `1` | Meters of each side of a voxel. |
| `chunkSize` | integer | `16` | Voxels along each side of a chunk, from 4 to 64. |
| `origin` | `Vec3` | `{0, 0, 0}` | The place of the lowest corner of the voxel `{0, 0, 0}`. |

```lua
local procedural3d = require('haylen.procedural3d')

local world = procedural3d.newVoxelVolume({voxelSize = 0.5})
world:fill({0, 0, 0}, {15, 3, 15}, 1)
print(world:blockAt({2, 3, 2}), world:blockAt({2, 4, 2})) -- 1 0
```

### volume:blockAt(voxel) and volume:setBlock(voxel, block)

The method `blockAt` returns the block of a voxel, and `setBlock` writes it, where block 0 digs it out.

```lua
local procedural3d = require('haylen.procedural3d')

local world = procedural3d.newVoxelVolume()
world:setBlock({-3, 0, 7}, 12)
print(world:blockAt({-3, 0, 7})) -- 12
```

### volume:fill(low, high, block)

Writes the block in every voxel from `low` to `high` with both of them.

### volume:fillGround(ground)

Fills columns of blocks up to a grid of heights. A voxel belongs to the ground when its center lies under the height of its column. The table `ground` takes these keys:

| Key | Type | Default | Description |
| --- | --- | --- | --- |
| `width`, `depth` | integer | required | The columns along `x` and `z`. |
| `heights` | FloatBuffer or list | required | The height of each column in meters above the origin, row by row from the smallest `z`, as [`noise:sampleGrid`](math.md#noisesamplegridoptions) returns them. |
| `layers` | list of tables | required | The blocks of a column from its top down, each `{block, thickness}` with a thickness of 1 voxel by default. The last layer reaches the bottom. |
| `x`, `z` | integer | `0` | The first column. |
| `bottom` | integer | `0` | The lowest voxel of every column. |

```lua
local procedural3d = require('haylen.procedural3d')

local world = procedural3d.newVoxelVolume()
world:fillGround({width = 2, depth = 1, heights = {3, 5}, layers = {{block = 2}, {block = 1}}})
print(world:blockAt({0, 2, 0}), world:blockAt({1, 4, 0}), world:blockAt({1, 0, 0})) -- 2 2 1
```

### volume:fillVeins(veins)

Writes a block where noise rises above a level, such as caves of air or veins of ore. The noise reads the centers of the voxels. The table `veins` takes these keys:

| Key | Type | Default | Description |
| --- | --- | --- | --- |
| `low`, `high` | `Vec3` | `{0, 0, 0}` | The box of voxels, with both ends. |
| `block` | integer | `0` | The block that it writes. |
| `replaces` | integer | none | Changes only the voxels of this block. |
| `level` | number | `0.4` | How high the noise must rise, from `-1` to `1`. A higher level makes thinner veins. |
| `seed` | integer | `0` | The seed of the noise. |
| `frequency` | number | `0.05` | Waves in each meter. |
| `basis`, `fractal`, `octaves`, `lacunarity`, `gain`, `pingPongStrength` | | | The options of [`noise:fractal`](math.md#noisefractalx-y-z-w-options), with their defaults. The `gain` is at least 0. |

```lua
local procedural3d = require('haylen.procedural3d')

local world = procedural3d.newVoxelVolume()
world:fill({0, 0, 0}, {63, 31, 63}, 1)
world:fillVeins({low = {0, 1, 0}, high = {63, 31, 63}, level = 0.45, seed = 3, frequency = 0.08})
world:fillVeins({low = {0, 0, 0}, high = {63, 12, 63}, block = 4, replaces = 1, level = 0.6, seed = 4, frequency = 0.2})
```

### volume:fillGroundAsync(ground) and volume:fillVeinsAsync(veins)

Do the same work on the worker threads and return a promise of `nil`, so a world grows while the game runs. Their tables take the keys above and `owner` and `cancel` of every [promise](#promises). A value out of its range raises at once, in the call.

The work reads the blocks as they are at the call. The game goes on building and digging meanwhile, and a voxel that changed since the call keeps its new block. The world takes the whole result of a call in one frame, the one in which its promise resolves, so a game with a large world splits the filling into several calls, such as one for each region of 64 by 64 columns. A call that is given up changes nothing. Wait for a call before the next one that builds on its blocks, such as the caves in a ground.

```lua
local async = require('async')
local procedural3d = require('haylen.procedural3d')

async.spawn(function()
    local heights = {}
    for column = 1, 64 * 64 do
        heights[column] = 24
    end

    local world = procedural3d.newVoxelVolume()
    world:fillGroundAsync({width = 64, depth = 64, heights = heights, layers = {{block = 2}, {block = 1}}}):await()
    world:fillVeinsAsync({low = {0, 1, 0}, high = {63, 23, 63}, level = 0.45, seed = 3}):await()
    print(#world:chunks()) -- 32
end)
```

### volume:raycast(ray, options)

Returns the first block that the `Ray3D` `ray` enters, or `nil`. The result is a table with the `cell`, its `block`, the `point` and the `normal` of the face, the `distance` from the origin of the ray and its `fraction` of the length of the ray. The voxel in front of the face is `hit.cell + hit.normal`. A ray that starts inside a block hits it at once with a normal of zero. The ray may start as far away as it likes, since only the way through the chunks with a block takes time. The table `options` takes `ignore`, a list of blocks that the ray passes through, such as water.

```lua
local m = require('haylen.math')
local procedural3d = require('haylen.procedural3d')

local world = procedural3d.newVoxelVolume()
world:fill({0, 0, 0}, {7, 0, 7}, 1)
local hit = world:raycast(m.ray3d({2.5, 10, 2.5}, {0, -1, 0}))
world:setBlock(hit.cell + hit.normal, 2)
print(hit.distance, world:blockAt({2, 1, 2})) -- 9.0 2
```

### volume:chunks() and volume:takeChanges()

The method `chunks` lists every chunk with a block. The method `takeChanges` lists the chunks whose mesh changed since its last call and forgets them, with the chunk next to a block that changed at its side and the chunks that lost their last block. Both lists run by layer, row and column.

### volume:chunkBlocks(chunk) and volume:setChunkBlocks(chunk, bytes)

The method `chunkBlocks` returns the blocks of a chunk as a string of 2 bytes each, the low byte first on every platform, or `nil` for a chunk of air. The voxels along `x` lie next to each other, then the rows along `y` and then the layers along `z`. The method `setChunkBlocks` takes the same bytes, as a string or a data view.

```lua
local procedural3d = require('haylen.procedural3d')

local first = procedural3d.newVoxelVolume()
first:fill({0, 0, 0}, {20, 5, 5}, 3)
local second = procedural3d.newVoxelVolume()
for _, chunk in ipairs(first:chunks()) do
    second:setChunkBlocks(chunk, first:chunkBlocks(chunk))
end
print(second:blockAt({18, 2, 2})) -- 3
```

### volume:cellAt(point), volume:centerOf(voxel), volume:chunkOf(voxel) and volume:chunkBounds(chunk)

The method `cellAt` returns the voxel that holds a place, `centerOf` the place of the center of a voxel, `chunkOf` the chunk of a voxel and `chunkBounds` the `Box3D` of a chunk.

## Meshes of blocks

### procedural3d.voxelMesh(volume, chunk, options)

Returns the mesh of a chunk of a [`VoxelVolume3D`](#voxelvolume3d) as a [`MeshData3D`](graphics3d.md#meshdata3d) at its place in the world, or `nil` for a chunk without a face to show. It holds only the faces that a player can see, joined into rectangles. The table `options` takes these keys:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `kinds` | list of tables | required | How each block looks, the first one for block 1. |
| `occlusion` | number | `0.5` | The share of light that the darkest corner between blocks loses, from `0` for none to `1`. |
| `merge` | boolean | `true` | Joins equal faces into rectangles. Without it, every face is a square of its own. |

Each kind takes these keys:

| Key | Type | Default | Description |
| --- | --- | --- | --- |
| `material` | integer | `1` | The place of its material in the list of `materials` of the [instance](graphics3d.md). |
| `top`, `side`, `bottom` | integer | the `material` | The material of its top, its four sides and its bottom. |
| `color` | `Color` | white | A linear color that multiplies its material. |
| `transparent` | boolean | `false` | Lets other blocks show through it. It hides only the faces between two blocks of its own kind. |

The texture coordinates count voxels, so a texture that repeats shows once on each block, upright on the sides.

```lua
local graphics3d = require('haylen.graphics3d')
local procedural3d = require('haylen.procedural3d')

local world = procedural3d.newVoxelVolume()
world:fill({0, 0, 0}, {15, 3, 15}, 1)
local mesh = procedural3d.voxelMesh(world, {0, 0, 0}, {kinds = {{material = 1, top = 2}}})
print(mesh.vertexCount, #mesh.submeshes) -- 24 2
local block = graphics3d.newMesh(mesh)
```

### procedural3d.voxelMeshAsync(volume, chunk, options)

Builds the mesh on a worker thread, as [`procedural3d.voxelMesh`](#procedural3dvoxelmeshvolume-chunk-options) does, and resolves with it or `nil`. The job works on a copy of the chunk with the voxels around it, so blocks that change after the call do not reach it.

```lua
local async = require('async')
local procedural3d = require('haylen.procedural3d')

local world = procedural3d.newVoxelVolume()
world:fill({0, 0, 0}, {40, 3, 40}, 1)
async.spawn(function()
    for _, chunk in ipairs(world:takeChanges()) do
        local mesh = procedural3d.voxelMeshAsync(world, chunk, {kinds = {{}}}):await()
        print(chunk.x, chunk.z, mesh.vertexCount)
    end
end)
```

## Erosion

### procedural3d.erode(ground)

Wears a grid of heights with rain and slides and returns a table with three float buffers in the order of the heights: the new `heights`, and how many meters each height lost, `worn`, and gained, `settled`. The heights that went in stay as they are. The table `ground` takes these keys:

| Key | Type | Default | Description |
| --- | --- | --- | --- |
| `heights` | FloatBuffer or list | required | The heights in meters, row by row from the smallest `z`. |
| `width`, `depth` | integer | required | The heights along `x` and `z`, at least 2 each and up to 16777216 together. |
| `spacing` | number | `1` | Meters between two heights. |
| `rain` | table | none | Sends drops down the slopes, before the slides. |
| `slides` | table | none | Lets ground fall that stands too steep. |

The table `rain` takes these keys:

| Key | Type | Default | Description |
| --- | --- | --- | --- |
| `seed` | integer | `0` | The seed of the places where the drops fall. |
| `drops` | integer | `50000` | How many drops fall. |
| `steps` | integer | `32` | How many heights a drop runs over before it dries up. |
| `inertia` | number | `0.05` | How far a drop keeps its way instead of following the slope, from `0` to `1`. |
| `capacity` | number | `2` | How much ground a fast drop carries. |
| `erosion` | number | `0.3` | The share of what a drop may still carry that it takes at each step, from `0` to `1`. |
| `deposition` | number | `0.2` | The share of what a drop carries too much that it leaves at each step, from `0` to `1`. |
| `gravity` | number | `1` | How fast a drop gains speed on a slope. |
| `radius` | integer | `3` | How wide a drop digs, from 1 to 16 heights. |

The table `slides` takes these keys:

| Key | Type | Default | Description |
| --- | --- | --- | --- |
| `passes` | integer | `20` | How often the ground slides. |
| `restAngle` | number | `0.6` | The steepest slope that stays, in radians, from `0` to below a quarter turn. |
| `rate` | number | `0.5` | The share of what stands too steep that falls in each pass, up to `1`. |

```lua
local m = require('haylen.math')
local procedural3d = require('haylen.procedural3d')

local heights = m.noise2d(5):sampleGrid({columns = 65, rows = 65, step = 0.04})
local ground = procedural3d.erode({heights = heights, width = 65, depth = 65, rain = {seed = 5, drops = 5000}})
print(#ground.heights, ground.heights[1] == heights[1]) -- 4225 true
```

### procedural3d.erodeAsync(ground)

Wears the heights on a worker thread, as [`procedural3d.erode`](#procedural3derodeground) does, and resolves with the same table.

```lua
local async = require('async')
local m = require('haylen.math')
local procedural3d = require('haylen.procedural3d')

async.spawn(function()
    local heights = m.noise2d(5):sampleGrid({columns = 257, rows = 257, step = 0.02})
    local ground = procedural3d.erodeAsync({heights = heights, width = 257, depth = 257, rain = {}, slides = {}}):await()
    print(#ground.worn) -- 66049
end)
```

## Scattering

### procedural3d.scatter(options)

Spreads things such as trees, stones and grass over a surface, evenly by its area, and returns a list of `{type, copies}` tables. The `type` counts from 1, and `copies` is a `FloatBuffer` with the matrix of each copy, as [`world:setBatch`](graphics3d.md#worldsetbatchinstance-copies-lists) takes it. The list has a batch for each type in each region, and more where one would hold over 65536 copies. The table `options` takes these keys:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `mesh` | `MeshData3D` | none | The triangles to stand on. A mesh with levels of detail takes the first one. |
| `ground` | table | none | The grid of heights to stand on, in place of a `mesh`. |
| `method` | string | `'random'` | The method `'random'` places `density` things on each square meter at random. The method `'poisson'` keeps them at least `spacing` meters apart, in a straight line, until few gaps stay. |
| `density` | number | `1` | Things on each square meter for `'random'`. |
| `spacing` | number | `1` | The smallest distance for `'poisson'`, in meters. |
| `maximumSpacing` | number | `0` | The distance for `'poisson'` where the share of the `mask` and the `densityMap` is close to 0. Without it, the share thins the things as it does for `'random'`. |
| `attempts` | integer | `30` | How hard `'poisson'` looks for gaps, from 1 to 1000. |
| `mask` | FloatBuffer or list | none | A share from 0 to 1 for each vertex of the mesh or each height of the ground, such as a painted path. |
| `densityMap` | function or noise table | none | A share from 0 to 1 at each place. |
| `exclude` | list | `{}` | The `Box3D` and `Sphere3D` zones that stay empty. |
| `weights` | list of numbers | `{}` | The weight of each type. Without weights, everything has type 1. |
| `layers` | list | `{}` | A list of `{minimum, maximum, weights}` tables. A thing takes the weights of the first layer that holds its height, and nothing stands outside every layer. A layer without a `minimum` or a `maximum` has no end there. |
| `biome` | function or noise table | none | A value at each place that picks the layer, in place of the height. It needs `layers`. |
| `maxSlope` | number | `math.pi / 2` | The steepest ground that carries something, in radians from the level ground. The value `math.pi` also takes ceilings. |
| `minScale`, `maxScale` | number | `1` | The range of the scale of each thing. |
| `alignToNormal` | boolean | `false` | Leans things with the surface instead of standing them up. |
| `offset` | number | `0` | Meters to move each thing along its own up axis, such as below 0 for roots. |
| `regionSize` | number | `0` | The side of the square regions of the world that split the batches, in meters, or `0` for one region. |
| `seed`, `random` | integer, `Random` | `0`, none | The seed of the places, or the generator to draw from. |

The table `ground` takes the `heights`, row by row from the smallest `z`, their `width` and `depth`, the `spacing` between two of them in meters, `1` by default, and the `origin`, the place of the first one when its height is 0.

A map is a function or a noise table. A function receives the place as a `Vec3` and returns a number. A noise table holds a `seed`, `0` by default, a `frequency`, `0.05` by default, and the options of [`noise:fractal`](math.md#noisefractalx-y-z-w-options). Noise goes from -1 to 1. The `densityMap` turns it into a share from 0 to 1, and the `biome` takes it as it is.

```lua
local graphics3d = require('haylen.graphics3d')
local procedural3d = require('haylen.procedural3d')

local hill = graphics3d.primitives.sphere({radius = 20})
local batches = procedural3d.scatter({mesh = hill, method = 'poisson', spacing = 2, weights = {3, 1}, maxSlope = math.rad(40), minScale = 0.8, maxScale = 1.3, seed = 8})
print(#batches, batches[1].type) -- 2 1
```

### procedural3d.scatterAsync(options)

Spreads the things on a worker thread, as [`procedural3d.scatter`](#procedural3dscatteroptions) does, and resolves with the same list. Its maps are noise tables, since a function of the app runs only on the frame thread.

```lua
local async = require('async')
local graphics3d = require('haylen.graphics3d')
local procedural3d = require('haylen.procedural3d')

async.spawn(function()
    local hill = graphics3d.primitives.sphere({radius = 20})
    local batches = procedural3d.scatterAsync({mesh = hill, density = 6, densityMap = {seed = 3, frequency = 0.1}, maxSlope = math.rad(40)}):await()
    print(#batches) -- 1
end)
```

## TreeSkeleton3D

A `TreeSkeleton3D` is the wood of a plant: nodes joined to the node they grew from, each with the radius of the wood there, and the leaves that rules placed. It never changes, so jobs and scripts share it. The [guide](../3d/procedural.md#trees-that-grow) shows how to grow, draw and climb a tree.

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `nodeCount` | integer | read | The nodes of the wood. |
| `leafCount` | integer | read | The leaves that rules or the app placed, without those that `skeleton:mesh` spreads along thin wood. |
| `box` | Box3D | read | The box around the nodes. The thickness of the wood and the leaves reach past it. |

Every function that makes one takes a table `thickness`, which gives each node its radius from the tips down:

| Key | Type | Default | Description |
| --- | --- | --- | --- |
| `tipRadius` | number | `0.01` | The radius at every tip, in meters. |
| `exponent` | number | `2.3` | Where branches meet, the radius below them to the power of this number is the sum of theirs, from 1 to 8. The value 2 keeps the area of the wood, and a higher one gives a slimmer trunk. |
| `taper` | number | `0.005` | How many meters thicker the wood gets for each meter toward the ground. |

### procedural3d.spaceColonization(options)

Grows a tree into the room of its crown and returns its `TreeSkeleton3D`. Points fill the crown, every tip grows toward the points that are closest to it, and a point goes out once wood came near. A root that is far from the crown first grows a trunk toward it. The table `options` takes these keys:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `crown` | Box3D | from `{-1.5, 1.5, -1.5}` to `{1.5, 4.5, 1.5}` | The box of the crown, in meters. |
| `shape` | string | `'ellipsoid'` | The shape that fills the box: `'ellipsoid'`, `'cone'` with its tip at the top, or `'box'`. |
| `pointCount` | integer | `600` | The points that fill the crown, from 1 to 1048576. |
| `points` | list of Vec3 | none | Points of the app, such as along a wall for ivy, in place of the crown, its shape and its count. |
| `root` | Vec3 | `{0, 0, 0}` | Where the wood starts. |
| `segmentLength` | number | `0.12` | The length of each piece of wood, in meters. |
| `influenceDistance` | number | `1` | How far a point draws wood toward it. |
| `killDistance` | number | `0.3` | How near wood comes before a point goes out, at least one segment. A shorter one gives denser twigs. |
| `lift` | number | `0` | Draws every piece toward the sky, or toward the ground below 0, where the points near it pull with a strength of 1. |
| `thickness` | table | the defaults above | The thickness of the wood. |
| `seed`, `random` | integer, `Random` | `0`, none | The seed of the points, or the generator to draw from. |

```lua
local m = require('haylen.math')
local procedural3d = require('haylen.procedural3d')

local fir = procedural3d.spaceColonization({crown = m.box3d({-1.2, 0.8, -1.2}, {1.2, 6, 1.2}), shape = 'cone', pointCount = 1200, seed = 4})
print(fir.nodeCount > 100, fir.leafCount) -- true 0
```

### procedural3d.spaceColonizationAsync(options)

Grows the tree on a worker thread, as [`procedural3d.spaceColonization`](#procedural3dspacecolonizationoptions) does, and resolves with it.

```lua
local async = require('async')
local procedural3d = require('haylen.procedural3d')

async.spawn(function()
    local oak = procedural3d.spaceColonizationAsync({pointCount = 3000, seed = 7}):await()
    local data = oak:meshAsync({leaves = {}}):await()
end)
```

### procedural3d.lSystem(options)

Grows a plant from rules that rewrite a text and returns its `TreeSkeleton3D`. Each round replaces every symbol that has a rule, all at once, and a pen that starts at the origin and points up draws the last text. The table `options` takes these keys:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `axiom` | string | `F` | The text before the first round. |
| `rules` | table | `{}` | The text that each symbol turns into, by the symbol. A list of `{text, weight}` tables picks one of its texts each time, by weights of `1` by default. |
| `rounds` | integer | `4` | How many times the rules run, from 0 to 32. |
| `angle` | number | `math.rad(25)` | The angle of each turn, in radians. |
| `step` | number | `0.25` | The length of a step, in meters. |
| `lengthScale` | number | `1` | The steps of a branch in brackets take this share of the length of the ones around it, above 0 and up to 1. |
| `angleVariation` | number | `0` | Changes each turn by up to this many radians at random. |
| `stepVariation` | number | `0` | Changes each step by up to this share at random, from 0 to below 1. |
| `bend` | number | `0` | Turns the pen toward the ground, or toward the sky below 0, by up to this many radians for each meter of wood. |
| `thickness` | table | the defaults above | The thickness of the wood. |
| `seed`, `random` | integer, `Random` | `0`, none | The seed of the rules and the variations, or the generator to draw from. |

These symbols move the pen, and every other one only takes part in the rules:

| Symbol | What it does |
| --- | --- |
| `F` | Grows wood one step forward. |
| `f` | Moves one step forward without wood. |
| `+`, `-` | Turn left and right. |
| `&`, `^` | Pitch down and up. |
| `\`, `/` | Roll left and right. A Lua string writes a backslash as two of them. |
| `\|` | Turns around. |
| `[`, `]` | Start a branch and go back to where it started. |
| `L` | Places a leaf. |

```lua
local procedural3d = require('haylen.procedural3d')

local twig = procedural3d.lSystem({axiom = 'F[+FL][-FL]FL', rounds = 0, step = 0.1})
print(twig.nodeCount, twig.leafCount) -- 5 3
```

### procedural3d.lSystemAsync(options)

Grows the plant on a worker thread, as [`procedural3d.lSystem`](#procedural3dlsystemoptions) does, and resolves with it.

```lua
local async = require('async')
local procedural3d = require('haylen.procedural3d')

async.spawn(function()
    local fern = procedural3d.lSystemAsync({axiom = 'X', rounds = 6, step = 0.02, rules = {X = 'F[+X][-X]FX', F = 'FF'}}):await()
end)
```

### procedural3d.newTreeSkeleton(options)

Returns the `TreeSkeleton3D` of wood that the app describes, such as roots, corals, cables or a tree drawn by hand. The table `options` takes these keys:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `nodes` | list | `{}` | A list of `{position, parent, radius}` tables. The `position` is `{0, 0, 0}` and the `radius` 0 by default. The `parent` is the number of an earlier node, counted from 1, and a node without one stands on the ground. |
| `leaves` | list | `{}` | A list of `{node, direction}` tables, each with the number of its node and the way it grows, up by default. |
| `thickness` | table | none | Gives every node its radius, in place of the `radius` of each one. |

```lua
local procedural3d = require('haylen.procedural3d')

local fork = procedural3d.newTreeSkeleton({
    nodes = {{}, {position = {0, 1, 0}, parent = 1}, {position = {0.5, 1.6, 0}, parent = 2}, {position = {-0.5, 1.6, 0}, parent = 2}},
    thickness = {tipRadius = 0.05},
})
print(#fork:segments()) -- 3
```

### skeleton:mesh(options)

Returns the [`MeshData3D`](graphics3d.md#meshdata3d) of the bark, with material slot 1, and of the leaves, with material slot 2. The table `options` is optional and takes these keys:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `sides` | integer | `8` | The sides of the thickest wood, from 3 to 64. Thinner wood takes fewer, down to 3. |
| `minRadius` | number | `0` | Leaves out wood thinner than this, in meters, such as for a mesh that shows from far away. The leaves along that wood go with it, and those that a rule placed stay, so a value at or above the `maxRadius` of the leaves makes a tree without rules bare. |
| `barkLength` | number | `1` | The picture of the bark repeats every so many meters along the wood, and as often around it as its girth needs. |
| `leaves` | table | none | Gives the tree leaves. An empty table takes every default. |
| `seed`, `random` | integer, `Random` | `0`, none | The seed of the leaves, or the generator to draw from. |

The table `leaves` takes these keys:

| Key | Type | Default | Description |
| --- | --- | --- | --- |
| `size` | Vec2 | `{0.1, 0.14}` | The width and the length of a leaf, in meters. Its stem is at the bottom of its picture. |
| `spacing` | number | `0.06` | The meters between two leaves along the wood. |
| `maxRadius` | number | `0.02` | Leaves stand on wood up to this radius, in meters, and wherever a rule placed one. |
| `tilt` | number | `0.9` | How far a leaf leans away from its twig, in radians. |
| `variation` | number | `0.25` | Changes the size of each leaf by up to this share, from 0 to below 1. |
| `cards` | integer | `1` | The flat cards of each leaf, from 1 to 8, which cross at its stem. |
| `roundness` | number | `0.7` | Bends the normals from those of the cards at 0 to straight out of the middle of the crown at 1. |

```lua
local graphics3d = require('haylen.graphics3d')
local procedural3d = require('haylen.procedural3d')

local tree = procedural3d.spaceColonization({seed = 2})
local data = tree:mesh({leaves = {size = {0.12, 0.16}, cards = 2}})
print(#data.submeshes) -- 2
local mesh = graphics3d.newMesh(data)
```

### skeleton:meshAsync(options)

Builds the mesh on a worker thread, as [`skeleton:mesh`](#skeletonmeshoptions) does, and resolves with it.

### skeleton:segments(options)

Returns the pieces of wood between two nodes as a list of `{from, to, fromRadius, toRadius}` tables, from the ground up, such as for the capsules of a body or a path to climb. The optional table `options` takes `minRadius`, the smallest radius at the end of a piece that stays in the list, 0 by default.

## CityLayout3D

A `CityLayout3D` is the plan of a city on the ground: its streets, the blocks between them and the lots of each block. A point of the plan is a `Vec2` whose `x` is `x` in the world and whose `y` is `z`, in meters. It never changes, so jobs and scripts share it. The [guide](../3d/procedural.md#cities-of-streets-lots-and-buildings) builds a district on one.

### procedural3d.cityLayout(options)

Plans a city inside an outline and returns its `CityLayout3D`. Streets cut the outline across its longer way until every block is small enough, and lots split the yards of the blocks in the same way. The table `options` takes these keys:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `outline` | list of Vec2 | required | The convex outline of the city in either winding, from 3 to 256 corners within 8192 meters from 0. Its sides count as sides of streets. |
| `blockArea` | number | `9000` | The largest area of a block in square meters. |
| `streetWidth`, `avenueWidth` | number | `9`, `18` | The widths of streets and avenues in meters, 1 at least. |
| `avenues` | integer | `1` | How many levels of the cuts are avenues, from 0 to 16. One level makes one avenue, and two levels make up to three. |
| `sidewalk` | number | `3` | The width of the sidewalk around each block, and 0 for none, which leaves only the curbs around the yards. |
| `lotArea` | number | `600` | The largest area of a lot in square meters. |
| `minLotWidth` | number | `10` | The narrowest a lot and its front get, 1 at least. It goes before the area, so a lot that no cut fits stays larger than `lotArea`. |
| `variation` | number | `0.4` | How much smaller than the areas the blocks and the lots may turn out, as a share from 0 to below 1. |
| `irregularity` | number | `0.3` | How far the cuts leave the middle and how far the streets turn, from 0 for a grid to 1. |
| `seed`, `random` | integer, `Random` | `0`, none | The seed of the plan, or the generator to draw from. |

```lua
local procedural3d = require('haylen.procedural3d')

local city = procedural3d.cityLayout({outline = {{0, 0}, {400, 0}, {400, 300}, {0, 300}}, seed = 7})
print(#city:streets(), #city:blocks(), #city:lots())
```

### procedural3d.cityLayoutAsync(options)

Plans the city on a worker thread, as [`procedural3d.cityLayout`](#procedural3dcitylayoutoptions) does, and resolves with it.

```lua
local async = require('async')
local procedural3d = require('haylen.procedural3d')

async.spawn(function()
    local city = procedural3d.cityLayoutAsync({outline = {{-3000, -3000}, {3000, -3000}, {3000, 3000}, {-3000, 3000}}, avenues = 4}):await()
    print(#city:lots())
end)
```

### city:streets()

Returns the list of the streets, each a table with `from` and `to`, the ends of its middle line, its `width` and its convex `outline`, which has a corner also where another street meets it.

### city:blocks()

Returns the list of the blocks, each a table with its convex `outline`, sidewalk included, and its `yard`, the outline inside the sidewalk. The yard of a block that its sidewalk covers is empty.

### city:lots()

Returns the list of the lots, block after block. A yard too narrow for a lot has none. Each lot is a table with these fields:

| Field | Type | Meaning |
| --- | --- | --- |
| `outline` | list of Vec2 | The convex outline of the lot. |
| `block` | integer | The number of its block in `city:blocks()`. |
| `front` | integer | The number of the corner of the outline where the front starts, the longest side of the lot on the sidewalk, which runs to the next corner. |

```lua
local m = require('haylen.math')
local procedural3d = require('haylen.procedural3d')

local city = procedural3d.cityLayout({outline = {{0, 0}, {400, 0}, {400, 300}, {0, 300}}})
for _, lot in ipairs(city:lots()) do
    local from, to = lot.outline[lot.front], lot.outline[lot.front % #lot.outline + 1]
    local door = (from + to) * 0.5
    print(lot.block, door.x, door.y)
end
```

### city:groundMesh(options)

Returns the `MeshData3D` of the ground, with a material slot for the streets, one for the sidewalks and one for the yards, in this order, each only where the city has them. A picture of a road lies across a street once and repeats along it by its width, and the pictures of the sidewalks and the yards count meters. The optional table `options` takes this key:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `curb` | number | `0.15` | How high the sidewalks and the yards stand over the streets, in meters. The streets lie at 0. |

```lua
local graphics3d = require('haylen.graphics3d')
local procedural3d = require('haylen.procedural3d')

local city = procedural3d.cityLayout({outline = {{0, 0}, {400, 0}, {400, 300}, {0, 300}}})
local ground = graphics3d.newMesh(city:groundMesh())
```

### city:groundMeshAsync(options)

Builds the ground on a worker thread, as [`city:groundMesh`](#citygroundmeshoptions) does, and resolves with it.

## Buildings

### procedural3d.buildingMesh(plan, options)

Raises a building over a floor plan and returns its `MeshData3D`, with its ground at 0. The first material takes the walls, the second one the windows and the third one the roof, and a building without windows keeps the numbers of its slots. The `plan` is an outline in either winding or a list of outlines, whose points are places on the ground as those of a [`CityLayout3D`](#citylayout3d), and an outline inside another one is a courtyard. The optional table `options` takes these keys:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `floors` | integer | `3` | The floors, from 1 to 512. |
| `floorHeight` | number | `3` | The height of a floor in meters. |
| `groundFloorHeight` | number | `floorHeight` | The height of the ground floor, such as a taller one with shops. |
| `windows` | table | none | Gives the walls windows. An empty table takes every default. |
| `roof` | table | a flat roof | The shape of the roof. |

The table `windows` takes these keys:

| Key | Type | Default | Description |
| --- | --- | --- | --- |
| `size` | Vec2 | `{1.2, 1.5}` | The width and the height of a window. |
| `sill` | number | `0.9` | The height of its lower side over the floor. |
| `spacing` | number | `2.4` | From the middle of one window to the middle of the next, above the width. Each wall takes as many as fit and centers them. |
| `margin` | number | `0.6` | The least wall between a window and the end of its wall. |
| `depth` | number | `0.15` | How far the windows stand back in the wall. |
| `groundFloor` | boolean | `true` | Whether the ground floor has windows too. |

The table `roof` takes these keys:

| Key | Type | Default | Description |
| --- | --- | --- | --- |
| `shape` | string | `'flat'` | The shape: `'flat'`, `'gable'`, which slopes to the long sides and closes the ends with walls, or `'hip'`, which slopes to every side. A roof that slopes needs a plan of one convex outline with up to 64 corners. |
| `parapetHeight` | number | `0.8` | The height of the wall around a flat roof, and 0 for none. |
| `parapetWidth` | number | `0.25` | The width of that wall. It narrows where a short side of the plan leaves it no room. |
| `pitch` | number | `0.6` | The angle of a roof that slopes, in radians from 0 to 1.4. |
| `overhang` | number | `0.4` | How far a roof that slopes reaches over the walls. |
| `thickness` | number | `0.15` | The thickness of a roof that slopes. |

```lua
local procedural3d = require('haylen.procedural3d')

local house = procedural3d.buildingMesh({{0, 0}, {12, 0}, {12, 8}, {0, 8}}, {
    floors = 2, windows = {size = {1, 1.4}, spacing = 2.2}, roof = {shape = 'gable', pitch = 0.7},
})
local yard = {{8, 8}, {22, 8}, {22, 22}, {8, 22}}
local palace = procedural3d.buildingMesh({{{0, 0}, {30, 0}, {30, 30}, {0, 30}}, yard}, {floors = 4, windows = {}})
print(#house.submeshes, #palace.submeshes) -- 3 3
```

### procedural3d.buildingMeshAsync(plan, options)

Raises the building on a worker thread, as [`procedural3d.buildingMesh`](#procedural3dbuildingmeshplan-options) does, and resolves with its `MeshData3D`.

## TileGrid3D

A `TileGrid3D` is a box of cells that each hold a tile and its quarter turns around `y`, counterclockwise seen from above. Tiles are numbers from 0, and `-1` is an empty cell. Cells are vectors of whole numbers that count from `{0, 0, 0}`. The function [`procedural3d.waveFunctionCollapse`](#procedural3dwavefunctioncollapseoptions) returns one, and an app paints one as its sample or as the cells that must stay. A [`TileMap3D`](terrain3d.md#mapsettilesgrid-corner) takes its cells to draw and collide with them.

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `width`, `height`, `depth` | integer | read | The cells along `x`, `y` and `z`. |

### procedural3d.newTileGrid(options)

Makes an empty grid. The table `options` takes `width`, `height` and `depth`, the cells along `x`, `y` and `z`, 1 each by default and up to 4194304 together.

### grid:tileAt(cell) and grid:setTile(cell, tile, turns)

The first returns two integers, the tile of a cell and its quarter turns, which are `-1` and `0` for an empty cell and outside the grid. The second puts a tile into a cell, with `0` turns when `turns` is missing. Turns past a full turn wrap around.

```lua
local procedural3d = require('haylen.procedural3d')

local room = procedural3d.newTileGrid({width = 3, height = 1, depth = 3})
room:setTile({1, 0, 1}, 4, 3)
print(room:tileAt({1, 0, 1})) -- 4 3
print(room:tileAt({0, 0, 0})) -- -1 0
```

### grid:matrices(tile, options)

Returns a `FloatBuffer` with the matrix of every copy of a tile, 16 floats by columns for each, which [`world:setBatch`](graphics3d.md#worldsetbatchinstance-copies-lists) of a render world takes. Each matrix puts the origin of the model on the middle of the floor of its cell and turns it as the tile is. The optional table `options` takes these keys:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `cellSize` | `Vec3` | `{1, 1, 1}` | The meters of a cell along each axis. |
| `origin` | `Vec3` | `{0, 0, 0}` | The lowest corner of the cell `{0, 0, 0}`. |

```lua
local procedural3d = require('haylen.procedural3d')

local street = procedural3d.newTileGrid({width = 4, depth = 1})
street:setTile({0, 0, 0}, 0)
street:setTile({2, 0, 0}, 0, 1)
print(#street:matrices(0, {cellSize = {4, 3, 4}}) / 16) -- 2.0
```

## Wave Function Collapse

Wave Function Collapse fills a box with tiles so that every pair of neighbors follows adjacency rules. It is the algorithm of [`procedural2d.waveFunctionCollapse`](procedural2d.md#wave-function-collapse) with six sides and with tiles that turn.

### procedural3d.waveFunctionCollapse(options)

Fills a box and returns a [`TileGrid3D`](#tilegrid3d), or `nil` when every attempt ran into a contradiction, a cell with no tile left. The rules come from a list of tiles or from a sample:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `tiles` | list of tables | none | The tiles, the first one as the tile 0. |
| `connections` | list of pairs | `{}` | Names that fit each other besides themselves, such as `{'wall', 'air'}`. |
| `oneSided` | list of strings | `{}` | Names that never fit themselves, only the names that `connections` pairs with them, such as the upper end of a stair, which needs a wall and no other stair. |
| `aligned` | list of strings | `{}` | Names that fit above one another only where both tiles have the same turns, such as the two halves of a spiral stair. |
| `allow` | list | `{}` | More rules, each `{first, second, side, firstTurns, secondTurns}`. It lets the tile `second` sit on `side` of the tile `first`, each with its quarter turns, `0` when they are missing. The opposite also holds. |
| `sample` | TileGrid3D | none | A small grid without empty cells. The rules and the weights come from its pairs of neighbors and from how often each tile appears, instead of from `tiles`. |
| `periodicSample` | boolean or table | `false` | Also pairs the cells of the sample across its opposite edges, along every axis or along the ones that a table such as `{x = true, z = true}` names. |
| `turned` | boolean | `false` | Every pair of the sample and of `allow` also holds in its four quarter turns. |
| `turns` | list of integers | `4` for each tile of a sample with turns, else `1` | How many quarter turns each tile of a sample knows apart, from the tile 0 on: `1`, `2` or `4`. |
| `weights` | list of numbers | the weights of the tiles or of the sample | The weight of each tile, from the tile 0 on. A weight of 0 keeps a tile out. |

A tile of the list takes these keys:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `sides` | table of strings | none | The names of the sides `right`, `up`, `back`, `left`, `down` and `forward`, along `+x`, `+y`, `+z`, `-x`, `-y` and `-z`, as the tile stands without a turn. Two sides that touch need the same name or a pair of `connections`. Tiles without `sides` follow only the rules of `allow`. |
| `turns` | integer | `1` | How many quarter turns the tile appears in: `1`, only as it stands, `2`, also a quarter turn on, such as a straight road, or `4`. |
| `weight` | number | `1` | How often the tile appears. Its turns share the weight. |

The output takes these keys:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `width`, `height`, `depth` | integer | `16`, `4` and `16` | The cells of the output along `x`, `y` and `z`. |
| `periodic` | boolean or table | `false` | Also matches the tiles across opposite edges, along every axis or along the ones that a table such as `{x = true, z = true}` names, so the output repeats without a seam. |
| `border` | table of strings | `{}` | The name that everything outside the box shows on a side of it, such as `{down = 'ground', up = 'air'}`. Only sides that fit the name touch that edge. A side without a name takes every tile. |
| `fixed` | TileGrid3D | none | A grid of the size of the output with the tile and the turns that each cell must take. Its empty cells stay free. |
| `attempts` | integer | `10` | How many times to start over after a contradiction, from 1 to 1000. |
| `seed` | integer | `0` | The seed of the choices. |
| `random` | `Random` | none | The generator of the choices, instead of a seed. |

```lua
local procedural3d = require('haylen.procedural3d')

local wall = {right = 'wall', left = 'wall', back = 'wall', forward = 'wall', up = 'floor', down = 'floor'}
local air = {right = 'air', left = 'air', back = 'air', forward = 'air', up = 'air', down = 'air'}
local house = procedural3d.waveFunctionCollapse({
    tiles = {{sides = air, weight = 2}, {sides = wall}},
    connections = {{'wall', 'air'}, {'floor', 'air'}, {'floor', 'ground'}, {'air', 'ground'}},
    border = {down = 'ground', up = 'air'},
    width = 6, height = 3, depth = 6, seed = 4,
})
print(house.width, house.height, house.depth) -- 6 3 6
```

### procedural3d.waveFunctionCollapseAsync(options)

Fills the box on a worker thread, as [`procedural3d.waveFunctionCollapse`](#procedural3dwavefunctioncollapseoptions) does, and resolves with the grid or with `nil`.

```lua
local async = require('async')
local procedural3d = require('haylen.procedural3d')

async.spawn(function()
    local sample = procedural3d.newTileGrid({width = 2, depth = 2})
    for index, cell in ipairs({{0, 0, 0}, {1, 0, 0}, {0, 0, 1}, {1, 0, 1}}) do
        sample:setTile(cell, index % 2)
    end
    local grid = procedural3d.waveFunctionCollapseAsync({sample = sample, periodicSample = true, width = 32, height = 1, depth = 32}):await()
    print(grid.width) -- 32
end)
```

## WaveFunctionCollapseRules3D

A `WaveFunctionCollapseRules3D` holds the tiles, their weights and which tile may sit beside which.

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `tileCount` | integer | read | The number of tiles. |

### procedural3d.waveFunctionCollapseRules(options)

Reads the rule keys of [`procedural3d.waveFunctionCollapse`](#procedural3dwavefunctioncollapseoptions), those of its first table, into rules that an app looks into. Use it to see what a sample taught, or to check a grid that a level editor painted.

### rules:allowed(first, second, side, firstTurns, secondTurns)

Tells whether the tile `second` may sit on `side` of the tile `first`, each with its quarter turns, `0` when they are missing. An unknown tile sits nowhere.

### rules:weight(tile) and rules:turns(tile)

Return the weight of a tile and how many quarter turns it knows apart, both `0` for an unknown tile.

### rules:valid(grid, periodic)

Tells whether every pair of neighbors of a [`TileGrid3D`](#tilegrid3d) follows the rules. An empty cell breaks them. The optional `periodic` also checks the pairs across opposite edges, as the option of the same name does.

```lua
local procedural3d = require('haylen.procedural3d')

local rules = procedural3d.waveFunctionCollapseRules({tiles = {{}, {turns = 4}}, turned = true, allow = {{0, 1, 'right'}}})
print(rules:allowed(0, 1, 'right'), rules:allowed(0, 1, 'forward', 0, 1), rules:allowed(1, 0, 'right')) -- true true false
```

## Metaballs

Metaballs are balls that melt into each other where they come near, such as slime, lava or drops. A ball alone is a sphere, and two balls that meet become one surface. The [guide](../3d/procedural.md#balls-that-melt) shows when to use them.

The balls come as a list of tables:

| Key | Type | Default | Description |
| --- | --- | --- | --- |
| `position` | `Vec3` | `{0, 0, 0}` | The center of the ball in meters. |
| `radius` | number | `0.5` | The radius in meters that the ball has alone. |
| `strength` | number | `1` | How hard the ball pulls. A value above 1 swells it, and one below 0 carves the balls around it. |
| `color` | `Color` | white | The linear color of the ball, which blends with the colors of the others where they melt. |

Many balls that move come faster as a [`FloatBuffer`](collections.md#floatbuffer) with 8 numbers for each ball: `x`, `y`, `z`, radius, strength, red, green and blue. A surface takes up to 1024 balls.

### procedural3d.metaballs(balls, options)

Returns the [`MeshData3D`](graphics3d.md#meshdata3d) of the closed surface of the balls, with smooth normals and colors, or `nil` when no ball reaches into the box. It suits a shape that is built once. The table `options` takes these keys:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `box` | `Box3D` | from `{-2, -2, -2}` to `{2, 2, 2}` | The space that holds the balls. A ball that leaves it ends flat at its side. |
| `spacing` | number | `0.1` | The size of a cell in meters. Smaller cells give a smoother surface with more triangles. The box holds up to 2097152 cells. |
| `reach` | number | `2` | How far a ball pulls at the others, in radii of its own, above 1 and up to 8. A longer reach melts balls that lie farther apart. |

```lua
local graphics3d = require('haylen.graphics3d')
local procedural3d = require('haylen.procedural3d')

local puddle = procedural3d.metaballs({
    {position = {-0.5, 0, 0}, radius = 0.6},
    {position = {0.4, 0.1, 0}, radius = 0.5},
    {position = {0, 0.7, 0}, radius = 0.4, strength = -1},
}, {spacing = 0.05})
local mesh = graphics3d.newMesh(puddle)
```

### procedural3d.metaballsAsync(balls, options)

Builds the surface on a worker thread, as [`procedural3d.metaballs`](#procedural3dmetaballsballs-options) does, and resolves with the mesh or `nil`.

```lua
local async = require('async')
local graphics3d = require('haylen.graphics3d')
local procedural3d = require('haylen.procedural3d')

async.spawn(function()
    local blob = procedural3d.metaballsAsync({{radius = 1}, {position = {1.4, 0, 0}}}, {spacing = 0.04}):await()
    local mesh = graphics3d.newMesh(blob)
end)
```

## MetaballMesh3D

A mesh on the GPU whose surface follows balls that move, made by [`procedural3d.newMetaballMesh`](#procedural3dnewmetaballmeshoptions). It has these properties, which are read only:

| Property | Type | Description |
| --- | --- | --- |
| `mesh` | [`Mesh3D`](graphics3d.md#mesh3d) | The mesh, which any material draws and which shows each update by itself. |
| `maxTriangles` | integer | The most triangles that it holds. |
| `computed` | boolean | Whether compute programs on the GPU build the surface. They compile in the background from the first update on, and the worker threads build the surface until then, or always where it is `false`. |

### procedural3d.newMetaballMesh(options)

Returns a `MetaballMesh3D` without a surface, which its first update brings. The table `options` takes the keys `box`, `spacing` and `reach` of [`procedural3d.metaballs`](#procedural3dmetaballsballs-options) and these ones:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `maxTriangles` | integer | by the box | The most triangles of the surface, from 1 to 1048576. The default suits a surface about twice as large as the sides of the box. Triangles past it stay out, and the log says so once. |
| `compute` | boolean | `true` | Whether the GPU builds the surface where the device has compute programs. `false` leaves the work to the worker threads on every device. |

### metaballs:update(balls)

Gives the mesh the surface of the balls in this frame. Call it before the frame renders, such as in the `update` of a scene, and only when the balls moved. The bounds of the mesh follow the balls.

```lua
local graphics3d = require('haylen.graphics3d')
local procedural3d = require('haylen.procedural3d')

local Slime = {drops = procedural3d.newMetaballMesh({spacing = 0.08}), time = 0}

function Slime.update(dt)
    Slime.time = Slime.time + dt
    local balls = {{radius = 0.6}}
    for drop = 1, 6 do
        local angle = Slime.time + drop
        balls[drop + 1] = {position = {math.cos(angle), math.sin(angle * 1.3) * 0.8, math.sin(angle)}, radius = 0.3}
    end

    Slime.drops:update(balls)
end
```

After the GPU lost its content, the mesh takes the surface of its last balls again by itself.

## TexturePattern3D

A `TexturePattern3D` is the pattern of a texture as one number for each texel, from which the images of the colors, the roughness and the normals of one surface come. It never changes, so jobs and scripts share it. The [guide](../3d/procedural.md#textures-of-noise) shows a material made of one.

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `width`, `height` | integer | read | The size in texels. |
| `depth` | integer | read | The slices of a volume, and 1 for a flat texture. |
| `repeating` | boolean | read | Whether its opposite sides meet, so its normals read across them. |

### procedural3d.texturePattern(options)

Paints layers of noise that repeat without a seam and returns their `TexturePattern3D`. The optional table `options` takes these keys:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `width`, `height` | integer | `256` | The size in texels, up to 16384 on a side. A pattern holds up to 16777216 texels. |
| `depth` | integer | `1` | The slices, more than 1 for a volume. |
| `layers` | list of tables | one layer of its defaults | The layers from the first one up, 32 at most. |
| `normalize` | boolean | `true` | Spreads the numbers from 0 to 1, whatever the layers give. |
| `seed`, `random` | integer, `Random` | `0`, none | The seed of the noise, or the generator to draw from. |

Each layer takes these keys:

| Key | Type | Default | Description |
| --- | --- | --- | --- |
| `kind` | string | `'fractal'` | The noise: `'noise'`, `'fractal'`, `'billow'`, `'ridged'`, `'cells'`, `'distance'` or `'edges'`, which the [guide](../3d/procedural.md#textures-of-noise) shows. |
| `frequency` | integer, Vec2 or Vec3 | `4` | The features across the texture, whole numbers from 1 to 4096. A flat texture takes a `Vec2` and a volume a `Vec3` for a number on each axis, such as `{2, 16}` for the grain of wood. |
| `octaves` | integer | `6` | The layers of finer detail of `'fractal'`, `'billow'` and `'ridged'`, from 1 to 16. Octaves finer than two texels stay out. |
| `gain` | number | `0.5` | The strength of each octave next to the one before it, from 0 to 1. A higher one looks rougher. |
| `jitter` | number | `1` | How far the points of `'cells'`, `'distance'` and `'edges'` move from the middle of their cells, from 0 for a grid to 1. |
| `warp` | number | `0` | Moves every place by up to that many features, which bends the layer into swirls. |
| `amount` | number | `1` | The factor of a layer that is added, and the share that any other blend takes. |
| `blend` | string | `'add'` | How the layer joins the ones before it, which start at 0: `'add'`, `'multiply'`, `'minimum'` or `'maximum'`. |

```lua
local procedural3d = require('haylen.procedural3d')

local bark = procedural3d.texturePattern({
    width = 128, height = 256, seed = 2,
    layers = {{kind = 'ridged', frequency = {8, 2}, warp = 0.5}, {frequency = 16, amount = 0.2}},
})
print(bark.width, bark.height, bark.repeating) -- 128 256 true
```

### procedural3d.texturePatternAsync(options)

Paints the pattern on the worker threads, as [`procedural3d.texturePattern`](#procedural3dtexturepatternoptions) does, and resolves with it.

```lua
local async = require('async')
local procedural3d = require('haylen.procedural3d')

async.spawn(function()
    local cloud = procedural3d.texturePatternAsync({width = 64, height = 64, depth = 64, seed = 5}):await()
    print(cloud.depth) -- 64
end)
```

### procedural3d.newTexturePattern(options)

Makes a pattern of the numbers of the app. The table `options` takes these keys:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `width`, `height` | integer | none | The size in texels, as in [`procedural3d.texturePattern`](#procedural3dtexturepatternoptions). |
| `depth` | integer | `1` | The slices. |
| `values` | [`FloatBuffer`](collections.md#floatbuffer) or list of numbers | none | One number for each texel, row by row from the top and slice by slice. |
| `repeating` | boolean | `false` | Whether the opposite sides meet, so the normals read across them. |

```lua
local procedural3d = require('haylen.procedural3d')

local steps = procedural3d.newTexturePattern({width = 3, height = 1, values = {0, 0.5, 1}})
local picture = steps:image({colors = {'#FF000000', '#FFFF0000'}})
print(picture:pixel(2, 0):toHex()) -- #FFFF0000
```

### pattern:image(gradient, options)

Returns an [`Image`](graphics.md#image) with the color of a gradient at each number, from the first color at 0 to the last one at 1. The table `gradient` takes the `stops` or the `colors` of a [gradient](graphics.md#gradients), and without it the image runs from black to white. The optional table `options` takes `slice`, the slice of a volume, which counts from 0.

### pattern:imageAsync(gradient, options)

Colors the slice on a worker thread, as [`pattern:image`](#patternimagegradient-options) does, and resolves with the image. The table `options` also takes the keys of [promises](#promises).

### pattern:normalMap(options)

Returns the normals of the pattern as an [`Image`](graphics.md#image), as if its numbers were heights. Make its texture with the `colorSpace` `'linear'`. The optional table `options` takes these keys:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `relief` | number | `0.05` | How far the number 1 stands above the number 0, as a share of the width of the texture. A value below 0 turns hills into holes. |
| `slice` | integer | `0` | The slice of a volume. |

```lua
local graphics = require('haylen.graphics')
local procedural3d = require('haylen.procedural3d')

local mud = procedural3d.texturePattern({layers = {{kind = 'edges', frequency = 5}}})
local normals = graphics.newTexture(mud:normalMap({relief = 0.03}), {filter = 'linear', wrap = 'repeat', colorSpace = 'linear'})
```

### pattern:normalMapAsync(options)

Makes the normals on a worker thread, as [`pattern:normalMap`](#patternnormalmapoptions) does, and resolves with the image. The table `options` also takes the keys of [promises](#promises).

### pattern:pixels(gradient)

Returns the colors of every slice, one slice after another, as a string of RGBA bytes. The option `pixels` of a volume texture takes it:

```lua
local graphics = require('haylen.graphics')
local procedural3d = require('haylen.procedural3d')

local cloud = procedural3d.texturePattern({width = 32, height = 32, depth = 32})
local volume = graphics.newTexture(32, 32, {kind = 'volume', depth = 32, pixels = cloud:pixels(), filter = 'linear', wrap = 'repeat', colorSpace = 'linear'})
```

### pattern:pixelsAsync(gradient, options)

Colors the slices on a worker thread, as [`pattern:pixels`](#patternpixelsgradient) does, and resolves with the string. The table `options` takes the keys of [promises](#promises).

### pattern:values()

Returns the numbers as a new [`FloatBuffer`](collections.md#floatbuffer), row by row from the top and slice by slice.

## Combining meshes

These functions join, cut and intersect closed meshes, such as a door in a wall or a tunnel through a hill. They need the plugin `haylen.procedural3d.manifold`, which is off by default, so the app names it in `engine.add` of `haylen.json`. The [guide](../3d/procedural.md#cutting-and-joining-meshes) shows when to use them and when to dig a distance field instead.

### procedural3d.combine(first, second, options)

Returns the [`MeshData3D`](graphics3d.md#meshdata3d) that the operation makes of two meshes, or `nil` when nothing is left. Both meshes stay as they are. Each face keeps the normals, the texture coordinates, the colors and the other attributes of the triangle that it comes from, and the result has one submesh for each material slot. The levels of detail, the morph targets and the barycentric coordinates stay behind.

Both meshes must be closed, with all of their triangles facing out, as every closed primitive is, and together they have up to 1048576 triangles. The table `options` takes these keys:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `operation` | string | `'union'` | `'union'` joins both meshes and drops the faces inside, `'subtract'` cuts the second mesh out of the first one, and `'intersect'` keeps only what both share. |
| `transform` | `Mat4` | none | Places the second mesh in the space of the first one. |
| `material` | integer | none | The material slot that the faces of the second mesh take, counted from 1. Without it, they keep their own slots, which follow those of the first mesh, as with `meshTools.merge`. |

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local procedural3d = require('haylen.procedural3d')

local wall = graphics3d.primitives.box({size = {4, 3, 0.3}})
local door = graphics3d.primitives.box({size = {1, 2, 1}})
local open = procedural3d.combine(wall, door, {operation = 'subtract', transform = m.compose({0, -0.5, 0}), material = 2})
local mesh = graphics3d.newMesh(open)
```

### procedural3d.combineAsync(first, second, options)

Combines the meshes on a worker thread, as [`procedural3d.combine`](#procedural3dcombinefirst-second-options) does, and resolves with the mesh or `nil`. The job works on copies, so both meshes can change after the call.

```lua
local async = require('async')
local graphics3d = require('haylen.graphics3d')
local procedural3d = require('haylen.procedural3d')

local rock = graphics3d.primitives.icosphere({radius = 2, subdivisions = 5})
local drill = graphics3d.primitives.cylinder({topRadius = 0.4, bottomRadius = 0.4, height = 6})
async.spawn(function()
    local pierced = procedural3d.combineAsync(rock, drill, {operation = 'subtract'}):await()
    local mesh = graphics3d.newMesh(pierced)
end)
```

## Errors

A `MeshData3D` whose attributes, indices or submeshes do not fit together raises the sentence that names the problem, as the [errors of a mesh](graphics3d.md#errors) list it.

| Message | When |
| --- | --- |
| `Combining meshes needs the plugin "haylen.procedural3d.manifold", which is off by default. Add it to "engine.add" in "haylen.json" to use it.` | `procedural3d.combine` in an app without the plugin, and without another plugin that combines meshes. |
| `The option "material" counts the material slots of the mesh from 1.` | A `material` of 0. |
| `A boolean takes 1048576 triangles at most for both meshes together, but these have <count>. Simplify them first.` | Meshes with too many triangles. |
| `The transform of the second mesh of a boolean flattens it, so it has no inside. Give every axis a scale other than 0.` | A `transform` with a scale of 0. |
| `The <first or second> mesh of a boolean must be closed, but <count> of its edges have no triangle on the other side, such as the one from <point> to <point>. Close its holes and turn its triangles so all of them face out.` | A mesh with a hole, such as a plane, or with triangles that face different ways. |
| `The <first or second> mesh of a boolean has no triangle with an area, so it has no inside.` | A mesh without triangles, or with flat ones alone. |
| `The triangles of the <first or second> mesh of a boolean must face out of a space that they close, but they face into it. Turn them around.` | A mesh that is inside out. |
| `The triangles of the <first or second> mesh of a boolean must face out of a space that they close, but they close none. Give the mesh a thickness.` | A flat mesh with two sides. |
| `These two meshes make more triangles together than a mesh holds. Simplify them before you combine them.` | A result that is too large. |
| `The radius of the tips of a tree must be above 0 and finite.` | A `tipRadius` that is not above 0. |
| `The exponent of the thickness of a tree must be from 1 to 8.` | An `exponent` out of its range. |
| `The taper of a tree must be 0 or above and finite.` | A `taper` below 0. |
| `A tree holds at most 1048576 nodes, not <count>.` | Too many `nodes`. |
| `Node <place> of the tree needs a finite place and a radius of 0 or above.` | A node with a `position` or a `radius` out of its range. |
| `Node <place> of the tree must stand after the node it grows from.` | A `parent` that names the node itself or a later one. |
| `The option "<parent or node>" is the number of a node, from 1 for the first one, not <number>.` | A number that names no node. |
| `Every leaf of the tree needs a node of the tree and a direction.` | A leaf past the last node, or with a `direction` of length 0. |
| `The keys of "rules" are symbols of one character, such as "F".` | A longer key, or a list in place of the table of `rules`. |
| `The rounds of an L-system must be from 0 to 32, not <number>.` | A number of `rounds` out of its range. |
| `The weight of a rule of "<symbol>" must be above 0 and finite.` | A `weight` that is not above 0. |
| `The rules of an L-system make a text of more than 16777216 symbols. Take fewer rounds.` | Rules that grow too fast for their `rounds`. |
| `The rules grow more than the 1048576 nodes that a tree holds. Take fewer rounds.` | Too much wood. |
| `The rules open a bracket "[" that no "]" closes.` | A branch without its end. |
| `The rules close a bracket "]" that no "[" opened.` | An end without its branch. |
| `The step of an L-system must be above 0 and finite.` | A `step` that is not above 0. |
| `The length scale of an L-system must be above 0 and at most 1.` | A `lengthScale` out of its range. |
| `The step variation of an L-system must be from 0 to below 1.` | A `stepVariation` out of its range. |
| `The angle and the bend of an L-system must be finite, and its angle variation 0 or above.` | An `angle`, a `bend` or an `angleVariation` out of its range. |
| `The crown of a tree must be a finite box with room on every axis.` | A `crown` that is flat or empty. |
| `The crown of a tree takes from 1 to 1048576 points, not <count>.` | A `pointCount` out of its range. |
| `The points of a crown must be finite and at most 1048576.` | Too many `points`, or one that is not finite. |
| `The root and the lift of a tree must be finite.` | A `root` or a `lift` that is not finite. |
| `A tree needs a segment length above 0, a kill distance of at least that length and an influence distance of at least the kill distance, all finite.` | Distances that do not grow in this order. |
| `The tree takes too much work. Give the crown fewer points, a shorter influence distance or longer segments.` | A tree of more than 268435456 comparisons between its points and its wood, which take about two seconds. |
| `The tree grows more than the 1048576 nodes that a tree holds. Give it longer segments or a smaller crown.` | Too much wood. |
| `The bark of a tree takes from 3 to 64 sides, not <count>.` | A number of `sides` out of its range. |
| `The smallest radius of the wood must be 0 or above and finite.` | A `minRadius` below 0. |
| `The length of the bark picture must be above 0 and finite.` | A `barkLength` that is not above 0. |
| `The size and the spacing of leaves must be above 0 and finite.` | A `size` or a `spacing` that is not above 0. |
| `The largest radius of wood with leaves must be 0 or above and finite, and the tilt of the leaves finite.` | A `maxRadius` or a `tilt` out of its range. |
| `The variation of leaves must be from 0 to below 1, and their roundness from 0 to 1.` | A `variation` or a `roundness` out of its range. |
| `A leaf takes from 1 to 8 cards, not <count>.` | A number of `cards` out of its range. |
| `The mesh of the tree needs more than 16777216 vertices. Give it fewer sides, a larger smallest radius or fewer leaves.` | A mesh that is too large. |
| `The outline of a city takes from 3 to 256 corners, not <count>.` | An `outline` that is missing or has too few or too many corners. |
| `The outline of a city stays within 8192 meters from 0.` | An `outline` that is too large or not finite. |
| `The outline of a city must be convex. Split another shape into convex pieces and plan a city on each.` | An `outline` that turns both ways. The function [`m.polygon.decompose`](math.md#mpolygondecomposeshape-maxvertices) splits one. |
| `The streets, the avenues and the lots of a city are from 1 to 8192 meters wide, not <width>.` | A `streetWidth`, an `avenueWidth` or a `minLotWidth` out of its range. |
| `The sidewalks of a city are from 0 to 8192 meters wide, not <width>.` | A `sidewalk` out of its range. |
| `The areas of the blocks and the lots of a city must be above 0 and finite.` | A `blockArea` or a `lotArea` that is not above 0. |
| `From 0 to 16 levels of the streets of a city are avenues, not <count>.` | A number of `avenues` out of its range. |
| `The variation of a city must be from 0 to below 1, and its irregularity from 0 to 1.` | A `variation` or an `irregularity` out of its range. |
| `The city holds more than 262144 blocks and lots. Give it a smaller outline or larger lots.` | A city that is too large for one plan. |
| `The height of the curbs runs from 0 to 8192 meters.` | A `curb` out of its range. |
| `The floor plan of a building takes from 3 to 4096 corners, not <count>.` | A `plan` without corners, or with too many in all of its outlines. |
| `The floor plan of a building stays within 8192 meters from 0.` | A `plan` that is too large or not finite. |
| `The floor plan of a building needs outlines of at least 3 corners that hold an area.` | An outline that is flat, or whose corners share a place. |
| `A roof that slopes needs a floor plan of one convex outline with up to 64 corners. Give the building a flat roof or split its plan.` | The shape `'gable'` or `'hip'` over a plan with a corner that turns in, or with a courtyard. |
| `A building has from 1 to 512 floors, not <count>.` | A number of `floors` out of its range. |
| `The floors of a building are from above 0 to 8192 meters high.` | A `floorHeight` or a `groundFloorHeight` out of its range. |
| `The parapet, the overhang and the thickness of a roof are from 0 to 8192 meters.` | A length of the `roof` out of its range. |
| `The pitch of a roof runs from 0 to 1.4 radians, not <pitch>.` | A `pitch` out of its range. |
| `The windows of a building have a size above 0, and a margin and a depth from 0, of up to 8192 meters.` | A `size`, a `margin` or a `depth` out of its range. |
| `The spacing of the windows of a building goes from the middle of one to the middle of the next, so it must be above their width.` | A `spacing` that is not above the width of the windows. |
| `A window that starts <sill> meters over the floor and is <height> meters high does not fit a floor of <height> meters.` | A window that is higher than the lowest floor with windows. |
| `The building needs more than 4194304 vertices. Give it fewer windows or floors.` | A mesh that is too large. |
| `The pattern of a texture takes from 1 to 32 layers, not <count>.` | An empty list of `layers`, or too many. |
| `Layer <place> of the texture needs a frequency of whole numbers from 1 to 4096.` | A `frequency` out of its range, or with a fraction. |
| `Layer <place> of the texture takes from 1 to 16 octaves, not <count>.` | A number of `octaves` out of its range. |
| `The gain and the jitter of layer <place> of the texture must be from 0 to 1.` | A `gain` or a `jitter` out of its range. |
| `The amount of layer <place> of the texture must be finite, and its warp at most 4096 features.` | An `amount` or a `warp` out of its range. |
| `The pattern of a texture has sides from 1 to 16384 texels and at most 16777216 texels together, not <width> by <height> by <depth>.` | A pattern without texels, or with too many. |
| `The pattern of a texture of <width> by <height> by <depth> texels takes <count> values, not <count>.` | A list of `values` that does not fill the texture. |
| `The pattern of the texture takes too much work. Give it fewer texels, layers or octaves.` | Layers that read more than 1073741824 cells of noise together. At each texel, an octave reads 4 cells of a flat texture and 8 of a volume, the scattered points of `'cells'`, `'distance'` and `'edges'` read 9 and 27, and a `warp` reads as many as one octave. |
| `The values of the pattern of a texture must be finite.` | A value that is infinite or no number. |
| `The pattern of the texture has <count> slices, which count from 0, so it has no slice <number>.` | A `slice` that the pattern lacks. |
| `The height of the relief of a normal map must be finite.` | A `relief` that is not finite. |
| `The box of metaballs needs finite corners and a size above 0 along every axis.` | A `box` without room. |
| `The spacing of metaballs must be a number of meters above 0.` | A `spacing` that is not above 0. |
| `The reach of metaballs must be a number of radii above 1 and up to 8.` | A `reach` out of its range. |
| `The box of the metaballs holds more than 2097152 cells. Give it a longer "spacing" or a smaller "box".` | Too many cells. |
| `Metaballs take at most 1024 balls, not <count>.` | Too many balls. |
| `The ball <place> of the metaballs needs a finite position and strength and a radius above 0.` | A ball with a `radius` of 0 or below, or with a number that is not finite. |
| `A buffer of balls holds 8 numbers for each one, its x, y, z, radius, strength, red, green and blue, and this one holds <count>.` | A `FloatBuffer` whose length is no multiple of 8. |
| `The mesh of the metaballs holds from 1 to 1048576 triangles.` | A `maxTriangles` out of its range. |
| `A distance field needs at least 2 samples along each axis.` | A `width`, `height` or `depth` below 2. |
| `A distance field holds up to 33554432 samples. Split a larger world into several fields, or make the spacing larger.` | Too many samples together. |
| `The spacing of a distance field must be above 0 and finite, and its origin finite.` | A `spacing` that is not above 0. |
| `The band of a distance field must be at least two spacings, or 0 for four of them.` | A `band` that is too narrow. |
| `The <name> of a shape of a distance field must be above 0 and finite.` | A `radius`, `size`, `height`, `tube`, relief `frequency` or relief `amplitude` that is not above 0. |
| `The center and the level of a shape of a distance field must be finite.` | A `center` or a `level` that is not a finite number. |
| `The rotation of a shape of a distance field must be a quaternion with a finite length above 0.` | A `rotation` such as `{0, 0, 0, 0}`. |
| `An edit that paints a distance field needs a color.` | The operation `'paint'` without a `color`. |
| `The "color" of an edit of a distance field must be a color of finite numbers.` | A part of the `color` that is not a finite number. |
| `The rounding of a box of a distance field runs from 0 to half of its smallest size.` | A `rounding` that does not fit in the box. |
| `The height of a capsule of a distance field holds both of its caps, so it is at least two radii.` | A capsule shorter than its caps. |
| `A shape of noise of a distance field needs a relief, which gives its noise.` | The shape `'noise'` without a `relief`. |
| `The relief of a shape of a distance field sums from 1 to 16 octaves.` | An `octaves` out of its range. |
| `The lacunarity, the gain and the ping-pong strength of the relief of a distance field must be finite, the gain at least 0, and so small that every octave of the noise stays finite.` | A `lacunarity`, `gain` or `pingPongStrength` that is not finite or that makes a later octave endless, or a `gain` below 0. |
| `The blend of an edit of a distance field runs from 0 to the band of the field, <band> meters here. Make the field with a larger band.` | A `blend` past the band. |
| `The distance field has <count> samples, but the list holds <count> distances.` | A list of `field:setValues` of another length. |
| `The distances of a distance field must be finite.` | A distance of `field:fill` or `field:setValues` that is not finite. |
| `The distance field has <count> samples, but the list holds <count> colors.` | A list of `field:setColors` of another length. |
| `The colors of a distance field take 4 numbers for each sample, but the list holds <count>.` | A list of `field:setColors` that is empty or splits a color. |
| `The "colors" of a distance field must be colors of finite numbers.` | A color of `field:setColors` that is not finite. |
| `A float buffer holds at most 67108864 floats, and <count> were asked for.` | The colors of a painted field of more than 16777216 samples in `field:colors`. |
| `The level of the surface of a distance field must be finite.` | A `level` of a surface that is not finite. |
| `The region of a distance field needs corners that are numbers.` | A `region` of a surface with a corner that is no number, such as the result of `0 / 0`. |
| `The voxel size of a voxel volume must be above 0 and finite, and its origin finite.` | A `voxelSize` that is not above 0. |
| `The chunks of a voxel volume have from 4 to 64 voxels along each side.` | A `chunkSize` out of its range. |
| `Cells, voxels and chunks are vectors of whole numbers from -1048576 to 1048576.` | A cell, a voxel or a chunk with a fraction, or too far away. |
| `The voxels of a volume count from -1048576 to 1048576 along each axis, and a box of them runs from its lowest voxel to its highest one.` | A box that leaves the volume, or whose `low` lies past its `high`. |
| `One call fills up to 67108864 voxels. Fill a larger box in parts.` | A box that is too large. |
| `The ground of a voxel volume needs a width and a depth of at least one column and one height for each column.` | A list of `heights` of another length than `width` times `depth`. |
| `The ground of a voxel volume needs at least one layer, each at least one voxel thick.` | An empty list of `layers`, or a `thickness` below 1. |
| `The heights of the ground of a voxel volume must be finite and inside the volume.` | A height that is not finite or too large. |
| `The frequency of the veins of a voxel volume must be above 0 and finite, and their level finite.` | A `frequency` or a `level` out of its range. |
| `The veins of a voxel volume sum from 1 to 16 octaves.` | An `octaves` out of its range. |
| `The lacunarity, the gain and the ping-pong strength of the veins of a voxel volume must be finite, the gain at least 0, and so small that every octave of the noise stays finite.` | A `lacunarity`, `gain` or `pingPongStrength` that is not finite or that makes a later octave endless, or a `gain` below 0. |
| `A chunk of this voxel volume holds <count> blocks, but the list holds <count>.` | Bytes of `volume:setChunkBlocks` of another length. |
| `The blocks of a chunk of a voxel volume take 2 bytes each.` | An odd count of bytes. |
| `The chunks of this voxel volume count from <first> to <last> along each axis.` | A chunk too far away for `volume:setChunkBlocks`. |
| `The materials of a kind of block count from 1.` | A `material`, `top`, `side` or `bottom` of 0. |
| `The chunk holds the block <block>, but the list of kinds describes only <count>.` | A block without a kind. |
| `The occlusion of the mesh of a voxel volume is a share of the light from 0 to 1.` | An `occlusion` out of its range. |
| `Erosion works on a grid of at least 2 by 2 heights and of up to 16777216 together.` | A `width` and `depth` out of their range. |
| `The grid of the erosion has <width> by <depth> heights, but the list holds <count>.` | A list of `heights` of another length. |
| `The spacing of the erosion must be above 0 and finite.` | A `spacing` that is not above 0. |
| `The heights of the erosion must stay within 1000000000 meters and within 1000000000 spacings from 0.` | A height that is not finite or too large, or a `spacing` too small for it. |
| `The inertia, the erosion and the deposition of the rain are shares from 0 to 1.` | One of them out of its range. |
| `The capacity and the gravity of the rain run from 0 to 1000000.` | A `capacity` or a `gravity` out of its range. |
| `The radius of the rain runs from 1 to 16 samples.` | A `radius` out of its range. |
| `The rain needs a grid whose sides are longer than two of its radii.` | A grid too small for the `radius`. |
| `The drops of a rain with the radius <radius> take at least one step each and up to <count> together.` | Too many `drops` times `steps`, which take up to 67108864 together with a `radius` up to 3 and fewer with a wider one. |
| `The passes of the slides are from 0 on and work on up to 536870912 heights together.` | Too many `passes` for the grid. |
| `The angle of rest of the slides runs from 0 to a quarter turn, and their rate from above 0 to 1.` | A `restAngle` or a `rate` out of its range. |
| `A scatter stands on a "mesh" or on a "ground", one of the two.` | Both of them, or neither. |
| `The "<option>" option takes a function or a noise table.` | A `densityMap` or a `biome` of another type. |
| `Asynchronous scattering takes a noise table for "<option>" instead of a function.` | A function in `procedural3d.scatterAsync`. |
| `The ground of a scatter has <width> by <depth> heights, at least 2 each way, but the list holds <count>.` | A list of `heights` of another length, or a side below 2. |
| `The spacing of the ground of a scatter must be above 0 and finite.` | A `spacing` of the `ground` that is not above 0. |
| `The surface of a scatter needs an area above 0 and finite places.` | A mesh without triangles, or a height that is not finite. |
| `Scattering needs a finite density of at least zero and a finite positive spacing.` | A `density` below 0 or a `spacing` that is not above 0. |
| `The "maximumSpacing" of a scatter must be finite and at least its spacing.` | A `maximumSpacing` below the `spacing`. |
| `Poisson sampling needs between 1 and 1000 attempts.` | An `attempts` out of its range. |
| `Poisson sampling draws up to 1073741824 places over a surface, so it needs fewer attempts or a larger spacing.` | Too many `attempts` for the area. |
| `Scattering over this surface would need more than 16777216 points, so the density must be lower or the spacing larger.` | Too many things for one call. |
| `The mask of a scatter holds a share for each of the <count> vertices of its surface, not <count>.` | A `mask` of another length. |
| `The mask of a scatter holds shares from 0 to 1.` | A share out of its range. |
| `The steepest slope of a scatter runs from 0 to half a turn.` | A `maxSlope` out of its range. |
| `The scales of a scatter must be above 0 and finite, the largest at least the smallest, and its offset finite.` | A `minScale`, a `maxScale` or an `offset` out of its range. |
| `The biome of a scatter picks a layer, so it needs "layers".` | A `biome` without `layers`. |
| `The size of the regions of a scatter must be 0 or a finite number above it.` | A `regionSize` below 0. |
| `The generator placed more copies than a float buffer holds. Fill a smaller space.` | A tile with too many copies for `grid:matrices`. |
| `A grid of tiles needs at least one cell on each side and at most 4194304 cells.` | A `width`, `height` or `depth` below 1, or too many cells together. |
| `The cell (<x>, <y>, <z>) is outside the grid of tiles.` | A cell of `grid:setTile` outside the grid. |
| `A tile of a grid is a number from 0 on, or -1 for an empty cell.` | A tile below `-1`. |
| `The cells of a grid of tiles need finite sides above zero and a finite origin.` | A `cellSize` that is not above 0. |
| `Wave function collapse needs from 1 to 4096 tiles.` | No tiles, or more than 4096 with each of their turns. |
| `A tile of a wave function collapse in 3D knows 1, 2 or 4 quarter turns.` | Another count of `turns`. |
| `The tile <tile> of the rules has no name on its side "<side>".` | A tile that names only some of its `sides`, or none beside tiles that do. |
| `The rules have no tile <tile>.` | A rule, a weight or a fixed cell with a tile beyond the list. |
| `Tile weights must be finite and cannot be negative.` | A weight that is negative or not finite. |
| `Every cell of a sample must hold a tile number from 0 to 4095.` | A sample with an empty cell. |
| `Wave function collapse tracks at most 4194304 cells times tiles, so the output or the tile set is too large.` | An output with too many cells for its tiles, each of their turns counted. |
| `Wave function collapse takes from 1 to 1000 attempts.` | An `attempts` out of its range. |
| `The fixed cells must match the size of the output.` | A `fixed` grid of another size. |
| `A border needs rules made from the names on the sides of tiles.` | A `border` with a sample or with tiles without `sides`. |
| `The side "<side>" of the output is periodic, so it has no border.` | A `border` on a side that `periodic` repeats. |
