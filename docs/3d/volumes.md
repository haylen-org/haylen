# 🫁 Volumes of values

This guide explains how to show what lies inside a thing: the scan of a body, the heat in a machine, the pressure around a wing or a fire. It covers the values of a volume, the colors that they get, cutting a volume open, light, fire, values that change, the component of nodes, picking, the limits and what a volume costs.

## What a volume is

A mesh is only a skin. A volume holds one number for each small cell of a box in space, such as how dense a body is there. A ray goes through each pixel and gathers the colors of the values that it passes, so soft parts look like mist, dense parts look solid, and the camera may fly inside.

| Need | Use |
| --- | --- |
| Values that the app has for every place of a box, such as a scan or a simulation, or a fire | A [`Volume3D`](../lua-api/graphics3d.md#volume3d) |
| A bank of fog with a place and a size, such as smoke or dust | A [volume of fog](fog.md#volumes-of-fog) |
| A fog in a box with a surface shader of its own | The [fog of the shader library](surfaces.md#particles-skies-and-fog) |
| Smoke or sparks that move away from their source | [Particles](particles.md) |
| A solid that players dig | The [solids of the procedural guide](procedural.md) |

## The values

The function `graphics3d.newVolumeData` makes a [`VolumeData3D`](../lua-api/graphics3d.md#volumedata3d) from the count of the cells along each side and one number for each cell. The first number lies at the smallest `x`, `y` and `z`. The next ones follow along `x`, then along `y` and then along `z`.

```lua
local graphics3d = require('haylen.graphics3d')
local collections = require('haylen.collections')
local scene = require('haylen.scene')

local side = 64
local values = collections.newFloatBuffer(side * side * side)
local place = 0
for z = 1, side do
    for y = 1, side do
        for x = 1, side do
            place = place + 1
            local dx, dy, dz = x / side - 0.5, y / side - 0.5, z / side - 0.5
            values[place] = math.max(1 - 2 * math.sqrt(dx * dx + dy * dy + dz * dz), 0)
        end
    end
end

local ball = graphics3d.newVolumeData({width = side, height = side, depth = side, values = values})
local world = graphics3d.renderWorld(scene.world(self))
local volume = world:addVolume({data = ball, size = {2, 2, 2}})
```

There are three ways to give the values:

- `values` takes a list or a `FloatBuffer` of any numbers, such as the units of a scanner. The GPU keeps them as half floats.
- `bytes` takes a string or a data view with one byte for each cell, which counts from 0 to 1. It takes half the memory.
- The asset type `volume3d` loads a KTX2 file of a 3D texture in the format `r8`, `r16Float` or `r32Float`, which a worker reads. The type has no file extension of its own, so name it: `assets.loadAsync('scans/head.ktx2', 'volume3d')`.

The function `graphics3d.newVolumeDataAsync` prepares large values on a worker thread. Many volumes may show the same data, and it then takes its memory once.

The box of a volume has its center at the origin of its `transform`. Its `size` gives the sides in meters. Without a size, every cell is a cube and the longest side is one meter.

## From a value to a color

Two options turn a value into a color.

The `window` names the two values that count as 0 and 1. In a scan in the units of a scanner, `{-100, 400}` shows soft tissue and `{300, 1500}` shows bone, with the same data.

The `transfer` lists points from 0 to 1 with a color and an alpha. The colors blend between two points. An alpha of 0 hides a value.

```lua
volume.window = {0, 1}
volume.transfer = {
    {value = 0.1, color = {r = 0.9, g = 0.4, b = 0.3, a = 0}},
    {value = 0.3, color = {r = 0.9, g = 0.4, b = 0.3, a = 0.05}},
    {value = 0.6, color = {r = 1, g = 0.95, b = 0.85, a = 1}},
}
volume.density = 40
```

The `density` tells how quickly a value with an alpha of 1 hides what lies behind it. It counts for each meter of the world: with a density of 10, one tenth of a meter leaves 37 percent of the light behind it. A small model of a scan therefore needs a higher density than a large one. The alpha stays the same whatever the size of a step of the ray.

A control may change `window`, `transfer`, `density`, `crop`, `color` and `transform` in every frame. The values stay on the GPU and only small tables go there again.

## Cutting it open

The `crop` keeps a part of the box, in shares of its sides from 0 to 1. Half of a head shows with:

```lua
local m = require('haylen.math')

volume.crop = m.box3d({0, 0, 0}, {0.5, 1, 1})
```

A plane at any angle comes from a [clip group](materials.md#clip-groups), which may cut meshes and volumes together:

```lua
local cuts = world:addClipGroup({planes = {m.plane3d(m.vec3(0.7, 0, 0.7), 0)}})
volume.clipGroup = cuts
```

A cut through solid values takes the light as a flat face, so it reads like a sliced apple. The `cap` of a group closes the meshes alone, since the values of a volume fill its cut themselves.

## Light

A volume with `lit`, which is the default, takes the lights of the view, their shadows, the light of the sky and the light of [light probes](light-probes.md). Where the values rise fast, such as at the skin of a bone, the light falls on them as on a surface. Where they are even, such as in mist, the light comes from every side alike.

Keep these in mind:

- A volume casts no shadow, neither on what stands around it nor on itself. The method `volume:support()` says so for `castShadows`.
- The shadows of other things fall on it, unless `receivesShadows` is `false`.
- Set `lit` to `false` for a chart of colors, such as heat, where a shadow would change what a color means.

## Fire

A fire gives light instead of taking it. Turn `lit` off, and raise the `emission`, which adds light of the color of each value, so the hottest values glow through the [bloom](post-processing.md#bloom) of the camera. The `noise` eats into the values and drifts through the box, so a still body of heat becomes flames. The data `heat` of the example holds values that are high in the middle of the box and fall off to its sides, as the `ball` above does:

```lua
local m = require('haylen.math')

local fire = world:addVolume({
    data = heat,
    size = {0.9, 0.6, 0.9},
    transform = m.compose({0, 0.6, 0}, m.fromAxisAngle(m.up(), 0), {1, 2, 1}),
    lit = false,
    emission = 2.5,
    density = 16,
    noise = {amount = 1, frequency = 6.5, speed = {0, 0.75, 0}, octaves = 4},
    transfer = {
        {value = 0.3, color = {r = 0.7, g = 0.06, b = 0, a = 0}},
        {value = 0.36, color = {r = 1, g = 0.23, b = 0.02, a = 0.4}},
        {value = 0.46, color = {r = 1, g = 0.54, b = 0.12, a = 0.7}},
        {value = 0.62, color = {r = 1, g = 0.82, b = 0.44, a = 1}},
    },
})
```

Three things make it look like a fire and not like a painted cone:

- The heat falls off slowly from the middle to the sides, so the noise finds something to eat everywhere.
- The `transfer` starts at about a third of the hottest value. What the noise pushes below it disappears, which cuts the tongues of the flames.
- The `transform` stretches the box upward. The noise counts its cells in the meters of the box before the transform, so it stretches with it.

The noise follows the time of the render world, so a pause holds the flames still. It lights nothing around it, so put a [point light](lighting.md) in the fire.

## Values that change

A simulation writes new values with `data:update`, for the whole box or for a part of it:

```lua
data:update({values = heat})
data:update({x = 10, y = 0, z = 10, width = 4, height = 64, depth = 4, values = column})
```

Only the slices along `z` that changed go to the GPU. The rays learn anew which blocks of cells are empty, and only around the box that changed.

## On nodes

The component `volume3d` shows a volume at the world transform of its [3D node](nodes.md#components). Its property `volume` is the path of the file, which scenes save. The function [`graphics3d.setVolumeData`](../lua-api/graphics3d.md#graphics3dsetvolumedatacomponent-data) gives it data that the app made.

```lua
local assets = require('haylen.assets')
local nodes3d = require('haylen.nodes3d')

local tree = nodes3d.tree(scene.world(self))
assets.loadAsync('scans/head.ktx2', 'volume3d'):await()
local head = tree:add({name = 'head'}):addComponent('volume3d', {volume = 'scans/head.ktx2', density = 40})
```

Tweens animate `windowStart`, `windowEnd`, `density`, `emission`, `color`, `cropMin`, `cropMax`, `noiseAmount`, `noiseFrequency` and `noiseGain`, so a cut that opens a machine is one tween of `cropMax`.

## Picking

A ray of [`world:raycast`](../lua-api/graphics3d.md#worldraycastray-options) meets a `pickable` volume where half of its light is gone, so it goes through thin mist and stops at a bone. It reads the values without their noise. The [pick through the GPU](render-worlds.md#picking-through-the-gpu) finds the place that shows the most.

## How it meets the rest of the view

- An opaque surface inside the box shows through what lies in front of it and hides what lies behind it.
- Blended surfaces, such as glass and particles, draw before or after a whole volume, by their distance or by `renderOrder`. Two volumes that cross each other blend in that order too.
- A camera inside the box sees the volume around it.
- A [mirror](cameras.md#mirrors-refractors-and-portals), a portal and a camera with clip planes show the volume as they show surfaces: the plane of the camera cuts it too.
- The [fog](fog.md) of the view lies in front of a volume by the mean distance of its places, each weighted by how much of it shows, so it stays even along a deep volume. The option `fog = false` keeps a volume clear of it.
- The [view under water](surfaces.md#under-water) fades a volume by the distance of the opaque surface behind it, as it fades every blended surface.
- A view that [traces paths](path-tracing.md) draws the volume over the traced image with its own lights. The paths pass it by, so no mirror in that image shows it.
- The two eyes of a stereo camera each march their own rays.

## The feature it needs

An app that lists `graphics3d.features` in `haylen.json` keeps `screenEffects` for volumes, as the [rendering guide](rendering.md#features-of-3d) explains, and `shadows` for the shadows that fall on them.

## Quality and cost

The cost follows the pixels that the box covers and the values along each ray. These help the most:

- Hide what nobody needs with an alpha of 0. A ray jumps over blocks of cells that show nothing, and a volume that shows nothing at all draws nothing.
- Raise the `density` or the alpha where the inside does not matter, since a ray stops once it shows nothing more.
- Turn `lit` off where the light tells nothing, since every light and shadow counts for each lit step.
- Raise `stepSize`, the size of a step in cells. The alpha and the thin bands of the `transfer` stay right, and only fine detail and the noise get coarser.

The option `maxSteps` bounds the steps of a ray. A box that needs more takes longer steps, so no volume ends early.

Smooth values look smooth. A sharp edge, such as a cell of 0 beside a cell of 1, shows the grid of the cells as rings. Blur such values a little, so an edge takes two cells or more. Each ray starts with a small shift of its own, which turns the rest of the rings into a fine grain. The grain holds still in a still view, and [temporal antialiasing](rendering.md#antialiasing) evens it out.

The data stays in memory and on the GPU. It takes one byte for each cell of `bytes` and two for each cell of `values`, and data that changes takes a second copy on the GPU. A device holds a bounded count of cells along each side, and data with more raises an error that names both numbers.

## From C++

The class `VolumeData3D` holds the values and `Graphics3DPlugin::createVolume` makes a `Volume3D` of them, which `RenderWorld3D::addPart` adds to a world.

<!-- example
void example(haylen::core::Engine& engine, haylen::graphics3d::RenderWorld3D& world)
-->
```cpp
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Volume3D.hpp"
#include "haylen/3d/graphics/VolumeData3D.hpp"
#include "haylen/core/Engine.hpp"

using haylen::graphics3d::VolumeData3D;

const auto& graphics = engine.getService<haylen::graphics3d::Graphics3DPlugin>();
const auto data = VolumeData3D::fromValues({.width = 2, .height = 2, .depth = 2}, std::array{0.0F, 0.1F, 0.2F, 0.3F, 0.4F, 0.5F, 0.6F, 1.0F});
const auto volume = graphics.createVolume({.data = data, .window = {0.0F, 1.0F}, .density = 20.0F});
world.addPart(volume);
volume->setCrop({{}, {0.5F, 1.0F, 1.0F}});
```

The methods and the properties are in the [reference](../lua-api/graphics3d.md#volume3d).
