# 🏙️ Large point clouds

This guide explains how to draw clouds of millions of points, such as the laser scan of a building, a street or a landscape. It covers the clouds of glTF files and those that the app makes itself, how many points a view draws, how wide they are, their light, the shade that shows the shape of a cloud without normals, picking, what the clouds cost and their limits.

A few thousand points that move, change or have a size of their own are the [`Points3D`](lines-and-points.md#points) of the guide of lines and points. A cloud of this guide, a [`PointCloud3D`](../lua-api/graphics3d.md#pointcloud3d), never changes its points and may hold tens of millions of them.

## How a large cloud draws

A screen has a few million pixels, and most points of a scan are too far away to tell apart. A large cloud is therefore split into an octree, a tree of cubes. The cube of the root holds a few points spread over the whole cloud, and each cube splits into eight smaller ones that hold the points between them. In every frame the engine starts at the root and adds cubes where the gaps between the points are the widest on the screen. It stops where every gap is narrow enough or where the count of points is spent.

The whole cloud therefore always shows, near parts show in more detail, and a cloud of 50 million points costs a view about as much as one of 2 million.

## A cloud from a file

Put the scan into the `content/` folder as a glTF file, or in another format that [Blender reads](models.md#models-of-other-formats), such as a PLY file, which the build converts. A cloud of more than 100,000 points gains its octree as the app builds, and the key `octree` of a [profile of models](models.md#clouds-of-points) changes that. Then load and place the file as any model:

```lua
local async = require('async')
local assets = require('haylen.assets')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')

local tree = nodes3d.tree(scene.world(self))

async.spawn(function()
    local street = assets.loadAsync('scans/street.glb', nil, {stream = true, owner = self}):await()
    if street then
        self.street = street:instantiate(tree)
    end
end)
```

With `stream = true` the points stay in their file. The model is ready once its octree is read, and the points of each cube load on a worker when a view comes to need them, the coarse ones first. Without it, every point loads into memory with the model.

The place of a cloud in the tree is a node with the component `pointCloud3d`, whose properties say how the cloud draws:

```lua
local cloud = self.street:find('Street'):component('pointCloud3d')
cloud:set('pixelSpacing', 1.5)
```

The list `model.pointClouds` holds the points of each mesh of the file, so the app can show them in a cloud of its own.

## A cloud from code

The function [`graphics3d.newPointCloudDataAsync`](../lua-api/graphics3d.md#graphics3dnewpointclouddataasynccloud-options) splits the points of the app into an octree on a worker, and [`world:addPointCloud`](../lua-api/graphics3d.md#worldaddpointcloudoptions) shows them. A [`FloatBuffer`](../lua-api/collections.md#floatbuffer) keeps many points out of Lua tables.

```lua
local async = require('async')
local graphics3d = require('haylen.graphics3d')
local scene = require('haylen.scene')

local world = graphics3d.renderWorld(scene.world(self))

async.spawn(function()
    local data = graphics3d.newPointCloudDataAsync({points = positions, colors = colors, normals = normals}, {owner = self}):await()
    if data then
        self.scan = world:addPointCloud({data = data})
    end
end)
```

The data never changes, and several clouds may show the same one, each at a place of its own. The octree puts the points in an order of its own and in a fine grid, whose cells are about half a millionth of the longest side of the cloud wide, such as half a millimeter for a scan of one kilometer. Points that share a cell become one.

## How many points draw

Two numbers decide it:

| Setting | What it does |
| --- | --- |
| `pixelSpacing` of a cloud | The widest gap between the points in pixels that the cloud may leave, `2` by default. A smaller value draws more points. |
| `maxPoints` of the section `graphics3d` of `haylen.json` | The most points that all the clouds of the app draw together in a frame, 1,000,000 by default and from 10,000 to 100,000,000. |

```json
{
  "graphics3d": {"maxPoints": 3000000}
}
```

All clouds and views share `maxPoints`, and the points go to where the gaps on the screen are the widest. Every cloud first draws the few thousand points of its coarsest level, the clouds that look the largest before the others, so an app whose clouds are too many for `maxPoints` shows the largest ones and leaves the others out. A cloud that casts shadows also keeps some of the points beside and behind the view, fewer the farther they lie from the camera. An app that lets the person pick the quality changes the count while it runs:

```lua
graphics3d.setMaxPoints(quality == 'high' and 4000000 or 750000)
```

## How wide the points are

A point is as wide as the gap to its neighbors, so the surface of a scan closes at every distance and no hole shows what lies behind it. A point is never thinner than a pixel. The option `size` gives every point one width instead, in meters, or in points of the screen with `screenSize = true`.

```lua
local survey = world:addPointCloud({data = data, size = 3, screenSize = true, shape = 'square'})
```

The points are round, or square with `shape = 'square'`, which is a little cheaper. In a view with several samples in each pixel, a round point of up to about nine pixels keeps a part of the corners of its square, so no hole opens where the points meet, and one under about four pixels looks nearly square. The points hide what lies behind them and never blend, so a point whose alpha, multiplied by that of the `color` of the cloud, is below one half does not draw.

## Light and shape

A cloud with normals takes the lights and the shadows of its world as a mesh does, and casts shadows. A cloud without normals shows its own colors, since the light has no surface to fall on. The colors of a scan are photographs of a lit place, so they often look best without more light, which `lit = false` keeps for a cloud with normals too.

A cloud that shows its own colors looks flat where the colors are even. The effect `'eyeDome'` gives it shape: it darkens each pixel that lies behind the pixels around it, so every edge, step and corner gains a soft dark line.

```lua
camera.post = {effects = {'eyeDome'}, eyeDome = {strength = 1.5, radius = 1.5}}
```

The effect reads only the depth of the view, so it works for clouds without normals and without lights, and it shades the meshes of the view as well. The `strength` says how dark a step turns and the `radius` how wide its shade is, in points of the screen.

## Pick a point

A cloud with `pickable = true` meets the rays of [`world:raycast`](render-worlds.md#picking) with the thresholds of [lines and points](lines-and-points.md#pick-a-line-or-a-point). The ray meets the points that the last frame drew, so what a person taps is what they see. The hit holds the `part`, the `point` in the world and, in `triangle`, the place of the point in the octree. A file with an octree keeps its points in that order, so `triangle` is the number of the point in the file as the build wrote it, counted from 1.

```lua
local hit = world:raycast(camera:ray(input.mousePosition()), {camera = camera, screenThreshold = 12})
if hit and hit.part == self.scan then
    marker.position = hit.point
end
```

## What clouds cost

| What | How much |
| --- | --- |
| Memory of the points | 12 bytes for each point of a cloud that the app makes or that loads without `stream`, and a few bytes for each cube of one that streams. |
| Memory of what draws | About 18 bytes for each point that draws, on the GPU and again in the memory of the app, within half of the `budget` that [`graphics.setStreaming`](../lua-api/graphics.md#graphicssetstreamingoptions) gives everything that streams. The field `pageBytes` of [`graphics.streaming`](../lua-api/graphics.md#graphicsstreaming) tells how much the clouds hold. |
| Time of the GPU | One quad of 4 vertices for each point that draws, again in each shadow map that the cloud casts into. |

A cloud that casts shadows also keeps a coarse part of itself outside the view, so its shadow stays whole. Turn `castsShadows` off for a cloud that shows its own colors.

An app that lists its [features of 3D](rendering.md#features-of-3d) lists `vertexColors` for the clouds, `alphaMask` for round points, `shadows` for their shadows and `screenEffects` for the effect `'eyeDome'`.

## Limits

- A cloud holds at most 134,217,728 points, and one buffer of a glTF file at most 1 GiB, which is about 50 million points with normals and colors. Split a larger scan into several files, which share `maxPoints`.
- The points of a cloud never move on their own. The whole cloud moves, turns and scales with its `transform` or its node.
- A skin, morph targets and copies of a mesh move no octree. Points of such a mesh are left out, as [`skippedPrimitives`](../lua-api/graphics3d.md#model3d) of the model counts.

## From C++

`PointCloudData3D::create` builds the data on any thread, the plugin `Graphics3DPlugin` makes the cloud, and `RenderWorld3D::addPart` adds it to a world.

<!-- example
void example(haylen::core::Engine& engine, haylen::graphics3d::RenderWorld3D& world, std::vector<haylen::math::Vec3> positions, std::vector<haylen::math::Color> colors)
-->
```cpp
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/PointCloud3D.hpp"
#include "haylen/3d/graphics/PointCloudData3D.hpp"

using haylen::graphics3d::PointCloudData3D;

const auto& graphics = engine.getService<haylen::graphics3d::Graphics3DPlugin>();
const auto data = PointCloudData3D::create({.points = positions, .colors = colors});
world.addPart(graphics.createPointCloud({.data = data, .pixelSpacing = 1.5F}));
```

The clouds of a model are `Model3D::getPointCloud`, by the mesh of the file.
