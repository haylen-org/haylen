# 🔆 3D light probes

This guide explains grids of light probes, which give the surfaces of a place the light that its walls throw back: how to add a grid, when it captures the world, how it follows a world that changes, how the light comes around corners, how grids meet, how an app gives a grid light of its own and what a grid costs. The [`haylen.graphics3d` reference](../lua-api/graphics3d.md#lightprobegridinstance3d) lists every property of a grid.

## Why a grid of probes

A lamp lights the red wall of a room, and the wall throws a part of that light back, so the floor beside it and the shirt of a person in front of it turn a little red. The [environment](environment.md#ambient-light) of a world knows nothing of the wall. It gives every surface the light of one sky, also deep inside a house where no sky shines.

A light probe is a point that knows how much light of which color reaches it from every side. A grid places many of them in a box, some across, some up and some deep. A surface inside the box takes the light between the eight probes around it, and the side that it turns to the red wall takes the red light.

The light of a grid takes the place of the ambient light of the environment and of the ambient and hemisphere lights of the world. The directional, point and spot lights shine as before. What a surface mirrors does not change either, since the [reflection probes](reflection-probes.md) give it that.

## Adding a grid

The function `world:addLightProbeGrid` adds a grid and returns a `LightProbeGridInstance3D`, whose properties read and write the world like those of a light. The box lies around the `position` of the grid, turned by its `rotation` and `size` meters large. The outer probes lie on the faces of the box, and `counts` says how many probes stand along each axis.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local scene = require('haylen.scene')

local world = graphics3d.renderWorld(scene.world(self))
local hall = world:addLightProbeGrid({
    position = m.vec3(0, 1.5, 0),
    size = m.vec3(9.6, 2.8, 5.6),
    counts = {7, 3, 5},
})
hall.intensity = 1.2
world:removeLightProbeGrid(hall)
```

These rules place a grid well:

- One probe for each 1 to 2 meters is enough in a room, and one for each 4 to 8 meters in a yard. The light changes slowly between them.
- Keep the outer probes a little inside the walls, as above, since a probe inside a wall holds the light of the wrong side.
- Three heights of probes, near the floor, in the middle and near the ceiling, suit most rooms.
- A grid holds from 2 to 64 probes along an axis and at most 16384 in all. Use a grid for each room instead of one large grid for a whole house, whose probes would stand in the walls.

A wall between two rooms has light on one side and none on the other, and a surface between them could take both. The option `normalBias` moves the place where a surface reads the light away from the surface, 0.2 meters by default, so a wall takes the light of the room in front of it. Raise it to about half the thickness of the walls when light leaks through them.

## When a grid captures

The renderer captures the light by itself. It draws six small views of the world around each probe and turns them into the light from every side. The option `update` says when it captures again:

- With `'once'`, the default, the grid captures the first time a view sees its box and keeps that light. It fits a place whose walls and lamps stay.
- With `'interval'`, it captures again every `updateInterval` seconds while a view sees its box, and at 0 as soon as the last capture ends. It fits a place whose sun moves or whose lamps change color.
- With `'move'`, it captures again whenever its place or its turn changed, such as a grid that rides with a ship.
- With `'live'`, it captures nothing and follows the world all the time, as [the next section](#grids-that-follow-their-world) explains. It fits a place whose doors open, whose lamps go on and off and whose walls move.

In every mode, `grid:refresh()` gathers the light again, and so does a change of what the capture shows, such as `counts`, `captureLayers` or `clearColor`. Nothing else starts a capture of a grid that captures once, so call `refresh` after a lamp went on or a door opened.

```lua
function MyScene:switchLamp()
    self.lamp.visible = not self.lamp.visible
    self.hall:refresh()
end
```

A capture draws the world between `nearPlane` and `farPlane` meters from each probe, with the instances whose `layers` share a bit with its `captureLayers`. Leave out what moves, such as the characters, so their light does not stay where they stood. Behind the surfaces it shows the environment of the world, or `clearColor` in a world without one.

A capture spreads over frames. A frame captures `probesPerFrame` probes, 1 by default and 8 at most, and one grid captures at a time: those without light go first, and then the one whose light is the oldest. The new light shows once every probe of a pass has it, so no surface shows half of a capture. Until the app shows its first complete frame, a frame captures 8 probes, and the splash screen and the screens of the navigation wait for the first light of a grid of up to 512 probes. A larger grid shows its light when it is ready, and until then its surfaces take the ambient light of the world.

## Grids that follow their world

A grid whose `update` is `'live'` sends rays from its probes through the world, a share of them in every frame, and lights what the rays meet with the lamps, with the sky, with what glows and with the light that the grid held before. A lamp that goes out, a door that opens or a red box that a person pushes along a white wall then changes the light of the whole room within a few frames, and nothing calls `refresh`.

```lua
local hall = world:addLightProbeGrid({
    position = m.vec3(0, 1.5, 0),
    size = m.vec3(9.6, 2.8, 5.6),
    counts = {7, 3, 5},
    update = 'live',
    raysPerProbe = 128,
    hysteresis = 0.95,
})
```

Two options trade a still light for a quick one:

- With `raysPerProbe`, 64 by default and from 16 to 256, each probe sends that many rays each time that the rays go over the grid. More of them find a small lamp or a narrow door sooner, and the light flickers less while the world moves.
- With `hysteresis`, 0.9 by default and at most 0.99, a probe keeps that share of its light and takes the rest from the new rays. A higher one holds stiller and follows a change later. A light that jumps, such as a lamp that goes out, takes a larger share of the new light by itself, so a dark room never glows on.

The rays of a frame have one budget, `lightProbes.raysPerFrame` of the [quality](rendering.md), which all the live grids in sight share. The grid of the highest `priority` takes its rays first, and grids of one priority take turns. A grid that got no ray for 30 frames takes one turn before all of them, so a grid of a low priority follows its world slowly beside a large one and never stops. The room above has 105 probes, so a pass over it takes 6720 rays at the default of 64, and the budget of the `high` quality goes over it in every frame. A grid of 2000 probes takes four frames for a pass and follows its world more slowly.

Once the world holds still, the light settles over about a hundred passes, and then the grid sends no more rays. A still room costs nothing more than one with a grid that captured once, and an app whose `window.redraw` is `onChange` stops drawing. The rays start again with any change of the instances, the materials, the lamps, the sky or the grid.

A live grid may move and turn, such as one that rides with a train or stays around the player. Every surface keeps the light of its place while the grid passes over it, since the grid holds its light by the place in the world and not by the number of a probe. A probe that enters a new place starts from the light of the nearest probe, and its first rays correct it within a few frames. A grid that jumps farther than its own size starts from the light of the sky and the ambient lights, so it is never black and never shows the light of the place that it left.

These rules hold for a live grid:

- Each probe also learns how far it sees in every direction, so a surface takes no light from a probe behind a wall. A thin wall between two rooms keeps their light apart without a higher `normalBias`.
- The light goes around one more corner in every pass, without a count of bounces. A surface throws back at most nine tenths of the light that falls on it, so a closed white room settles at ten times the light of its lamps instead of growing without an end.
- Skinned characters and meshes with morph targets take the light of the grid and throw none back, since the rays meet only what holds its shape. Give a character that must color its surroundings a simple box or capsule that moves with it on a layer of `captureLayers` that the camera does not see.
- Particles, sprites, texts, the fog of a view and the materials that [no path sees](path-tracing.md#what-the-usual-drawing-keeps), such as those with a surface shader, throw nothing back either.
- The rays go as far as `farPlane` and meet the instances of `captureLayers`, and `clearColor` stands behind them in a world without a sky. The options `resolution`, `probesPerFrame`, `bounces`, `updateInterval` and `nearPlane` belong to captures.

The splash screen and the screens of the navigation wait until the rays went twelve times over each grid in sight of up to 8192 probes in all its levels, and those first frames send four times the rays, so an app never opens on a dark room that brightens. A larger grid shows its light when it is ready.

The rays need compute programs that read eight storage buffers. On a device without them, such as WebGL2, a live grid captures its world by its `updateInterval` instead, and the [capabilities](performance.md#what-a-device-draws-with-less) and the list `degraded` name `lightProbeGridRays`. Set `probesPerFrame`, `bounces` and `updateInterval` for those devices, since they shape the light there. The probes of a capture do not learn how far they see, so there the light of a grid that spans two rooms passes the wall between them, up to the first probes behind it. Give each room a grid of its own in an app that runs on such devices.

Such a capture also rests while nothing changes. After 32 passes over a still world the light is settled, the grid draws no more faces, and an app whose `window.redraw` is `onChange` stops drawing. The next change starts the captures again as soon as the `updateInterval` since the last one passed. The change of a lamp, an instance, a material, a decal, the sky, the fog or the grid itself counts, and so does a surface shader that reads the time. An instance counts while it stands within `farPlane` of the box of the grid on a layer of `captureLayers`. The same holds for everything else that a world draws, such as batches, lines, points, splats, texts, sprites, panels, particles, volumes, water and the chunks of a terrain. The debug drawings do not count, since no capture shows them.

Unlike the rays, a capture also draws what never holds still: a skinned character that walks, particles that play, water with waves, a video on a screen. Each of them keeps the captures going while it moves in reach of the grid. A terrain does so while the camera travels, since its chunks change their detail with the distance. Put such things on a layer that `captureLayers` leaves out, and the grid rests while they move.

## A grid around the player

A street, a forest or a long cave is too large for one box of close probes. Give a live grid several `levels` and put it under the [node](nodes.md) of the player. Every level is a box around the same middle with the same `counts`, and each one is twice as large as the one before it. The light is fine where the player stands and still reaches far away.

```lua
local around = self.player:add({name = 'light-around'})
around:addComponent('lightProbeGrid3d', {
    size = m.vec3(16, 8, 16),
    counts = m.vec3(16, 8, 16),
    update = 'live',
    levels = 4,
})
```

The first level of this grid has a probe for about every meter, and the fourth one is 128 meters wide with a probe for about every 8 meters. These rules hold for a grid of more than one level:

- The grid takes the position of its node alone and keeps the axes of the world, so a player who turns around moves no probe.
- Each level moves by whole cells, so its probes stay at their places while the player walks between them. Only the probes that enter at an edge are new. They start from the light of the next wider level, and those of the widest one from the light at its edge.
- A player who jumps far away, such as through a portal, finds the light of the wider level there. Past the widest level the light starts from the sky and the ambient lights, so nothing is black.
- Each level fades into the next one over its last cell on every side, and the widest one fades the same way into the ambient light. The option `blendDistance` does nothing. Make the first level large enough that the floor and the walls around the player lie inside its last cell.
- A view counts each level as one of the 16 grids that it takes, so a grid of 4 levels leaves room for 12 rooms with grids of their own. A grid for a house gives its share before the levels when its `priority` is higher.
- The rays of a frame go around all the levels, so 4 levels follow a change four times later than one. Raise `lightProbes.raysPerFrame` of the [quality](rendering.md) where the light must follow faster.
- Where a view of the same world also runs the [global illumination of the voxels](post-processing.md#global-illumination-of-the-voxels), the rays of every level past the first go through the volume of voxels instead of the triangles, as long as the volume holds the whole level. Their price then does not grow with the count of triangles in the world. A ray that leaves the volume sees the sky. The first level always sends its rays through the triangles, so its light stays exact near the player. A grid that takes fewer `captureLayers` than all of them never reads the volume, which holds the instances of every layer.

A surface that has both the grid and that effect takes the light of the voxels for the share that the effect found and the light of the grid for the rest, so nothing counts twice.

A grid that captures the world or gives baked `probes` lights its first level alone, and so does a live grid on a device that traces no rays.

## Light around more corners

The first pass over a grid gathers the light that the surfaces throw back from the lamps. That light falls on other surfaces, which throw a part of it back again. With `bounces`, 2 by default, a capture goes over the grid once more for each further bounce, and the surfaces that it draws then take the light of the pass before. A white room with one window needs 3 or 4, and a yard 1.

A grid that captures by an interval goes over its probes once each time, since the light that it already holds brings the bounces before. A lamp that goes on therefore fills the room over a few captures.

## Where grids meet

A grid gives its whole light inside its box. Outside, its share shrinks to nothing over `blendDistance` meters, 1 by default, and the ambient light of the world or the next grid takes over, so no line shows where a grid ends. A `blendDistance` of 0 ends the grid at its faces.

Where two grids meet, the grid of the higher `priority` gives its share first and leaves the rest to the others. Among grids of one priority the smaller box goes first, so a fine grid around a stage inside a hall works without a priority. The `layers` of a grid pick the instances that take its light.

```lua
world:addLightProbeGrid({position = m.vec3(0, 3, 0), size = m.vec3(40, 6, 20), counts = {11, 3, 6}})
world:addLightProbeGrid({position = m.vec3(6, 1.5, 0), size = m.vec3(6, 3, 4), counts = {7, 4, 5}, blendDistance = 0.5})
```

## Probes with light of your own

A grid with `probes` captures nothing and shows the light that they hold, a [`LightProbes3D`](../lua-api/lighting3d.md#lightprobes3d). Use it for light that the app computed or that it read back from a file.

The light of one probe is a [`LightHarmonics3D`](../lua-api/lighting3d.md#lightharmonics3d): nine colors, the spherical harmonics of the first three bands, which hold the soft light from every side within a few percent. The function `addLight` adds light that comes from a direction, and `illuminance` answers the light of a surface that faces one.

```lua
local lighting3d = require('haylen.lighting3d')

local harmonics = {}
for probe = 1, 8 do
    local light = lighting3d.newLightHarmonics()
    light:addLight(m.vec3(0, 1, 0), m.vec3(0.6, 0.7, 1), 2)
    light:addLight(m.vec3(probe % 2 == 1 and -1 or 1, 0, 0), m.vec3(1, 0.4, 0.2), 0.5)
    harmonics[probe] = light
end

local probes = lighting3d.newLightProbes({counts = {2, 2, 2}, harmonics = harmonics})
world:addLightProbeGrid({size = m.vec3(6, 3, 6), probes = probes})
```

The probes run along x first, then along z and then along y, and their light lies along the axes of the grid, so it turns with the grid. The `weights` of the probes say how much each one counts. Give 0 to a probe inside a wall, and the light around it comes from the probes beside it.

The command [`haylen app bake lightmaps`](lightmaps.md#light-for-what-moves) with `--light-probes` bakes such grids for the rooms of a glTF file while the app is built. Use it for a place that stands still, since its probes hold every bounce and cost no capture.

The same harmonics light things that no grid reaches. The function `probes:sample` answers the light at a place of the grid, from 0 to 1 along each axis, which the `ambientHarmonics` of an environment take from its `colors`.

## The light at a point

An app asks the world for the light of its grids at any point, such as to tell how well a guard sees the player in a dark corner, or to light something that it draws itself. The function `world:sampleLightProbes` reads the grids as a surface at that point reads them: the grid of the higher priority first, each one with its share and its fade.

```lua
local seen = world:sampleLightProbes(player.worldPosition)
local up = seen.light:illuminance(m.vec3(0, 1, 0))
if seen.complete and up.x + up.y + up.z < 0.5 then
    guard:lose(player)
end
```

The answer holds the light from every side in `light`, as harmonics along the axes of the world, and the part of the surroundings that the grids take in `share`. The rest, `1 - share`, belongs to the environment and to the ambient lights of the world, which the answer leaves out.

Only baked probes answer, since the light that the renderer captures or gathers with rays stays on the GPU. Where such a grid reaches the point, `complete` is `false` and `light` lacks what that grid gives. An app then has three ways to go on:

- It gives that grid baked `probes`, so the answer is whole. This fits a place that stands still.
- It treats `light` as the least light that is there, and counts the lamps around the point itself.
- It draws a small view at the point into a render target and reads its pixels back, which takes some frames.

## Baked light of plugins

A plugin that bakes light with a tool of its own brings it through two services of the [plugin contract](../tools/contract.md) from any language that calls C. The service `haylen.lighting3d.LightProbes3D` makes the light of a grid from a data view and gives it to the `lightProbeGrid3d` component of a node. The service `haylen.lighting3d.LightProfiles3D` makes the [profile](lighting.md#light-profiles) of a lamp from its shares or from the text of an IES file, which a light of `haylen.graphics3d.RenderWorlds3D` takes. The function `sampleLightProbes` of `RenderWorlds3D` answers the light at a point as `world:sampleLightProbes` does.

```cpp
#include "haylen/3d/lighting/LightProbes3DClient.hpp"
#include "haylen/platform/DataViewsClient.hpp"

// The numbers hold 27 floats for each probe, along x first, then along z and then along y.
void lightRoom(const haylen::lighting3d::LightProbes3DClient& probes, const haylen::platform::DataViewsClient& views, HaylenOwner owner, std::span<const float> numbers, std::uint64_t tree, std::uint64_t node) {
    const std::span<const std::byte> bytes = std::as_bytes(numbers);
    varn_dataview* const harmonics = views.allocate(bytes.size());
    views.write(harmonics, 0, bytes);
    const HaylenHandle light = probes.create(owner, {.countX = 7, .countY = 3, .countZ = 5, .harmonics = harmonics});
    views.release(harmonics);

    // The component keeps the light, so the handle may go.
    probes.setOfComponent(light, tree, node);
    probes.release(light);
}
```

## Grids of nodes

The `lightProbeGrid3d` component keeps a grid at a [node](nodes.md), so a room that a scene file holds brings its light. Its properties are the options of a grid. Before each frame draws, the engine places the grid at the world position and rotation of the node, with its `size` times the world scale of the node. A node that goes off hides its grid, and the grid leaves with its component, its node or its world.

```lua
local tree = nodes3d.tree(scene.world(self))
local room = tree:add({name = 'hall', position = m.vec3(0, 1.5, 0)})
local grid = room:addComponent('lightProbeGrid3d', {size = m.vec3(9.6, 2.8, 5.6), counts = m.vec3(7, 3, 5)})
grid:set('bounces', 3)
graphics3d.refreshLightProbeGrid(grid)
```

The function `graphics3d.setLightProbeGrid` gives a component a whole grid at once, with `probes` too.

## Which surfaces take the light

Every lit surface takes the light of the grids, also batches, skinned characters, terrains and [surface shaders](surfaces.md). A person who walks through a grid takes the light of each place, pixel by pixel. The occlusion texture of a material and the [ambient occlusion](post-processing.md) of the screen darken it in creases, as they darken the light of the sky. [Water](surfaces.md#under-water) takes the color of its depths from the grids too, on its surface and for a camera under it. A light map of a material takes its place by the share of the map.

## The light of a grid in the fog

Haze in a dark cellar is dark, whatever the sky outside looks like. A [`volumetric`](fog.md#shafts-shadows-and-lamps-in-the-fog) fog with an `environment` above 0 takes that share of its light from the probes around each place, as the surfaces do, and from the environment outside every grid. The share shrinks over the `blendDistance` of the grid, so a fog that drifts out of a door shows no line at the faces of the box.

A grid lights the fog when its `layers` hold the first layer, so a grid for the characters alone, such as one with `layers = 2`, leaves the fog as it is. The fog of a device without compute programs, and the fog past the `volumetricDistance`, follow the formula of the fog, which knows the environment alone, so a grid costs a frame nothing there.

## What a grid costs

A capture costs six small views of the world for each probe, spread over the frames that `probesPerFrame` gives it, and nothing once it shows. A smaller `resolution` of the faces, a shorter `farPlane` and fewer `captureLayers` make it cheaper. The light is so soft that faces of 16 or 32 pixels are enough. A grid that captures by an interval keeps costing that much while a view sees it, also in an app whose `window.redraw` is `onChange`, which it keeps drawing.

The light of the grids lies in the pages of the [reflection probes](reflection-probes.md#what-probes-cost), and a probe takes 56 bytes there. The [clusters of the view](lighting.md#the-lights-that-a-view-takes) list the grids, so a surface tests only those near it. A pixel inside a grid reads 14 texels, and a world without grids costs a surface one comparison. A probe of a live grid takes 800 bytes more in those pages and 496 bytes of its own, twice while the grid turns or changes its size, and a pixel inside such a grid reads 28 texels of light and 8 of distances. Each level costs the memory of a grid, so 4 levels of 2048 probes take about 11 MB, and a pixel or a place in a volumetric fog reads one level, or two where they fade into each other. When the pages have no room for a grid, its surfaces take the ambient light of the world, and the list `degraded` of [`graphics3d.stats`](../lua-api/graphics3d.md#graphics3dstats) names `lightProbeGridTiles`.

A view takes at most 16 grids, where each level of a grid counts as one, and those that cover the most of it. The [statistics](../tools/developer-tools.md#statistics) count them as `lightProbeGrids3D`, those that it left out as `lightProbeGridsCut3D`, the faces that the frame captured as `lightProbeFaces3D` and the rays that it sent as `lightProbeRays3D`. A device that cannot bake an environment shows no grids, and `degraded` names `lightProbeGrids`.

## From C++

The class `graphics3d::RenderWorld3D` holds the grids with `graphics3d::LightProbeGridInstance3D` handles, and `lighting3d::LightProbeGrid3D` holds the options of one. The function `Graphics3DPlugin::getLightProbeGridType` names the component type, and `setLightProbeGrid`, `getLightProbeGrid` and `refreshLightProbeGrid` of the plugin work on the grid of a component. The function `RenderWorld3D::sampleLightProbes` answers the light at a point.

```cpp
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/LightProbeGrid3D.hpp"

haylen::lighting3d::LightProbeGrid3D options{.position = {0.0F, 1.5F, 0.0F}, .size = {9.6F, 2.8F, 5.6F}, .counts = {7, 3, 5}};
options.update = haylen::lighting3d::LightProbeGrid3D::Update::Interval;
const haylen::graphics3d::LightProbeGridInstance3D hall = world.addLightProbeGrid(options);

world.refreshLightProbeGrid(hall);
world.removeLightProbeGrid(hall);
```
