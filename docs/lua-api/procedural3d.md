# 📖 `haylen.procedural3d`

The module `haylen.procedural3d` makes 3D content from a few options and a seed: solids of any form that players dig and paint, worlds of blocks, ground that rain and slides wear, and the meshes that draw them. The same options give the same content to the bit on every platform. Every distance and size is in meters. The [procedural guide](../3d/procedural.md) explains which generator suits which content and how the results reach the renderer, the physics and the navigation.

```lua
local procedural3d = require('haylen.procedural3d')
```

## Functions

The module has these functions. Each one is described in the section of what it makes.

| Function | Returns | Section |
| --- | --- | --- |
| [`procedural3d.erode(ground)`](#procedural3derodeground) | Worn heights with their marks | [Erosion](#erosion) |
| [`procedural3d.erodeAsync(ground)`](#procedural3derodeasyncground) | A promise of the same heights | [Erosion](#erosion) |
| [`procedural3d.newDistanceField(options)`](#procedural3dnewdistancefieldoptions) | A solid on a grid of samples | [DistanceField3D](#distancefield3d) |
| [`procedural3d.newDistanceFieldAsync(options)`](#procedural3dnewdistancefieldasyncoptions) | A promise of the same solid | [DistanceField3D](#distancefield3d) |
| [`procedural3d.newVoxelVolume(options)`](#procedural3dnewvoxelvolumeoptions) | A world of blocks | [VoxelVolume3D](#voxelvolume3d) |
| [`procedural3d.surface(field, options)`](#procedural3dsurfacefield-options) | The mesh of the surface of a solid | [Surfaces](#surfaces) |
| [`procedural3d.surfaceAsync(field, options)`](#procedural3dsurfaceasyncfield-options) | A promise of the same mesh | [Surfaces](#surfaces) |
| [`procedural3d.voxelMesh(volume, chunk, options)`](#procedural3dvoxelmeshvolume-chunk-options) | The mesh of a chunk of blocks | [Meshes of blocks](#meshes-of-blocks) |
| [`procedural3d.voxelMeshAsync(volume, chunk, options)`](#procedural3dvoxelmeshasyncvolume-chunk-options) | A promise of the same mesh | [Meshes of blocks](#meshes-of-blocks) |

### Promises

Functions whose names end in `Async` take the same options and return a promise at once. The work runs on the worker threads of the engine, and the promise resolves on a later frame. Wait for it with `:await()` inside a coroutine that `async.spawn` starts. Their options also take two keys of the call:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

A promise that is given up rejects with the code `cancelled`, which never stops the app. An unknown option or a value of the wrong type raises at once, in the call, and a failure of the generator itself rejects the promise with the message that the other version raises.

## DistanceField3D

A `DistanceField3D` is a solid on a grid of samples, each of which holds its distance to the surface, below zero inside the solid. Edits join shapes to the solid, cut them out of it or paint it.

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `width`, `height`, `depth` | integer | read | The samples along `x`, `y` and `z`. |
| `spacing` | number | read | The meters between two samples. |
| `origin` | `Vec3` | read | The place of the first sample. |
| `band` | number | read | The farthest distance that a sample keeps. |
| `bounds` | `Box3D` | read | The box from the first sample to the last. |

### procedural3d.newDistanceField(options)

Makes a field without a solid and applies the `edits` to it in order. The table `options` takes these keys:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `width`, `height`, `depth` | integer | `33` | Samples along `x`, `y` and `z`, at least 2 each and up to 33554432 together. |
| `spacing` | number | `0.25` | Meters between two samples. |
| `origin` | `Vec3` | `{0, 0, 0}` | The place of the first sample. |
| `band` | number | four spacings | The farthest distance that a sample keeps, at least two spacings. An edit touches only the samples this near to its shape. |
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

### volume:raycast(ray, options)

Returns the first block that the `Ray3D` `ray` enters, or `nil`. The result is a table with the `cell`, its `block`, the `point` and the `normal` of the face, the `distance` from the origin of the ray and its `fraction` of the length of the ray. The voxel in front of the face is `hit.cell + hit.normal`. A ray that starts inside a block hits it at once with a normal of zero. The table `options` takes `ignore`, a list of blocks that the ray passes through, such as water.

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

## Errors

| Message | When |
| --- | --- |
| `A distance field needs at least 2 samples along each axis.` | A `width`, `height` or `depth` below 2. |
| `A distance field holds up to 33554432 samples. Split a larger world into several fields, or make the spacing larger.` | Too many samples together. |
| `The spacing of a distance field must be above 0 and finite, and its origin finite.` | A `spacing` that is not above 0. |
| `The band of a distance field must be at least two spacings, or 0 for four of them.` | A `band` that is too narrow. |
| `The <name> of a shape of a distance field must be above 0 and finite.` | A `radius`, `size`, `height`, `tube`, relief `frequency` or relief `amplitude` that is not above 0. |
| `The center and the level of a shape of a distance field must be finite.` | A `center` or a `level` that is not a finite number. |
| `The rotation of a shape of a distance field must be a quaternion with a finite length above 0.` | A `rotation` such as `{0, 0, 0, 0}`. |
| `An edit that paints a distance field needs a color.` | The operation `'paint'` without a `color`. |
| `The color of an edit of a distance field must be finite.` | A part of the `color` that is not a finite number. |
| `The rounding of a box of a distance field runs from 0 to half of its smallest size.` | A `rounding` that does not fit in the box. |
| `The height of a capsule of a distance field holds both of its caps, so it is at least two radii.` | A capsule shorter than its caps. |
| `A shape of noise of a distance field needs a relief, which gives its noise.` | The shape `'noise'` without a `relief`. |
| `The relief of a shape of a distance field sums from 1 to 16 octaves.` | An `octaves` out of its range. |
| `The lacunarity, the gain and the ping-pong strength of the relief of a distance field must be finite, the gain at least 0, and so small that every octave of the noise stays finite.` | A `lacunarity`, `gain` or `pingPongStrength` that is not finite or that makes a later octave endless, or a `gain` below 0. |
| `The blend of an edit of a distance field runs from 0 to the band of the field, <band> meters here. Make the field with a larger band.` | A `blend` past the band. |
| `The distance field has <count> samples, but the list holds <count> distances.` | A list of `field:setValues` of another length. |
| `The distances of a distance field must be finite.` | A distance of `field:fill` or `field:setValues` that is not finite. |
| `The level of the surface of a distance field must be finite.` | A `level` of a surface that is not finite. |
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
| `The heights of the erosion must be finite.` | A height that is not finite. |
| `The inertia, the erosion and the deposition of the rain are shares from 0 to 1.` | One of them out of its range. |
| `The capacity and the gravity of the rain must be finite numbers from 0 on.` | A `capacity` or a `gravity` below 0. |
| `The radius of the rain runs from 1 to 16 samples.` | A `radius` out of its range. |
| `The rain needs a grid whose sides are longer than two of its radii.` | A grid too small for the `radius`. |
| `The drops of the rain take at least one step each and up to 4294967296 together.` | Too many `drops` times `steps`. |
| `The passes of the slides are from 0 on and work on up to 4294967296 heights together.` | Too many `passes` for the grid. |
| `The angle of rest of the slides runs from 0 to a quarter turn, and their rate from above 0 to 1.` | A `restAngle` or a `rate` out of its range. |
