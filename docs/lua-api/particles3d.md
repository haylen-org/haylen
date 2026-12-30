# 📖 `haylen.particles3d`

The module `haylen.particles3d` simulates and draws particle effects in the world: emitters, systems of several emitters, trails, liquids, cloth and `.particles3d` effect files. The [particles guide](../3d/particles.md) explains how particles are born, move and look, how effects fit together and what particles cost.

```lua
local particles3d = require('haylen.particles3d')
```

## Functions

The module has these functions. Each one is described in the section of what it makes.

| Function | Returns | Section |
| --- | --- | --- |
| [`particles3d.newEmitter(options)`](#particles3dnewemitteroptions) | An emitter of emitter options | [ParticleEmitter3D](#particleemitter3d) |
| [`particles3d.newEmitter(effect, overrides)`](#particles3dnewemittereffect-overrides) | An emitter of an effect of one emitter | [ParticleEmitter3D](#particleemitter3d) |
| [`particles3d.support()`](#particles3dsupport) | Whether the particles that ask for the GPU run on it | [ParticleEmitter3D](#particleemitter3d) |
| [`particles3d.newSystem(effect, options)`](#particles3dnewsystemeffect-options) | A system of the emitters of an effect | [ParticleSystem3D](#particlesystem3d) |
| [`particles3d.newTrail(options)`](#particles3dnewtrailoptions) | A ribbon that follows a point | [Trail3D](#trail3d) |
| [`particles3d.newMeshShape(data, options)`](#particles3dnewmeshshapedata-options) | A mesh to emit from | [MeshShape3D](#meshshape3d) |
| [`particles3d.newHeightField(heights, sampleCount, options)`](#particles3dnewheightfieldheights-samplecount-options) | A ground to fall on | [HeightField3D](#heightfield3d) |
| [`particles3d.newVectorField(options)`](#particles3dnewvectorfieldoptions) | Vectors on a grid that push or carry particles | [VectorField3D](#vectorfield3d) |
| [`particles3d.newFluid(options)`](#particles3dnewfluidoptions) | A liquid in a box | [Fluid3D](#fluid3d) |
| [`particles3d.newCloth(data, options)`](#particles3dnewclothdata-options) | A cloth of a mesh | [Cloth3D](#cloth3d) |
| [`particles3d.setEffect(component, effect)`](#particles3dseteffectcomponent-effect) | Nothing | [Particles of nodes](#particles-of-nodes) |
| [`particles3d.setEmitter(component, options)`](#particles3dsetemittercomponent-options) | Nothing | [Particles of nodes](#particles-of-nodes) |
| [`particles3d.system(component)`](#particles3dsystemcomponent) | The system that a node plays, or `nil` | [Particles of nodes](#particles-of-nodes) |
| [`particles3d.emitter(component)`](#particles3demittercomponent) | The emitter that a node plays, or `nil` | [Particles of nodes](#particles-of-nodes) |

### Emitter options

An options table describes how particles are born, move, look and die. Every key is optional. A key that needs a range takes a number, or a pair `{min, max}` from which each particle picks its own value. Sizes and distances are in meters, speeds in meters per second and angles in radians.

#### Emission

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `rate` | number | `20` | Particles spawned per second while emitting. Fractions carry over between updates. |
| `rateOverDistance` | number | `0` | Particles spawned per meter the emitter moves, added to the rate, so fast emitters leave no gaps. The particles spread along the path the emitter moved in the update. |
| `bursts` | table | none | A list of `{time = seconds, count = n or {min, max}, cycles = 1, interval = 0, probability = 1}`. A burst fires when the emission cycle reaches its time and repeats `cycles` times, `interval` seconds apart. Each time it picks a count in its range and fires with its probability. |
| `delay` | number | `0` | Seconds before the emission cycle starts. |
| `cycle` | string | `'endless'` | With `'endless'` the emitter emits until the app stops it, and each burst fires once. With `'once'` it emits for one cycle of `duration` and stops, and with `'loop'` it starts the cycle again when it ends. |
| `duration` | number | `1` | The length of the cycle of `'once'` and `'loop'` in seconds, at least 0.001 for them. |
| `prewarm` | number | `0` | Seconds simulated on the first update, from 0 to 60, so effects such as smoke start fully grown. |
| `maxParticles` | integer | `256` | The most live particles, from 1 to 65536 on the CPU and to 4194304 on the GPU. An emitter whose `simulation` is `'gpu'` holds at most the `maxParticles` of [`particles3d.support()`](#particles3dsupport), which its `config` then shows. New particles are skipped while the emitter is full. |
| `simulation` | string | `'cpu'` | Where the particles live and move: `'cpu'`, or `'gpu'`, where compute programs move, spawn and draw them without the frame thread touching a particle, as [GPU simulation](../3d/particles.md#gpu-simulation) explains. A device without compute programs simulates on the CPU, with at most 65536 particles, which the property `simulation` and [`particles3d.support()`](#particles3dsupport) tell. Changing it drops the live particles. |
| `seed` | integer | `0` | The seed of the random numbers of the emitter. The same seed, options and updates always give the same particles. Only `particles3d.newEmitter` takes it. |

#### Spawn area

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `shape` | string | `'point'` | The spawn area: `'point'`, `'sphere'`, `'hemisphere'`, `'box'`, `'cone'`, `'ring'`, `'mesh'`, `'meshVolume'` or `'meshEdge'`, as the [guide](../3d/particles.md#shapes) shows. |
| `shapeSize` | Vec3 | `{0, 0, 0}` | The size of the spawn area: the radius in `x` of a sphere, a hemisphere, the base of a cone and a ring, the length of a cone in `y`, and half the width, height and depth of a box. |
| `shapeRotation` | Quat | no turn | Turns the spawn area within the emitter. |
| `shapeThickness` | number | `0` | The width of the tube of a ring that particles spawn in. |
| `shapeSurface` | boolean | `false` | Spawns on the surface of a sphere, a hemisphere and a box alone. |
| `shapeMesh` | MeshShape3D | none | The mesh of the shapes `'mesh'`, `'meshVolume'` and `'meshEdge'`, from [`particles3d.newMeshShape`](#particles3dnewmeshshapedata-options). |
| `localSpace` | boolean | `false` | Keeps live particles relative to the emitter, so they move and turn with it. |

#### Motion

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `lifetime` | range | `1` | Seconds each particle lives. |
| `speed` | range | `1` | The starting speed. |
| `speedCurve` | curve | none | Eases the speed from its full value at birth to 0 at the end of the life. The value `false` removes the curve. |
| `direction` | Vec3 | `{0, 1, 0}` | The way particles leave along, turned with the emitter. |
| `directionMode` | string | `'fixed'` | The value `'fixed'` uses `direction`, `'outward'` sends particles away from the center of the spawn area, or out of the surface of a mesh, `'inward'` the other way, and `'tangent'` around the `y` axis of the emitter. |
| `spread` | number | `0.5` | The whole angle of the cone around that way that particles leave in, up to `6.2832` for every direction. The shape `'cone'` opens by this angle. |
| `inheritVelocity` | number | `0` | The share of the velocity of the moving emitter that new particles take. |
| `gravity` | Vec3 | `{0, 0, 0}` | A constant acceleration in the world, such as `{0, -9.81, 0}`. |
| `radialAcceleration` | range | `0` | An acceleration away from the emitter, or toward it when negative. |
| `tangentialAcceleration` | range | `0` | An acceleration around the `y` axis of the emitter. |
| `damping` | number | `0` | The loss of velocity. Each second the velocity is multiplied by `e` raised to `-damping`. |
| `turbulence` | table | `{strength = 0, frequency = 0.5, speed = 0.5}` | Noise that pushes particles around: `strength` in meters per second squared, `frequency`, the scale of the noise in the world, and `speed`, how fast it changes. |
| `attractors` | table | none | A list of `{position, strength, radius = 5, killRadius = 0, space = 'emitter'}`. Each pulls the particles inside its radius toward its position, harder the closer they get, and removes those within the kill radius. The position is relative to the emitter, or a point of the world with `space = 'world'`. |
| `collision` | table | `{type = 'none'}` | Makes particles hit something, as [collision](#collision) describes. |
| `bounds` | Box3D | none | A box around the emitter that particles stay in. The value `false` removes it. |
| `boundsMode` | string | `'kill'` | Particles that leave the bounds die with `'kill'` and come back on the other side with `'wrap'`. |

#### Look

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `texture` | Texture | white | The picture of the quads. |
| `frames` | table | none | The source `Rect2D` values of the frames in the texture. |
| `frameGrid` | table | none | `{columns, rows, count = 0}` cuts the texture into equal frames, row by row, of which the first `count` play, all of them when it is 0. An emitter takes frames or a frame grid, not both. |
| `frameMode` | string | `'overLife'` | The frames play once across the life with `'overLife'`, loop at the frame rate with `'loop'`, loop from a random frame with `'loopRandomStart'`, or stay on one random frame with `'random'`. |
| `frameRate` | number | `10` | Frames per second of the looping modes. |
| `startSize`, `endSize` | range | `0.1` | The height when a particle is born and when it dies. |
| `endSizeScale` | range | none | Picks the end size of each particle as a multiple of its own start size instead of `endSize`. The value `false` removes it. |
| `sizeCurve` | curve | `'linear'` | How the size moves from the start size to the end size. |
| `aspect` | range | `1` | The width divided by the height of each particle. |
| `facing` | string | `'camera'` | Quads face the camera with `'camera'`, stretch along their velocity with `'velocity'`, lie flat on the ground with `'horizontal'`, and stand upright and turn around `y` toward the camera with `'vertical'`. A mesh turns around its axis with `'camera'` and heads along its velocity with `'velocity'`, and takes no other facing. |
| `stretch` | number | `0` | The seconds of its motion that a particle of the facing `'velocity'` is longer by. |
| `rotation`, `spin` | range | `0` | The turn at birth and the turn per second. |
| `rotationStep` | number | `0` | Snaps every drawn turn to multiples of this angle. |
| `spinCurve` | curve | none | Eases the spin from its full value at birth to 0 at the end of the life. The value `false` removes it. |
| `rotationAxis` | Vec3 | none | The axis that the meshes of particles turn around. Without one, each particle picks its own. |
| `colors` | table | `{'#FFFFFFFF'}` | Colors over the lifetime, spread evenly or at `colorTimes`, multiplied with the texture. A color with channels above 1, such as `{r = 3, g = 2, b = 1}`, shines brighter than white, which the bloom of the camera spreads. |
| `colorTimes` | table | none | One time from 0 to 1 for each color, in growing order. |
| `colorBlend` | string | `'smooth'` | The colors blend into each other with `'smooth'` and hold until the next one with `'steps'`. |
| `tints` | table | none | Colors that new particles pick from to multiply their colors. |
| `tintMode` | string | `'random'` | New particles pick a tint at random with `'random'`, in order with `'cycle'`, or by their moment in the emission cycle with `'cycleTime'`. |

A curve takes the forms of the `ease` option of [`haylen.tween`](tween.md), except functions, because a curve runs for every particle on worker threads.

#### Draw options

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `mesh` | Mesh3D | none | Draws a copy of this mesh for each particle instead of a quad. The value `false` removes it. |
| `materials` | table | none | The [`Material3D`](graphics3d.md#material3d) of each submesh of the mesh, which a mesh needs. For quads, one material of a [particle surface shader](../3d/surfaces.md) that replaces the one that the emitter makes of the options below. |
| `blend` | string | `'normal'` | How particles blend with what lies behind: `'normal'`, `'additive'`, `'subtractive'`, `'multiply'` or `'premultiplied'`. |
| `lit` | boolean | `false` | Lights the quads by the lights and the environment of the world. |
| `softDistance` | number | `0` | The meters over which quads fade where they meet the surfaces behind them. |
| `particleOrder` | string | `'farthestFirst'` | With `'farthestFirst'` the nearer particles draw over the farther ones, which sorts only the particles whose blending depends on the order. New particles draw on top with `'oldestFirst'` and below the older ones with `'newestFirst'`, which sort nothing. |
| `renderOrder` | integer | `0` | Draws the particles before or after the other blended surfaces, from -128 to 127. |
| `layers` | integer | every layer | The bits of the layers that cameras see the particles on. |
| `castsShadows` | boolean | `false` | Whether the particles cast shadows. |
| `receivesShadows` | boolean | `true` | Whether the shadows of the lights fall on lit particles. |

#### Collision

The `collision` table takes these keys:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `type` | string | `'none'` | The value `'floor'` stops particles at the height `y` over the emitter, `'bounds'` keeps them inside `area`, `'world'` casts their moves against the bodies of the physics world that `emitter:setCollisionWorld` gives the emitter, for emitters on the CPU, `'heights'` keeps them over the ground that `emitter:setCollisionHeights` gives the emitter, `'field'` keeps them out of the solid of the distance field that `emitter:setCollisionField` gives the emitter, and `'depth'` stops them on the surfaces that a [view of the world](../3d/particles.md#the-depth-of-the-view) shows, for emitters on the GPU. |
| `y` | number | `0` | The height of the floor over the emitter. |
| `area` | Box3D | empty | A box around the emitter whose walls the `'bounds'` type uses. |
| `bounce` | number | `0.5` | The share of the speed into the surface that a bouncing particle keeps. |
| `friction` | number | `0` | The share of the speed along the surface that a hit takes, from 0 to 1. |
| `result` | string | `'bounce'` | Particles that hit bounce with `'bounce'`, stop where they hit with `'stick'`, or die with `'die'`. A particle that hits slower than half a meter per second comes to rest instead of bouncing and reports no hit, while particles stick and die at any speed. |
| `lifeLoss` | number | `0` | The share of the lifetime each hit takes, from 0 to 1. |
| `sizeScale` | number | `1` | A particle stops at half its size times this scale from what it hits, so `1` rests it on its edge and `0` collides at its center. |
| `thickness` | number | `0.5` | How far behind a surface that the view shows a particle of the `'depth'` type still comes out of it, in meters, above 0. |

#### Sub-emitters

The `subEmitters` key takes a list of sub-emitters. Each spawns the particles of another effect where the particles of this emitter are born, die, hit something or, at a rate, while they live. Every sub-emitter keeps one emitter for all its particles, which updates and draws with its parent. It ignores the rate, bursts, delay, prewarm, light and local space of its effect.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `effect` | ParticleEffect3D or table | required | The effect of the spawned particles: a loaded effect of one emitter or an options table. |
| `overrides` | table | none | Options applied on top of the effect. |
| `trigger` | string | `'death'` | The moment that spawns: `'birth'`, `'death'`, `'collision'` or `'alive'`. |
| `count` | integer or range | `1` | The particles spawned each time. |
| `rate` | number | `10` | Particles per second for each living particle of the `'alive'` trigger. |
| `probability` | number | `1` | The chance of each spawn, from 0 to 1. |
| `inheritVelocity` | number | `0` | The share of the velocity of the particle that the spawned particles take. |
| `inheritColor` | boolean | `false` | Tints the spawned particles with the color the particle had. |

#### Observers

The `observers` key takes a list of at most 32 observers. Each watches a condition and acts once every time the condition becomes true.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `condition` | string | required | What the observer watches. The `'age'` in seconds, the `'speed'` in meters per second, the `'distance'` to the emitter in meters and a `'collision'` belong to each particle. The `'count'` of live particles and the `'time'` of the emission cycle in seconds belong to the emitter. |
| `above`, `below` | number | none | The bound that makes the condition true. Every condition needs one of the two, except `'collision'`, which takes none. |
| `action` | string | required | What the observer does: `'emit'`, `'change'`, `'sound'` or `'event'`. |
| `name` | string | `''` | The name that the events of the action `'event'` carry, which needs one. |

Each action takes keys of its own:

| Action | Keys | Meaning |
| --- | --- | --- |
| `'emit'` | `effect`, `overrides`, `count = 1`, `inheritVelocity = 0`, `inheritColor = false` | Spawns particles of another effect where the condition became true, with the keys of a sub-emitter. |
| `'change'` | `change` | Replaces values of the emitter with those of the table `change`: `rate`, `gravity`, `damping`, `turbulence` and `emitting`. They hold until another observer replaces them, or until `restart` or `configure` takes them back, and an observer of `count` or `time` whose condition still holds then replaces them again in the next update. The value of `emitting` holds until `restart` or until the app sets it. |
| `'sound'` | `sound`, `bus = 'sfx'`, `volume = 1`, `pitch = 1`, `pitchVariation = 0`, `voices = 4` | Plays a [`Sound`](audio.md) at the place, at most `voices` times in one update. |
| `'event'` | none | Tells the listeners of [`observed`](#observed). |

#### Modules

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `modules` | table | none | A list of the modules of particles that plugins added, each one its name, such as `'weather.wind'`, or a table with its `name` and its `options`, such as `{name = 'weather.wind', options = {strength = 40}}`, whose values are numbers, vectors, colors or lists of 1 to 4 numbers. The emitter runs them in that order in every update, after its particles moved and before the expired ones leave. The [particles guide](../3d/particles.md#modules-of-plugins) explains how a plugin adds one. |

#### Trails and lights

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `trail` | table | `{length = 0}` | A ribbon behind every particle, turned toward the camera: `length`, the points it keeps, at most 64, `lifetime = 0.25`, the seconds it spans, `widthStart = 0.05` and `widthEnd = 0`, `colors = {'#FFFFFFFF', '#00FFFFFF'}` from the particle to the end, multiplied by the color of the particle, and `texture`. A length of 0 draws no trail. |
| `light` | table | none | A point light at the emitter while it has particles: `offset`, `radius = 5`, `color`, `intensity = 100` in candela, `flicker = {speed, amount}`, which wavers like a flame, and `fade`, which is `'none'` to keep its strength, `'cycle'` to go out when the emitter stops emitting, or `'count'` to scale with the live particles over their peak. The value `false` removes it. |
| `particleLights` | table | none | `{radius = 1, intensity = 5, max = 8}` puts a small point light in the color of up to `max` particles, spread over them and scaled by their alpha. The value `false` removes them. |

### Effect files

A `.particles3d` file is a JSON object with the [emitter options](#emitter-options), except `seed` and `materials`, and with `filter` and `wrap`, the options of its textures. Load it with [`haylen.assets`](assets.md), which maps the extension to the asset type `particles3d` and returns a [`ParticleEffect3D`](#particleeffect3d). Every path is relative to the effect file, and the textures, models and sounds that it names load with it.

| Key | JSON value |
| --- | --- |
| `texture`, the `texture` of `trail`, the `sound` of an observer | A path. |
| `filter`, `wrap` | The names of the texture options, as in [`assets.texture`](assets.md). |
| `mesh` | The path of a glTF model, whose mesh draws with its own materials, or `{"path", "mesh"}` with the place of the mesh in the file, counted from 0. |
| `shapeMesh` | The path of a glTF model, or `{"path", "mesh", "volumeSegments", "edgeAngle"}` with the options of [`newMeshShape`](#particles3dnewmeshshapedata-options). |
| A range | A number, or a `[min, max]` pair. |
| A vector, a rotation | A list of three numbers, and of the four numbers `[x, y, z, w]`. |
| `bounds` and the `area` of `collision` | `{"min": [x, y, z], "max": [x, y, z]}`. |
| `frames` | A list of `[x, y, width, height]` rectangles. |
| A color | A `"#AARRGGBB"` or `"#RRGGBB"` string. |
| `sizeCurve`, `speedCurve`, `spinCurve` | A curve name such as `"quadOut"`, or an object such as `{"points": [0, 1.2, 1]}`, as in the [files of 2D](particles2d.md#effect-file-format). |
| The `effect` of a sub-emitter or an observer | The path of another effect file, with `overrides`, an object of emitter keys applied on top of it. An object inside the overrides, such as `turbulence` or `light`, keeps the values it leaves out. |

```json
{
    "texture": "../images/spark.png",
    "filter": "linear",
    "blend": "additive",
    "rate": 0,
    "bursts": [{"time": 0, "count": [40, 60]}],
    "cycle": "once",
    "duration": 0.05,
    "lifetime": [0.6, 1.2],
    "speed": [3, 6],
    "spread": 6.2832,
    "gravity": [0, -9.81, 0],
    "facing": "velocity",
    "stretch": 0.03,
    "startSize": [0.03, 0.05],
    "endSize": 0,
    "colors": ["#FFFFF0A0", "#FFFF8020", "#00FF2000"],
    "collision": {"type": "floor", "y": -1, "bounce": 0.3},
    "subEmitters": [{"effect": "puff.particles3d", "trigger": "collision", "probability": 0.3}],
    "light": {"radius": 6, "color": "#FFFFC060", "fade": "count"}
}
```

A file whose only key is `emitters` describes a composite effect: a list of emitters that `particles3d.newSystem` creates together. Each entry is another effect file, with `"effect": "path"` and optional `overrides`, or the emitter options themselves, next to these keys:

| Key | JSON value | Meaning |
| --- | --- | --- |
| `name` | String | The name that `system:emitter(name)` finds the emitter by. |
| `offset` | `[x, y, z]` | The position relative to the system, turned and scaled with it. |
| `scale` | Number | The scale of the emitter relative to the system, `1` by default. |
| `delay` | Number | Seconds added to the delay of the emitter, so parts start in sequence. |

```json
{
    "emitters": [
        {"name": "smoke", "effect": "smoke.particles3d", "offset": [0, 0.5, 0], "delay": 0.05},
        {"name": "sparks", "effect": "sparks.particles3d", "overrides": {"rate": 0}}
    ]
}
```

### Particles of nodes

The `particles3d` component of [3D nodes](nodes3d.md) plays the particles of the `.particles3d` file that its property `effect` names, a package path, at the place of its node, turned and scaled with it. The engine advances them after the scenes update while their node is on, and a clone of the node plays particles of its own. These functions hand it an effect or one emitter that code made, which a saved description leaves out, and give the system or the emitter that plays. The components of a tree take their seeds in the order they were added, so two torches of one effect never burn alike. The value `pauseOffscreen` of the component, `true` by default, pauses [endless particles that nobody sees](../3d/particles.md#particles-that-nobody-sees). A component of another type raises `This call needs a component of the type "particles3d".`

```lua
local nodes3d = require('haylen.nodes3d')
local particles3d = require('haylen.particles3d')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        local tree = nodes3d.tree(scene.world(self))
        tree:add({name = 'torch', position = {2, 1.5, 0}, components = {particles3d = {effect = 'effects/torch.particles3d'}}})
        local fountain = tree:add({name = 'fountain'}):addComponent('particles3d')
        particles3d.setEmitter(fountain, {rate = 200, maxParticles = 600, lifetime = 2, speed = {4, 5}, spread = 0.3, gravity = {0, -9.81, 0}})
    end,
})
```

#### particles3d.setEffect(component, effect)

Plays the emitters of a [`ParticleEffect3D`](#particleeffect3d) in the component.

#### particles3d.setEmitter(component, options)

Plays one emitter of the [emitter options](#emitter-options) in the component.

#### particles3d.system(component)

Returns the [`ParticleSystem3D`](#particlesystem3d) that the component plays for an effect, or `nil` while it plays none. It stands where the node stands now, so a burst right after leaves from there.

#### particles3d.emitter(component)

Returns the [`ParticleEmitter3D`](#particleemitter3d) that the component plays for the options of `setEmitter`, or `nil` while it plays none. It stands where the node stands now, so a burst right after leaves from there.

## ParticleEmitter3D

A `ParticleEmitter3D` spawns, moves and draws particles. It is a part of a render world: [`world:add(emitter)`](graphics3d.md#worldaddoptions) shows it until `world:remove(emitter)` takes it out, and the app updates it.

### particles3d.newEmitter(options)

Creates an emitter from the [emitter options](#emitter-options). A mistake raises one of the [errors](#errors).

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local particles3d = require('haylen.particles3d')
local scene = require('haylen.scene')

local smoke = particles3d.newEmitter({
    texture = assets.texture('effects/smoke.png', {filter = 'linear'}),
    rate = 12,
    prewarm = 4,
    lifetime = {3, 5},
    speed = {0.4, 0.8},
    turbulence = {strength = 0.6, frequency = 0.4},
    startSize = {0.3, 0.5},
    endSize = {1.2, 1.8},
    rotation = {0, 6.2832},
    spin = {-0.4, 0.4},
    colors = {'#00808080', '#A0808080', '#00808080'},
    softDistance = 0.4,
    lit = true,
})

scene.push({
    enter = function(self)
        graphics3d.renderWorld(scene.world(self)):add(smoke)
    end,
    update = function(self, dt)
        smoke:update(dt)
    end,
})
```

### particles3d.newEmitter(effect, overrides)

Creates an emitter from a [`ParticleEffect3D`](#particleeffect3d) of one emitter. The optional table `overrides` takes the emitter options that differ from the effect and `seed`. A composite effect raises `The particle effect holds several emitters, so create it with "particles3d.newSystem".`

```lua
local assets = require('haylen.assets')
local particles3d = require('haylen.particles3d')

local sparks = particles3d.newEmitter(assets.load('effects/sparks.particles3d'), {seed = 7, startSize = 0.02})
```

### particles3d.support()

Returns a table that says whether the emitters, the liquids and the cloths whose `simulation` is `'gpu'` run on the GPU of this device: `state`, which is `'supported'`, or `'fallback'` where they simulate on the CPU, `reason`, the sentence that says what the device lacks, empty for a supported one, and `maxParticles`, the most particles that such an emitter holds on this device.

```lua
local particles3d = require('haylen.particles3d')

local support = particles3d.support()
local flakes = support.state == 'supported' and math.min(400000, support.maxParticles) or 20000
local snow = particles3d.newEmitter({simulation = 'gpu', maxParticles = flakes, rate = flakes // 5, lifetime = 5, shape = 'box', shapeSize = {40, 0, 40}, direction = {0, -1, 0}, speed = 2})
print(snow.simulation)
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `x`, `y`, `z` | number | read and write | The position in the world. |
| `position` | Vec3 | read and write | The same position as a vector. |
| `rotation` | Quat | read and write | The turn of the direction and of the spawn area of new particles, and of every particle of `localSpace`. |
| `scale` | number | read and write | Multiplies the spawn area, the speeds, the sizes, the gravity and the accelerations of new particles, `1` by default and at least 0. |
| `emitting` | boolean | read and write | Whether the emitter spawns particles, while the ones it has live on. |
| `simulation` | string | read | Where the emitter simulates now, `'cpu'` or `'gpu'`, which is `'cpu'` for an emitter that asks for `'gpu'` on a device without compute programs. |
| `count` | integer | read | The live particles, without those of the sub-emitters. An emitter whose `simulation` is `'gpu'` reads the number back from the GPU, so it shows the particles of a few frames ago. |
| `alive` | boolean | read | The value is `true` while the emitter emits, waits for its delay, or while it or its sub-emitters have particles. |
| `cycleTime` | number | read | The seconds into the emission cycle. |
| `config` | table | read | The options of the emitter as a table that `particles3d.newEmitter` takes. |
| `clipGroup` | [ClipGroup3D](graphics3d.md#clipgroup3d) or nil | read and write | The [clip group](../3d/materials.md#clip-groups) of its render world whose planes cut the particles. |
| `world` | RenderWorld3D or nil | read | The render world that shows the emitter. |

### emitter:update(dt)

Moves the particles by `dt` seconds and emits new ones, on the worker threads for many particles.

### emitter:burst(count)

Spawns `count` particles at once, up to `maxParticles`. It spawns nothing while [`haylen.snapshots`](snapshots.md) replays steps after a restore, because the burst showed when the step first ran.

```lua
local particles3d = require('haylen.particles3d')

local hit = particles3d.newEmitter({rate = 0, spread = 6.2832, lifetime = 0.3, startSize = 0.04, endSize = 0, blend = 'additive'})
hit.position = {2, 1, 0}
hit:burst(16)
```

### emitter:configure(options)

Changes the configuration. Only the keys present in `options` change, with the same keys, checks and errors as `particles3d.newEmitter`, except `seed`. Live particles stay, except when `simulation` changes and when an emitter on the GPU gets another room, such as another `maxParticles` or another length of its trails. The emission cycle goes on from its moment, so a burst of the new list whose time has passed waits for the next cycle. What the observers of the action `'change'` replaced goes back to the values of the configuration.

```lua
local particles3d = require('haylen.particles3d')

local rain = particles3d.newEmitter({rate = 50, direction = {0, -1, 0}, spread = 0.05, speed = 8, shape = 'box', shapeSize = {10, 0, 10}})
rain:configure({rate = 200, colors = {'#C0A0C0FF'}})
```

### emitter:setAttractor(index, position)

Moves the attractor at `index`, from 1 to the number of attractors, in the space it was given in.

```lua
local particles3d = require('haylen.particles3d')

local souls = particles3d.newEmitter({rate = 0, lifetime = 3, damping = 1, attractors = {{strength = 20, radius = 50, killRadius = 0.3, space = 'world'}}})
souls:setAttractor(1, {0, 1.6, 0})
souls:burst(10)
```

### emitter:setCollisionWorld(world, filter)

Gives the collision type `'world'` the bodies of a physics world of [`haylen.physics3d`](physics3d.md), or takes it away with `nil`. The optional table `filter` takes `mask`, the categories of the bodies that particles hit, every category by default. An update without a world raises an error that names this method.

```lua
local particles3d = require('haylen.particles3d')
local physics3d = require('haylen.physics3d')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        local world = physics3d.world(scene.world(self))
        self.embers = particles3d.newEmitter({gravity = {0, -9.81, 0}, collision = {type = 'world', bounce = 0.3}})
        self.embers:setCollisionWorld(world, {mask = 1})
    end,
    update = function(self, dt)
        self.embers:update(dt)
    end,
})
```

### emitter:setCollisionHeights(field)

Gives the collision type `'heights'` a [`HeightField3D`](#heightfield3d), or takes it away with `nil`.

### emitter:setCollisionField(field, options)

Gives the collision type `'field'` a [`DistanceField3D`](procedural3d.md#distancefield3d), or takes it away with `nil`. The option `position`, `{0, 0, 0}` by default, is where the origin of the space of the field stands in the world. The particles follow the later edits of the field, and [distance fields](../3d/particles.md#distance-fields) explains what a field sees.

```lua
local particles3d = require('haylen.particles3d')
local procedural3d = require('haylen.procedural3d')

local ball = procedural3d.newDistanceField({origin = {-4, -4, -4}, edits = {{radius = 2}}})
local sparks = particles3d.newEmitter({gravity = {0, -9.81, 0}, collision = {type = 'field', bounce = 0.4}})
sparks.position = {0, 5, 0}
sparks:setCollisionField(ball, {position = {0, 1, 0}})
```

### emitter:setVectorField(field, options)

Pushes the particles inside the area of a [`VectorField3D`](#vectorfield3d), or takes the field away with `nil`. The field also moves the particles of the sub-emitters. The table `options` takes these keys:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `position` | [Vec3](math.md) | `{0, 0, 0}` | Where the origin of the space of the field stands, in the world or in the space of the emitter. |
| `strength` | number | `1` | Multiplies the vectors. |
| `grip` | number | `0` | With `0`, the vectors are accelerations in meters per second squared. Above `0`, they are the speed of a wind in meters per second that carries the particles, whose difference to the wind shrinks to `exp(-grip)` of it in a second. The scale of the emitter multiplies the vectors, as it does every acceleration, except a wind in the world, which blows at one speed for every emitter. |
| `space` | string | `'world'` | With `'world'` the area of the field lies in the world, and with `'emitter'` it moves, turns and scales with the emitter. |

### emitter:particle(index)

Returns the live particle at `index`, from 1 to `count` in the order the particles were born, as a table of its `position` and `velocity` in the world, its `age` and `lifetime` in seconds and its `width`, `height`, `rotation` and `color` as it draws now. An emitter whose `simulation` is `'gpu'` keeps its particles on the GPU, so this method, `positions` and `readPositions` raise `A particle emitter that simulates on the GPU keeps its particles on the GPU, so the CPU reads none of them. Simulate the emitter on the CPU to read its particles.`

### emitter:positions()

Returns a list with the position of every live particle as a `Vec3`, in the world, or in the space of the emitter for `localSpace`.

### emitter:readPositions(buffer, first)

Copies the `x`, `y` and `z` of every live particle into a [float buffer](collections.md#float-buffers), three values for each particle from the value at `first`, which defaults to 1, and returns how many particles fit. It creates no vector for each particle, so it suits large emitters read in every frame.

```lua
local collections = require('haylen.collections')
local particles3d = require('haylen.particles3d')

local swarm = particles3d.newEmitter({rate = 0, maxParticles = 1000})
swarm:burst(400)
local positions = collections.newFloatBuffer(3 * 1000)
print(swarm:readPositions(positions)) -- 400
```

### emitter:clear()

Removes every live particle, also those of the sub-emitters. Emission goes on.

### emitter:restart()

Removes every live particle, takes back what the observers changed, rewinds the emission cycle, arms the delay, the bursts and the prewarm again and turns `emitting` back on.

### emitter:on(event, listener, options)

Calls the function `listener` for the [event](#events) and returns a [`Connection`](events.md). The table `options` takes the `owner` that ends it.

## ParticleEffect3D

A `ParticleEffect3D` is a loaded `.particles3d` file, the template of new emitters and systems.

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `composite` | boolean | read | The value is `true` for a file of several emitters. |
| `texturePath` | string or nil | read | The package path of the texture of the effect, or `nil` without one and for a composite effect. |
| `config` | table or nil | read | The effect as an emitter options table, or `nil` for a composite effect. |
| `parts` | table | read | The emitters of a composite effect as `{name, offset, scale, texturePath, config}`, empty for an effect of one emitter. |

## ParticleSystem3D

A `ParticleSystem3D` holds the emitters of an effect, which update, draw, move, scale, turn and restart together. It is a part of a render world, as an emitter is.

### particles3d.newSystem(effect, options)

Creates a system from a loaded [`ParticleEffect3D`](#particleeffect3d), with one emitter for each entry of a composite effect, or one for an effect of one emitter. The optional table `options` takes `seed`, the seed of the first emitter, from which the seeds of the others count up.

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local particles3d = require('haylen.particles3d')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        self.explosion = particles3d.newSystem(assets.load('effects/explosion.particles3d'), {seed = 2})
        self.explosion.position = {0, 1, -4}
        graphics3d.renderWorld(scene.world(self)):add(self.explosion)
    end,
    update = function(self, dt)
        self.explosion:update(dt)
        if not self.explosion.alive then
            self.explosion:restart()
        end
    end,
})
```

### System properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `x`, `y`, `z`, `position` | number, Vec3 | read and write | The position of the system in the world. |
| `rotation`, `scale` | Quat, number | read and write | The turn and the scale that every emitter takes, on top of its own offset and scale. |
| `emitting` | boolean | read and write | Whether any emitter emits. Setting it starts or stops them all. |
| `count` | integer | read | The live particles of every emitter. |
| `alive` | boolean | read | The value is `true` while any emitter is alive. |
| `clipGroup` | [ClipGroup3D](graphics3d.md#clipgroup3d) or nil | read and write | The [clip group](../3d/materials.md#clip-groups) of its render world whose planes cut the particles of every emitter. |
| `world` | RenderWorld3D or nil | read | The render world that shows the system. |

### system:emitter(name)

Returns the `ParticleEmitter3D` with the `name` of its entry in the composite file, or `nil`.

### system:emitters()

Returns the list of every emitter, in the order of the effect.

### Methods of the emitters

The methods `system:update(dt)`, `system:restart()`, `system:clear()`, `system:setCollisionWorld(world, filter)`, `system:setCollisionHeights(field)`, `system:setCollisionField(field, options)` and `system:setVectorField(field, options)` do for every emitter what the methods of a [`ParticleEmitter3D`](#particleemitter3d) do.

## Trail3D

A `Trail3D` is a ribbon that follows its position, such as the streak of a sword, a comet or the marks of tires. It adds a point whenever its position moves `minDistance` away from the last point and drops the points older than its lifetime. It is a part of a render world, as an emitter is.

### particles3d.newTrail(options)

Creates a trail. The optional table `options` takes these keys:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `lifetime` | number | `0.4` | The seconds each point of the ribbon lives. |
| `minDistance` | number | `0.05` | The distance the position moves before the trail adds a point. |
| `maxPoints` | integer | `64` | The most points the trail keeps, from 2 to 16384. The oldest goes when a new one needs room. |
| `widthStart`, `widthEnd` | number | `0.2`, `0` | The width at the head and at the end of the life of a point. |
| `widthCurve` | curve | `'linear'` | How the width goes from the one to the other, a [curve](math.md) such as `{points = {0, 1, 0}}`, which reaches `widthEnd` in the middle of the life and comes back to `widthStart`. |
| `colors` | table | `{'#FFFFFFFF', '#00FFFFFF'}` | Colors over the life of a point, spread evenly or at `colorTimes`. |
| `colorTimes` | table | none | One time from 0 to 1 for each color, in growing order, such as `{0, 0.1, 1}`. An empty table spreads the colors evenly again. |
| `texture` | Texture | white | The picture of the ribbon, along its way and across its width. |
| `textureMode` | string | `'stretch'` | The texture stretches once over the whole length of the ribbon with `'stretch'`, so it widens as the ribbon grows, or repeats every `tileLength` meters with `'tile'`, where it stays in place as the head moves on. Both run from the tail at its left edge to the head at its right edge. A texture that tiles needs the `wrap` `'repeat'` or `'mirror'`. |
| `tileLength` | number | `1` | The meters of one repeat of the texture. |
| `facing` | string | `'camera'` | The ribbon turns toward the camera with `'camera'`, or lies across `alignment` with `'aligned'`. |
| `alignment` | Vec3 | `{0, 1, 0}` | The direction that an aligned ribbon faces, such as up for tire marks on flat ground. |
| `blend`, `lit`, `softDistance`, `renderOrder`, `layers` | | `'normal'`, `false`, `0`, `0`, every layer | As in the [draw options](#draw-options) of an emitter. |

```lua
local graphics3d = require('haylen.graphics3d')
local particles3d = require('haylen.particles3d')
local scene = require('haylen.scene')

local comet = particles3d.newTrail({lifetime = 0.8, widthStart = 0.3, colors = {'#FFFFF0C0', '#80FF9030', '#00FF2000'}, blend = 'additive'})
local time = 0

scene.push({
    enter = function(self)
        graphics3d.renderWorld(scene.world(self)):add(comet)
    end,
    update = function(self, dt)
        time = time + dt
        comet.position = {math.cos(time) * 3, 1, math.sin(time) * 3}
        comet:update(dt)
    end,
})
```

### Trail properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `x`, `y`, `z`, `position` | number, Vec3 | read and write | The point the trail follows. |
| `emitting` | boolean | read and write | Whether the head leaves new points. A trail that stops keeps fading until its last point expires, and one that starts again begins a band of its own at its position, which nothing joins to the band that still fades. |
| `count` | integer | read | The points the trail keeps. |
| `alive` | boolean | read | The value is `true` while the trail emits or keeps points. |
| `config` | table | read | The options of the trail as a table that `particles3d.newTrail` takes. |
| `clipGroup` | [ClipGroup3D](graphics3d.md#clipgroup3d) or nil | read and write | The [clip group](../3d/materials.md#clip-groups) of its render world whose planes cut the ribbon. |
| `world` | RenderWorld3D or nil | read | The render world that shows the trail. |

### trail:update(dt)

Ages the points by `dt` seconds and moves the head to the position.

### trail:teleport(position)

Moves the trail to `position` without a band over the way, for what it follows that jumps to another place. The points it left keep fading where they are, and the next update starts a band of its own there.

### trail:point(index)

Returns the point at `index` as a `Vec3`, from 1 at the head to `count` at the tail.

### trail:clear()

Drops every point.

### trail:configure(options)

Changes only the options that `options` names and keeps the newest points, with the keys, checks and errors of `particles3d.newTrail`.

## MeshShape3D

A `MeshShape3D` is a mesh prepared for the shapes `'mesh'`, `'meshVolume'` and `'meshEdge'`, which pick even places on its surface, inside it and along its sharp edges. Several emitters share one.

### particles3d.newMeshShape(data, options)

Prepares the [`MeshData3D`](graphics3d.md#meshdata3d) `data`. The optional table `options` takes these keys:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `volumeSegments` | integer | `4096` | The straight ways through the inside of a closed mesh that the particles of `'meshVolume'` are born on, from 1 to 65536. More of them fill the inside more evenly. |
| `edgeAngle` | number | `0.5` | The angle between two faces, in radians from 0 to pi, past which the edge that they share is one to emit from. An open edge always is. |
| `skinWeights` | [SkinWeights3D](animation3d.md) | the joints and weights of the mesh | The weights of a mesh whose vertices follow more joints than its own data holds. |

```lua
local graphics3d = require('haylen.graphics3d')
local particles3d = require('haylen.particles3d')

local crystal = particles3d.newMeshShape(graphics3d.primitives.sphere({radius = 0.5}))
local frost = particles3d.newEmitter({shape = 'mesh', shapeMesh = crystal, directionMode = 'outward', spread = 0, speed = 0.1})
```

### shape:setPose(skin, pose)

Moves the shape of a skinned mesh to the pose of its [`Skin3D`](animation3d.md), so particles leave a character where it is now. It takes the matrices of the joints as the pose last computed them.

### Mesh shape properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `skinned` | boolean | read | Whether the shape has the weights of a skin. |
| `hasVolume` | boolean | read | Whether the mesh is closed, so `'meshVolume'` takes it. |
| `hasEdges` | boolean | read | Whether the mesh has an edge for `'meshEdge'`. |
| `reach` | number | read | The distance from the origin of the shape to its farthest vertex in meters, in the pose it has now. |

## HeightField3D

A `HeightField3D` is a ground of heights that the particles of the collision type `'heights'` fall on.

### particles3d.newHeightField(heights, sampleCount, options)

Makes a ground of `sampleCount` rows of `sampleCount` heights with the parameters and the options `scale`, `offset` and `holes` of [`physics3d.newHeightField`](physics3d.md#physics3dnewheightfieldheights-samplecount-options), whose surface is the same. Use it when the app has the heights and no physics world, or for many particles, since it costs one lookup for each particle, while `collision.type = 'world'` already hits a terrain that is a body.

```lua
local particles3d = require('haylen.particles3d')

local dunes = particles3d.newHeightField({0, 0, 0, 0, 1, 0, 0, 0, 0}, 3, {scale = {5, 1, 5}, offset = {-5, 0, -5}})
local sand = particles3d.newEmitter({gravity = {0, -9.81, 0}, collision = {type = 'heights', friction = 0.6, bounce = 0.1}})
sand:setCollisionHeights(dunes)
print(dunes:ground(0, 0)) -- 1.0 and the normal
```

### field:ground(x, z)

Returns the height of the ground at the place and its normal as a `Vec3`, or nothing over a hole and past the edge.

### HeightField3D properties

| Property | Type | Access | Description |
| --- | --- | --- | --- |
| `offset` | [Vec3](math.md) | read, write | Where the first sample at height 0 stands in the world. A new offset moves the whole ground under every emitter that falls on it, such as when the [origin of the world moves](../3d/world-cells.md#what-the-app-moves-itself). A value that is not finite raises `The offset of a height field must be a vector of three finite numbers.` |

## VectorField3D

A `VectorField3D` holds vectors on a grid over a box, which push or carry the particles of the emitters that take it with [`emitter:setVectorField`](#emittersetvectorfieldfield-options). Several emitters share one field.

### particles3d.newVectorField(options)

Makes a field from the table `options`, which needs either `values` or `sample`:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `width`, `height`, `depth` | integer | required | The samples along `x`, `y` and `z`, from 2 to 256 each and at most 4194304 together. |
| `area` | [Box3D](math.md) | required | The box that the samples span, whose first and last ones stand on its sides. |
| `values` | [float buffer](collections.md#float-buffers) or list of numbers | none | The `x`, `y` and `z` of the vector of each sample, the samples along `x` next to each other, then the rows along `y` and then the layers along `z`. |
| `sample` | function | none | Returns the `x`, `y` and `z` of the vector at the place `(x, y, z)` that it takes. It runs once for each sample on the frame thread, so a large field takes `values`. |

```lua
local m = require('haylen.math')
local particles3d = require('haylen.particles3d')

local gust = particles3d.newVectorField({width = 2, height = 2, depth = 2, area = m.box3d({-5, 0, -5}, {5, 4, 5}), sample = function(x, y, z)
    return y, 0, 0
end})
local snow = particles3d.newEmitter({rate = 200, gravity = {0, -1, 0}})
snow:setVectorField(gust, {grip = 3})
print(gust:valueAt({0, 2, 0}).x) -- 2.0
```

### field:valueAt(point)

Returns the vector at a place in the space of the area as a `Vec3`, blended between the samples around it, or `nil` outside of the area.

### VectorField3D properties

| Property | Type | Access | Description |
| --- | --- | --- | --- |
| `area` | [Box3D](math.md) | read | The box that the samples span. |
| `width`, `height`, `depth` | integer | read | The samples along `x`, `y` and `z`. |

## Fluid3D

A `Fluid3D` is a liquid of particles in a box, whose surface is a mesh that any material draws. It is for the eyes alone: it flows around the walls of its box, moving balls and a solid, and pushes none of them. The [guide](../3d/particles.md#liquids) explains its two methods and what they cost.

### particles3d.newFluid(options)

Makes a liquid without particles. The optional table `options` takes these keys, in meters and seconds:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `box` | [Box3D](math.md) | `m.box3d({-1, 0, -1}, {1, 1, 1})` | The box that holds the liquid, in the space of its mesh. |
| `radius` | number | `0.025` | The radius of a particle. Particles at rest lie two radii apart, and the surface shows waves and drops from about that size on. Each side of the box is at least four radii long, and the box holds at most 262144 cells whose sides are four radii long. |
| `method` | string | `'sph'` | How the particles push each other: `'sph'`, which splashes into fine drops, or `'mpm'`, which flows as one body and costs less for each particle. |
| `simulation` | string | `'gpu'` | Where the particles move: `'gpu'`, or `'cpu'`, where the worker threads move them. A device without the compute programs moves them on the CPU, which the property `simulation` and [`particles3d.support()`](#particles3dsupport) tell. |
| `iterations` | integer | `4` | The passes of a step, from 1 to 16. More of them compress the liquid less and cost more. |
| `viscosity` | number | `0.02` | The share of the difference between the speeds of neighbors that a step evens out, from 0 for water to 1 for honey. |
| `friction` | number | `0` | The share of its speed along a surface that a particle loses in a step that touches it, from 0 to 1. |
| `restitution` | number | `0` | The share of its speed into a surface that a particle bounces back with, from 0 to 1. |
| `gravity` | [Vec3](math.md) | `{0, -m.standardGravity, 0}` | The acceleration of every particle, [standard gravity](math.md#mstandardgravity) by default. |
| `maxSpeed` | number | `20` | The fastest speed of a particle. |
| `maxParticles` | integer | `65536` | The most particles, from 1 to 1048576. |
| `maxTriangles` | integer | by the box | The most triangles of the surface, from 1 to 1048576. Triangles past it stay out, and the log says so once. |

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local particles3d = require('haylen.particles3d')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        self.water = particles3d.newFluid({box = m.box3d({-1, 0, -0.5}, {1, 1.2, 0.5}), radius = 0.03})
        self.water:fill(m.box3d({-1, 0, -0.5}, {-0.3, 1, 0.5}))
        local material = graphics3d.newMaterial({baseColor = '#2A7FA8FF', roughness = 0.08})
        graphics3d.renderWorld(scene.world(self)):add({mesh = self.water.mesh, materials = {material}})
    end,
    update = function(self, dt)
        self.water:update(dt)
    end,
})
```

### Fluid properties

| Property | Type | Access | Description |
| --- | --- | --- | --- |
| `mesh` | [`Mesh3D`](graphics3d.md#mesh3d) | read | The mesh of the surface, which shows each update by itself. Its colors are white and it has no texture coordinates. |
| `count` | integer | read | The particles, none of which leaves before a `clear`. |
| `gravity` | [Vec3](math.md) | read and write | The acceleration of every particle, such as one that turns with a glass that tilts. |
| `viscosity` | number | read and write | The share of the difference between the speeds of neighbors that a step evens out. |
| `radius` | number | read | The radius of a particle. |
| `method` | string | read | `'sph'` or `'mpm'`. |
| `simulation` | string | read | Where the particles move, `'gpu'` or `'cpu'`. |

### fluid:update(dt)

Moves the liquid by `dt` seconds and gives the mesh its new surface. Call it once in each frame before the frame renders, such as in the `update` of a scene. The liquid moves in steps of 1/60 of a second, at most four in one update, so it slows down in a frame longer than that. It waits while its compute programs compile.

### fluid:spawn(position, velocity)

Adds a particle and returns whether the liquid had room for it. The box takes in a position outside of it. The `velocity` is `{0, 0, 0}` by default.

### fluid:fill(area, velocity)

Fills the part of the [Box3D](math.md) `area` that lies inside the box of the liquid with particles two radii apart, and returns how many it added. Call it where no particle is yet, since particles that start inside others burst apart.

### fluid:readPositions(buffer, first)

Copies the `x`, `y` and `z` of every particle, where the surface of the last update shows it, into a [float buffer](collections.md#float-buffers), three values for each particle from the value at `first`, which defaults to 1, and returns how many particles fit. The order of the particles changes from one update to the next. A liquid whose property `simulation` is `'gpu'` raises an error, so make the liquid that a script reads with `simulation = 'cpu'`.

```lua
local collections = require('haylen.collections')
local m = require('haylen.math')
local particles3d = require('haylen.particles3d')

local tank = particles3d.newFluid({simulation = 'cpu', radius = 0.05, maxParticles = 4000})
tank:fill(m.box3d({-1, 0, -1}, {1, 0.4, 1}))
local positions = collections.newFloatBuffer(3 * 4000)
print(tank:readPositions(positions) == tank.count) -- true
```

### fluid:clear()

Takes every particle away.

### fluid:setObstacles(obstacles)

Places the balls that the liquid flows around from the next update on, at most 16, and an empty list takes them away. Each one is a table of `position`, `radius`, which is `0.25` by default, and `velocity`, which carries the liquid along. Call it in each frame that moves them:

```lua
local m = require('haylen.math')
local particles3d = require('haylen.particles3d')

local pool = particles3d.newFluid({method = 'mpm'})
pool:fill(m.box3d({-1, 0, -1}, {1, 0.4, 1}))
pool:setObstacles({{position = {0, 0.3, 0}, radius = 0.2, velocity = {1, 0, 0}}})
```

### fluid:setCollisionField(field, options)

Gives the liquid a solid to flow around, a [`DistanceField3D`](procedural3d.md#distancefield3d), or takes it away with `nil`. The option `position`, `{0, 0, 0}` by default, is where the origin of the space of the field stands in the space of the mesh. The liquid follows the later edits of the field. A particle that lies deeper in the solid than the `band` of the field stays there, so fill the liquid beside the solid.

## Cloth3D

A `Cloth3D` turns the vertices and triangles of a mesh into cloth, such as a flag, a curtain, a cape or a tablecloth, whose mesh any material draws. It is for the eyes alone: it lies on moving balls and capsules, a solid and the walls of a box, and pushes none of them. The [guide](../3d/particles.md#cloth) explains how it hangs, what holds it stiff and when a soft body of physics fits better.

### particles3d.newCloth(data, options)

Makes a cloth of a [`MeshData3D`](graphics3d.md#meshdata3d) of at most 262144 vertices, whose triangles, texture coordinates, colors, submeshes and tangents it keeps, with normals of its own. Vertices at one place move as one point, so a seam of the texture coordinates never opens. The optional table `options` takes these keys, in meters and seconds:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `pinned` | table | none | A list of the vertices that hold the cloth, counting from 1. |
| `pinnedBox` | [Box3D](math.md) | none | A box around more vertices that hold the cloth, in the data of the mesh, such as the top of a curtain. |
| `position` | [Vec3](math.md) | `{0, 0, 0}` | Where the cloth starts and its pinned vertices hold it, in the space of its mesh. |
| `rotation` | [Quat](math.md) | no turn | How the cloth turns there. |
| `simulation` | string | `'gpu'` | Where the cloth moves: `'gpu'`, or `'cpu'`, where the worker threads move it. A device without the compute programs moves it on the CPU, which the property `simulation` and [`particles3d.support()`](#particles3dsupport) tell. |
| `substeps` | integer | `8` | The parts of a step, from 1 to 16. More of them stretch the cloth less and cost more. |
| `iterations` | integer | `2` | The passes over the links between the points in each part, from 1 to 16. |
| `stiffness` | number | `1` | The share of its stretch that a step takes back, from 0 to 1. |
| `foldStiffness` | number | `0.1` | The share of its folds that a step flattens, from 0 for silk to 1 for a sheet that hardly bends. |
| `selfCollision` | boolean | `true` | Whether the parts of the cloth that lie apart in its mesh stay apart where they meet, so folds pile up in layers instead of passing through each other. The layers keep 0.8 of the mean distance between two vertices that share a side, so a finer mesh folds tighter. It costs about a quarter more on the CPU. |
| `damping` | number | `0.01` | The share of its speed that a step takes away, from 0 to 1. |
| `drag` | number | `3` | How hard the air pushes the cloth, about 0.6 divided by the kilograms of a square meter of it. |
| `gravity` | [Vec3](math.md) | `{0, -m.standardGravity, 0}` | The acceleration of the cloth, [standard gravity](math.md#mstandardgravity) by default. |
| `wind` | [Vec3](math.md) | `{0, 0, 0}` | The speed of the air. |
| `gusts` | number | `0.3` | The share of the wind that its gusts sway to the sides, from 0 to 1. Half as much blows up and down and along the wind. |
| `gustLength` | number | `2` | The length of a gust. Shorter ones make smaller and faster waves. |
| `thickness` | number | `0.01` | The distance that the cloth keeps from what it touches. |
| `friction` | number | `0.5` | The friction of what it touches, at least 0. The cloth lies still on a slope that rises by less than this for each meter across. |
| `box` | [Box3D](math.md) | none | Walls that the cloth stays inside, such as a floor, and the bounds that views cull it by. A cloth needs it unless each of its vertices hangs from a pinned one. |
| `motion` | boolean | `true` | Whether the effects that follow the motion of the surfaces, such as temporal antialiasing and motion blur, follow the cloth as it bends, as the [guide](../3d/particles.md#cloth) explains. It costs nothing without such an effect. An app whose `graphics3d.features` leaves `morphTargets` out sets it to `false`. |

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local particles3d = require('haylen.particles3d')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        local sheet = graphics3d.primitives.plane({size = m.vec2(1.5, 1), widthSegments = 30, depthSegments = 20})
        self.flag = particles3d.newCloth(sheet, {
            pinnedBox = m.box3d({-0.76, -0.01, -0.51}, {-0.74, 0.01, 0.51}),
            position = {0, 2, 0},
            rotation = m.fromAxisAngle(m.right(), m.halfPi),
            wind = {7, 0, 0},
        })
        local material = graphics3d.newMaterial({baseColor = '#C8452FFF', roughness = 0.8, doubleSided = true})
        graphics3d.renderWorld(scene.world(self)):add({mesh = self.flag.mesh, materials = {material}})
    end,
    update = function(self, dt)
        self.flag:update(dt)
    end,
})
```

### Cloth properties

| Property | Type | Access | Description |
| --- | --- | --- | --- |
| `mesh` | [`Mesh3D`](graphics3d.md#mesh3d) | read | The mesh of the cloth, which shows each update by itself. |
| `position`, `rotation` | [Vec3](math.md), [Quat](math.md) | read | Where the pinned vertices stand, which `setPose` changes. |
| `gravity` | [Vec3](math.md) | read and write | The acceleration of the cloth. |
| `wind` | [Vec3](math.md) | read and write | The speed of the air. |
| `gusts` | number | read and write | The share of the wind that its gusts sway to the sides. |
| `held` | boolean | read | Whether pinned vertices hold the cloth, `false` after `release`. |
| `pointCount` | integer | read | The points that move, one for all the vertices at one place. |
| `simulation` | string | read | Where the cloth moves, `'gpu'` or `'cpu'`. |

### cloth:update(dt)

Moves the cloth by `dt` seconds and gives the mesh its new shape. Call it once in each frame before the frame renders, such as in the `update` of a scene. The cloth moves in steps of 1/60 of a second, at most four in one update, so it slows down in a frame longer than that. It waits in the shape of its mesh while its compute programs compile.

### cloth:setPose(position, rotation)

Moves the pinned vertices, such as a cape with the shoulders that wear it. The next update draws them there, and the rest of the cloth follows. The rotation stays as it is without `rotation`. Call `restart` after a jump to a far place, so the cloth does not fly there.

### cloth:release()

Lets go of the pinned vertices, so the cloth falls until `restart` pins them again. A cloth without a `box` would fall forever, so it raises an error.

### cloth:restart()

Puts the cloth back in the shape of its mesh at its pose, at rest and pinned, in the next update.

### cloth:readPositions(buffer, first)

Copies the `x`, `y` and `z` of every vertex, where the mesh shows it, into a [float buffer](collections.md#float-buffers), three values for each vertex in the order of the mesh from the value at `first`, which defaults to 1, and returns how many vertices fit. A cloth whose property `simulation` is `'gpu'` raises an error, so make the cloth that a script reads with `simulation = 'cpu'`, such as a flag whose corner drops a spark:

```lua
local collections = require('haylen.collections')
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local particles3d = require('haylen.particles3d')

local sheet = graphics3d.primitives.plane({size = m.vec2(1.5, 1), widthSegments = 30, depthSegments = 20})
local flag = particles3d.newCloth(sheet, {simulation = 'cpu', pinnedBox = m.box3d({-0.76, -0.01, -0.51}, {-0.74, 0.01, 0.51}), wind = {7, 0, 0}})
local positions = collections.newFloatBuffer(3 * sheet.vertexCount)
flag:update(1 / 60)
local count = flag:readPositions(positions)
print(positions[3 * count - 2], positions[3 * count - 1], positions[3 * count]) -- The last corner of the flag.
```

### cloth:setObstacles(obstacles)

Places the balls and the capsules that the cloth lies on from the next update on, at most 16, and an empty list takes them away. Each one is a table of `position`, `radius`, which is `0.25` by default, `velocity`, which carries the cloth along, and `tip`, the other end of a capsule, such as an arm or a leg. Call it in each frame that moves them:

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local particles3d = require('haylen.particles3d')

local sheet = graphics3d.primitives.plane({size = m.vec2(1.2, 1.2), widthSegments = 32, depthSegments = 32})
local cover = particles3d.newCloth(sheet, {position = {0, 1.2, 0}, box = m.box3d({-2, 0, -2}, {2, 3, 2})})
cover:setObstacles({{position = {0, 0.6, 0}, radius = 0.3}, {position = {-0.5, 0.4, 0}, tip = {0.5, 0.4, 0}, radius = 0.1}})
```

### cloth:setCollisionField(field, options)

Gives the cloth a solid to lie on, a [`DistanceField3D`](procedural3d.md#distancefield3d), or takes it away with `nil`. The option `position`, `{0, 0, 0}` by default, is where the origin of the space of the field stands in the space of the mesh. The cloth follows the later edits of the field. A point that lies deeper in the solid than the `band` of the field stays there, so start the cloth outside of it.

## Events

### observed

An emitter tells what its observers of the action `'event'` saw. The listener takes one list of every event of the update, once at the end of that update, whose items are tables `{name, position, velocity, age}`: the name of the observer and the particle, or the emitter with the time of its cycle in `age` for the conditions `'count'` and `'time'`.

```lua
local particles3d = require('haylen.particles3d')

local drops = particles3d.newEmitter({
    direction = {0, -1, 0}, speed = 6, collision = {type = 'floor', y = -4, result = 'die'},
    observers = {{name = 'splash', condition = 'collision', action = 'event'}},
})
drops:on('observed', function(events)
    for _, seen in ipairs(events) do
        print(seen.name, seen.position.x, seen.position.z)
    end
end)
```

## Errors

An unknown key raises `Unknown option "<key>".`, a name that is not in its list raises an error that contains `unknown value '<name>'`, and an index outside what it counts raises an argument error that says so. A mistake of an effect file names the file and the key, as [the files of 2D](particles2d.md#errors-of-effect-files) do. These are the other errors:

| Message | Cause |
| --- | --- |
| `A particle emitter takes at most 32 observers.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `The <name> of a particle emitter needs finite numbers, with the minimum of a range at most its maximum.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `The <name> of a particle emitter must be at least 0.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `A particle emitter of 3D holds from 1 to 65536 particles on the CPU and to 4194304 on the GPU.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `The particles of an emitter that simulates on the GPU collide with the floor, with bounds, with heights, with a distance field or with the depth of the view, and not with the bodies of a physics world. Simulate the emitter on the CPU for them.` | Raised by the collision type `'world'` with the simulation `'gpu'`, on every device. |
| `The particle module "<name>" of the plugin "<plugin>" gives no compute program, so an emitter that simulates on the GPU cannot run it. Give the module a compute program, or simulate the emitter on the CPU.` | Raised by `modules` with the simulation `'gpu'`, on every device. |
| `The particle module "<name>" has no option "<option>".` | Raised by `modules` for a name in the `options` of a module that the module lacks. The sentence goes on with the closest name. |
| `The option "<option>" of the particle module "<name>" takes <count> numbers, not <given>.` | Raised by `modules` for a value with another count of numbers. |
| `The particle module "<name>" declares options that its compute program does not read. Include the block of the options in the program.` | Raised by `modules` for a module of an emitter on the GPU whose program lacks the block of its options. |
| `The observers of an emitter that simulates on the GPU watch its "count" and its "time", since the CPU reads none of its particles. Simulate the emitter on the CPU for the other conditions.` | Raised by an observer of another condition with the simulation `'gpu'`, on every device. |
| `Particles need a finite, non-negative rate and a positive lifetime range.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `Particle durations must be finite and not negative, and prewarm times must be from 0 to 60 seconds.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `A particle emitter that plays once or loops needs a duration of at least 0.001 seconds.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `A particle delay and a rate over distance must be finite and not negative.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `A particle burst needs at least one cycle, an interval of at least 0, a count range whose minimum is at most its maximum and a probability from 0 to 1.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `Particle bursts need a time inside the emission cycle.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `The bursts of a particle emitter fire at most 65536 times together.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `The direction of a particle emitter must be a finite vector with a length above 0.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `The spread of a particle emitter must be from 0 to a full turn in radians.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `The inherited velocity, the gravity and the damping of a particle emitter must be finite.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `The rotation axis of a particle emitter must be a finite vector with a length above 0.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `Particle turbulence needs a finite strength and speed and a positive frequency.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `A particle attractor needs a finite position and strength and a radius and a kill radius of at least 0.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `Particle bounds need a finite box with a size above 0 along every axis.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `Particle collision needs a finite height, a bounce of at least 0, and a friction and a life loss from 0 to 1.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `Particle collision needs a finite size scale of at least 0.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `Particle collision needs a finite thickness above 0.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `Only the particles of an emitter that simulates on the GPU collide with the depth of the view, which the CPU never reads. Give the emitter the simulation "gpu".` | Raised by the collision type `'depth'` without the `simulation` `'gpu'`. |
| `Particle collision with bounds needs a finite area with a size above 0 along every axis.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `A particle stretch and rotation step must be at least 0, and an aspect must be positive.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `A particle emitter takes either frames or a frame grid, not both.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `A particle frame grid needs at least one column and one row, at most 65536 cells and a count of at most its cells.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `The frames of a particle emitter must lie inside its texture and have a size above 0.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `A particle frame rate must be positive and finite.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `A particle emitter needs at least one color.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `The "<option>" of a particle emitter must be colors of finite numbers.` | Raised for the `colors`, the `tints` and the `trail.colors` of the [emitter options](#emitter-options). |
| `The "light.color" of a particle emitter must be a color of finite numbers.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `Particle color times need one time from 0 to 1 for each color, in growing order.` | Raised by the `colorTimes` of the [emitter options](#emitter-options) and of a [`Trail3D`](#trail3d). |
| `A particle trail holds at most 64 points, 131072 points with the particles themselves across the whole emitter, and needs a positive lifetime, widths of at least 0 and at least one color.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `A particle light needs a positive radius, an intensity and a flicker speed of at least 0 and a flicker amount from 0 to 1.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `Particle lights need a positive radius, an intensity of at least 0 and at most 256 lights.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `A particle emitter that draws a mesh needs at least one material for it.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `The meshes of a particle emitter turn around their axis with the facing "camera" or along their velocity with "velocity", while "horizontal" and "vertical" belong to its quads.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `The materials of a particle emitter must be valid.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `A particle emitter needs a flat texture.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `The blend "custom" of particles needs the equation of a material. Give the emitter its material in "materials".` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `The soft distance of a particle emitter must be a finite number of meters of at least 0.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `The render order of a particle emitter must be from -128 to 127.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `The shape size and the shape thickness of a particle emitter must be finite and at least 0.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `The shape rotation of a particle emitter must be a rotation.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `The shapes "mesh", "meshVolume" and "meshEdge" of a particle emitter need a shape mesh.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `The shape "meshVolume" of a particle emitter needs a closed mesh, whose surface leaves no gap.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `The shape "meshEdge" of a particle emitter needs a mesh with an edge as sharp as the edge angle of its shape mesh.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `A particle emitter names the module "<name>", which no plugin added.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `A particle emitter names the module "<name>", which left its registry.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `A particle sub-emitter needs an effect, a count range whose minimum is at most its maximum, a finite rate of at least 0 and a probability from 0 to 1.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `A particle observer of the condition "collision" takes neither "above" nor "below", since a particle hits something or it does not.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `A particle observer of the condition "<name>" needs either "above" or "below".` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `The bound of a particle observer of the condition "<name>" must be a finite number.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `A particle observer of the action "emit" needs an effect, a count range whose minimum is at most its maximum and a finite inherited velocity.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `A particle observer of the action "change" needs a rate, a gravity, a damping, a turbulence or whether the emitter emits.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `The change of a particle observer needs a finite rate of at least 0, a finite gravity and damping, and a turbulence with a finite strength and speed and a positive frequency.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `A particle observer of the action "sound" needs a sound, a volume of at least 0, a positive pitch, a pitch variation from 0 to 1 and at least one voice.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `A particle observer of the action "event" needs a name, which its events carry.` | Raised by the [emitter options](#emitter-options), which the sentence names. |
| `The curve "<name>" takes a curve name or a table, not a function, because it runs for every particle.` | Raised by the [emitter options](#emitter-options) and by the `widthCurve` of a trail. |
| `A sub-emitter needs an effect of one emitter, not a composite effect.` | Raised by the `effect` of a sub-emitter and, as `An observer that emits`, of an observer. |
| `A sub-emitter needs a "ParticleEffect3D" or an options table in "effect".` | Raised for any other value there. |
| `A sub-emitter cannot take as its effect an options table that holds it.` | Raised for an options table that holds itself, at any depth, and with `overrides` for its overrides. |
| `An observer that changes the emitter needs a table of its new values in "change".` | Raised by an observer of the action `'change'`. |
| `The observer of a particle emitter plays on the audio bus "<name>", which does not exist. Add the bus before the emitter updates.` | Raised by `emitter:update`. |
| `The particles of an emitter whose collision has the type "world" need a physics world. Give the emitter one with "setCollisionWorld" before it updates.` | Raised by `emitter:update`, and with `"heights"` for a missing height field. |
| `The particles of an emitter whose collision has the type "field" need a distance field. Give the emitter one with "setCollisionField" before it updates.` | Raised by `emitter:update`. |
| `The position of the distance field that particles collide with must be finite.` | Raised by `setCollisionField`. |
| `The vector field of a particle emitter takes a finite position and strength, and a grip that is finite and not below 0.` | Raised by `setVectorField`. |
| `A vector field takes its vectors from "values" or from the function "sample", one of the two.` | Raised by `particles3d.newVectorField` for both or none of them. |
| `The values of a vector field hold three numbers for each sample.` | Raised by `particles3d.newVectorField` for a count of `values` that three does not divide. |
| `A vector field of <width> by <height> by <depth> samples takes <count> vectors and got <count>.` | Raised by `particles3d.newVectorField`. |
| `The vectors of a vector field must be finite.` | Raised by `particles3d.newVectorField`. |
| `The sides of a vector field hold from 2 to 256 samples.` | Raised by `particles3d.newVectorField`. |
| `A vector field holds at most 4194304 samples.` | Raised by `particles3d.newVectorField`. |
| `The area of a vector field must be a finite box with a width, a height and a depth above 0.` | Raised by `particles3d.newVectorField`. |
| `The compute program "<program>" of the particle module "<name>" runs workgroups of <x> by <y> by <z> invocations, and the program of a module runs workgroups of 128 by 1 by 1, one invocation for each particle.` | Raised by `modules` with the simulation `'gpu'`, where the device runs it. |
| `The particle module "<name>" left its registry while an emitter still named it. Remove a module once the emitters that name it ended.` | Raised by `emitter:update` after a plugin removed its module. |
| `The particle effect holds several emitters, so create it with "particles3d.newSystem".` | Raised by `particles3d.newEmitter`. |
| `A particle emitter that simulates on the GPU keeps its particles on the GPU, so the CPU reads none of them. Simulate the emitter on the CPU to read its particles.` | Raised by `emitter:particle`, `emitter:positions` and `emitter:readPositions`. |
| `The particle effect "<path>" refers to itself through "<path>".` | Raised by effect files that name each other in a loop. |
| `The particle effect "<path>" joins more than 256 other effects. Name fewer effects in its emitters, sub-emitters and observers.` | Raised by an effect file, which counts an effect each time it or a file it names names one. |
| `The particle effect "<path>" nests effects inside effects more than 16 levels deep.` | Raised by an effect file. |
| `The particle effect "<path>" refers to the composite effect "<path>", where it needs an effect of one emitter.` | Raised by an effect file. |
| `This call needs a component of the type "particles3d".` | Raised by [Particles of nodes](#particles-of-nodes). |
| `A trail of 3D holds from 2 to 16384 points.` | Raised by the options, the time or the position of a [`Trail3D`](#trail3d). |
| `A trail of 3D needs a positive lifetime, a minimum distance and widths of at least 0 and at least one color.` | Raised by the options, the time or the position of a [`Trail3D`](#trail3d). |
| `The "colors" of a trail of 3D must be colors of finite numbers.` | Raised by the options of a [`Trail3D`](#trail3d). |
| `The texture "<path>" does not repeat, so a trail of 3D cannot tile it. Load the texture with the option "wrap" set to "repeat" or "mirror".` | Raised by the `textureMode` `'tile'` of a [`Trail3D`](#trail3d) with a texture whose `wrap` is `'clamp'`, the default, or `'border'`. |
| `A trail of 3D needs a positive tile length and an alignment that is a finite vector with a length above 0.` | Raised by the options, the time or the position of a [`Trail3D`](#trail3d). |
| `A trail of 3D needs a soft distance of at least 0 meters and one of the blends "normal", "additive", "subtractive", "multiply" and "premultiplied".` | Raised by the options, the time or the position of a [`Trail3D`](#trail3d). |
| `The render order of a trail of 3D must be from -128 to 127.` | Raised by the options, the time or the position of a [`Trail3D`](#trail3d). |
| `A trail of 3D needs a flat texture.` | Raised by the options, the time or the position of a [`Trail3D`](#trail3d). |
| `The position of a trail must be finite.` | Raised by the options, the time or the position of a [`Trail3D`](#trail3d). |
| `The time of an update of a trail must be a finite number of seconds of 0 or more.` | Raised by the options, the time or the position of a [`Trail3D`](#trail3d). |
| `The shape of a mesh needs from 1 to 65536 volume segments and an edge angle from 0 to pi radians.` | Raised by [`MeshShape3D`](#meshshape3d). |
| `The skin of the shape of a mesh needs weights for each vertex of the mesh.` | Raised by [`MeshShape3D`](#meshshape3d). |
| `The shape of a mesh needs at least one triangle with an area.` | Raised by [`MeshShape3D`](#meshshape3d). |
| `The shape of a mesh without a skin takes no pose.` | Raised by [`MeshShape3D`](#meshshape3d). |
| `The mesh of the shape names <count> joints, and the skin has <count>.` | Raised by [`MeshShape3D`](#meshshape3d). |
| `The box of a fluid needs finite numbers.` | Raised by [`particles3d.newFluid`](#particles3dnewfluidoptions). |
| `The radius of the particles of a fluid is above 0.` | Raised by [`particles3d.newFluid`](#particles3dnewfluidoptions). |
| `Each side of the box of a fluid is at least four times as long as the radius of its particles.` | Raised by [`particles3d.newFluid`](#particles3dnewfluidoptions). |
| `The box of a fluid holds at most 262144 cells, whose sides are four times as long as the radius of its particles. Give the particles a larger "radius" or the fluid a smaller "box".` | Raised by [`particles3d.newFluid`](#particles3dnewfluidoptions). |
| `A fluid takes from 1 to 16 iterations.` | Raised by [`particles3d.newFluid`](#particles3dnewfluidoptions). |
| `A fluid holds from 1 to 1048576 particles.` | Raised by [`particles3d.newFluid`](#particles3dnewfluidoptions). |
| `The "maxSpeed" of a fluid is above 0.` | Raised by [`particles3d.newFluid`](#particles3dnewfluidoptions). |
| `The mesh of the fluid holds from 1 to 1048576 triangles.` | Raised by [`particles3d.newFluid`](#particles3dnewfluidoptions). |
| `The <name> of a fluid goes from 0 to 1.` | Raised by the `viscosity`, `friction` or `restitution` of a [`Fluid3D`](#fluid3d). |
| `The <name> of a fluid needs finite numbers.` | Raised by a vector or an area that a [`Fluid3D`](#fluid3d) takes, which the sentence names. |
| `A fluid flows around at most 16 obstacles.` | Raised by `fluid:setObstacles`. |
| `The radius of an obstacle of a fluid is above 0.` | Raised by `fluid:setObstacles`. |
| `The time of the update of a fluid is at least 0.` | Raised by `fluid:update`. |
| `A fluid that moves on the GPU keeps its particles there, so the CPU reads none of them. Make the fluid with the simulation "cpu" to read its particles.` | Raised by `fluid:readPositions`. |
| `The mesh of a cloth holds at most 262144 vertices.` | Raised by [`particles3d.newCloth`](#particles3dnewclothdata-options). |
| `The pinned vertices of a cloth name a vertex past the last one of its mesh.` | Raised by [`particles3d.newCloth`](#particles3dnewclothdata-options). |
| `A cloth with vertices that hang from no pinned one needs a "box" to fall in.` | Raised by [`particles3d.newCloth`](#particles3dnewclothdata-options). |
| `The "<name>" of a cloth go from 1 to 16.` | Raised by the `substeps` or the `iterations` of [`particles3d.newCloth`](#particles3dnewclothdata-options). |
| `The "<name>" of a cloth goes from 0 to 1.` | Raised by the `stiffness`, `foldStiffness`, `damping` or `gusts` of a [`Cloth3D`](#cloth3d). |
| `The "<name>" of a cloth is at least 0.` | Raised by the `drag`, `thickness` or `friction` of [`particles3d.newCloth`](#particles3dnewclothdata-options). |
| `The "gustLength" of a cloth is above 0.` | Raised by [`particles3d.newCloth`](#particles3dnewclothdata-options). |
| `The "<name>" of a cloth holds no space, because its first corner lies past its second one.` | Raised by the `box` or the `pinnedBox` of [`particles3d.newCloth`](#particles3dnewclothdata-options). |
| `The option "motion" needs the feature of 3D "morphTargets", which "graphics3d.features" in "haylen.json" does not list. Add "morphTargets" to "graphics3d.features", or set "motion" to "false".` | Raised by [`particles3d.newCloth`](#particles3dnewclothdata-options). |
| `The <name> of a cloth needs finite numbers.` | Raised by a vector that a [`Cloth3D`](#cloth3d) takes, which the sentence names. |
| `A cloth falls forever without a "box" to land in, so its pinned vertices stay. Make the cloth with a "box" to release it.` | Raised by `cloth:release`. |
| `A cloth lies on at most 16 obstacles.` | Raised by `cloth:setObstacles`. |
| `The radius of an obstacle of a cloth is above 0.` | Raised by `cloth:setObstacles`. |
| `The time of the update of a cloth is at least 0.` | Raised by `cloth:update`. |
| `A cloth that moves on the GPU keeps its vertices there, so the CPU reads none of them. Make the cloth with the simulation "cpu" to read its vertices.` | Raised by `cloth:readPositions`. |
| `An observer needs "<key>" in its table.` | An entry of the `observers` of an emitter lacks its `condition` or its `action`. |
| `A sub-emitter cannot take as its overrides an options table that holds it.` | The `overrides` of a sub-emitter hold the table that the sub-emitter belongs to. |
