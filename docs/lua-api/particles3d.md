# 📖 `haylen.particles3d`

The module `haylen.particles3d` makes emitters of 3D particles, which simulate on the CPU and draw as the copies of one batch of a mesh instance, and trails and ribbons that moving points leave behind. The [particles guide](../3d/particles.md) explains how they move, look and draw.

```lua
local particles3d = require('haylen.particles3d')
```

## Functions

The module has these functions. Each one is described in the section of what it makes.

| Function | Returns | Section |
| --- | --- | --- |
| [`particles3d.newEmitter(options, seed)`](#particles3dnewemitteroptions-seed) | A new emitter | [Emitter3D](#emitter3d) |
| [`particles3d.newQuadMesh()`](#particles3dnewquadmesh) | A new `Mesh3D` | [Emitter3D](#emitter3d) |
| [`particles3d.newTrail(options)`](#particles3dnewtrailoptions) | A new trail | [Trail3D](#trail3d) |

## Emitter3D

An `Emitter3D` emits particles from a shape, moves them and draws them as the copies of the batch of a mesh instance whose material has the particle surface shader of [`graphics3d.surfaceShader('particle')`](graphics3d.md#graphics3dsurfaceshadername).

### particles3d.newEmitter(options, seed)

Returns a new emitter. The table `options` is optional and takes these keys, where a range is a number or a list `{min, max}` that each particle picks in:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `maxParticles` | integer | `1000` | The most particles alive at once, from 1 to 65536. |
| `cycle` | string | `'endless'` | How long the emitter emits: `'endless'` until it stops emitting, with each burst fired once, `'once'` for one cycle of `duration`, and `'loop'` in cycles of `duration` that start again at their end. |
| `duration` | number | `1` | The seconds of one cycle of `'once'` and `'loop'`, at least 0.001 for them. An endless emitter has no cycle. |
| `rate` | number | `10` | The particles that leave each second while the emitter emits. |
| `bursts` | list | none | Bursts of the cycle, which fire inside the cycle of `'once'` and `'loop'`, tables `{time, count, cycles, interval}`: `count` particles, `10` by default, `time` seconds into the cycle, `0` by default, repeated `cycles` times, `1` by default, every `interval` seconds. |
| `shape` | string | `'point'` | Where particles start: `'point'`, `'sphere'`, `'hemisphere'`, `'box'`, `'cone'` or `'ring'`, as the [guide](../3d/particles.md#shapes) shows. |
| `radius` | number | `0.5` | The radius in meters of a sphere, a hemisphere, the base of a cone or a ring. |
| `size` | `Vec3` | `{1, 1, 1}` | The size in meters of a box. |
| `angle` | number | `0.4` | The angle in radians of a cone from its axis, up to a right angle. |
| `space` | string | `'world'` | `'world'` keeps particles where they were born, and `'local'` moves them with the emitter. |
| `lifetime` | range | `1` | The seconds each particle lives, above 0. |
| `speed` | range | `1` | The meters per second each particle leaves at. |
| `gravity` | `Vec3` | `{0, 0, 0}` | The acceleration of every particle in meters per second squared. |
| `drag` | number | `0` | The share of its speed that a particle loses each second. |
| `inheritVelocity` | number | `0` | The share of the velocity of the emitter that a particle takes as it is born. |
| `startSize`, `endSize` | range | `0.1` | The size in meters at the birth and at the end of a particle. |
| `rotation` | range | `0` | The turn in radians of a particle around the line of sight as it is born. |
| `spin` | range | `0` | The turn of a particle in radians per second. |
| `startColor`, `endColor` | `Color` | white, and white with alpha 0 | The color in sRGB at the birth and at the end of a particle, which tints its copy. |

The integer `seed`, `0` by default, picks every random choice, so two emitters of one seed and the same updates move the same. An unknown option raises `Unknown option "<key>".`, an unknown shape or space raises an error that names it, and values out of their ranges raise sentences such as `An emitter of 3D holds from 1 to 65536 particles.`, `The options of an emitter of 3D need finite numbers and ranges whose minimum is at most their maximum.`, `An emitter of 3D needs lifetimes above 0, and a duration, a rate, a radius, a size, a drag, speeds and particle sizes of 0 or more.`, `An emitter of 3D that plays once or loops needs a duration of at least 0.001 seconds.`, `The angle of the cone of an emitter of 3D lies from 0 to a right angle in radians.`, `A burst of an emitter of 3D needs a time of 0 or more, at least 1 cycle and an interval above 0 for more than one cycle.` and `The bursts of an emitter of 3D that plays once or loops fire inside its cycle.`

```lua
local m = require('haylen.math')
local particles3d = require('haylen.particles3d')

local smoke = particles3d.newEmitter({rate = 8, shape = 'sphere', radius = 0.2, speed = {0.3, 0.6}, lifetime = {3, 5}, gravity = m.vec3(0, 0.4, 0), drag = 0.5, startSize = 0.3, endSize = 1.2, spin = {-0.5, 0.5}, startColor = {r = 0.5, g = 0.5, b = 0.5, a = 0.6}, endColor = {r = 0.3, g = 0.3, b = 0.3, a = 0}})
```

### particles3d.newQuadMesh()

Returns the quad that the particle surface shader draws each particle as, a [`Mesh3D`](graphics3d.md#mesh3d) one meter wide from `-0.5` to `0.5` along `x` and `y`, facing `+z`, with normals and texture coordinates.

```lua
local sparks = world:add({mesh = particles3d.newQuadMesh(), materials = {graphics3d.newMaterial({shader = graphics3d.surfaceShader('particle'), alphaMode = 'blend'})}})
```

### emitter:update(deltaSeconds)

Moves the cycle by the seconds, emits, moves every particle and removes the particles whose life ended. A time that is negative or not finite raises `The time of an update of an emitter of 3D must be a finite number of seconds of 0 or more.`

```lua
function scene:update(dt)
    smoke:update(dt)
end
```

### emitter:writeTo(instance, eye)

Makes the particles the copies of the batch of the [`MeshInstance3D`](graphics3d.md#meshinstance3d), each a matrix that places, sizes and turns the quad and a tint of its color, and sets the transform of the instance to the place of the emitter for the `'local'` space and to the identity for the `'world'` space. With the `Vec3` of the eye of the camera, the copies sort from the farthest to the nearest, so blended particles cover each other in order.

```lua
smoke:writeTo(puffs, camera.position)
```

### emitter:burst(count), emitter:clear() and emitter:restart()

The method `burst` spawns `count` particles at once, as many as `maxParticles` leaves room for, `clear` removes every particle and `restart` removes every particle and starts the cycle again. A count below 0 raises a bad argument error. While [`haylen.snapshots`](snapshots.md) plays steps again after a restore, `burst` spawns nothing, since the burst already showed when the step first ran, as the sounds that start in those steps stay silent.

```lua
explosion:burst(200)
```

### emitter:setOptions(options)

Changes the options that the table names and keeps the others, with the checks of `newEmitter`. Particles alive keep what they picked.

```lua
smoke:setOptions({rate = 20})
```

### Emitter3D properties

| Property | Type | Access | Description |
| --- | --- | --- | --- |
| `position` | `Vec3` | read and write | The place of the emitter in the world. |
| `rotation` | `Quat` | read and write | The turn of the emitter, which turns its shape. |
| `emitting` | boolean | read and write | Whether the rate and the bursts emit, while the particles alive finish their lives. |
| `count` | integer | read | The particles alive. |
| `alive` | boolean | read | Whether the emitter emits, still has bursts to fire in its cycle or has particles. |
| `cycleTime` | number | read | The seconds into the current cycle. |

## Trail3D

A `Trail3D` is a trail or ribbon that a moving point leaves behind, a strip in a dynamic mesh that the trail surface shader of [`graphics3d.surfaceShader('trail')`](graphics3d.md#graphics3dsurfaceshadername) draws, with a material that is double sided, since its faces turn with the camera. The trail surface has no variant of the shadow maps, so a trail draws with a blended material, or with `castsShadows = false` on its instance when its material is opaque.

### particles3d.newTrail(options)

Returns a new trail with its mesh. The table `options` is optional and takes these keys:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `maxPoints` | integer | `64` | The most points of the trail, from 2 to 16384. |
| `lifetime` | number | `1` | The seconds each point lives, above 0. |
| `minDistance` | number | `0.1` | The meters the head moves before it drops a new point. |
| `startWidth`, `endWidth` | number | `0.2`, `0` | The width in meters at the head and at the tail. |
| `startColor`, `endColor` | `Color` | white, and white with alpha 0 | The color in sRGB at the head and at the tail. |
| `textureMode` | string | `'stretch'` | `'stretch'` stretches the texture once along the trail, and `'tile'` repeats it every `tileLength` meters. |
| `tileLength` | number | `1` | The meters of one repeat of the texture, above 0. |
| `facing` | string | `'camera'` | `'camera'` turns the strip toward the camera, and `'aligned'` lays it across `alignment`. |
| `alignment` | `Vec3` | `{0, 1, 0}` | The direction that an aligned strip lies across, such as up for tire marks on flat ground. |

An unknown option raises `Unknown option "<key>".`, a count of points out of its range raises `A trail of 3D holds from 2 to 16384 points.`, and other values out of their ranges raise `A trail of 3D needs finite numbers and colors, a lifetime and a tile length above 0, a minimum distance and widths of 0 or more and an alignment with a direction.`

```lua
local graphics3d = require('haylen.graphics3d')
local particles3d = require('haylen.particles3d')

local trail = particles3d.newTrail({maxPoints = 32, lifetime = 0.5, startWidth = 0.25, textureMode = 'tile', tileLength = 0.5})
local streak = world:add({mesh = trail.mesh, materials = {graphics3d.newMaterial({shader = graphics3d.surfaceShader('trail'), alphaMode = 'blend', doubleSided = true})}})
```

### trail:update(deltaSeconds, head)

Ages every point, removes the points whose life ended, moves the head of the trail to the `Vec3`, which drops a new point once it moved past `minDistance` from the last one while the trail emits, and writes the strip into the mesh. A time that is negative or not finite raises `The time of an update of a trail of 3D must be a finite number of seconds of 0 or more.`, and a head that is not finite raises `The head of a trail of 3D must be a finite point.`

```lua
function scene:update(dt)
    trail:update(dt, comet.position)
end
```

### trail:clear() and trail:setOptions(options)

The method `clear` removes every point. The method `setOptions` changes the options that the table names and keeps the others, with the checks of `newTrail`, and a `maxPoints` other than the one of the trail raises `A trail keeps the <count> points it was made with.`

```lua
trail.emitting = false
trail:setOptions({lifetime = 2})
```

### Trail3D properties

| Property | Type | Access | Description |
| --- | --- | --- | --- |
| `mesh` | `Mesh3D` | read | The dynamic mesh of the strip, which an instance draws. |
| `pointCount` | integer | read | The points from the head to the tail. |
| `emitting` | boolean | read and write | Whether the head drops new points, while the points it dropped keep fading. |

## Errors

| Message | Cause |
| --- | --- |
| `Unknown option "<key>".` | Raised by `particles3d.newEmitter`, as its section explains. |
| `The time of an update of an emitter of 3D must be a finite number of seconds of 0 or more.` | Raised by `emitter:update`, as its section explains. |
| `A trail of 3D holds from 2 to 16384 points.` | Raised by `particles3d.newTrail`, as its section explains. |
| `A trail of 3D needs finite numbers and colors, a lifetime and a tile length above 0, a minimum distance and widths of 0 or more and an alignment with a direction.` | Raised by `particles3d.newTrail`, as its section explains. |
| `The time of an update of a trail of 3D must be a finite number of seconds of 0 or more.` | Raised by `trail:update`, as its section explains. |
| `The head of a trail of 3D must be a finite point.` | Raised by `trail:update`, as its section explains. |
| `A trail keeps the <count> points it was made with.` | Raised by `trail:clear`, as its section explains. |
