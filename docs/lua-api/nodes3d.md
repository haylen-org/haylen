# 📖 `haylen.nodes3d`

The module `haylen.nodes3d` keeps retained trees of 3D nodes, for objects made of parts that move together in 3D space. Positions are in meters and rotations are quaternions, as the [3D conventions](../3d/coordinates.md) say. The [3D nodes guide](../3d/nodes.md) explains how a tree keeps its world state current, which parts of a parent a node takes and how nodes are found, moved, cloned and listened to.

```lua
local nodes3d = require('haylen.nodes3d')
```

## Functions

The module has these functions. Each one is described in the section of what it makes.

| Function | Returns | Section |
| --- | --- | --- |
| [`nodes3d.newWorldCells(world, options)`](#nodes3dnewworldcellsworld-options) | The cells of a large world, which load around its viewers | [WorldCells3D](#worldcells3d) |
| [`nodes3d.path(component)`](#nodes3dpathcomponent) | The path of a `path3d` component | [Path3D](#path3d) |
| [`nodes3d.pathFollower(component)`](#nodes3dpathfollowercomponent) | The follower of a `pathFollower3d` component | [PathFollower3D](#pathfollower3d) |
| [`nodes3d.tree(world)`](#nodes3dtreeworld) | The 3D tree of a world | [NodeTree3D](#nodetree3d) |

The descriptions, prefabs and components that trees of both dimensions share belong to [`haylen.nodes`](nodes.md).

## NodeTree3D

A `NodeTree3D` holds the 3D nodes of a [`World`](nodes.md#world), which [`nodes3d.tree`](#nodes3dtreeworld) returns. Two tree values compare equal with `==` when they refer to the same tree. A tree is a part of [`snapshots.add`](snapshots.md#snapshotsaddname-part-options), as [rolling a tree back](../3d/nodes.md#rolling-a-tree-back) explains.

### nodes3d.tree(world)

Returns the [`NodeTree3D`](#nodetree3d) of the [`World`](nodes.md#world) `world`, which the world makes empty the first time it is asked for, so every call returns the same tree. Its components run while the world is not paused, its bodies build in the 3D physics world of the same world, and its meshes show in its render world. The tree ends with its world, and a destroyed world raises the sentence of [`World`](nodes.md#world).

```lua
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')

local tree, mill, sails

scene.push({
    enter = function(self)
        tree = nodes3d.tree(scene.world(self))
        mill = tree:add({name = 'mill', position = m.vec3(0, 0, -20)})
        sails = mill:add({name = 'sails', position = m.vec3(0, 8, 1)})
    end,
    update = function(self, dt)
        sails.rotation = sails.rotation * m.fromAxisAngle(m.vec3(0, 0, 1), dt)
    end,
})
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `key` | integer | read | A number that names the tree among every tree of the process, which events carry. |
| `size` | integer | read | The number of nodes. |
| `updatedCount` | integer | read | The nodes that the last update with changes to apply computed again, which a read of world state also counts. |
| `componentCount` | integer | read | The components of every node of the tree. |
| `processMode` | string | read and write | How the components of the tree run while the game is paused: `'inherit'` and `'pausable'` rest them, `'whenPaused'` runs them only then, `'always'` always and `'disabled'` never. `'inherit'` by default. |

### tree:add(properties)

Adds a node at the root, after the roots the tree already has, and returns its [`Node3D`](#node3d). The table `properties` takes these keys, all optional:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `name` | string | `''` | The name in paths. |
| `position` | Vec3 | `(0, 0, 0)` | The local position in meters. |
| `rotation` | Quat | no rotation | The local rotation, normalized as it is set. |
| `scale` | Vec3 | `(1, 1, 1)` | The local scale. |
| `visible` | boolean | `true` | Whether the node and its descendants show. |
| `enabled` | boolean | `true` | Whether the node and its descendants are on. |
| `layers` | integer | `1` | The mask of 32 bits that cameras and lights match with their own masks. |
| `static` | boolean | `false` | Whether the node never moves, so renderers may batch it and bakers may bake it. |
| `frustumCulling` | boolean | `true` | Whether the node may be left out when it seems outside the view. |
| `renderOrder` | integer | `0` | Nodes of lower orders draw first. |
| `inheritPosition`, `inheritRotation`, `inheritScale` | boolean | `true` | Which parts of the world transform of the parent the node takes. |
| `interpolate` | boolean | `false` | Whether the frames draw the node between the fixed steps, for a node that `fixedUpdate` moves, as [smooth motion of the fixed step](../3d/nodes.md#smooth-motion-of-the-fixed-step) explains. |
| `tags` | list of strings | none | The tags of the node, which [`tree:findTagged`](#treefindtaggedtag) finds. |
| `data` | table | a new table | The table that [`node.data`](#node3d) returns. |
| `children` | list | none | Properties tables of children, added in order. |

These errors can come up:

- Any other key raises `Unknown option "<key>".`
- A `position` or a `scale` that is not finite, or a `rotation` that is not finite or has no length, raises the sentence of [Properties](#properties) with the path of the node that would join, and the node is not added.
- A tree holds at most 16,777,216 nodes, and one more raises `A node tree holds at most 16777216 nodes.`

```lua
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')

local nodesWorld = nodes.newWorld()
local tree = nodes3d.tree(nodesWorld)
local robot = tree:add({
    name = 'robot',
    position = m.vec3(0, 0, -5),
    tags = {'unit'},
    data = {health = 10},
    children = {
        {name = 'head', position = m.vec3(0, 1.6, 0)},
        {name = 'arm', position = m.vec3(0.4, 1.2, 0), children = {{name = 'hand', position = m.vec3(0, -0.6, 0)}}},
        {name = 'shadow', inheritRotation = false, renderOrder = -1},
    },
})
print(robot.data.health, tree.size)
```

### tree:find(path)

Returns the node at a path of names from the roots separated by slashes, such as `'robot/arm/hand'`, or `nil`.

### tree:findByKey(key)

Returns the node whose [`key`](#node3d) is `key`, or `nil` once that node is gone.

### tree:findTagged(tag)

Returns a list of every node with the tag, in no particular order, or an empty list.

```lua
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')

local nodesWorld = nodes.newWorld()
local tree = nodes3d.tree(nodesWorld)
tree:add({name = 'goblin', tags = {'enemy'}})
tree:add({name = 'bat', tags = {'enemy', 'flying'}})
for _, enemy in ipairs(tree:findTagged('enemy')) do
    print(enemy.name)
end
```

### tree:roots()

Returns a list of the roots, in order.

### tree:load(description, options)

Builds a node and its descendants from a [description](nodes.md#descriptions) whose `dimension` is `3`, as [`tree:load`](nodes.md#treeloaddescription-options) of `haylen.nodes` describes.

### tree:instantiate(prefab, options)

Builds the subtree of a [`Prefab`](nodes.md#prefab) of 3D nodes, as [`tree:instantiate`](nodes.md#treeinstantiateprefab-options) of `haylen.nodes` describes.

### tree:instantiateAsync(prefab, options)

Builds the subtree of a [`Prefab`](nodes.md#prefab) of 3D nodes over frames and returns a promise of its root, as [`tree:instantiateAsync`](nodes.md#treeinstantiateasyncprefab-options) of `haylen.nodes` describes.

### tree:update()

Computes the world state of every node whose local state changed, and of its descendants, on the worker threads of the job system when 4096 nodes or more changed. The engine runs it for every tree after the scenes update, and reads of world state are current without it, so a call suits a scene that moves many nodes and reads them in the same update.

### tree:clear()

Destroys every node, deepest first, and calls their listeners. The nodes that a listener adds meanwhile go too, without an event.

### tree:on(event, listener, options)

Listens to the event `'destroyed'` of every node of the tree, which calls the listener with each node right before it goes, descendants before their parents and before the listeners of the node itself, and returns a `Connection`. The optional table `options` takes `owner`, which ends the listener with its owner. Without one, the listener takes the default owner. Another event raises `The node tree has no event "<event>". Its only event is "destroyed".`.

```lua
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')

local tree

scene.push({
    enter = function(self)
        tree = nodes3d.tree(scene.world(self))
        tree:add({name = 'crate', children = {{name = 'lid'}}})
        tree:on('destroyed', function(node) print(node.path .. ' is gone.') end, {owner = self})
        tree:clear()
    end,
})
```

### tree:newNodeList(nodes)

Returns a new [`NodeList3D`](#nodelist3d) of the tree, filled with the nodes of the Lua array `nodes` in order, or empty without it. The calls `tree:writeTransforms` and `tree:readWorldTransforms` take such a list, which they read in place, so moving thousands of nodes walks no Lua table and allocates nothing.

```lua
local flock = tree:newNodeList()
flock:add(tree:add({}))
```

### tree:writeTransforms(nodes, buffer, first)

Sets the local position and rotation of every node of the [`NodeList3D`](#nodelist3d) `nodes` from the `FloatBuffer` `buffer`, seven floats for each node in order, `x`, `y`, `z` and the `x`, `y`, `z` and `w` of its rotation, from the position `first`, 1 unless the call names another. A rotation is normalized. The layout is the one of [`world:readTransforms`](physics3d.md#worldreadtransformsbodies-buffer-first-interpolated) of 3D physics.

- A list of another tree raises `This list of nodes belongs to another 3D node tree.`, a node of the list that was destroyed raises `The node was destroyed.`, and a place or a rotation that no node can hold raises the sentence of [Properties](#properties), before any node moves.
- A buffer without seven values for each node from `first` raises `The transforms of 3D nodes take seven floats for each node.`.
- A `first` outside the buffer raises an error about that argument.

### tree:readWorldTransforms(nodes, buffer, first)

Copies the world position and rotation of every node of the list into the buffer, in the layout of [`tree:writeTransforms`](#treewritetransformsnodes-buffer-first), with its errors.

```lua
local collections = require('haylen.collections')
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')

local nodesWorld = nodes.newWorld()
local tree = nodes3d.tree(nodesWorld)
local flock = tree:newNodeList()
for index = 1, 100 do
    flock:add(tree:add({position = m.vec3(index, 10, 0)}))
end
local places = collections.newFloatBuffer(#flock * 7)
tree:readWorldTransforms(flock, places)
for index = 1, #flock do
    places[index * 7 - 5] = places[index * 7 - 5] + math.sin(index) * 0.1
end
tree:writeTransforms(flock, places)
```

### tree.origin

The place in the world, a [`DVec3`](math.md#dvec3), that the zero of the tree stands for. It starts at zero. The positions of nodes, bodies and cameras are 32-bit numbers around it, so a world of many kilometers moves the origin along with the player, as the [guide](../3d/world-cells.md#worlds-of-many-kilometers) explains.

### tree:shiftOrigin(offset)

Moves the origin by `offset`, a `DVec3`, a `Vec3` or a table of three numbers. Every node keeps its place in the world, so its position in the tree becomes smaller by the offset, and the physics world of the tree and its cells move along. The event [`originShifted`](events.md#engine-events) then tells the app. An offset that is not finite raises `The offset of the origin of a 3D node tree must be a vector of three finite numbers.`.

A shift happens at once, from the update of a scene, a timer, a listener of another event or before and after a step of the physics world. Everywhere else a position is in use, so the call raises an error that says why:

- `The origin of a 3D node tree cannot move while its components run. Move it from the update of a scene, a timer or a fixed step.`
- `The origin of a 3D node tree cannot move while it tells its listeners of a move. Move it from the update of a scene, a timer or a fixed step.`
- `The origin of a 3D node tree cannot move inside a step of its physics world. Move it before or after the step.`

```lua
tree:shiftOrigin({1024, 0, -512})
print(tree.origin) -- DVec3(1024.0, 0.0, -512.0) in a tree that never moved before
```

### tree:followOrigin(node, options)

Keeps the origin near a node, such as the player, from now on. At the start of a fixed step in which the node is farther from the origin than `distance`, the origin moves to the node by whole steps. Calling it again follows another node, and `tree:followOrigin(nil)` leaves the origin where it is. It is off until the app calls it.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `distance` | number | `1024` | How far the node goes before the origin moves, in meters, at least one step. |
| `step` | number | `64` | The origin moves by whole multiples of this on each axis, in meters. |

A node that is destroyed leaves the origin where it is, until the app follows another one or a saved state brings the node back.

```lua
tree:followOrigin(player, {distance = 2000})
```

### tree:toGlobal(position)

Returns the place in the world, a `DVec3`, of a position in the space of the tree, such as the `worldPosition` of a node. A save, a map and a message to another player hold this place, since no move of the origin changes it.

### tree:toLocal(place)

Returns the position in the space of the tree, a `Vec3`, of a place in the world, a `DVec3`.

```lua
local place = tree:toGlobal(player.worldPosition)
tree:shiftOrigin({4096, 0, 0})
print(tree:toLocal(place) == player.worldPosition) -- true
```

### tree:raycast(ray, options)

Casts the [`Ray3D`](math.md#ray3d) `ray`, in the world, against what the nodes of the tree show, and returns a table of the nearest hit, or `nil`. The ray meets the pickable meshes, sprites, texts, lines, points and panels of the components of the nodes where the last frame drew them, as [`world:raycast`](graphics3d.md#worldraycastray-options) of the render world does with the same options, `layers`, `hidden`, `camera`, `viewSize`, `threshold` and `screenThreshold`, and passes what no node of the tree shows, such as an instance that the app added to the render world itself. The table holds `node`, the [`Node3D`](#node3d) whose component the ray met, and the fields `copy`, `submesh`, `triangle`, `point`, `normal`, `smoothNormal`, `uv`, `front` and `distance` of a hit of the render world.

The methods `tree:raycast`, `tree:pick` and `tree:pickRect` come from the 3D graphics, so a tree of an app that leaves out the plugin `haylen.graphics3d` has none of them.

```lua
local m = require('haylen.math')

local hit = tree:raycast(m.ray3d(m.vec3(0, 10, 0), m.vec3(0, -1, 0)))
if hit then
    print(hit.node.path, hit.distance)
end
```

### tree:pick(camera, x, y, options)

Returns the node that the person sees at `x` and `y` of the screen through the `Camera3D` `camera`, in the table of [`tree:raycast`](#treeraycastray-options), or `nil`. A point that the interface of the app covers answers `nil`, since the person sees a button there and not the world behind it, and so does a point outside the part of the destination that the camera draws.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `layers` | integer | the `layers` of the camera | The layers whose nodes the pick reaches. |
| `hidden` | boolean | `false` | Whether the pick reaches what the world hides, as in [`world:raycast`](graphics3d.md#worldraycastray-options). |
| `destination` | `Rect2D` | the visible part of the screen | The rectangle that the camera draws its view into, in the units of the point. |
| `throughUi` | boolean | `false` | Whether the pick looks through the interface. |
| `threshold` | number | `0` | The meters past the edge of a line of [`Lines3D`](graphics3d.md#lines3d) or a point of [`Points3D`](graphics3d.md#points3d) or [`PointCloud3D`](graphics3d.md#pointcloud3d) within which the pick still meets it. |
| `screenThreshold` | number | `0` | The same distance in points of the screen, which stays the same at any distance and density, for a tap or a click. |

```lua
local input = require('haylen.input')

if input.mousePressed('left') then
    local x, y = input.mousePosition()
    local hit = tree:pick(camera, x, y)
    print(hit and hit.node.path or 'Nothing')
end
```

### tree:pickRect(camera, rect, options)

Returns the list of the nodes that the `Rect2D` `rect` of the screen reaches through the camera, each node once, such as those that a person drags a rectangle around. The rectangle may have a width or a height below `0`, as one that is dragged to the left or up has, and a rectangle without area selects nothing. The options are `layers`, `hidden` and `destination` of [`tree:pick`](#treepickcamera-x-y-options), and `whole`, a boolean that is `false` by default and with which only the nodes that lie inside the rectangle as a whole are selected, with everything that they show and a ray could meet, so a ship with a label is selected once the rectangle holds both. The test is that of [`world:queryFrustum`](graphics3d.md#worldqueryfrustumfrustum-options), by the triangles that a node shows and not by its bounds.

```lua
local m = require('haylen.math')

local selected = tree:pickRect(camera, m.rect2d(200, 100, 300, 240), {whole = true})
print(#selected .. ' nodes selected.')
```

## NodeList3D

A `NodeList3D`, named `haylen.NodeList3D` in messages, is an ordered list of nodes of one tree, which [`tree:newNodeList`](#treenewnodelistnodes) makes. The engine reads it in place, so `tree:writeTransforms` and `tree:readWorldTransforms` walk no Lua table and a frame that moves thousands of nodes runs no Lua for each one. A list reads like a Lua array, and `ipairs` walks it.

| Member | Meaning |
| --- | --- |
| `list[index]` | The node at the position, or `nil` past the ends. |
| `#list` | The number of nodes. |
| `list[index] = node` | Replaces the node at the position, or adds one at `#list + 1`. |
| `list:add(node)` | Adds the node after the last one. |
| `list:remove(index)` | Takes the node at the position out, or the last one without a position, moves the later ones down and returns it. |
| `list:clear()` | Takes every node out. |

- A node of another tree raises `This 3D node belongs to another 3D node tree.`.
- A node that was destroyed raises `The 3D node was destroyed.` when it joins. A node that the list holds when it is destroyed stays in the list until the app takes it out, and the calls that read the list raise `The node was destroyed.` for it.
- A position outside `1` to `#list + 1` raises `The list holds <count> values, so a value goes at a position from 1 to <count + 1>.`, and `nil` raises `A list holds no nil. Take a value out with "remove".`.
- A position that `remove` does not hold raises `The list holds <count> values, so it has no position <index> to remove.`, and an empty list raises `The list is empty, so it has nothing to remove.`.

```lua
local flock = tree:newNodeList()
for index = 1, 10 do
    flock:add(tree:add({}))
end
flock:remove():destroy() -- Takes the last node out and destroys it.
```

## Node3D

A `Node3D` is a handle to a node of a tree, which `tree:add`, `node:add`, `tree:find` and the other functions of a tree return. It keeps its tree alive. Every member of a destroyed node raises `The node was destroyed.`, except `valid`. Two node values compare equal with `==` when they refer to the same node.

### Properties

The properties `position`, `x`, `y`, `z`, `rotation`, `scale`, `worldPosition` and `worldRotation` are native properties, so [tweens](tween.md) animate them without running Lua. The world properties are always current: a read first computes what changed.

A node holds finite numbers alone, so a value such as `0 / 0` or `math.huge` raises an error at the line that writes it, which names the node, the property and the value, such as `The property "position" of the node "car/wheel" takes finite numbers, while it was given (0, nan, 1.5).`, and the node keeps the value that it has.

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `name` | string | read and write | The name in paths. |
| `position` | Vec3 | read and write | The local position in meters. |
| `x`, `y`, `z` | number | read and write | The parts of the local position. |
| `rotation` | Quat | read and write | The local rotation. A rotation is normalized as it is set, and one without a length raises `The property "rotation" of the node "car" takes a rotation of finite numbers with a length, while it was given (0, 0, 0, 0).`. |
| `scale` | Vec3 | read and write | The local scale. |
| `transform` | Transform3D | read and write | The local position, rotation and scale together. |
| `visible` | boolean | read and write | Whether the node and its descendants show. |
| `enabled` | boolean | read and write | Whether the node and its descendants are on. A node that is off is hidden too. |
| `layers` | integer | read and write | The mask of 32 bits that cameras and lights match. |
| `static` | boolean | read and write | Whether the node never moves. |
| `frustumCulling` | boolean | read and write | Whether the node may be left out when it seems outside the view. |
| `renderOrder` | integer | read and write | Nodes of lower orders draw first. |
| `inheritPosition`, `inheritRotation`, `inheritScale` | boolean | read and write | Which parts of the world transform of the parent the node takes. A part it does not take is a part of the world. |
| `interpolate` | boolean | read and write | Whether the frames draw the node between the fixed steps, as [smooth motion of the fixed step](../3d/nodes.md#smooth-motion-of-the-fixed-step) explains. The local transform always holds what the step gave it. |
| `parent` | Node3D or nil | read | The parent, or `nil` at the root. The method [`node:reparent`](#nodereparentparent-options) moves the node under another parent. |
| `childCount` | integer | read | The number of children. |
| `path` | string | read | The names from the root, such as `'robot/arm'`. |
| `tags` | list of strings | read | The tags of the node. |
| `data` | table | read | A table for the app, the same for every handle of the node, which goes with the node. A node that C++ made with data starts it from that data, and data that is neither a JSON object nor an array raises an error that names the node. |
| `worldMatrix` | Mat4 | read | The matrix that places the node in the world exactly. |
| `worldPosition` | Vec3 | read and write | The position in the world. Setting it under a parent scaled to nothing raises `A node under a parent scaled to nothing has no local position for a world position.`. |
| `worldRotation` | Quat | read and write | The rotation in the world, the rotations of the chain combined, with the forward and the up that the node shows under every [negative scale](../3d/nodes.md#world-matrices-rotations-and-scales) of the chain. Setting it keeps the scale of the node. |
| `worldScale` | Vec3 | read | The scales of the chain combined, with at most one minus, which stands on `x`. |
| `worldVisible` | boolean | read | Whether the node and every ancestor are visible and on. |
| `worldEnabled` | boolean | read | Whether the node and every ancestor are on. |
| `key` | integer | read | A number that names the node among every node its tree has held. |
| `valid` | boolean | read | Whether the node exists. |

```lua
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')
local tween = require('haylen.tween')

local nodesWorld = nodes.newWorld()
local tree = nodes3d.tree(nodesWorld)
local lamp = tree:add({name = 'lamp', position = m.vec3(0, 3, 0), layers = 3})
local bulb = lamp:add({name = 'bulb', position = m.vec3(0, 0.2, 0)})
bulb.data.watts = 60
lamp.scale = m.vec3(2, 2, 2)
print(bulb.worldPosition, bulb.worldScale, bulb.worldVisible, bulb.path)
lamp.enabled = false
print(bulb.worldEnabled, bulb.enabled)
tween.to(lamp, 1, {rotation = m.fromAxisAngle(m.up(), math.pi)})
```

### node:add(properties)

Adds a child after the children the node already has, with the keys of [`tree:add`](#treeaddproperties), and returns it.

### node:find(path)

Returns the descendant at a path of names below the node, or `nil`.

### node:children()

Returns a list of the children, in order.

### node:reparent(parent, options)

Moves the node and its subtree under `parent`, a node of the same tree, or to the root with `nil`, after the children the parent has. Under the parent that it has, it becomes the last child without an event. The node keeps its local transform, so it takes the same place relative to its new parent, unless the optional table `options` sets `keepWorld`, which keeps the place of the node in the world instead. A move under itself or one of its descendants raises `A node cannot move under itself or under one of its descendants.`, and a move with `keepWorld` under a parent scaled to nothing raises `A node cannot keep its place in the world under a parent scaled to nothing.`, both before anything changes.

```lua
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')

local nodesWorld = nodes.newWorld()
local tree = nodes3d.tree(nodesWorld)
local truck = tree:add({name = 'truck', position = m.vec3(12, 0, 0)})
local crate = truck:add({name = 'crate', position = m.vec3(0, 1, -2)})
crate:reparent(nil, {keepWorld = true})
print(crate.position)
```

### node:clone(options)

Copies the node and its descendants with their names, local state, flags, tags and data, and returns the copy of the node. The data table of each node is copied as a new table that holds the same values. The copy goes under the parent of the node, after its children, unless the optional table `options` names another `parent`, a node of the tree or `false` for the root. Listeners are not copied. The components of the nodes are copied too, each with its properties and with whatever more its type keeps, as the [guide](../3d/nodes.md#components) explains.

```lua
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')

local nodesWorld = nodes.newWorld()
local tree = nodes3d.tree(nodesWorld)
local post = tree:add({name = 'post', children = {{name = 'lamp', position = m.vec3(0, 4, 0)}}})
for index = 1, 10 do
    local copy = post:clone({parent = false})
    copy.x = index * 6
end
print(#tree:roots())
```

### node:addTag(tag)

Adds the tag to the node. A tag the node has already changes nothing.

### node:removeTag(tag)

Removes the tag from the node. A tag the node lacks changes nothing.

### node:hasTag(tag)

Returns whether the node has the tag.

### node:toWorld(point)

Returns the `Vec3` of the world where a point of the space of the node lies, through the world matrix.

### node:toLocal(point)

Returns the point of the space of the node at a point of the world. A node scaled to nothing raises `A node scaled to nothing has no local space to convert a point into.`.

```lua
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')

local nodesWorld = nodes.newWorld()
local tree = nodes3d.tree(nodesWorld)
local gun = tree:add({position = m.vec3(2, 1, 0), rotation = m.fromAxisAngle(m.up(), 0.4)})
local muzzle = gun:toWorld(m.vec3(0, 0, -1.2))
print(muzzle, gun:toLocal(muzzle))
```

### node:lookAt(target, up)

Turns the node in the world so its forward axis, negative `z`, points at the `Vec3` `target`, with its up axis as close to `up`, `m.up()` unless the call names another, as it can. A target at the place of the node, which a point within the rounding of `vec3:approximately` counts as, raises `A node cannot look at a target at its own place in the world. Give it a target away from the node.`, and a target straight along `up` from the node raises the error of [`m.lookRotation`](math.md#mlookrotationdirection-up).

### node:resetInterpolation()

Draws a node with `interpolate` where it stands until the next fixed step begins, for a step that puts the node somewhere else instead of moving it there. It does nothing for a node without `interpolate`.

### node:destroy()

Destroys the node and its descendants, deepest first, and calls their listeners. The nodes that a listener adds under it meanwhile go with it, without an event.

### node:save()

Returns the [description](nodes.md#descriptions) of the node and its descendants, as [`node:save`](nodes.md#nodesave) of `haylen.nodes` describes.

### Components of a node

The methods `node:addComponent`, `node:component`, `node:components`, `node:removeComponent`, `node:saveComponents` and `node:loadComponents` add, find, remove, save and load the [components](nodes.md#component) of a node, as `haylen.nodes` describes.

### node:on(event, listener, options)

Listens to an event of the node and returns a `Connection`. The listener receives the node, or the child that joined or left for `childAdded` and `childRemoved`. The optional table `options` takes `owner`, which ends the listener with its owner. Without one, the listener takes the default owner. Another event raises `The node has no event "<event>". Its events are "destroyed", "parentChanged", "childAdded", "childRemoved" and "enabledChanged".`.

| Event | When |
| --- | --- |
| `destroyed` | Right before the node goes, after its descendants. |
| `parentChanged` | After the node moved under another parent. |
| `childAdded` | After a child joined the node, by `add`, a prefab, a clone or a new parent. A child that `add`, `load` or a prefab makes has its data, components and children by then. |
| `childRemoved` | After a child left the node, by a new parent or its destruction. |
| `enabledChanged` | After the node turned on or off in the hierarchy, by its own flag, an ancestor or a new parent. |

```lua
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')

local tree, cart

scene.push({
    enter = function(self)
        tree = nodes3d.tree(scene.world(self))
        cart = tree:add({name = 'cart'})
        cart:on('childAdded', function(child) print(child.name .. ' got on.') end, {owner = self})
        cart:on('enabledChanged', function(node) print(node.name .. ' on: ' .. tostring(node.worldEnabled)) end, {owner = self})
        cart:add({name = 'rider'})
        cart.enabled = false
    end,
})
```

## Path3D

A `Path3D` is the curve of a node with a component `path3d`, as the [guide of paths](../3d/paths.md#a-path) explains. Every member but `component` raises a sentence once the node or its component is gone.

### nodes3d.path(component)

Returns the `Path3D` of a [`Component`](nodes.md#component) of the type `path3d`. A component of another type raises `A path needs a component of the type "path3d".`.

```lua
local nodes3d = require('haylen.nodes3d')

local road = tree:add({name = 'Road'})
local path = nodes3d.path(road:addComponent('path3d', {points = {{0, 0, 0}, {20, 1, -5}, {40, 0, 0}}}))
print(path.length)
```

### Properties of the path

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `component` | [`Component`](nodes.md#component) | read | The component `path3d`. |
| `spline` | [`Spline3D`](math.md#spline3d) or `nil` | read and write | A copy of the curve in the space of the node, or `nil` for a path without points. Setting it writes the points and the options of the curve into the component, which keeps its `tilts` and its `orientation`. |
| `length` | number | read | The length of the curve in meters in the space of the node, and `0` without points. |

### Properties of the path component

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `points` | list of `Vec3` | `{}` | The points of the curve in the space of the node, as [`m.spline3d`](math.md#mspline3dpoints-options) takes them for the `kind`. No point makes no path. |
| `kind`, `closed`, `alpha`, `tension`, `weights`, `knots`, `degree` | as in [`m.spline3d`](math.md#mspline3dpoints-options) | as in `m.spline3d` | The options of the curve, with the same errors. |
| `tilts` | list of numbers | `{}` | How far the path leans about its way ahead at each of its joints in radians, where a positive angle leans to the right. The joints are the points that the segments of the curve meet at, and the ones without an angle do not lean. |
| `orientation` | string | `'upright'` | What up means along the curve: `'upright'` keeps the up of the node as far as the slope allows, and `'carried'` takes the up of the start along with as little turn as possible, such as through a loop. |

More angles than joints raise `The curve of a path has <count> joints, and its "tilts" hold <count> angles. Give at most one for each joint.`, and an angle that is not finite raises `The "tilts" of a path take finite numbers.`. Points on one spot give the curve no direction there and raise `The spline stands still at this parameter, so it has no direction.`. A refused value leaves the path as it was.

### path:place(distance)

Returns the table `{position, rotation}` of what stands `distance` meters from the start, in the world: the `-z` of the rotation looks ahead along the path and its `y` is the up of the path with its tilts. A closed path goes around, and an open one ends at its ends. On a node scaled to nothing, such as one that grows from `0`, the rotation is the one without the scale. A path without points raises `The path of "<path>" has no points. Give it "points" first.`, and a distance that is not finite raises `The distance along a path must be a finite number.`.

```lua
local place = path:place(12)
sign.position, sign.rotation = place.position, place.rotation
```

### path:closestDistance(point)

Returns how many meters from the start the point of the path nearest to the `point` of the world lies. A path without points raises the sentence of [`path:place`](#pathplacedistance), a point that is not finite raises `The point near a path must hold finite numbers.`, and a node scaled to nothing raises the sentence of [`node:toLocal`](#nodetolocalpoint).

## PathFollower3D

A `PathFollower3D` is the trip of a node with a component `pathFollower3d` along a path, as the [guide of paths](../3d/paths.md#moving-along-a-path) explains. Every member but `component` raises a sentence once the node or its component is gone.

### nodes3d.pathFollower(component)

Returns the `PathFollower3D` of a [`Component`](nodes.md#component) of the type `pathFollower3d`. A component of another type raises `A path follower needs a component of the type "pathFollower3d".`.

```lua
local nodes3d = require('haylen.nodes3d')

local cart = tree:add({name = 'Cart'})
local follower = nodes3d.pathFollower(cart:addComponent('pathFollower3d', {path = 'Road', speed = 4, loop = 'pingPong'}))
```

### Properties of the follower

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `component` | [`Component`](nodes.md#component) | read | The component `pathFollower3d`, whose properties change the trip. |
| `path` | [`Path3D`](#path3d) or `nil` | read | The path that the node travels, or `nil` while it finds none. |

### Properties of the follower component

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `path` | string | `''` | The path of the node that holds the `path3d`, looked for as [`node:find`](#nodefindpath) does, from the nearest node above and then from the roots. An empty text takes the nearest `path3d` above the node. |
| `distance` | number | `0` | Where the node stands, in meters from the start. |
| `speed` | number | `0` | The meters per second, backward below 0. |
| `loop` | string | `'loop'` | What the end does: `'loop'` starts over, `'once'` stays there and `'pingPong'` turns back. |
| `returning` | boolean | `false` | Whether a `'pingPong'` trip is on its way back. |
| `turning` | string | `'full'` | How the node turns with the path: `'full'` as the path does with its tilts, `'direction'` along it with level sides, `'yaw'` around the up of the space of the path alone and `'none'` not at all. |
| `facesTravel` | boolean | `false` | Whether the node looks where it goes when it goes backward. |
| `offsetPosition` | `Vec3` | `{0, 0, 0}` | How far the node keeps from the curve in meters: `x` to the right, `y` up and `z` back. |
| `fixedStep` | boolean | `false` | Whether it moves with the fixed steps, as what carries a kinematic body does. |

A `distance` or a `speed` that is not finite raises `The properties "distance" and "speed" of a path follower take finite numbers.`, and such an offset raises `The path follower property "offsetPosition" takes finite numbers.`. A follower without a path stays where it is and logs `The path follower of "<path>" finds no "path3d" with points above it, so it stays where it is.` once, or names the node that it looks for.

### follower:on(event, listener, options)

Calls the listener with the table `{distance, passes}` and returns a [`Connection`](events.md#connection), which ends with the `owner` of the options. Another event raises `A path follower has no event "<event>". Listen to "complete" or "loop".`.

| Event | When |
| --- | --- |
| `'complete'` | A trip with `loop = 'once'` reached the end that it goes to. The field `distance` tells where, and `passes` is `0`. |
| `'loop'` | A trip started over or came back to its start. The field `passes` counts how often in this step. |

```lua
follower:on('loop', function(event) laps = laps + event.passes end, {owner = self})
```

## Follow and marker components

These components of a [`Node3D`](#node3d) have no handle of their own, so [`node:addComponent`](nodes.md#nodeaddcomponenttype-options) and the [`Component`](nodes.md#component) do everything.

### Properties of the follow component

The component `follow3d` places its node where another node of the tree stands, at the end of the phase `lateUpdate`, as the [guide](../3d/paths.md#following-another-node) explains.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `target` | string | `''` | The path of the node to follow, looked for from the nearest node above and then from the roots. An empty text follows nothing. |
| `followPosition` | boolean | `true` | Whether it takes the position. |
| `followRotation` | boolean | `true` | Whether it takes the rotation. |
| `followScale` | boolean | `false` | Whether it takes the scale. |
| `offsetPosition` | `Vec3` | `{0, 0, 0}` | The offset in the space of the target, in meters. |
| `offsetRotation` | `Quat` | no turn | The turn from the target. |

An offset that is not finite raises `The follower property "offsetPosition" takes finite numbers.`, and a rotation without a length raises `The follower property "offsetRotation" takes a rotation with a length.`. A component whose target is not there leaves its node where it is and logs `The "follow3d" of "<path>" finds no node at "<target>", so it stays where it is.` once.

### Properties of the marker component

The component `marker3d` marks the place of its node for people who build the app, and the debug drawing `markers3d` shows it, as the [guide](../3d/paths.md#marking-places) explains.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `size` | number | `0.25` | The length of the axes that the drawing shows, in meters. |
| `color` | [`Color`](math.md#color) | an amber | The color of the ball and the name. |
| `label` | boolean | `true` | Whether the drawing shows the name of the node. |

A `size` of 0 or less raises `The size of a marker must be a finite number above 0.`.

## WorldCells3D

The type `WorldCells3D` holds the cells of a world that is too large to load at once, such as the districts of a city. Each cell is a prefab in its place, which loads as a viewer comes near and leaves as every viewer goes away. The [world cells guide](../3d/world-cells.md) explains the states, the far views and how to keep what changed.

### nodes3d.newWorldCells(world, options)

Returns the `WorldCells3D` of the 3D tree of the [`World`](nodes.md#world) `world`, without a cell yet. The optional table `options` takes these keys:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `loadDistance` | number | `256` | The distance in meters from a viewer to the bounds of a cell at which its nodes load. |
| `farDistance` | number | `math.huge` | The distance in meters at which the far view of a cell loads. |
| `unloadMargin` | number | `64` | How many meters farther than the distance it loaded at a cell leaves. |
| `maxLoads` | integer | `2` | How many prefabs build at once, from `1` up. |
| `retryDelay` | number | `5` | The seconds after which a cell that failed tries again while a viewer is near. |
| `fadeDuration` | number | `0.25` | The seconds that the nodes stay once the far view shows again, at least the longest `lodFadeDuration` of the cameras. |
| `parent` | Node3D | The root of the tree | The node that holds the cells. |
| `owner` | table or userdata | The [default owner](events.md#owners) | Destroys the cells when it ends. Without one they last until [`cells:destroy`](#cellsdestroy) or the end of their world, whether or not Lua still holds them. |

```lua
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')

scene.push({
    load = function(self)
        self.cells = nodes3d.newWorldCells(scene.world(self), {loadDistance = 200, owner = self})
        self.cells:add({
            name = 'harbor',
            prefab = 'city/harbor.prefab',
            farPrefab = 'city/harbor-far.prefab',
            bounds = m.box3d(m.vec3(-100, 0, -100), m.vec3(100, 60, 100)),
        })
        self.cells:loadAsync(m.vec3(0, 2, 0), {owner = self}):await()
    end,
    update = function(self, dt)
        self.cells:update(m.vec3(0, 2, 0), dt)
    end,
})
```

### Properties of the cells

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `loadDistance`, `farDistance`, `unloadMargin`, `maxLoads`, `retryDelay`, `fadeDuration` | number | read and write | The options, which the next update takes. |
| `root` | Node3D | read | The node that holds the cells, which the app may move and turn but not scale, or `nil` once the cells were destroyed. It stays near the origin of the tree as the origin moves, and the cells under it take the difference. |
| `cellCount` | integer | read | The number of cells, in every state. |
| `progress` | number | read | The share from `0` to `1` of what is in reach of the viewers of the last update that stands or failed. |
| `destroyed` | boolean | read | Whether the cells ended. |

### cells:add(cell)

Adds a cell, which the next update may load. The table `cell` takes these keys, of which `name`, `prefab` and `bounds` are required:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `name` | string | | The name of the cell, which no other cell has. |
| `prefab` | string or [`Prefab`](nodes.md#prefab) | | The nodes of the cell: the path of a `.prefab` file, which the cell reads as it loads, or a prefab. |
| `bounds` | Box3D | | The box around everything that the cell holds, in the space of the cell. |
| `farPrefab` | string or [`Prefab`](nodes.md#prefab) | none | A light prefab that shows while the nodes do not. It needs the plugin of 3D graphics, and an app without that plugin shows none. |
| `position` | DVec3 | `(0, 0, 0)` | The place of the cell in the world, or in the space of the `parent` of the cells. |
| `rotation` | Quat | no rotation | The rotation of the cell, normalized as it is set. |
| `overrides` | table | none | What the nodes change of the prefab, as [`tree:instantiate`](nodes.md#treeinstantiateprefab-options) takes it. |
| `group` | string | none | A [preload group](assets.md#preload-groups) that loads before the nodes. |
| `loadDistance` | number | The one of the options | The distance at which the nodes of this cell load. |
| `farScreenSize` | number | `0` | The share of the view, from `0` to below `1`, under which the far view shows although the nodes stand. |

A group belongs to the cells that name it, so the last cell that needs it unloads it, even when the app preloaded that group itself.

A cell that breaks a rule of this table raises a sentence that names it, as [Errors](#errors) lists. A file that is missing or damaged fails the cell when it loads.

### cells:update(viewers, dt)

Loads the cells that came into reach, nearest first, lets the cells go that left the reach of every viewer, and moves the fades and the retries on by `dt` seconds. The value `viewers` is one Vec3 in the world or a list of them, such as one for each player. Call it once in every update. A viewer that is not finite raises `The viewers of the cells of a world must be finite points.`. While the `parent` of the cells or a node above it is scaled to nothing, the cells stay as they are.

An empty list of viewers makes every cell leave at once: the loads that run are given up, and the cells that stand start to unload. So a game whose player is gone for a moment, such as between a defeat and the next start, must not pass an empty list, or the whole world around the player loads again. It passes the last place of the player until the player is back.

### cells:loadAsync(viewers, options)

Updates the cells for the viewers, as `cells:update(viewers, 0)` does, and returns a promise that resolves once everything in reach stands or failed. The result is a list of strings, one for each part that failed, the name of the cell with the reason, such as `harbor: ` in front of the sentence of a file that is missing, and it is empty when everything stands. The loads go on without another update. The optional table `options` takes `owner` and `cancel`, which give the wait up while the cells go on loading. The promise rejects with the code `cancelled` when they do, and with the message `The cells ended before everything in reach stood.` when the cells end first.

### cells:remove(name)

Takes a cell away with its nodes at once, without an event, and returns whether there was one.

### cells:contains(name)

Returns whether a cell has the name.

### cells:names()

Returns the names of every cell as a list, in the order they were added until a cell is removed, whose place the last one takes.

### cells:state(name)

Returns the state of a cell, one of the [states](#events-of-the-cells).

### cells:node(name)

Returns the root of the nodes of a cell while they stand, in the states `loaded` and `unloading`, and `nil` otherwise.

### cells:count(state)

Returns how many cells are in a state.

### cells:overrides(name)

Returns a copy of the overrides that the next nodes of the cell take, an empty table when there are none.

### cells:setOverrides(name, overrides)

Replaces the overrides of the cell. The nodes that stand keep what they are.

### cells:saveOverrides(name)

Compares the nodes of the cell that stand with their prefab file and keeps the difference as the overrides of the cell, so its next nodes come back as these are. It raises an error for a cell whose nodes do not stand and for a cell with a prefab made in code, which has no file to compare with.

### cells:on(state, listener, options)

Listens to the cells that enter a state and returns a `Connection`. The optional table `options` takes `owner`, which ends the listener with its owner. Without one, the listener takes the default owner.

A listener runs once the call that changed the cell finished its own work, so it may add cells, remove cells or destroy all of them, also while an update runs. A cell that a listener removes tells nothing more.

### cells:destroy()

Destroys the cells with their nodes and unloads their groups. The cells also end with their owner, with the scene and with the world. Ended cells hold no cell, and updating them or adding a cell raises an error.

### Events of the cells

The events carry the names of the states. The listener receives one table with the `name` of the cell, its `state` and, for `failed`, the reason in `error`.

| Event | When |
| --- | --- |
| `loading` | The cell started to load its content and its nodes. |
| `loaded` | The nodes stand and are on, after a load or because a viewer came back while they were leaving. |
| `unloading` | The cell starts to leave. Its nodes still stand, so this is the place to save what changed in them. |
| `unloaded` | The nodes are gone, or a load was given up. |
| `failed` | The cell did not load. It tries again after `retryDelay` while a viewer is near. |

The end of the cells emits nothing, whichever way it comes: a call of `cells:destroy()`, the end of the owner or the unload of the scene. An app that saves what changed in its cells calls `cells:update({}, 0)` first, which emits `unloading` for every loaded cell while its nodes still stand. The `unload` hook of a scene runs before the cells end, so it is the place for that call:

```lua
function city:unload()
    self.cells:update({}, 0)
end
```

## Errors

| Message | Cause |
| --- | --- |
| `Unknown option "<key>".` | Raised by `tree:add`, as its section explains. |
| `The property "<property>" of the node "<path>" takes finite numbers, while it was given <values>.` | Raised by [Properties](#properties), `tree:add`, `tree:writeTransforms` and `tree:shiftOrigin` for a value that is not finite. |
| `The property "<property>" of the node "<path>" takes a rotation of finite numbers with a length, while it was given <values>.` | Raised by [Properties](#properties), `tree:add` and `tree:writeTransforms`, as their sections explain. |
| `A node tree holds at most 16777216 nodes.` | Raised by `tree:add`, as its section explains. |
| `The node tree has no event "<event>". Its only event is "destroyed".` | Raised by `tree:on`, as its section explains. |
| `The node was destroyed.` | Raised by `tree:writeTransforms`, as its section explains. |
| `This list of nodes belongs to another 3D node tree.` | Raised by `tree:writeTransforms` and `tree:readWorldTransforms`, as their section explains. |
| `This 3D node belongs to another 3D node tree.` | Raised when a node joins a `NodeList3D`, as its section explains. |
| `The 3D node was destroyed.` | Raised when a destroyed node joins a `NodeList3D`, as its section explains. |
| `The offset of the origin of a 3D node tree must be a vector of three finite numbers.` | Raised by `tree:shiftOrigin`. |
| `The origin of a 3D node tree cannot move while its components run. Move it from the update of a scene, a timer or a fixed step.` | Raised by `tree:shiftOrigin` from the code of a component. |
| `The origin of a 3D node tree cannot move while it tells its listeners of a move. Move it from the update of a scene, a timer or a fixed step.` | Raised by `tree:shiftOrigin` from a listener of `originShifted`. |
| `The origin of a 3D node tree cannot move inside a step of its physics world. Move it before or after the step.` | Raised by `tree:shiftOrigin` from a step hook. |
| `The step by which the origin of a 3D node tree moves must be a finite number above zero.` | Raised by `tree:followOrigin` for its `step`. |
| `The distance at which the origin of a 3D node tree follows a node must be a finite number of at least one step.` | Raised by `tree:followOrigin` for its `distance`. |
| `The transforms of 3D nodes take seven floats for each node.` | Raised by `tree:writeTransforms`, as its section explains. |
| `A node under a parent scaled to nothing has no local position for a world position.` | Raised by [Properties](#properties), as its section explains. |
| `A node cannot move under itself or under one of its descendants.` | Raised by `node:reparent`, as its section explains. |
| `A node cannot keep its place in the world under a parent scaled to nothing.` | Raised by `node:reparent`, as its section explains. |
| `A node scaled to nothing has no local space to convert a point into.` | Raised by `node:toLocal` and `path:closestDistance`, as their sections explain. |
| `A node cannot look at a target at its own place in the world. Give it a target away from the node.` | Raised by `node:lookAt`, as its section explains. |
| `The node has no event "<event>". Its events are "destroyed", "parentChanged", "childAdded", "childRemoved" and "enabledChanged".` | Raised by `node:on`, as its section explains. |
| `A path needs a component of the type "path3d".` | Raised by `nodes3d.path` for a component of another type. |
| `The curve of a path has <count> joints, and its "tilts" hold <count> angles. Give at most one for each joint.` | Raised by the [path component](#properties-of-the-path-component) for too many `tilts`. |
| `The spline stands still at this parameter, so it has no direction.` | Raised by the [path component](#properties-of-the-path-component) for a curve whose points share one spot. |
| `The "tilts" of a path take finite numbers.` | Raised by the [path component](#properties-of-the-path-component) for an angle that is not finite. |
| `The path of "<path>" has no points. Give it "points" first.` | Raised by `path:place` and `path:closestDistance` for a path without points. |
| `The distance along a path must be a finite number.` | Raised by `path:place`. |
| `The point near a path must hold finite numbers.` | Raised by `path:closestDistance`. |
| `A path follower needs a component of the type "pathFollower3d".` | Raised by `nodes3d.pathFollower` for a component of another type. |
| `The properties "distance" and "speed" of a path follower take finite numbers.` | Raised by the [follower component](#properties-of-the-follower-component). |
| `The path follower property "offsetPosition" takes finite numbers.` | Raised by the [follower component](#properties-of-the-follower-component). |
| `A path follower has no event "<event>". Listen to "complete" or "loop".` | Raised by `follower:on`, as its section explains. |
| `The follower property "offsetPosition" takes finite numbers.` | Raised by the [follow component](#properties-of-the-follow-component). |
| `The follower property "offsetRotation" takes a rotation with a length.` | Raised by the [follow component](#properties-of-the-follow-component). |
| `The size of a marker must be a finite number above 0.` | Raised by the [marker component](#properties-of-the-marker-component). |
| `The parent of the cells of a world must be a node of the tree that holds them.` | Raised by `nodes3d.newWorldCells` for a node of another tree. |
| `The distances of the cells of a world must be numbers of meters from 0 up, of which only the far distance may be infinite.` | Raised by `nodes3d.newWorldCells` and its properties for a distance out of range. |
| `The cells of a world need room for at least one load at a time.` | Raised by `nodes3d.newWorldCells` and its properties for a `maxLoads` of `0`. |
| `The times of the cells of a world must be finite numbers of seconds from 0 up.` | Raised by `nodes3d.newWorldCells` and its properties for a `retryDelay` or `fadeDuration` out of range. |
| `A cell of a world needs a name.` | Raised by `cells:add` for a cell without a name. |
| `A cell of a world needs its "bounds", the box around everything that it holds.` | Raised by `cells:add` for a cell without bounds. |
| `The cell "<name>" needs a prefab.` | Raised by `cells:add` for a cell without a prefab. |
| `The cell "<name>" takes prefabs of 3D alone.` | Raised by `cells:add` for a prefab of 2D. |
| `The cell "<name>" needs a finite position and finite bounds whose largest corner does not lie below the smallest one.` | Raised by `cells:add` for an empty box or numbers that are not finite. |
| `The cell "<name>" needs a load distance in meters from 0 up.` | Raised by `cells:add` for a `loadDistance` out of range. |
| `The cell "<name>" needs a far screen size from 0 to below 1.` | Raised by `cells:add` for a `farScreenSize` out of range. |
| `The world already has a cell named "<name>".` | Raised by `cells:add` for a name that another cell has. |
| `A world holds up to 65536 cells.` | Raised by `cells:add` for one cell more. |
| `The world has no cell named "<name>".` | Raised by the methods that take the name of a cell. |
| `The nodes of the cell "<name>" do not stand, so none of their changes can be kept.` | Raised by `cells:saveOverrides`, as its section explains. |
| `The cell "<name>" has a prefab made in code, which has no file to compare its nodes with. Keep its changes with overrides of your own.` | Raised by `cells:saveOverrides`, as its section explains. |
| `The viewers of the cells of a world must be finite points.` | Raised by `cells:update` and `cells:loadAsync`. |
| `The cells of a world move on by a finite number of seconds from 0 up.` | Raised by `cells:update` for a `dt` out of range. |
| `The cells of the world are gone, so they take no cell anymore.` | Raised by `cells:add` once the cells ended. |
| `The cells of the world are gone, so nothing updates them anymore.` | Raised by `cells:update` and `cells:loadAsync` once the cells ended. |
