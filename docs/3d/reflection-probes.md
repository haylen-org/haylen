# 🪞 3D reflection probes

This guide explains reflection probes, which let the surfaces of a room mirror the room instead of the sky far above it: how to place one, when it captures the world again, how the reflections meet the walls, how probes blend into each other, how they ride on nodes and what they cost. The [`haylen.graphics3d` reference](../lua-api/graphics3d.md#reflectionprobeinstance3d) lists every property.

## Why a probe

The [environment](environment.md#reflections) of a world is one sky for every surface. Outdoors that is right, but a metal kettle in a kitchen would mirror the clouds through the ceiling. A reflection probe captures the world around one place, six pictures that together look in every direction, and gives them to the surfaces inside its box. The kettle then mirrors the cupboards, the lamp and the window.

A surface looks for what it mirrors in this order:

1. The [reflections of the screen](post-processing.md#reflections-of-the-screen), when the camera asks for them, where their ray finds something that the view shows.
2. The reflection probes whose boxes hold the point of the surface.
3. The environment of the view, for the share that the probes leave.

Each one gives its share and leaves the rest to the next, so no edge shows where one ends.

## Adding a probe

The function `world:addReflectionProbe` adds a probe and returns a `ReflectionProbeInstance3D`, whose properties read and write the world like those of a light. The box lies around the `position` of the probe, turned by its `rotation` and `size` meters large. Make the box as large as the room, with its faces on the walls.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local scene = require('haylen.scene')

local world = graphics3d.renderWorld(scene.world(self))
local kitchen = world:addReflectionProbe({
    position = m.vec3(0, 1.5, 0),
    size = m.vec3(6, 3, 4),
    resolution = 256,
})
kitchen.intensity = 0.8
world:removeReflectionProbe(kitchen)
```

The capture stands in the middle of the box. When a column or a table fills that place, `captureOffset` moves the capture along the axes of the box and leaves the box where it is. The capture draws the world between `nearPlane` and `farPlane` meters from it, with the instances whose `layers` share a bit with its `captureLayers`, so a character that walks through the room stays out of the mirrors of a probe that captures once. Behind the surfaces it shows the environment of the world, or `clearColor` in a world without one.

## When a probe captures

The option `update` says when the probe captures the world again:

- With `'sky'`, the default, the probe captures the first time a view sees its box, and again whenever the sky of the world changed: another environment or other options of it, its turn, and the light that shows the sun or the moon. A lamp that goes off starts no capture. Under a sun that moves all day, one capture follows the other.
- With `'once'`, it captures the first time a view sees its box and keeps that light. It fits a room without windows.
- With `'interval'`, it captures again every `updateInterval` seconds while a view sees its box, and at 0 as soon as the last capture shows. It fits a room with moving things that its surfaces should mirror.
- With `'move'`, it captures again whenever the place of its capture changed, such as a probe that rides with a car.

In every mode, `probe:refresh()` captures again, and so does a change of what the capture shows, such as `resolution`, `captureLayers` or `clearColor`. Nothing else starts a capture, so call `refresh` after a door opened, a lamp went off or a texture finished streaming, and under `'once'` after the sky changed too.

```lua
local hall = world:addReflectionProbe({size = m.vec3(20, 6, 10), update = 'interval', updateInterval = 0.5, facesPerFrame = 2})

function MyScene:openDoor()
    self.door.open = true
    self.kitchen:refresh()
end
```

A capture spreads over frames. The renderer draws `facesPerFrame` of the six faces in a frame, those that the [quality](rendering.md#quality) gives for a probe that names none, 1 unless the app changes it, blurs them once the last one drew and then changes the light of the probe at once, so a surface never mirrors half of a capture. One probe captures at a time: those without light go first, and then the one whose light is the oldest. While a probe that a view sees has no light yet, its surfaces mirror the environment and the frame counts as incomplete, so the splash screen and a screen of the navigation wait for it. Until the app shows its first complete frame, a capture draws all six faces in one frame, whatever `facesPerFrame` says, so the probes in sight hold the splash screen only briefly.

The light inside a capture comes from the lights and the environment of the world, without the probes, so a mirror in a mirror shows the sky.

## Reflections that meet the walls

What a probe captured is right for the place of its capture alone. Seen from the other end of a room, a picture on the wall would slide along the wall as the camera moves. With `boxProjection`, which is on by default, a reflection goes to the face of the box that it hits, and the surface mirrors what the capture saw there, so the reflections stay where the walls stand. That is why the faces of the box belong on the walls. In an open place, such as a yard or a field, turn it off, and the light of the probe lies far away as that of a sky.

## Where probes meet

A probe gives its whole light inside its box, up to its faces, so a floor and the walls of a room mirror the room. Outside the box its share shrinks to nothing over `blendDistance` meters, 0.5 by default, so the reflections of one room fade into those of the next one just past the door, and a car that leaves a garage takes up the sky step by step. A `blendDistance` of 0 ends the probe at its faces. That share also reaches the other side of a thin wall, so keep the distance short between two rooms that share one.

Where the light of two probes meets, the probe of the higher `priority` gives its share first and leaves the rest to the others. Among probes of one priority the smaller box goes first, so a small probe around a car in a large hall works without a priority. The `layers` of a probe pick the instances that take its light, those whose own `layers` share a bit with them.

```lua
world:addReflectionProbe({position = m.vec3(0, 3, 0), size = m.vec3(40, 6, 20)})
world:addReflectionProbe({position = m.vec3(6, 1.2, 0), size = m.vec3(3, 2.4, 2), blendDistance = 0.2, priority = 1})
```

## A probe with an environment of its own

A probe with an `environment` captures nothing and shows the sky of that [`Environment3D`](../lua-api/lighting3d.md#environment3d), such as a cube that an artist painted or that a tool rendered. Its rotation and its `reflectionIntensity` apply, and `boxProjection` works as with a capture. An environment whose faces are larger than 512 pixels shows at 512.

```lua
local lighting3d = require('haylen.lighting3d')

local studio = lighting3d.newEnvironment({sky = 'studio'})
world:addReflectionProbe({size = m.vec3(8, 4, 8), environment = studio})
```

The sky stays where it is while the box turns, as the sky of a world does. With `turnsEnvironment` it turns with the box, which is right for faces that show the walls of a room along the axes of its box.

## Baked reflections

The command [`haylen app bake lightmaps`](lightmaps.md#light-for-what-moves) with `--reflection-probes` works out what the rooms of a glTF file look like, while the app is built, and writes it into the baked model. Each place of the model then brings its probes, a `reflectionProbe3d` component with an environment on a node of its own, so nothing captures while the app runs and the first frame mirrors the room. The probes follow the model wherever it stands and turns, since their `turnsEnvironment` is on. A probe folds its light again for each turn, so a room that turns in every frame, such as the cabin of a wheel, costs a small pass in each of them.

## Which surfaces take probes

Every lit surface that mirrors the environment takes probes, also batches, skinned characters, terrains and [surface shaders](surfaces.md), and the light behind a [transmissive](materials.md) surface comes from them where it lies outside the view. A material with a [reflection environment of its own](environment.md#the-reflection-environment-of-a-material) mirrors that one alone, and a material of a [model](materials.md#models-of-a-material) that reflects no environment takes no probes. Probes change what a surface mirrors and leave the ambient light of the environment as it is, which [light probes](light-probes.md) change.

## Probes of nodes

The `reflectionProbe3d` component keeps a probe at a [node](nodes.md), so a room that a scene file holds brings its probe. Its properties are the options of a probe. Before each frame draws, the engine places the probe at the world position and rotation of the node, with its `size` times the world scale of the node. A node that goes off hides its probe, and the probe leaves with its component, its node or its world.

```lua
local tree = nodes3d.tree(scene.world(self))
local room = tree:add({name = 'kitchen', position = m.vec3(0, 1.5, 0)})
local probe = room:addComponent('reflectionProbe3d', {size = m.vec3(6, 3, 4), resolution = 256})
probe:set('intensity', 0.8)
graphics3d.refreshReflectionProbe(probe)
```

The function `graphics3d.setReflectionProbe` gives a component a whole probe at once, with an `environment` too.

## What probes cost

A capture costs six small views of the world and one bake, spread over the frames that `facesPerFrame` gives it, and nothing once it shows. A smaller `resolution`, a shorter `farPlane` and fewer `captureLayers` make its faces cheaper. A probe that captures by an interval keeps costing that much while a view sees it, also in an app whose `window.redraw` is `onChange`, which it keeps drawing.

The light of every probe lies in one texture array with the layers of the shadows, and the [clusters of the view](lighting.md#the-lights-that-a-view-takes) list the probes after the lights and the decals. A surface therefore tests only the probes near it, and a world without probes costs a surface one comparison. The faces of a probe fold over an octahedron into a square of twice their `resolution`, with smaller levels for rougher surfaces beside it. The pages that hold these squares are 2048 by 1024 pixels, half of that on a small device, and there are at most 8. A page takes about 17 megabytes and holds 20 probes of 128 pixels, and a world without probes makes none. When the probes in sight ask for more room than the pages have, some show their captures at a smaller resolution, and the list `degraded` of [`graphics3d.stats`](../lua-api/graphics3d.md#graphics3dstats) names `reflectionProbeTiles`.

A view takes at most 32 probes, those that cover the most of it. The [statistics](../tools/developer-tools.md#statistics) count them as `reflectionProbes3D`, those that it left out as `reflectionProbesCut3D` and the faces that the frame captured as `reflectionProbeFaces3D`. A device that cannot bake an environment shows no probes, and `degraded` names `reflectionProbes`.

## From C++

The class `graphics3d::RenderWorld3D` holds the probes with `graphics3d::ReflectionProbeInstance3D` handles, and `lighting3d::ReflectionProbe3D` holds the options of one. The function `Graphics3DPlugin::getReflectionProbeType` names the component type, and `setReflectionProbe`, `getReflectionProbe` and `refreshReflectionProbe` of the plugin work on the probe of a component.

<!-- example
void example(haylen::graphics3d::RenderWorld3D& world)
-->
```cpp
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/ReflectionProbe3D.hpp"

haylen::lighting3d::ReflectionProbe3D options{.position = {0.0F, 1.5F, 0.0F}, .size = {6.0F, 3.0F, 4.0F}};
options.update = haylen::lighting3d::ReflectionProbe3D::Update::Move;
const haylen::graphics3d::ReflectionProbeInstance3D kitchen = world.addReflectionProbe(options);

world.refreshReflectionProbe(kitchen);
world.removeReflectionProbe(kitchen);
```
