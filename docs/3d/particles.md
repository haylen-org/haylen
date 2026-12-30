# ✨ Particles

This page explains the particles of 3D: emitters that simulate sparks, smoke, dust, rain and magic, the shapes they emit from, their cycles, how particles move, hit things and look over their lives, the observers that act on what happens to them, effect files, the particles of nodes, trails, liquids, cloth, the modules of plugins, the simulation on the GPU and what particles cost.

## What an emitter is

An emitter spawns particles, moves them and draws them as one batch. It speaks the same words as the emitters of [2D](../2d/particles.md), with positions in meters, speeds in meters per second and angles in radians, as everywhere in 3D. The app adds the emitter to a render world, which shows it, and updates it in every frame.

```lua
local graphics3d = require('haylen.graphics3d')
local particles3d = require('haylen.particles3d')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        self.sparks = particles3d.newEmitter({
            rate = 60,
            lifetime = {0.6, 1.2},
            speed = {2, 4},
            spread = 0.6,
            gravity = {0, -9.81, 0},
            startSize = 0.08,
            endSize = 0.02,
            colors = {'#FFFFCC4D', '#00FF3300'},
            blend = 'additive',
        })
        self.sparks.position = {0, 1, 0}
        graphics3d.renderWorld(scene.world(self)):add(self.sparks)
    end,
    update = function(self, dt)
        self.sparks:update(dt)
    end,
})
```

The [reference](../lua-api/particles3d.md#emitter-options) lists every option. An emitter keeps its options, so `emitter:configure({rate = 200})` changes one and leaves the others.

In a [large world](world-cells.md#what-the-app-moves-itself) whose origin moves, the render world takes its emitters, trails and systems along, with the particles that fly, their trails and the attractors of the space `'world'` and the places of their distance fields and vector fields, so an app moves none of them. An emitter that is in no render world keeps its place, and the app sets its position.

## Shapes

The shape of an emitter decides where new particles start, around the `position` of the emitter and turned by its `rotation`.

| Shape | Where particles start |
| --- | --- |
| `'point'` | At the position. |
| `'sphere'`, `'hemisphere'` | Inside a sphere of the radius `shapeSize.x`, or its upper half, and on its surface with `shapeSurface`. |
| `'box'` | Inside a box whose half extents are `shapeSize`, and on its surface with `shapeSurface`. |
| `'cone'` | On a round base of the radius `shapeSize.x`, or along the `shapeSize.y` meters over it, and leave along the lines of a cone that opens by `spread`. |
| `'ring'` | On a ring of the radius `shapeSize.x` around `y`, in a tube as wide as `shapeThickness`. |
| `'mesh'` | On the surface of a mesh, evenly by its area. |
| `'meshVolume'` | Inside a closed mesh. |
| `'meshEdge'` | Along the sharp and open edges of a mesh. |

The `directionMode` decides where they head: along `direction`, away from the center or out of the surface with `'outward'`, the other way with `'inward'`, or around the axis with `'tangent'`, each within `spread`.

The three shapes of a mesh take a `MeshShape3D`, which prepares a mesh once for many emitters. The shape of a skinned mesh follows the pose of a character, so its body can burn, freeze or fall apart while it moves:

```lua
local shape = particles3d.newMeshShape(meshData)
local frost = particles3d.newEmitter({shape = 'mesh', shapeMesh = shape, directionMode = 'outward', spread = 0.2, speed = 0.1})

function Scene:update(dt)
    pose:sample(walk, time)
    pose:computeModelMatrices()
    shape:setPose(skin, pose)
    frost:update(dt)
end
```

## Cycles and bursts

The `cycle` of an emitter says how long it emits after its `delay`. An `'endless'` emitter emits until the app stops it and fires each burst once, a `'once'` emitter emits for one cycle of `duration` seconds, and a `'loop'` emitter starts its cycle again at its end. An endless emitter may run for months, such as the torch of a sign: its turbulence and the flicker of its light keep their pace. While it emits, `rate` particles leave each second, `rateOverDistance` particles leave for each meter the emitter moved, and its `bursts` fire at their times. The method `emitter:burst(count)` spawns particles at once. The property `alive` tells when an effect ended, so the app takes it out of the world or starts it again with `restart`.

The same `seed`, options and updates always give the same particles, on one thread or on many, and on every machine that runs the app.

Particles are an effect that a rollback never takes back, like sounds, so they stay out of the [snapshots](../lua-api/snapshots.md). While the snapshots play steps again after a restore, `emitter:burst` spawns nothing, since the burst already showed when the step first ran. C++ code that bursts emitters from the steps of a simulation asks `Snapshots::isResimulating` of `Engine::getSnapshots` first, as the Lua binding does.

## How particles move

Each particle picks its lifetime, speed, sizes and turns in their ranges when it is born. Then `gravity`, the radial and tangential accelerations, `turbulence` and the `attractors` push it, `damping` slows it, and `speedCurve` eases its speed over its life.

With `localSpace`, particles move and turn with the emitter, as the flames of a torch in a hand do. Without it, they stay where they were born as the emitter moves, as smoke from a chimney does.

A particle whose place would leave the range of numbers dies where it was, so no option ever makes a particle that draws nowhere.

### Vector fields

An attractor pulls to one point. A vector field holds a direction for every place of a box, such as the wind between houses, the swirl over a drain or a flow that a tool for effects wrote. The function `particles3d.newVectorField` takes the vectors of a grid from a function or from a list, and between the samples the vectors blend:

```lua
local m = require('haylen.math')
local particles3d = require('haylen.particles3d')

local swirl = particles3d.newVectorField({
    width = 16, height = 2, depth = 16,
    area = m.box3d({-4, 0, -4}, {4, 6, 4}),
    sample = function(x, y, z)
        return -z, 1.5, x
    end,
})

local leaves = particles3d.newEmitter({shape = 'box', shapeSize = {6, 0.2, 6}, rate = 60, lifetime = {3, 5}, gravity = {0, -1, 0}})
leaves:setVectorField(swirl, {position = {0, 0, -10}, grip = 2})
```

The `grip` decides what the vectors mean. Without one, they are accelerations that push the particles, as gravity does. With one, they are the speed of a wind that carries the particles along, and a higher `grip` makes them take up that speed faster, as light leaves do. The field stands in the world at its `position`, or moves with the emitter with `space = 'emitter'`. A particle outside the box feels nothing.

## Collision

| `collision.type` | What particles hit | When to use it |
| --- | --- | --- |
| `'floor'` | A flat ground at the height `y` over the emitter. | Sparks over a flat floor. |
| `'bounds'` | The walls of a box around the emitter, from inside. | A snow globe, a tank. |
| `'heights'` | The ground of a height field. | Rain, sand or leaves over a landscape. |
| `'field'` | The solid of a distance field. | Sparks in a cave, water over a statue, many particles against one still object. |
| `'depth'` | The surfaces that a view shows, for emitters on the GPU. | Rain, sparks or snow over any scene, without a setup. |
| `'world'` | The bodies of a world of 3D physics, terrains among them. | Debris in a scene of physics. |

Particles then bounce, stick or die. A slow bounce comes to rest, while particles stick and die at any speed, such as snow that settles. The types `'floor'`, `'bounds'`, `'heights'`, `'field'` and `'depth'` cost a few numbers for each particle. The type `'world'` casts a ray for each particle that moves, all of them in one batch on the worker threads, so it suits hundreds or a few thousand particles. The particles never push the bodies.

### Heights

A landscape is a grid of heights, so a particle finds the ground under it with one lookup. The function [`particles3d.newHeightField`](../lua-api/particles3d.md#particles3dnewheightfieldheights-samplecount-options) takes the same heights as the terrain that the app draws or collides with, and `emitter:setCollisionHeights` gives them to an emitter of the type `'heights'`:

```lua
local particles3d = require('haylen.particles3d')

local dunes = particles3d.newHeightField({0, 0, 0, 0, 1, 0, 0, 0, 0}, 3, {scale = {5, 1, 5}, offset = {-5, 0, -5}})
local sand = particles3d.newEmitter({
    shape = 'box', shapeSize = {4, 0, 4}, rate = 200, lifetime = 3, gravity = {0, -9.81, 0},
    collision = {type = 'heights', friction = 0.6, bounce = 0.1},
})
sand.position = {0, 4, 0}
sand:setCollisionHeights(dunes)
```

### Distance fields

A [distance field](procedural.md) is a grid that knows how far each place is from the surface of a solid, so a particle finds the surface of any form with one lookup, on the CPU and on the GPU alike. The field takes its solid from the edits that players dig with, or from the triangles of a closed mesh:

```lua
local gltf = require('haylen.gltf')
local particles3d = require('haylen.particles3d')
local physics3d = require('haylen.physics3d')
local procedural3d = require('haylen.procedural3d')
local spatial3d = require('haylen.spatial3d')

local model = gltf.read('models/statue.glb')
local statue = procedural3d.newDistanceField({
    width = 48, height = 96, depth = 48, spacing = 0.05, origin = {-1.2, 0, -1.2},
    mesh = spatial3d.newMeshBvh(physics3d.newMesh(model, model.nodes[1]):triangles()),
})

local rain = particles3d.newEmitter({
    simulation = 'gpu', maxParticles = 200000, rate = 40000, lifetime = 4,
    shape = 'box', shapeSize = {4, 0, 4}, gravity = {0, -9.81, 0},
    collision = {type = 'field', bounce = 0.2, friction = 0.3},
})
rain.position = {0, 6, 0}
rain:setCollisionField(statue, {position = {0, 0, 0}})
```

The option `position` is where the origin of the field stands in the world, so many copies of one statue share one field. The particles follow every edit of the field from the next update on, such as a wall that a player digs through, and an edit of a field that particles on the GPU hit sends its samples to the GPU again.

A field sees only what lies within its `band` of the surface. A particle that moves farther than that into the solid in one update stays inside, so a fast particle needs a wider `band`, and nothing collides past the samples of the field. A part of a mesh thinner than one spacing falls between the samples.

### The depth of the view

While a camera draws a world, the GPU knows how far each pixel lies from the camera. The collision type `'depth'` lets the particles hit those surfaces, so sparks bounce off every model, terrain and animated character in sight, and the app gives the emitter nothing. The emitter simulates on the GPU:

```lua
local particles3d = require('haylen.particles3d')

local sparks = particles3d.newEmitter({
    simulation = 'gpu', maxParticles = 50000, rate = 8000, lifetime = {1, 2},
    speed = {2, 5}, spread = 0.8, gravity = {0, -9.81, 0}, startSize = 0.03, endSize = 0.01,
    collision = {type = 'depth', bounce = 0.4, friction = 0.2, thickness = 0.3},
})
```

The camera sees only the front of things, so this type trades exactness for ease:

- Particles hit what one view shows: the first view on the screen that draws the world, or its first view when none shows on the screen. Out of its sight, and behind what it shows, they fall freely.
- The view does not know how thick a surface is. A particle up to `thickness` meters behind a surface, 0.5 by default, comes out of it, and one farther behind goes on. A larger value holds fast particles, and a smaller one lets particles fall behind thin things.
- The particles read the depth of the frame before, so they follow a moving surface one frame late. The depth keeps the camera that drew it, so after the view changed its size or its camera, and while the app draws no view of the world, the particles hit the surfaces where the last view saw them.
- Opaque and masked surfaces are in the depth, and blended ones are not. Particles that draw with an opaque or a masked material are in it too and hit each other, so give an emitter of this type a blended look.
- The view draws the depth in one more pass, only while an emitter of the type lives. It needs the feature `screenEffects` of [`graphics3d.features`](rendering.md#features-of-3d).

Use a distance field or heights where every particle has to stop, in sight or not. On a device that simulates the emitters of the GPU on the CPU, or that gives no `sceneDepth` in [`graphics3d.capabilities()`](../lua-api/graphics3d.md#graphics3dcapabilities), the particles pass through the surfaces.

## Look

The `colors`, the size and the frames of a picture go over the life of each particle. The `facing` turns its quad:

| `facing` | What the quad does | Such as |
| --- | --- | --- |
| `'camera'` | Faces the camera. | Smoke, glows. |
| `'velocity'` | Stretches along its motion, longer by `stretch` seconds of it. | Sparks, rain. |
| `'horizontal'` | Lies on the ground. | Rings on water, dust waves. |
| `'vertical'` | Stands upright and turns around `y` toward the camera. | Flames, grass. |

With `mesh` and `materials`, each particle draws a copy of a mesh instead, such as a coin, a leaf or a stone, which turns around an axis or heads along its velocity.

Blended particles cover each other in order only from back to front, so `particleOrder` is `'farthestFirst'` by default. The emitter sorts its particles for the camera only when the blend depends on the order: `'additive'` and other blends that give the same picture in any order skip the sort. The `softDistance` fades particles where they meet the surfaces behind them, so a cloud of dust never shows a hard line where it cuts the ground. With `lit`, the quads take the lights and the environment of the world.

A `trail` gives every particle a ribbon, a `light` puts one light at the emitter and `particleLights` puts small lights on some of its particles, which light the scene around them.

A material of an app or a plugin takes the place of the one of the engine through `materials`, with a surface shader that includes `haylen/3d/particles3d.glsl`, as the [surface shaders guide](surfaces.md) explains.

## Sub-emitters

An entry of `subEmitters` spawns the particles of another effect where a particle is born, dies, hits something or, at a rate, while it lives. So a rocket leaves smoke while it flies, breaks into stars when it dies, and rain splashes where it lands:

```lua
local splash = {rate = 0, lifetime = 0.3, speed = {0.5, 1}, spread = 2, startSize = 0.02, endSize = 0, gravity = {0, -9.81, 0}}
local rain = particles3d.newEmitter({
    shape = 'box', shapeSize = {6, 0, 6}, direction = {0, -1, 0}, spread = 0, speed = 9, rate = 400, maxParticles = 800,
    facing = 'velocity', stretch = 0.04, startSize = 0.01, endSize = 0.01, lifetime = 2,
    collision = {type = 'floor', y = -5, result = 'die'},
    subEmitters = {{effect = splash, trigger = 'collision', count = {2, 4}}},
})
```

Effects nest at most 16 deep, and an effect that names itself is an error.

## Observers

An observer watches a condition and acts once every time it becomes true. It watches the age, the speed or the distance of each particle, a collision, the count of live particles or the time of the cycle. It then emits another effect, changes the emitter, plays a sound or tells the app:

```lua
local fire = particles3d.newEmitter({
    rate = 40,
    gravity = {0, -9.81, 0},
    collision = {type = 'floor', y = -1},
    observers = {
        {condition = 'time', above = 5, action = 'change', change = {rate = 10}},
        {condition = 'collision', action = 'sound', sound = assets.load('audio/tick.ogg'), volume = 0.4},
        {name = 'landed', condition = 'collision', action = 'event'},
    },
})
fire:on('observed', function(events)
    for _, seen in ipairs(events) do
        scorch(seen.position)
    end
end)
```

A batch of events arrives once for each update, however many particles it tells of, so a thousand hits cost one call. The `rate`, `gravity`, `damping` and `turbulence` that an observer changed hold until another observer replaces them, or until `restart` or `configure` takes them back. An observer of the count or the time whose condition still holds then changes them again in the next update. The `emitting` that an observer changed holds until `restart` or until the app sets it.

## Effect files

An effect lives best in a `.particles3d` file, a JSON object with the same keys, which the app loads as an asset with its textures, models and sounds. A file whose only key is `emitters` joins several emitters into one effect, such as the flash, the smoke and the sparks of an explosion, which `particles3d.newSystem` plays together. The [reference](../lua-api/particles3d.md#effect-files) describes both.

```lua
local explosion = particles3d.newSystem(assets.load('effects/explosion.particles3d'))
explosion.position = {4, 0, -2}
world:add(explosion)
```

## Particles of nodes

The component `particles3d` of a [3D node](nodes.md) plays an effect file at the place of its node, turned and scaled with it, and the engine updates it, so a torch in a scene or a prefab needs no code:

```lua
tree:add({name = 'torch', position = {2, 1.5, 0}, components = {particles3d = {effect = 'effects/torch.particles3d'}}})
```

## Particles that nobody sees

An emitter of a node whose `cycle` is `'endless'` or `'loop'`, such as a torch, a waterfall or the smoke of a chimney, pauses while no view shows it, so a level with hundreds of torches costs only the ones on the screen. As it leaves every view, it first runs on until its particles took their whole room once, which takes its `delay`, its cycle and the longest life of its particles. The engine learns from that where the particles would show, so nobody sets an area by hand. As that room comes near a view again, the emitter goes on where it stopped, with all of its particles. A node that moved meanwhile has them around its new place.

A change that moves where the particles show wakes a paused emitter, which runs until they took their new room and then pauses again. Such changes are a new effect, emitter or configuration, a moved attractor, another surface to hit or another vector field, a restart, a `clear`, and a node that scales or turns. Particles that fly in all directions from a point or a sphere look the same turned, so a node that turns leaves them at rest, such as the sparkles around a spinning coin. Every other emitter under a node that turns without end never pauses.

Some particles never pause:

- Those that end by themselves, such as an explosion with the `cycle` `'once'`, and those of an emitter that the app stopped. They run to their end wherever they are.
- A burst that code asks for, which keeps its emitter running until the burst is over.
- Those of an emitter that the app updates itself, without a node, since the app decides when it runs.

A dedicated server draws nothing, so the endless particles of its nodes pause too.

Set `pauseOffscreen` of the component to `false` for particles that the game reads or that do something besides showing, such as a module of a plugin that counts them, or an observer that plays a sound:

```lua
tree:add({name = 'geyser', components = {particles3d = {effect = 'effects/geyser.particles3d', pauseOffscreen = false}}})
```

## Trails

A `Trail3D` is the streak that a moving point leaves behind, such as the swing of a sword, a comet, the wake of a boat or the marks of tires. The app moves its `position` and updates it. The trail keeps a point for every `minDistance` meters of the way, each point lives `lifetime` seconds, and the width and the colors go over that life. The width goes from `widthStart` to `widthEnd` by the `widthCurve`, whose `points` give it any shape, such as a streak that is thin at both ends and wide in the middle. The `colors` are as many as the trail needs, spread evenly over the life or each at its time of `colorTimes`.

The ribbon turns toward the camera, or lies across its `alignment` with `facing = 'aligned'`, as tire marks lie on the ground. Its texture stretches once over the whole length of the ribbon, so it widens as the ribbon grows, or repeats every `tileLength` meters with `textureMode = 'tile'`, where each repeat stays in its place while the head moves on. A texture that repeats loads with `wrap = 'repeat'`.

```lua
local slash = particles3d.newTrail({lifetime = 0.4, widthStart = 0.3, colors = {'#FFFFFFFF', '#0066CCFF'}, blend = 'additive'})
world:add(slash)

function Scene:update(dt)
    slash.position = sword.tip
    slash:update(dt)
end
```

One trail serves every swing of a sword. Set `emitting` to `false` between two swings: the last band keeps fading, and the next one starts where the tip is when `emitting` turns on again. What jumps to another place while its trail emits, such as a character that respawns, calls `slash:teleport(position)`, so no band crosses the way between the two places.

This trail leaves the tread of a tire on the ground, with a tread of half a meter that repeats. It stays dark for most of its life and then fades:

```lua
local tread = assets.load('images/tread.png', nil, {filter = 'linear', wrap = 'repeat'})
local mark = particles3d.newTrail({
    lifetime = 8, maxPoints = 512, widthStart = 0.25, widthEnd = 0.25,
    texture = tread, textureMode = 'tile', tileLength = 0.5, facing = 'aligned',
    colors = {'#FF202020', '#FF202020', '#00202020'}, colorTimes = {0, 0.7, 1},
})
world:add(mark)
```

## Liquids

A splash of an emitter falls apart, because its particles know nothing of each other. The particles of a liquid push each other: they keep their distance, so the liquid keeps its volume, fills a glass, breaks in waves and comes to rest with a level surface. The function `particles3d.newFluid` makes one in a box, and draws no particle but the surface around all of them, as a mesh for any material:

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local particles3d = require('haylen.particles3d')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        self.time = 0
        self.water = particles3d.newFluid({box = m.box3d({-1.5, 0, -0.5}, {1.5, 1.5, 0.5}), radius = 0.03, method = 'mpm'})
        self.water:fill(m.box3d({-1.5, 0, -0.5}, {-0.5, 1.2, 0.5}))
        local glass = graphics3d.newMaterial({baseColor = '#BFE6F2FF', roughness = 0.05, transmission = 0.9, thickness = 0.4})
        graphics3d.renderWorld(scene.world(self)):add({mesh = self.water.mesh, materials = {glass}})
    end,
    update = function(self, dt)
        self.time = self.time + dt
        local x = math.sin(self.time)
        self.water:setObstacles({{position = {x, 0.2, 0}, radius = 0.2, velocity = {math.cos(self.time), 0, 0}}})
        self.water:update(dt)
    end,
})
```

The option `method` picks how the particles push each other:

| Method | How it works | Use it for |
| --- | --- | --- |
| `'sph'` | Smoothed particle hydrodynamics. Each particle looks for the neighbors around it and moves until none stands too close. | Splashes and fine drops, such as a fountain, a glass that spills or a dam that breaks. |
| `'mpm'` | The material point method. The particles give their mass and their speed to a grid, the grid works out the forces, and the particles take their speed back. | Many particles, waves that carry far and thick liquids, such as a tank, lava or mud. |

The triangles of a liquid are new in every update, so its surface has no motion of its own for the effects that follow one, only the motion of its instance.

A liquid is for the eyes. It flows around the walls of its box, up to 16 balls that the app moves and one [distance field](#distance-fields), such as the inside of a bowl, and it pushes none of them back. A body that floats takes its forces from a force field of the kind `'buoyancy'` of [3D physics](physics.md).

The box and everything that the liquid takes, such as its obstacles and its gravity, stand in the space of the mesh. So an instance of the mesh places, turns and scales the liquid in the world. For a glass that a hand tilts, turn the instance and set `gravity` to the gravity of the world turned back into the space of the glass.

The `radius` decides everything else. Half of it takes eight times as many particles for the same volume, and eight times as many cells for the same box. Start with a large radius and make it smaller until the drops look right. The box holds at most 262144 cells with sides of four radii.

The compute programs move the particles and build the surface on a device that runs them, so no particle comes back to the CPU. On another device, such as one of WebGL2, the worker threads do the same work, which suits a few thousand particles, and the property `simulation` says `cpu`. The two look alike but do not repeat each other to the bit, so nothing of the rules of a game should depend on where the liquid went. After the GPU lost its content, a liquid there goes on empty, and the app fills it again.

## Cloth

A cloth is a mesh whose vertices hold each other. The function `particles3d.newCloth` makes one of any mesh, such as a plane split into a grid, and every update gives the mesh a new shape: it hangs from its pinned vertices, waves in the wind and drapes over what it falls on. A cape follows its character through `setPose`:

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local particles3d = require('haylen.particles3d')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        self.time = 0
        local sheet = graphics3d.primitives.plane({size = m.vec2(0.6, 1), widthSegments = 18, depthSegments = 30})
        self.upright = m.fromAxisAngle(m.right(), m.halfPi)
        self.cape = particles3d.newCloth(sheet, {
            pinnedBox = m.box3d({-0.31, -0.01, -0.51}, {0.31, 0.01, -0.49}),
            position = {0, 1, 0},
            rotation = self.upright,
            wind = {0, 0, 2},
        })
        local wool = graphics3d.newMaterial({baseColor = '#8E2436FF', roughness = 0.9, doubleSided = true})
        graphics3d.renderWorld(scene.world(self)):add({mesh = self.cape.mesh, materials = {wool}})
    end,
    update = function(self, dt)
        self.time = self.time + dt
        local x = math.sin(self.time)
        self.cape:setPose({x, 1, 0}, self.upright)
        self.cape:setObstacles({{position = {x, 0.6, -0.2}, tip = {x, 1.4, -0.2}, radius = 0.18, velocity = {math.cos(self.time), 0, 0}}})
        self.cape:update(dt)
    end,
})
```

The points of the cloth are the places of the vertices, and three kinds of links join them. A link along each side of a triangle keeps its length, one across each two triangles resists folds by `foldStiffness`, and one from each point to the pinned ones nearest to it along the cloth keeps it from ever hanging longer than it is. The last kind holds a long banner as well as a short one, so a cloth with pins needs few passes.

A finer mesh makes finer folds and stretches more, since what pulls at one end takes more links to reach the other. Give such a cloth more `substeps` first, which hold it better than as many more `iterations`. About one vertex for each three centimeters shows the folds of a cape or a flag.

The wind pushes each point along the normal of the cloth, by the speed of the air against it, so a sheet that lies along the wind only flutters by its `gusts`. The gusts are waves that travel with the wind. A light cloth, such as silk, takes a `drag` of 6 or more, and a heavy one, such as leather, about 1.

The [wind of the scene](surfaces.md#foliage-and-wind) says how far it bends a plant, while a cloth takes the speed of the air. The gusts of that wind cross the ground by `frequency` times `gustLength` meters in a second, so a flag that takes this speed blows with the grass around it, and its gusts pass as often:

```lua
self.wind = {direction = m.vec3(1, 0, 0.3), strength = 0.2, frequency = 0.5, gustLength = 12, gustStrength = 0.4}
graphics3d.setSceneWind(self.wind)

self.flag = particles3d.newCloth(sheet, {
    pinnedBox = m.box3d({-0.76, -0.01, -0.51}, {-0.74, 0.01, 0.51}),
    position = {0, 3, 0},
    rotation = m.fromAxisAngle(m.right(), m.halfPi),
    wind = self.wind.direction:normalized() * (self.wind.frequency * self.wind.gustLength),
    gusts = self.wind.gustStrength,
    gustLength = self.wind.gustLength,
})
```

The effects that follow the motion of the surfaces, such as temporal antialiasing and [motion blur](post-processing.md#motion-blur), follow each vertex of a cloth, so a flag that waves leaves no trail behind its folds. A view without such an effect pays nothing for it. The motion draws with the shaders of morph targets, so an app that lists its `graphics3d.features` adds `morphTargets` or makes its cloths with `motion = false`. The [motion of the vertices](meshes.md#motion-of-the-vertices) says which draws leave it out. A cloth that jumps to another place calls `restart` after `setPose`, and no effect takes the jump for motion. Update a cloth once in a frame, since of two updates on the GPU the effects follow the last one alone.

A cloth is for the eyes. It lies on up to 16 balls and capsules that the app moves, on one [distance field](#distance-fields) and inside the walls of its `box`, and it pushes none of them back. The option `selfCollision` keeps its own layers apart, so a flag that falls lands in a heap of folds and a curtain gathers in pleats. The layers stay about as far from each other as the vertices of the mesh lie, so a finer mesh folds tighter, and two vertices that lie next to each other in the mesh never push each other, so a cloth at rest keeps its shape. A cloth that hardly folds, such as a banner that hangs flat, runs without it at `selfCollision = false`. A cloth that pushes bodies or decides the rules of a game is a [soft body](physics.md) of 3D physics, which the function `physics3d.newCloth` shapes.

Everything that the cloth takes stands in the space of the mesh. Place its instance at the origin of the world and move the cloth with `setPose`, so it swings when its pins move. A cloth whose instance moves, such as a curtain in a train, hangs still in it.

The compute programs move the cloth and write the vertices of its mesh on a device that runs them, and the worker threads do the same work with the same numbers everywhere else, such as on WebGL2, where the property `simulation` says `cpu`. After the GPU lost its content, a cloth there starts again from the shape of its mesh.

## Modules of plugins

A plugin of any language adds a module of particles to the registry `haylen.particles3d.Modules3D`, and an emitter or an effect file runs it by its name in `modules`. The module gets the particles of an update as data views that share their memory, such as their positions and velocities, and changes them in place, such as a wind of the app that blows every effect alike. The [plugin contract](../reference/contract.md) lists its functions.

```cpp
#include "haylen/3d/particles/Module3DProvider.hpp"
#include "varn/dataview/DataView.h"

class Wind final : public haylen::particles3d::Module3DProvider {
  public:
    void update(const haylen::particles3d::Module3DClient::Step& step) override {
        const auto velocities = varn::dataview::DataView::share(step.velocities);
        for (haylen::math::Vec3& velocity : std::span(reinterpret_cast<haylen::math::Vec3*>(velocities.data()), step.count)) {
            velocity.x += 2.0F * step.deltaSeconds;
        }
    }
};
```

### Options of a module

A module tells the options that it takes with `listOptions`, at most 16, each with its name, its default and its count of numbers, from 1 for a strength to 4 for a color. An emitter gives them by their names, and the engine refuses a name that the module lacks and a value with another count of numbers with a sentence that names both. The step carries one value for each option, in the order that the module lists them, with the default for every option that the emitter leaves out.

```cpp
void listOptions(HaylenSink options) noexcept override {
    const HaylenParticles3DModule3DOption strength{.header = {.type = HAYLEN_PARTICLES3D_MODULE3D_OPTION_TYPE, .flags = 0, .next = nullptr}, .name = {"strength", 8}, .value = {80.0F, 0.0F, 0.0F, 0.0F}, .size = 1};
    options.write(options.user, &strength);
}

void update(const haylen::particles3d::Module3DClient::Step& step) override {
    blow(step, step.options[0].x);
}
```

```lua
local particles3d = require('haylen.particles3d')

local gale = particles3d.newEmitter({rate = 30, modules = {{name = 'weather.wind', options = {strength = 6}}}})
```

An effect file writes the same: `"modules": [{"name": "weather.wind", "options": {"strength": 200}}]`, where an option of several numbers is a list.

Besides the positions, velocities, ages and lifetimes, the step has views of the `rotations`, the `spins`, the `startSizes` and `endSizes` and the `tints` of the particles, which the module may change too. Its `emitter` is a key that no other emitter of the app has, so a module that keeps a state for each emitter, such as the phase of a swarm, finds it again in the next update.

### Modules on the GPU

An emitter on the [GPU](#gpu-simulation) runs the compute program of each module instead of its `update`. A module gives the bytes of a shader package with `getKernel` and the name of its compute program with `getKernelProgram`, while one that serves the CPU alone, such as the one above, leaves both out, and one that serves the GPU alone leaves out `update`. An emitter that asks for the GPU refuses a module that gives none with a sentence that names the module and its plugin. The program includes the block `particles3d_module` of `haylen/3d/particlekernel3d.glsl` from the [shader library](../graphics/shaders.md#the-shader-library), runs workgroups of 128 invocations, one for each particle, and reads and writes the particles with `particles3d_load` and `particles3d_store`. The block `particles3d_record` declares the fields of a particle, its position, age, velocity, lifetime, sizes, rotation, spin, accelerations, aspect, axis, tint, frame and flags.

```glsl
// The updraft of the weather plugin, which lifts every particle of an emitter on the GPU the more, the closer it is to the axis of the emitter.
@include haylen/3d/particlekernel3d.glsl

@cs updraft_cs
@include_block particles3d_module
layout(local_size_x = 128) in;

void main() {
    uint index = gl_GlobalInvocationID.x;
    if (index >= particles3d_count()) {
        return;
    }

    Particle3D particle = particles3d_load(index);
    float away = length(particle.position.xz - particles3d_center().xz);
    particle.velocity.y += 6.0 / (1.0 + away * away) * particles3d_delta_seconds();
    particles3d_store(index, particle);
}
@end

@program updraft updraft_cs
```

A module with options also includes the block `particles3d_options`, and `particles3d_option(0)` then returns the numbers of its first option as a `vec4`. The engine refuses a module that lists options that its program does not read.

The tooling compiles the source in `content/shaders/` of the plugin with the other shaders of the app, and the module reads the package from the package of the app, as the [module of 2D](../2d/particles.md#modules-on-the-gpu) does.

The engine cannot know how far the program of a module carries a particle, so nothing but the `bounds` of the emitter limits the box that culls it. Give such an emitter `bounds` where you can, since it draws in every view without them. A module may also keep its particles younger than their lifetime, and they then live on until it lets them age.

## Cloths and liquids of plugins

A plugin of any language that calls C makes cloths through the service `haylen.particles3d.Cloths3D` of the [plugin contract](../tools/contract.md), such as the sails of a ship or the curtain of a stage. A cloth takes the vertices and the triangles of a [mesh of the plugin](rendering.md#scenes-of-plugins) that was made with `keepData`, lives under a handle until `release` or the end of its owner, and moves when the plugin calls `update`, once in each frame. The function `getMesh` returns the mesh that shows it, which `RenderWorlds3D.addMesh` places in a render world.

This class of an engine part hangs a sail from its upper edge and tells where its last vertex is, such as to tie a rope there:

```cpp
#include <cstdint>
#include <cstring>

#include "haylen/3d/particles/Cloths3DClient.hpp"
#include "haylen/3d/particles/SimulationMode3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/platform/DataViewsClient.hpp"

class Sail final {
  public:
    using Cloths = haylen::particles3d::Cloths3DClient;

    Sail(Cloths service, haylen::platform::DataViewsClient memory, HaylenHandle sheet, haylen::math::Box3D edge, HaylenOwner owner) : cloths(service), views(memory) {
        Cloths::Options options = cloths.getDefaults();
        options.mesh = sheet;
        options.hasPinnedBox = true;
        options.pinnedBox = edge;
        options.simulation = haylen::particles3d::SimulationMode3D::Cpu;
        cloth = cloths.create(owner, options);
        places = views.allocate(sizeof(haylen::math::Vec3) * cloths.describe(cloth).vertexCount);
    }

    ~Sail() {
        views.release(places);
    }

    void blow(haylen::math::Vec3 wind, float deltaSeconds) const {
        cloths.setWind(cloth, wind);
        cloths.update(cloth, deltaSeconds);
    }

    [[nodiscard]] haylen::math::Vec3 findCorner() const {
        const std::uint32_t count = cloths.readPositions(cloth, places);
        haylen::math::Vec3 corner;
        std::memcpy(&corner, views.read(places).data() + sizeof(corner) * (count - 1), sizeof(corner));
        return corner;
    }

  private:
    Cloths cloths;
    haylen::platform::DataViewsClient views;
    varn_dataview* places = nullptr;
    HaylenHandle cloth = 0;
};
```

The function `readPositions` writes the place of every vertex into a data view in one call. It reads a cloth that moves on the CPU, so the plugin asks for the simulation `cpu`, while a cloth that only draws keeps the default `gpu`.

The cloth lies on what the plugin hands it. The function `setObstacles` takes up to 16 balls and capsules, whose places and speeds the plugin reads from the [bodies of 3D physics](physics.md#worlds-and-bodies-from-plugins) in each frame, and `setCollisionField` takes a solid of any form on a grid of samples, such as one that `haylen.procedural3d.Generators3D` joined from shapes.

An obstacle stands in the space of the mesh. This function of an engine part lays the cloth of a render instance without a transform, whose space is the one of the world, on a ball of the physics:

<!-- example
extern HaylenObject clothsObject;
extern HaylenObject bodiesObject;
struct Table {
    void follow(HaylenHandle cloth, HaylenHandle world, HaylenHandle ball, float radius) const;
};
-->
```cpp
#include <array>

#include "haylen/3d/particles/Cloths3DClient.hpp"
#include "haylen/3d/physics/Bodies3DClient.hpp"

void Table::follow(HaylenHandle cloth, HaylenHandle world, HaylenHandle ball, float radius) const {
    const haylen::particles3d::Cloths3DClient cloths(clothsObject);
    const haylen::physics3d::Bodies3DClient bodies(bodiesObject);
    haylen::particles3d::Cloths3DClient::Obstacle obstacle{.radius = radius};
    obstacle.position = bodies.getTransform(world, ball).position;
    obstacle.velocity = bodies.getLinearVelocity(world, ball);
    cloths.setObstacles(cloth, std::array{haylen::particles3d::Cloths3DClient::Obstacle::toC(obstacle)});
}
```

The service `haylen.particles3d.Fluids3D` makes liquids the same way. A plugin gives `create` the box of the liquid, pours particles into it with `fill` or `spawn`, moves it with `update` and places the mesh of its surface with a material such as glass or lava. This function of an engine part fills a tank with water:

<!-- example
extern HaylenObject fluidsObject;
extern HaylenObject worldsObject;
struct Aquarium {
    HaylenHandle fillTank(HaylenHandle world, HaylenHandle glass, HaylenOwner owner) const;
};
-->
```cpp
#include <array>

#include "haylen/3d/graphics/RenderWorlds3DClient.hpp"
#include "haylen/3d/particles/Fluids3DClient.hpp"
#include "haylen/math/Mat4.hpp"

HaylenHandle Aquarium::fillTank(HaylenHandle world, HaylenHandle glass, HaylenOwner owner) const {
    const haylen::particles3d::Fluids3DClient fluids(fluidsObject);
    const haylen::graphics3d::RenderWorlds3DClient worlds(worldsObject);
    haylen::particles3d::Fluids3DClient::Options options = fluids.getDefaults();
    options.box = {.min = {-1.0F, 0.0F, -0.5F}, .max = {1.0F, 1.0F, 0.5F}};
    options.method = haylen::particles3d::Fluids3DClient::Method::Mpm;
    const HaylenHandle water = fluids.create(owner, options);
    static_cast<void>(fluids.fill(water, {.min = {-1.0F, 0.0F, -0.5F}, .max = {1.0F, 0.6F, 0.5F}}, {}));

    const std::array materials{glass};
    haylen::graphics3d::RenderWorlds3DClient::Options placed = worlds.getDefaults();
    placed.materials = materials;
    worlds.addMesh(world, fluids.getMesh(water, owner), haylen::math::Mat4{}, placed, owner);
    return water;
}
```

Its obstacles are balls, its `readPositions` writes the places of the particles, whose order changes in every update, and its solid is one that the water flows around, such as the inside of a bowl.

The functions `getInstance` and `fromInstance` hand a cloth to a script and take one from it as an object of the registered type `Cloth3D`, and those of the liquids do the same with `Fluid3D`, so a script changes the wind of a sail that a plugin made. Every function is listed in [the contract reference](../reference/contract.md).

## Emitters of nodes from plugins

A plugin plays particles in the nodes of the app too, such as one that throws sparks where two ships collide. It adds the component `particles3d` to a node through `haylen.nodes.Trees`, and the service `haylen.particles3d.Emitters3D` does the rest by the keys of the tree and of the node:

- The function `setEffect` plays an effect in the component. An effect is an object of the registered type `ParticleEffect3D`, which `getValue` of `haylen.assets.Assets` returns for an asset of the type `particles3d`. The function `load` of that service loads a `.particles3d` file, and `decode` makes an effect from the text of one that the plugin wrote itself.
- The functions `burst`, `start`, `stop`, `restart` and `clear` steer the emitter of a name of the effect, or every emitter for an empty name.
- The function `getFacts` counts the particles and tells whether the emitters still emit or live, so a plugin removes a node whose effect ended.

<!-- example
extern HaylenObject assetsObject;
extern HaylenObject emittersObject;
struct SparksPlugin {
    void strike(std::uint64_t tree, std::uint64_t node);
};
-->
```cpp
#include "haylen/3d/particles/Emitters3DClient.hpp"
#include "haylen/assets/AssetsClient.hpp"

void SparksPlugin::strike(std::uint64_t tree, std::uint64_t node) {
    static constexpr std::string_view kSparks = R"({"texture": "spark.png", "rate": 0, "lifetime": 0.4, "speed": [1, 4], "spread": 6.2, "startSize": 0.05, "endSize": 0})";
    const haylen::assets::AssetsClient assets(assetsObject);
    const haylen::particles3d::Emitters3DClient emitters(emittersObject);

    // The image loads from the folder `effects/` of the content, where the name puts the effect.
    const HaylenHandle effect = assets.decode("", "effects/strike.particles3d", std::as_bytes(std::span(kSparks)), {}, 0);
    emitters.setEffect(tree, node, assets.getValue(effect));
    assets.release(effect);
    emitters.burst(tree, node, "", 40);
}
```

The component keeps the effect while it plays, so the plugin lets its asset go at once. A plugin that strikes often keeps the asset instead and plays it again. Every function is listed in [the contract reference](../reference/contract.md).

## GPU simulation

An emitter whose `simulation` is `gpu` keeps its particles on the GPU. Compute programs move, spawn, end and draw them, so the frame thread only records a few dispatches, the calls that start compute programs, for every update and one draw for every pass, whatever the number of particles. It suits large effects, such as a snowfall over a valley or the dust of a collapse, and holds up to 4194304 particles where the buffers of the device take them. The default `cpu` keeps the particles in the arrays of the CPU, where scripts read them.

```lua
local graphics3d = require('haylen.graphics3d')
local particles3d = require('haylen.particles3d')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        self.snow = particles3d.newEmitter({
            simulation = 'gpu', rate = 100000, maxParticles = 1000000, lifetime = {8, 10}, shape = 'box', shapeSize = {60, 0, 60},
            direction = {0, -1, 0}, speed = {1, 2}, startSize = 0.03, turbulence = {strength = 0.6, frequency = 0.4}, collision = {type = 'floor', y = -12},
        })
        self.snow.position = {0, 12, 0}
        graphics3d.renderWorld(scene.world(self)):add(self.snow)
    end,
    update = function(self, dt)
        self.snow:update(dt)
    end,
})
```

The GPU simulation needs a device that runs compute programs with indirect arguments, at least five storage buffers in a compute program and workgroups of 128 invocations, which the devices of Metal, Direct3D, Vulkan and WebGPU give, as do those of OpenGL 4.3 and the drivers of OpenGL ES 3.1 that bind five such buffers. On another device, such as one of WebGL2 or OpenGL ES 3.0, an emitter that asks for `gpu` simulates on the CPU with at most 65536 particles, its property `simulation` says `cpu`, and `particles3d.support()` answers `fallback` with what the device lacks, which the log tells once. The options that the GPU refuses raise their error on every device, so an effect that plays on one plays on all.

Each particle of `maxParticles` takes 304 bytes on the GPU, two records of 80 bytes and the 144 bytes of its copy, so a million particles take 304 MB, before the buffers of a sort. A storage buffer holds all the copies, and some devices bind only 128 MiB in one, which is room for 932067 particles. There an emitter that asks for more holds what fits, its `config.maxParticles` shows the number, the log tells it once with both numbers, and `particles3d.support().maxParticles` answers it before you make the emitter. The births that the sub-emitters of one emitter take from one update share a buffer of the same size. A particle with a trail takes 128 bytes more, and up to 176 for each point of `trail.length`, and the trails of an emitter hold as many points together as on the CPU, 131072 with the particles themselves.

The compute programs of the simulation compile in the background when the first emitter needs them. Until they are ready, the emitters hold their time: no particle spawns, the bursts wait, and the effect then plays from its start. A frame that waits this way is not complete, so the splash screen stays until the effects of the first scene can play.

These run on the GPU as they run on the CPU: the emission with its bursts and cycles, every shape, the shapes of meshes among them, every force, the curves, the collision with a floor, with bounds, with a ground of heights and with a distance field, which the GPU alone joins with the depth of the view, the push of a vector field, the sub-emitters of every trigger, the lights of particles, the trails, the frames, facings, meshes and materials of the look, and the order of the particles. An update runs these dispatches, in the order of the steps of the CPU:

1. A plan writes the workgroups of the next dispatches into the arguments of the emitter.
2. The particles move and collide, and the compute programs of the modules of plugins change them.
3. The particles that live are marked with the records of the sub-emitters they fire, a scan sums the marks, and the live particles move into the other buffer of the emitter in the order they were born, with their trails.
4. New particles spawn.
5. The trails take the places of the particles as their next points, once the time between two points passed.
6. The sub-emitters spawn from the records their parent fired.

The first view that draws an emitter in a frame writes the copies of its particles for the material, with the place each one had in the frame before for the motion vectors, sorted by the distance to the camera where the blend depends on the order, and the ribbons of their trails into the vertices of one mesh. An emitter without particles dispatches nothing. When the [origin of the world moves](world-cells.md#what-the-app-moves-itself), the particles on the GPU move with it, their trails and their places in the frame before included, so a shift shows in no motion vector.

Since the particles never come back to the CPU, an emitter on the GPU differs in a few ways:

- It takes no module without a compute program, no collision of the type `world` and only the observers of `count` and `time`, and each one raises an error that says so.
- The methods `particle`, `positions` and `readPositions` raise an error, and `count` reads the number back from the GPU, so it shows the particles of a few frames ago.
- The curves of size, speed and spin are sampled at 64 points along the life of a particle.
- The box that the renderer culls the emitter by holds every place that a particle can reach by its options, so it is larger than the box of the same emitter on the CPU, and a `bounce` above 1 and the modules of plugins have no such limit, so there the `bounds` of the emitter alone make the box, and an emitter without them draws in every view.
- The option `prewarm`, the seconds that an effect plays before it first shows, runs all its steps in the first frame, at most 120 of them.
- A change of the room of the emitter, such as `maxParticles`, the length of the trails or the sub-emitters, and a change of the simulation between `cpu` and `gpu` drop the live particles.

## Costs

An emitter on the CPU costs its particles in each update, on every worker thread once it holds thousands, and one draw call for each pass it draws in, with one more for its trails. An emitter on the GPU costs the frame thread the same few dispatches for ten particles as for a million, so a small effect belongs on the CPU. The arrays of an emitter never grow past `maxParticles`, at most 65536 on the CPU, so an update and a draw allocate nothing. The features that the options leave out cost nothing. The bursts of an emitter fire at most 65536 times together.

A lit particle costs the lights of every pixel it covers, and large particles that overlap cost more than many small ones, so a few big puffs with a good picture beat hundreds of small ones.

A liquid costs its particles times its `iterations` in each step of 1/60 of a second, and its surface costs the cells of its box in each update, full or empty, so give it the smallest box that holds it.

A cloth costs its points times its `substeps` times its `iterations` in each step of 1/60 of a second, and its vertices once in each update. Its `selfCollision` adds about a quarter to that on the CPU, and a little more while the cloth lies in a heap. On the GPU the frame thread only sends a few dispatches for each part of a step, whatever the size of the cloth.

## From C++

The classes live in `engine/include/haylen/3d/particles/`. The plugin `Particles3DPlugin` makes what draws and what simulates on the GPU, whose support `getSupport` tells, and an `ParticleEmitter3D` made without it only simulates on the CPU.

```cpp
#include "haylen/3d/particles/ParticleEmitter3D.hpp"
#include "haylen/3d/particles/Particles3DPlugin.hpp"
#include "haylen/core/Engine.hpp"

std::shared_ptr<haylen::particles3d::ParticleEmitter3D> addDust(haylen::core::Engine& engine, haylen::graphics3d::RenderWorld3D& world) {
    haylen::particles3d::EmitterConfig3D config;
    config.shape = haylen::particles3d::EmitterConfig3D::Shape::Hemisphere;
    config.shapeSize.x = 2.0F;
    config.rate = 30.0F;
    config.lifetime = {2.0F, 4.0F};
    config.speed = {0.05F, 0.2F};
    const auto dust = engine.getService<haylen::particles3d::Particles3DPlugin>().makeEmitter(config, 7);
    world.addPart(dust);
    return dust;
}
```

The method `Particles3DPlugin::makeFluid` makes a `Fluid3D`, whose `getMesh` any instance of a render world draws, and `makeCloth` makes a `Cloth3D` of a `MeshData3D`, whose `getMesh` does the same.

The particles are an optional plugin of the engine, `haylen.particles3d`, on top of `haylen.graphics3d`, `haylen.physics3d` and `haylen.procedural3d`. It needs no backend of physics: an app without one uses every type of collision besides `'world'`.
