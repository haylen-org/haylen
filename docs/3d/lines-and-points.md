# 🧵 Lines and points in the world

This guide explains the lines and the points of a 3D world: paths, orbits, wires, grids, clouds of points, charts and stars. It covers their data, how wide they are, the joints, the caps and the dashes of lines, how to move their points while the app runs, how a finger picks them, the components of nodes, the lines and points of glTF files, and what they cost.

## Which one to use

| Need | Use |
| --- | --- |
| A path, an orbit, a border, a wire or a grid that belongs to the app | A [`Lines3D`](../lua-api/graphics3d.md#lines3d) |
| The marks of a chart, stars, the handles of an editor or a cloud of some thousands of points | A [`Points3D`](../lua-api/graphics3d.md#points3d) |
| A scan of hundreds of thousands to many millions of points | A [`PointCloud3D`](point-clouds.md) |
| The edges of a mesh | The [wireframe](materials.md#wireframes) of its material, or `Lines3D` with the edges that [`graphics3d.primitives.edges`](../lua-api/graphics3d.md#graphics3dprimitivesedgesdata-thresholdangle) finds |
| The silhouette of a thing that is selected | An [outline](rendering.md#outlines) |
| The path that a moving thing leaves behind it and that fades by itself | A [trail](particles.md) |
| What a system knows, while you look for a mistake | A [debug drawing](rendering.md#debug-drawings) |

## A line in the world

A line runs through a list of points in meters. The method `world:addLines` adds it to a [render world](render-worlds.md) and returns it. It faces the camera from every side, and its edges fade over one pixel at any width, distance and density, so it needs no samples to look smooth.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local scene = require('haylen.scene')

local world = graphics3d.renderWorld(scene.world(self))
local route = world:addLines({
    points = {m.vec3(-4, 0, 0), m.vec3(0, 0, -2), m.vec3(4, 0, 0)},
    width = 4,
    join = 'round',
    cap = 'round',
    color = {r = 1, g = 0.8, b = 0.2, a = 1},
})
```

One `Lines3D` may hold many lines, which draw together:

| Option | What the points mean |
| --- | --- |
| None | One line through all the points. |
| `closed = true` | The last point of each line joins its first, such as the border of a field. |
| `starts = {1, 5, 9}` | A line starts at each of these points, counted from 1. |
| `segments = true` | Each pair of points is a line of its own, such as the lines of a grid. |

A color for each point in `colors` and a width for each point in `widths` blend along each segment.

## Width in points or in meters

A width is in points of the screen by default, so a line of `width = 2` is as wide from near as from far, as the line of a map is. With `screenSize = false` the width is in meters, so the line shrinks with the distance as a rope does, and it grows with the scale of its `transform`. The `size` of points follows the same rule. A line thinner than a pixel keeps the width of one pixel and fades instead, so a far wire never breaks into dots.

```lua
local rope = world:addLines({points = curve, width = 0.05, screenSize = false, lit = true, castsShadows = true})
```

Lines and points draw in their own colors. With `lit`, the lights of the world shade a line as a tube and a round point as a ball. Without `depthTest` they draw over everything in front of them, and with `toneMapped = false` their colors reach the screen as they are written, as the lines of an editor need.

## Joints, caps and dashes

| Option | Values |
| --- | --- |
| `join` | `'round'`, the default, `'miter'` for a sharp corner and `'bevel'` for a corner that is cut off. |
| `miterLimit` | How far a sharp corner may reach, in halves of the width. A corner that would reach farther is cut off. |
| `cap` | `'butt'`, the default, ends a line at its last point, `'round'` ends it in half a circle, and `'square'` ends it half a width later. |
| `dashes` | The lengths of the dashes and the gaps in turn, such as `{8, 4}`, in the unit of the width. |
| `dashOffset` | How far into the pattern a line starts. A value that grows makes the dashes march, and it costs only one number in each frame. |

```lua
local border = world:addLines({points = corners, closed = true, width = 2, dashes = {8, 5}})

function Scene:update(dt)
    border.dashOffset = border.dashOffset - 12 * dt
end
```

Dashes in points of the screen measure their length at the distance of the middle of the lines. A line that runs far into the depth therefore shows shorter dashes at its far end, and the dashes slide a little while the camera comes closer. Dashes always end flat.

## Points

The method `world:addPoints` adds points that face the camera, round or square, with one `size` for all or a size, a color and a turn for each point. A `texture` covers the square around each point and multiplies its color, so a cloud of points shows stars, flakes or icons.

```lua
local stars = world:addPoints({points = positions, colors = colors, sizes = sizes, shape = 'circle'})
local pins = world:addPoints({points = places, size = 24, shape = 'square', texture = pin, depthTest = false})
```

For sparks and puffs that are born, move and die, use an emitter of [particles](particles.md), which moves them itself. For a scan of many points that stand still, use a [large point cloud](point-clouds.md), which draws only the points that a view can tell apart.

## Points that move

The method `setData` gives a line or a set of points new data. The first call gives it a mesh of its own, and later calls write into that mesh, so a line that changes in every frame takes no new memory once it has grown. A [`FloatBuffer`](../lua-api/collections.md#floatbuffer) in place of a table keeps thousands of points out of Lua tables, and `count` says how many of its entries count.

```lua
local collections = require('haylen.collections')

local positions = collections.newFloatBuffer(500 * 3)
local wave = world:addLines({width = 3})
local time = 0

function Scene:update(dt)
    time = time + dt
    for index = 1, 500 do
        local x = index * 0.02
        positions[index * 3 - 2] = x
        positions[index * 3 - 1] = math.sin(x * 3 + time)
        positions[index * 3] = 0
    end

    wave:setData({points = positions, count = 500})
end
```

Another `transform` or `color` changes no points, so move a whole line by its transform. Lines made with `data = other` share the points of the lines `other` and draw as instances of one mesh, such as the same orbit around many planets.

## Pick a line or a point

Lines and points with `pickable = true` meet the rays of [`world:raycast`](render-worlds.md#picking). A line 2 points wide is hard to hit with a finger, so a ray takes two thresholds, which count from the edge of the line or of the point:

| Option | Meaning |
| --- | --- |
| `screenThreshold` | The distance in points of the screen, the same at every distance and on every density. Use it for a tap or a click, with the option `camera`. |
| `threshold` | The distance in meters, for a ray that starts in the world, such as the aim of a controller. |

```lua
local hit = world:raycast(camera:ray(input.mousePosition()), {camera = camera, screenThreshold = 12})
if hit and hit.part == route then
    print('Segment ' .. hit.triangle .. ' at ' .. tostring(hit.point))
end
```

The field `triangle` of the hit is the number of the point that the segment starts at, or of the point that the ray met, counted from 1. The `uv.x` tells how far along the segment the ray met it, from 0 to 1. Where the ray meets one segment and only passes near another, the hit names the one it meets. Without `camera`, a width in points of the screen has no size, so only `threshold` counts. The method [`tree:pick`](../lua-api/nodes3d.md#treepickcamera-x-y-options) takes the same two thresholds.

The function [`graphics3d.pickAsync`](render-worlds.md#picking-through-the-gpu) finds lines and points by drawing them, whether they are pickable or not, and only where they show.

## On nodes

The `lines3d` and `points3d` components of a [3D node](nodes.md#components) show lines and points at the world transform of their node. Their properties are the options above, which scenes save and the inspector shows, and tweens animate `width`, `size`, `dashOffset`, `rotation` and `color`. The functions [`graphics3d.setLineData`](../lua-api/graphics3d.md#graphics3dsetlinedatacomponent-data) and [`graphics3d.setPointData`](../lua-api/graphics3d.md#graphics3dsetpointdatacomponent-data) give a component the points that the app made itself.

```lua
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')

local tree = nodes3d.tree(scene.world(self))
local planet = tree:add({name = 'planet'})
planet:addComponent('lines3d', {points = circle, closed = true, width = 1.5, color = {r = 0.5, g = 0.7, b = 1, a = 1}})
```

## Lines and points of glTF files

A [model](models.md) draws the primitives of points, lines, line strips and line loops of its file as the `points3d` and `lines3d` components of its nodes. They draw unlit, one point of the screen wide, in the base color of their material with the colors of their vertices and the light that the material gives off. Three things of a file do not reach them: textures, the variants of materials, and animations of materials. The primitives of a mesh with a skin, with morph targets, with levels of detail or with copies are left out, and `skippedPrimitives` of the [model](../lua-api/graphics3d.md#model3d) counts them.

## What they cost

Each segment is one strip of 8 vertices and each point one quad of 4 vertices, and the GPU lays them on the screen. So a camera that moves costs nothing on the CPU, and each view, each mirror and each eye of a headset gets its own. All the lines of one `Lines3D` draw in one call, and so do all the points of one `Points3D`, so put the lines of a grid into one `Lines3D` with `segments`. Lines and points in points of the screen draw in every view of their layers, since no sphere of the world holds what keeps its size on the screen, while those in meters stay out of the views that do not see them.

An app that lists its [features of 3D](rendering.md#features-of-3d) lists `vertexColors` for points, and `materialTextures` and `vertexColors` for lines.

A line that passes behind the camera is cut just in front of it. With a color for each point, its cut end shows the color of the point that is hidden.

## From C++

The plugin `Graphics3DPlugin` makes a `Lines3D` and a `Points3D` from their options, and `RenderWorld3D::addPart` adds them to a world. Their data, `LineData3D` and `PointData3D`, is shared, so many parts may show the same points. In C++, `LineData3D::starts` count from 0.

<!-- example
void example(haylen::core::Engine& engine, haylen::graphics3d::RenderWorld3D& world)
-->
```cpp
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Lines3D.hpp"
#include "haylen/3d/graphics/Points3D.hpp"

using haylen::graphics3d::LineData3D;
using haylen::graphics3d::Lines3D;
using haylen::graphics3d::PointData3D;

const auto& graphics = engine.getService<haylen::graphics3d::Graphics3DPlugin>();
const auto path = std::make_shared<const LineData3D>(LineData3D{.points = {{-4.0F, 0.0F, 0.0F}, {0.0F, 0.0F, -2.0F}, {4.0F, 0.0F, 0.0F}}});
const auto route = graphics.createLines({.data = path, .width = 4.0F, .cap = Lines3D::Cap::Round});
const auto stops = graphics.createPoints({.data = std::make_shared<const PointData3D>(PointData3D{.points = path->points}), .size = 12.0F});
world.addPart(route);
world.addPart(stops);
```
