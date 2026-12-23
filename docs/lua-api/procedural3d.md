# 📖 `haylen.procedural3d`

The module `haylen.procedural3d` makes 3D content from a few options and a seed: solids of any form that players dig and paint, and the meshes of their surfaces. The same options give the same content to the bit on every platform. Every distance and size is in meters. The [procedural guide](../3d/procedural.md) explains which generator suits which content and how the results reach the renderer, the physics and the navigation.

```lua
local procedural3d = require('haylen.procedural3d')
```

## Functions

The module has these functions. Each one is described in the section of what it makes.

| Function | Returns | Section |
| --- | --- | --- |
| [`procedural3d.newDistanceField(options)`](#procedural3dnewdistancefieldoptions) | A solid on a grid of samples | [DistanceField3D](#distancefield3d) |
| [`procedural3d.newDistanceFieldAsync(options)`](#procedural3dnewdistancefieldasyncoptions) | A promise of the same solid | [DistanceField3D](#distancefield3d) |
| [`procedural3d.surface(field, options)`](#procedural3dsurfacefield-options) | The mesh of the surface of a solid | [Surfaces](#surfaces) |
| [`procedural3d.surfaceAsync(field, options)`](#procedural3dsurfaceasyncfield-options) | A promise of the same mesh | [Surfaces](#surfaces) |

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
