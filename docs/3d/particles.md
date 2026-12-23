# ✨ Particles

This page explains the particles of 3D: emitters that simulate sparks, smoke, dust, rain and magic, the shapes they emit from, their cycles, how particles move, hit things and look over their lives, the observers that act on what happens to them, effect files, the particles of nodes, trails, the modules of plugins and what particles cost.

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

In a [large world](world-cells.md#what-the-app-moves-itself) whose origin moves, the render world takes its emitters, trails and systems along, with the particles that fly, their trails and the attractors of the space `'world'`, so an app moves none of them. An emitter that is in no render world keeps its place, and the app sets its position.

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

function scene:update(dt)
    pose:sample(walk, time)
    pose:computeModelMatrices()
    shape:setPose(skin, pose)
    frost:update(dt)
end
```

## Cycles and bursts

The `cycle` of an emitter says how long it emits after its `delay`. An `'endless'` emitter emits until the app stops it and fires each burst once, a `'once'` emitter emits for one cycle of `duration` seconds, and a `'loop'` emitter starts its cycle again at its end. While it emits, `rate` particles leave each second, `rateOverDistance` particles leave for each meter the emitter moved, and its `bursts` fire at their times. The method `emitter:burst(count)` spawns particles at once. The property `alive` tells when an effect ended, so the app takes it out of the world or starts it again with `restart`.

The same `seed`, options and updates always give the same particles, on one thread or on many, and on every machine that runs the app.

Particles are an effect that a rollback never takes back, like sounds, so they stay out of the [snapshots](../lua-api/snapshots.md). While the snapshots play steps again after a restore, `emitter:burst` spawns nothing, since the burst already showed when the step first ran. C++ code that bursts emitters from the steps of a simulation asks `Snapshots::isResimulating` of `Engine::getSnapshots` first, as the Lua binding does.

## How particles move

Each particle picks its lifetime, speed, sizes and turns in their ranges when it is born. Then `gravity`, the radial and tangential accelerations, `turbulence` and the `attractors` push it, `damping` slows it, and `speedCurve` eases its speed over its life.

With `localSpace`, particles move and turn with the emitter, as the flames of a torch in a hand do. Without it, they stay where they were born as the emitter moves, as smoke from a chimney does.

A particle whose place would leave the range of numbers dies where it was, so no option ever makes a particle that draws nowhere.

## Collision

| `collision.type` | What particles hit | When to use it |
| --- | --- | --- |
| `'floor'` | A flat ground at the height `y` over the emitter. | Sparks over a flat floor. |
| `'bounds'` | The walls of a box around the emitter, from inside. | A snow globe, a tank. |
| `'heights'` | The ground of a height field. | Rain, sand or leaves over a landscape. |
| `'world'` | The bodies of a world of 3D physics, terrains among them. | Debris in a scene of physics. |

Particles then bounce, stick or die. The types `'floor'`, `'bounds'` and `'heights'` cost a few numbers for each particle. The type `'world'` casts a ray for each particle that moves, all of them in one batch on the worker threads, so it suits hundreds or a few thousand particles. The particles never push the bodies.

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
        {condition = 'collision', action = 'sound', sound = assets.sound('audio/tick.ogg'), volume = 0.4},
        {name = 'landed', condition = 'collision', action = 'event'},
    },
})
fire:on('observed', function(events)
    for _, seen in ipairs(events) do
        scorch(seen.position)
    end
end)
```

A batch of events arrives once for each update, however many particles it tells of, so a thousand hits cost one call. The change of an observer holds until `restart` or `configure`, which take it back.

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

## Trails

A `Trail3D` is the streak that a moving point leaves behind, such as the swing of a sword, a comet, the wake of a boat or the marks of tires. The app moves its `position` and updates it. The trail keeps a point for every `minDistance` meters of the way, each point lives `lifetime` seconds, and the width and the colors go over that life, from `widthStart` to `widthEnd` by the `widthCurve`.

The ribbon turns toward the camera, or lies across its `alignment` with `facing = 'aligned'`, as tire marks lie on the ground. Its texture stretches once along the whole ribbon, or repeats every `tileLength` meters with `textureMode = 'tile'`, where each repeat stays in its place while the head moves on.

```lua
local slash = particles3d.newTrail({lifetime = 0.4, widthStart = 0.3, colors = {'#FFFFFFFF', '#0066CCFF'}, blend = 'additive'})
world:add(slash)

function scene:update(dt)
    slash.position = sword.tip
    slash:update(dt)
end
```

## Modules of plugins

A plugin of any language adds a module of particles to the registry `haylen.particles3d.Modules`, and an emitter or an effect file runs it by its name in `modules`. The module gets the particles of an update as data views that share their memory, the positions, velocities, ages and lifetimes, and changes them in place, such as a wind of the app that blows every effect alike. The [plugin contract](../reference/contract.md) lists its functions.

```cpp
#include "haylen/3d/particles/ModuleProvider.hpp"
#include "varn/dataview/DataView.h"

class Wind final : public haylen::particles3d::ModuleProvider {
  public:
    void update(const haylen::particles3d::ModuleClient::Step& step) override {
        const auto velocities = varn::dataview::DataView::share(step.velocities);
        for (haylen::math::Vec3& velocity : std::span(reinterpret_cast<haylen::math::Vec3*>(velocities.data()), step.count)) {
            velocity.x += 2.0F * step.deltaSeconds;
        }
    }
};
```

## Costs

An emitter costs its particles on the CPU in each update, on every worker thread once it holds thousands, and one draw call for each pass it draws in, with one more for its trails. Its arrays never grow past `maxParticles`, at most 65536, so an update and a draw allocate nothing. The features that the options leave out cost nothing. The bursts of an emitter fire at most 65536 times together.

A lit particle costs the lights of every pixel it covers, and large particles that overlap cost more than many small ones, so a few big puffs with a good picture beat hundreds of small ones.

## From C++

The classes live in `engine/include/haylen/3d/particles/`. The plugin `Particles3DPlugin` makes what draws, and an `Emitter3D` made without it only simulates.

```cpp
#include "haylen/3d/particles/Emitter3D.hpp"
#include "haylen/3d/particles/Particles3DPlugin.hpp"

std::shared_ptr<haylen::particles3d::Emitter3D> addDust(haylen::core::Engine& engine, haylen::graphics3d::RenderWorld3D& world) {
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

The particles are an optional plugin of the engine, `haylen.particles3d`, on top of `haylen.graphics3d` and `haylen.physics3d`. It needs no backend of physics: an app without one uses every type of collision besides `'world'`.
