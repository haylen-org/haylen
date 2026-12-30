# 🛤️ Paths and followers

This guide explains the components that put 3D nodes in relation to other things: a path that nodes travel, such as the track of a train, a node that keeps the place of another node or of a bone, the marks that name places in a level, and the notices of a node that comes on the screen and leaves it.

## Which one to use

| Need | Use |
| --- | --- |
| A train, a guard on patrol, a platform that goes to and fro | A [`path3d`](#a-path) with a [`pathFollower3d`](#moving-along-a-path) |
| Many things along one curve, such as lamps along a road | The places of the [path](#a-path), read once |
| A camera behind a car, a lamp at the end of a crane, a shadow without the turn of its owner | A [`follow3d`](#following-another-node) |
| A sword in a hand, a light on a helmet | A [`boneAttachment3d`](animation.md#nodes-that-follow-a-bone) |
| The place where the player starts or an item appears | A [`marker3d`](#marking-places) |
| Logic that rests while nobody sees it | A [`visibility3d`](#knowing-what-the-screen-shows) |
| Walking around obstacles to a target | An [agent](navigation.md#agents-and-obstacles-on-nodes) |
| The arms that hold the view of a player | A [camera control](cameras.md) |

## A path

The component `path3d` gives a node a curve through `points`, which lie in meters in the space of the node, so the path moves, turns and scales with it. The points are the points of a [`Spline3D`](../lua-api/math.md#mspline3dpoints-options), and so are its options: `kind` is `'catmullRom'` by default, a smooth curve through every point, and `closed` brings the end back to the start.

```lua
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')

local tree = nodes3d.tree(scene.world(self))
local track = tree:add({name = 'Track', position = m.vec3(0, 1, 0)})
local path = nodes3d.path(track:addComponent('path3d', {
    points = {{0, 0, 0}, {10, 2, -5}, {20, 0, -5}, {30, 0, 5}},
    closed = true,
}))

for distance = 0, path.length, 5 do
    local place = path:place(distance)
    tree:add({name = 'Lamp', position = place.position, rotation = place.rotation})
end
```

The handle that `nodes3d.path` returns measures the path in meters of its node. `path:place(distance)` tells where something stands there and how it turns, both in the world: `-z` looks ahead along the path and `y` points up from it. `path:closestDistance(point)` answers the other question, how far along the path the point nearest to `point` lies. A curve that code made, such as an oval of [`m.ellipse3d`](../lua-api/math.md#mellipse3dcenter-xaxis-yaxis-options), reaches the path through `path.spline`.

### Which way is up

The property `orientation` decides what up means along the curve:

- `'upright'`, the default, keeps the up of the node as far as the slope allows, such as a road, a river or a flight.
- `'carried'` takes the up of the start along the curve with as little turn as possible, so it goes over the top of a loop upside down, such as a roller coaster.

The list `tilts` leans the path about its way ahead at its points, in radians, where a positive angle leans to the right. The angles between two points ease from one to the other, and the points after the last angle of the list do not lean:

```lua
local rails = tree:add({name = 'Rails'})
rails:addComponent('path3d', {points = {{0, 0, 0}, {10, 2, -5}, {20, 0, -5}, {30, 0, 5}}, tilts = {0, math.rad(20), math.rad(35), 0}})
```

## Moving along a path

The component `pathFollower3d` moves its node along a path at `speed` meters per second. A follower below the node of its path finds it without a name. Every other one names the node of the path in `path`, as `node:find` takes it, looked for from the nearest node above and then from the roots of the tree.

```lua
local train = tree:add({name = 'Train'})
local follower = nodes3d.pathFollower(train:addComponent('pathFollower3d', {path = 'Track', speed = 8, loop = 'once'}))
follower:on('complete', function(event) print('Arrived after ' .. event.distance .. ' meters.') end, {owner = self})
```

The property `loop` decides what the end of the path does, with the words of the clips:

| Value | At the end |
| --- | --- |
| `'loop'` | The node starts over, or goes on around a closed path. This is the default, and it tells `loop`. |
| `'once'` | The node stays at the end, or at the start with a speed below 0, and tells `complete`. |
| `'pingPong'` | The node turns back, as a platform that goes to and fro does, and tells `loop` when it is back where it started. |

The property `turning` decides how much of the path the rotation of the node takes:

| Value | The node |
| --- | --- |
| `'full'` | Turns as the path does, with its slopes and tilts, such as a train. This is the default. |
| `'direction'` | Looks along the path and keeps its sides level, such as a plane without a bank. |
| `'yaw'` | Turns around the up of the space of the path alone, such as a character that walks up a slope. |
| `'none'` | Keeps the rotation that the app gives it, such as a balloon. |

With `facesTravel` the node looks where it goes, so it turns around on the way back. The vector `offsetPosition` keeps it beside the curve, `x` to the right, `y` up and `z` back, such as two lanes of one road.

Everything about the trip lives in the properties. An app without a speed sets `distance` itself, such as a lift that follows a lever, and a save, a clone or a [snapshot](../lua-api/snapshots.md) goes on from the same place in the same direction. The followers move in the phase `update`, before the scene updates. A follower that carries a kinematic body takes `fixedStep = true`, so it moves with the steps of the physics, and what stands on the platform rides along. A follower with `fixedStep` and without a body moves in steps too, so set `interpolate` on its node to draw it evenly on a faster display, as [smooth motion of the fixed step](nodes.md#smooth-motion-of-the-fixed-step) explains.

## Following another node

The component `follow3d` places its node where another node stands, wherever both are in the tree. The property `target` names that node as `path` does, and `offsetPosition` and `offsetRotation` move and turn the follower in the space of the target.

```lua
local lamp = tree:add({name = 'Lamp'})
lamp:addComponent('follow3d', {target = 'Crane/Tip', offsetPosition = m.vec3(0, -0.5, 0), followRotation = false})
```

The booleans `followPosition`, `followRotation` and `followScale` choose the parts it takes. The position and the rotation are on and the scale is off by default, and the node keeps its own value of a part that is off. A child of the target would take every part and go with it when it is destroyed, while a follower stays where it was once its target is gone.

The followers move at the end of the phase `lateUpdate`, after the bodies, the bones and the vehicles moved their nodes, so a follower never trails a frame behind. Followers that follow each other settle in the same frame in any order. To follow a bone, use the [`boneAttachment3d`](animation.md#nodes-that-follow-a-bone), which has the same parts and offsets.

## Marking places

The component `marker3d` marks a place that nobody sees in the app, such as the point where the player starts. Code finds the node by its name or its tags, and the debug drawing `markers3d` shows the axes of the node, a small ball in the `color` of the marker and the name of the node. The property `size` is the length of the axes in meters, and `label = false` hides the name.

```lua
local start = tree:add({name = 'Start', tags = {'spawn'}, position = m.vec3(4, 0, 2)})
start:addComponent('marker3d', {color = m.color(0.2, 0.9, 0.4)})

local place = tree:findTagged('spawn')[1]
```

The drawing `paths3d` shows the curve of every path with its up, its name and an arrow at its start. Turn both on with `debug.setDrawing` of [`haylen.debug`](../lua-api/debug.md#debugsetdrawingname-enabled).

## Knowing what the screen shows

The component `visibility3d` tells when a box around its node comes on the screen and leaves it. The box is `size` meters large around `center`, in the space of the node, and nothing draws it, so make it as large as what should not pop in.

```lua
local graphics3d = require('haylen.graphics3d')

local visibility = graphics3d.visibility(guard:addComponent('visibility3d', {center = m.vec3(0, 1, 0), size = m.vec3(1, 2, 1)}))
visibility:on('enter', function() self:wake() end, {owner = self})
visibility:on('exit', function() self:rest() end, {owner = self})
```

- The box counts for every view that draws the world to the screen, through its real camera, such as both halves of a split screen. The option `renderTargets` counts the views into render targets too, such as a mirror or the screen of a security camera.
- A node that is off or hidden, or that shares no layer with a camera, is on no screen.
- The test is one of the box alone. A wall in front of the node does not hide it, and a box close to the edge of the view may count a little early, so nothing appears late.
- The listeners run at the start of the frame after the one that drew, so they may change nodes. The property `onScreen` tells the state at any time.
- A paused world and a scene under another one keep what they last saw.

A script that hears the events in its component type names them under the type: `events = {visibility3d = {enter = ...}, pathFollower3d = {complete = ...}}`, as [component types of Lua](nodes.md#component-types-of-lua) explains.

## From C++

The handles `nodes3d::Path3D`, `nodes3d::PathFollower3D` and `graphics3d::Visibility3D` do the same from a `nodes::Component`:

<!-- example
#include "haylen/3d/nodes/Node3D.hpp"
struct Railway {
    haylen::core::Connection connection;
    void example(haylen::core::Engine& engine, haylen::nodes3d::Node3D train);
    void arrive(float distance);
    haylen::core::Lifetime getLifetime();
};
void Railway::example(haylen::core::Engine& engine, haylen::nodes3d::Node3D train)
-->
```cpp
#include "haylen/3d/nodes/PathFollower3D.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/NodesPlugin.hpp"

const haylen::nodes::ComponentTypes& types = engine.getService<haylen::nodes::NodesPlugin>().getComponentTypes();
const haylen::nodes3d::PathFollower3D follower(train.addComponent(types.find("pathFollower3d"), {{"path", "Track"}, {"speed", 8.0F}, {"loop", "once"}}));
connection = follower.onComplete([this](const haylen::nodes3d::PathFollower3D::Passage& passage) { arrive(passage.distance); }, {.owner = getLifetime()});
```

The functions, properties and errors are in the references of [`haylen.nodes3d`](../lua-api/nodes3d.md#path3d) and [`haylen.graphics3d`](../lua-api/graphics3d.md#visibility3d).
