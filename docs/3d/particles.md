# ✨ Particles

This page explains the particles of 3D: emitters that simulate sparks, smoke, dust, rain and magic on the CPU and draw them as one batch, the shapes they emit from, their cycles and bursts, how particles move and look over their lives, world and local space, the order of blended particles, soft particles that fade into the ground, and the trails and ribbons that moving points leave behind.

## What an emitter is

An `Emitter3D` of `haylen.particles3d` keeps its particles in parallel arrays with room for the most particles of its options, so an update and a draw allocate nothing. Each update moves the cycle of the emitter, emits new particles, moves every particle and removes those whose life ended. Positions are in meters, speeds in meters per second and angles in radians, as everywhere in 3D.

An emitter draws through a mesh instance of a render world: `emitter:writeTo(instance, eye)` makes its particles the copies of the [batch](surfaces.md#batches) of the instance, and the particle surface shader of the engine turns each copy into a quad that faces the camera. So a thousand particles are one draw call, lit or unlit, in every pass that the renderer draws.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local particles3d = require('haylen.particles3d')

local nodesWorld = nodes.newWorld()
local world = graphics3d.renderWorld(nodesWorld)
local material = graphics3d.newMaterial({shader = graphics3d.surfaceShader('particle'), model = 'unlit', alphaMode = 'blend', softDistance = 0.3})
local sparks = world:add({mesh = particles3d.newQuadMesh(), materials = {material}, castsShadows = false})

local emitter = particles3d.newEmitter({rate = 60, shape = 'cone', angle = 0.3, speed = {2, 4}, lifetime = {0.6, 1.2}, gravity = m.vec3(0, -9.81, 0), startSize = 0.08, endSize = 0.02, startColor = {r = 1, g = 0.8, b = 0.3, a = 1}, endColor = {r = 1, g = 0.2, b = 0, a = 0}})
emitter.position = m.vec3(0, 1, 0)

function scene:update(dt)
    emitter:update(dt)
    emitter:writeTo(sparks, camera.position)
end
```

## Shapes

The shape of an emitter decides where new particles start and where they head, around the `position` of the emitter and turned by its `rotation`.

| Shape | Where particles start | Where they head |
| --- | --- | --- |
| `'point'` | At the position. | Along `+y`. |
| `'sphere'` | Inside a sphere of `radius`. | Away from the center. |
| `'hemisphere'` | Inside the upper half of a sphere of `radius`. | Away from the center. |
| `'box'` | Inside a box of `size`. | Along `+y`. |
| `'cone'` | On the base of a cone of `radius`. | Along the cone, at most `angle` from `+y`. |
| `'ring'` | On a ring of `radius` on the plane `x`, `z`. | Along `+y`. |

## Cycles and bursts

The `cycle` of an emitter says how long it emits, with the same words as the emitters of 2D: an `endless` emitter emits until it stops emitting and fires each burst once, a `once` emitter emits for one cycle of `duration` seconds, and a `loop` emitter starts its cycle again at its end. While it emits, `rate` particles leave each second, and its `bursts` fire at their times in each cycle, each one `count` particles at once that repeat `cycles` times every `interval` seconds, as a firework does. The method `emitter:burst(count)` spawns particles at once, and `emitter.emitting = false` stops the rate and the bursts while the particles alive finish their lives. The property `alive` tells whether the emitter still emits, has bursts to fire or has particles, so an app removes a one-shot effect once it turns `false`.

Particles are an effect that a rollback never takes back, like sounds, so they stay out of the [snapshots](../lua-api/snapshots.md). While the snapshots play steps again after a restore, `emitter:burst` spawns nothing, since the burst already showed when the step first ran, and an emitter keeps moving its particles by the frames, not by the steps. C++ code that bursts emitters from the steps of a simulation asks `Snapshots::isResimulating` of `Engine::getSnapshots` first, as the Lua binding does.

## How particles move and look

Each particle picks its lifetime, its speed, its start and end size, its rotation and its spin in their ranges when it is born, from the random numbers of the seed of the emitter, so two emitters with one seed and the same updates move the same. A range is a number or `{min, max}`. A particle falls by `gravity`, slows by the share `drag` of its speed each second and takes the share `inheritVelocity` of the velocity of the emitter, so sparks of a moving sword trail after it. Over its life its size goes from its start size to its end size and its color from `startColor` to `endColor` in sRGB, which tints its copy, and it turns around the line of sight by its spin.

## World and local space

In the `'world'` space a particle stays where it was born as the emitter moves, as smoke from a chimney does. In the `'local'` space particles move with the emitter, as the flames of a torch in a hand do, and `writeTo` sets the transform of the instance to the place of the emitter, so the batch moves as one.

## Order and soft particles

Blended particles cover each other in order only from back to front, so `writeTo` takes the position of the eye of the camera and sorts the copies from the farthest to the nearest. Additive particles, such as sparks and fire, look the same in any order and skip the sort without an eye. The particle material reads `particle_color`, which multiplies its texture `particle_texture` in linear light, and `particle_settings`, whose first number is the share of the light that adds to what lies behind, so one material goes from smoke at 0 to fire at 1, and whose second number is 1 when the texture holds sRGB values that its sampler does not decode. A material of particles of an app or a plugin takes a surface shader of its own that includes `haylen/3d/particles3d.glsl`, which turns each copy into a quad that faces the camera as the particles of the engine do, as [particles, skies and fog](surfaces.md#particles-skies-and-fog) describe.

A material with `softDistance` fades its particles where they meet the opaque surfaces behind them, over that many meters, so a cloud of dust never shows a hard line where it cuts the ground, as the [surface shaders guide](surfaces.md#soft-and-additive-surfaces) explains.

## Trails

A `Trail3D` is the streak that a moving point leaves behind, such as the swing of a sword, a comet, the wake of a boat or the marks of tires. Each update moves the head of the trail to a point, which drops a new point once it moved `minDistance` meters from the last one while the trail emits, and every point fades over `lifetime` seconds. The strip through the points narrows from `startWidth` at the head to `endWidth` at its tail and goes from `startColor` to `endColor`. The strip is a dynamic mesh that the trail keeps, so its points never allocate, and `trail:update` writes it before the frame draws.

The trail surface shader of the engine turns the strip toward the camera, so it always shows its face, or keeps it across the `alignment` of a ribbon with `facing = 'aligned'`, as tire marks lie on the ground. Its texture stretches once along the whole trail with `textureMode = 'stretch'`, or repeats every `tileLength` meters with `'tile'`, and its material reads `trail_color`, `trail_settings` and the texture `trail_texture`.

```lua
local trail = particles3d.newTrail({maxPoints = 48, lifetime = 0.4, minDistance = 0.05, startWidth = 0.3, endColor = {r = 0.4, g = 0.8, b = 1, a = 0}})
local slash = world:add({mesh = trail.mesh, materials = {graphics3d.newMaterial({shader = graphics3d.surfaceShader('trail'), model = 'unlit', alphaMode = 'blend', doubleSided = true})}})

function scene:update(dt)
    trail:update(dt, sword.tip)
end
```

## Costs

An emitter costs its particles on the CPU each update and one draw call for each pass it draws in, and its arrays never grow past `maxParticles`. Sorting costs a sort of the particles each write, which additive effects skip. A trail costs its points each update and one upload of its strip. An emitter holds at most 65536 particles and a trail at most 16384 points.

## From C++

The classes are `particles3d::Emitter3D` and `particles3d::Trail3D` in `engine/include/haylen/3d/particles/`, with `Emitter3D::makeQuad` for the quad of the particle surface shader.

```cpp
#include "haylen/3d/particles/Emitter3D.hpp"

haylen::particles3d::Emitter3D makeDust() {
    haylen::particles3d::Emitter3D::Options options;
    options.shape = haylen::particles3d::Emitter3D::Shape::Hemisphere;
    options.radius = 2.0F;
    options.rate = 30.0F;
    options.lifetime = {2.0F, 4.0F};
    options.speed = {0.05F, 0.2F};
    return haylen::particles3d::Emitter3D(options, 7);
}
```
