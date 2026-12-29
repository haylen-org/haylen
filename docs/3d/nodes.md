# 🌲 3D nodes

This guide explains 3D node trees, the retained 3D objects of the module `haylen.nodes3d`. It is for developers who build objects made of parts in 3D, such as a car with its wheels, a robot with its arms or a ship with its turrets. It covers what a tree is, how a node places itself relative to its parent, how a tree keeps its world state current at a low cost, and how to find, move, clone and listen to nodes. The [`haylen.nodes3d` reference](../lua-api/nodes3d.md) lists every function, option and error.

## What a 3D node tree is

A node tree holds nodes. A node is one part of an object. It has a parent, or none when it sits at the root of the tree, and it can have children. A child moves with its parent: when a car turns, its wheels turn with it, and each wheel can still spin on its own.

Each node has a local transform: a `position` in meters, a `rotation` as a quaternion and a `scale`. The local transform is relative to the parent. Combined with the transforms of every ancestor, it gives the world transform, the place of the node in the world. The axes and units follow the [3D conventions](coordinates.md): `y` points up, a node looks along negative `z`, and one unit is one meter.

```lua
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')

local nodesWorld = nodes.newWorld()
local tree = nodes3d.tree(nodesWorld)
local car = tree:add({name = 'car', position = m.vec3(0, 0, -10)})
local wheel = car:add({name = 'wheel', position = m.vec3(0.8, 0.3, -1.2)})
car.rotation = m.fromAxisAngle(m.up(), 0.5)
print(wheel.worldPosition)
```

A tree places nodes and nothing else. It draws nothing by itself and holds no physics. What a node shows or simulates comes from the parts that belong to it, such as meshes, lights, cameras and bodies, which read the world state of the tree.

## World state that is always current

A node reads its world state through `worldMatrix`, `worldPosition`, `worldRotation`, `worldScale`, `worldVisible` and `worldEnabled`. These values are always current. When you change a node and then read a world value, the tree first computes the world state of that node through the changed nodes above it, so the read sees the change at once, and a loop that adds nodes and reads each one costs only those nodes.

A node takes finite numbers alone. A division by zero or an endless number raises an error where it is written, with the path of the node and the name of the property, whether a script, a tween, an animation or a physics body writes it, so the mistake never travels to a later part of the frame. A scale of zero is a value like any other: the node and what hangs from it show nothing until it grows again.

The tree only computes the subtrees that changed. It marks each node whose local state changes, and before the next read it walks only the subtrees under the highest marked nodes. A tree of a hundred thousand nodes where one wheel turned computes that wheel and its children, and nothing else. A tree where nothing changed costs almost nothing to read.

Every frame, after the scenes updated, the engine updates the 3D tree of each [world](../lua-api/nodes.md#world), such as the world that every scene owns and that [`nodes3d.tree(world)`](../lua-api/nodes3d.md#nodes3dtreeworld) returns. The update does the same work as a read, but it splits large changes over the worker threads of the job system. A change of 4096 nodes or more runs in parallel, even inside one deep subtree, because the tree splits a subtree below its root. Call `tree:update()` to run that work earlier, such as in the middle of the update of a scene that moved many nodes and then reads them. The property `tree.updatedCount` tells how many nodes the last update computed.

```lua
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')

local tree, fans

scene.push({
    enter = function(self)
        tree = nodes3d.tree(scene.world(self))
        fans = {}
        for index = 1, 500 do
            fans[index] = tree:add({position = m.vec3(index * 2, 0, 0), children = {{name = 'blade'}}})
        end
    end,
    update = function(self, dt)
        for _, fan in ipairs(fans) do
            fan.rotation = fan.rotation * m.fromAxisAngle(m.up(), dt)
        end
    end,
})
```

## World matrices, rotations and scales

The world matrix places a node exactly. A parent that is scaled more along one axis than another and a child that turns give the child a shear, a slant that turns a cube into a slanted box. The world matrix keeps that shear, so a point that `node:toWorld(point)` converts lands where the matrix puts it, and `node:toLocal(point)` converts it back.

The world rotation and the world scale combine the rotations and the scales of the chain of the node and leave the shear out, since a rotation and a scale cannot hold one. They are what a camera, a light or a sound needs: the direction a node faces and how large it is.

A negative scale mirrors a node along the axis that carries the minus, and you can mirror a node along `x`, `y`, `z` or several of them. The world parts say it in one form: `worldScale` holds at most one minus, which stands on `x`, and `worldRotation` holds the rest as a turn, so its forward and its up are always the ones that you see. The world position, the world rotation and the world scale give the world matrix again, up to the shear. A camera, a light, a sound or a body on a mirrored node or on a child of one therefore points where the model draws it:

```lua
local hero = tree:add({scale = m.vec3(-1, 1, 1)})
local lamp = hero:add({rotation = m.fromAxisAngle(m.up(), 0.5)})

-- The lamp turned to the left of the hero, which the mirror along `x` shows as a turn to the right.
print(lamp.worldRotation:rotate(m.forward()).x > 0)

-- A mirror along `z` turns the front of a node to its back.
local reflection = tree:add({scale = m.vec3(1, 1, -1)})
print(reflection.worldRotation:rotate(m.forward()).z > 0)
print(reflection.worldScale) -- Vec3(-1.0, 1.0, 1.0)
```

The own `rotation` and `scale` of a node always stay as you set them. So a node with its own minus on `y` or `z` reads another `worldRotation` than its `rotation`, even without a parent. A node that leaves a part of its parent out takes the other parts in this form too.

You can also set the world position and the world rotation. The tree then sets the local position or rotation that gives it. Under a parent scaled to nothing on an axis, the local position has no answer, so setting the world position raises an error.

`node:lookAt(target)` turns a node so its forward axis, negative `z`, points at a target in the world. Its up axis stays as close to `up` as it can, which is the world up axis unless you pass another.

```lua
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')

local nodesWorld = nodes.newWorld()
local tree = nodes3d.tree(nodesWorld)
local tower = tree:add({name = 'tower', position = m.vec3(0, 0, 0), scale = m.vec3(2, 2, 2)})
local cannon = tower:add({name = 'cannon', position = m.vec3(0, 3, 0)})
cannon:lookAt(m.vec3(10, 0, -20))
local muzzle = cannon:toWorld(m.vec3(0, 0, -1.5))
print(muzzle, cannon.worldRotation)
```

## Smooth motion of the fixed step

The code in `fixedUpdate` runs at a fixed rate, such as 60 times in a second, while a display may draw 144 frames in that second. A node that only moves in the steps then stands still in some frames and jumps in others, which the eye sees as a shake.

Set `interpolate` on such a node. Each frame then draws it between the place where the last step found it and the place where the step left it, by the time that passed since. The motion is even at any frame rate, and the node shows at most one step behind.

- The local transform, such as `position` and `rotation`, always holds what the step gave it, so the steps compute the same at every frame rate. The world state, such as `worldPosition`, holds the drawn place outside the steps, and the children of the node follow it.
- A part that something changes between the steps, such as in `update` or by a tween, shows at once.
- The method `node:resetInterpolation()` draws the node where it stands until the next step begins. Call it when a step puts the node somewhere else instead of moving it there, such as at the start of a new round, so no frame draws it on the way.
- A node that a physics body moves needs no `interpolate`, since the `body3d` of a world that interpolates places its node between the steps itself.

```lua
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')

local Flight = {}

function Flight.load(self)
    self.drone = nodes3d.tree(scene.world(self)):add({name = 'drone', interpolate = true})
end

function Flight.fixedUpdate(self, step)
    self.drone.rotation = m.fromAxisAngle(m.up(), step) * self.drone.rotation
    self.drone.x = self.drone.x + 4 * step
    if self.drone.x > 40 then
        self.drone.x = 0
        self.drone:resetInterpolation()
    end
end
```

## Which parts of the parent a node takes

A node takes the position, the rotation and the scale of its parent by default. Turn off `inheritPosition`, `inheritRotation` or `inheritScale` to leave one out. A part that the node does not take is a part of the world: with `inheritRotation` off, the node keeps its own rotation in the world however its parent turns.

- A compass needle on a ship keeps pointing north while the ship turns, with `inheritRotation` off.
- A health bar over a unit keeps its size while the unit grows, with `inheritScale` off.
- A node with all three off ignores its parent and still belongs to its subtree, so it goes when the subtree goes. Effects such as trails and smoke use it, since they stay in the world while their source moves on.

A node that takes every part multiplies the matrices, which keeps the shear above. A node that leaves a part out builds its matrix from the world position, rotation and scale it takes.

```lua
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')

local nodesWorld = nodes.newWorld()
local tree = nodes3d.tree(nodesWorld)
local ship = tree:add({name = 'ship', rotation = m.fromAxisAngle(m.up(), 1.2)})
local compass = ship:add({name = 'compass', position = m.vec3(0, 2, 0), inheritRotation = false})
print(compass.worldRotation) -- the rotation of the world, not the ship's
```

## Visibility, the enabled state and layers

A node passes more than its transform to its descendants:

- Its `visible` hides the node and every descendant when it is `false`.
- Its `enabled` turns the node and every descendant off when it is `false`. A node that is off is hidden too, and what works on a node reads `worldEnabled` to know that it rests.

The results are `worldVisible` and `worldEnabled`. A node that is off keeps its own `enabled` flag, so turning the parent on again brings back each node as it was.

Other properties belong to the node alone:

- `layers` is a mask of 32 bits, `1` by default, that cameras and lights match with masks of their own, so a node shows only to those that share a bit with it.
- `renderOrder` draws the node before nodes of higher orders, for things such as a sky that must draw first.
- `frustumCulling` set to `false` keeps the node from being left out when it seems outside the view, for things whose bounds the renderer cannot know in advance.
- `static` says that a node never moves, so renderers may merge static nodes into batches and bakers may bake their light. Moving a static node later costs a rebuild of what took it in.

## Finding and moving nodes

Give nodes a `name` to find them later. A path joins the names from a root with slashes, such as `'car/wheel'`.

- `tree:find(path)` searches from the roots, and `node:find(path)` searches below a node. Both return `nil` when no node has that path.
- `tree:roots()` and `node:children()` return lists of nodes in order.
- `node.path` gives the path of a node, and `node.parent` its parent.

Tags group nodes across the tree, wherever they sit. A node can have many tags, and `tree:findTagged(tag)` returns every node with a tag, at the same cost however large the tree is.

To move a node and its subtree under another parent, call `node:reparent(parent)`, with `nil` for the root. The node keeps its local transform, so it takes the same place relative to its new parent. Call `node:reparent(parent, {keepWorld = true})` to keep its place in the world instead, such as a part that falls off a car. A node cannot move under itself or under one of its descendants, and the tree refuses such a move without changing anything.

```lua
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')

local nodesWorld = nodes.newWorld()
local tree = nodes3d.tree(nodesWorld)
local car = tree:add({name = 'car', position = m.vec3(5, 0, 0), children = {{name = 'door', position = m.vec3(1, 0.5, 0), tags = {'loose'}}}})
for _, part in ipairs(tree:findTagged('loose')) do
    part:reparent(nil, {keepWorld = true})
end
print(tree:find('door').worldPosition)
```

## Finding nodes by what they show

The 3D graphics find a node by the mesh, the sprite, the text, the lines, the points or the panel that its components show, without physics. The function `tree:raycast(ray)` returns the first node along a ray, with the point, the normal and the texture coordinate where the ray met it. The function `tree:pick(camera, x, y)` casts the ray that the camera sees through a point of the screen, and answers `nil` where the interface of the app covers that point. The function `tree:pickRect(camera, rect)` returns every node that a rectangle of the screen reaches, or with `whole = true` only those that lie inside it completely, with everything that they show.

They test the triangles that the last frame drew, in the pose of a skinned mesh, so a rectangle over the empty corner beside a round tree does not select the tree. Only meshes made with `pickable = true` and sprites, texts, lines and points whose `pickable` is `true` take part, as [picking](render-worlds.md#picking) explains. Every pick takes the `layers` it reaches, so one click selects a unit and never the ground below it.

```lua
local input = require('haylen.input')
local m = require('haylen.math')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        local x, y = input.mousePosition()
        if input.mousePressed('left') then
            self.start = m.vec2(x, y)
        end

        if self.start and input.mouseReleased('left') then
            self.selected = tree:pickRect(camera, m.rect2d(self.start.x, self.start.y, x - self.start.x, y - self.start.y))
            local hit = tree:pick(camera, x, y)
            if #self.selected == 0 and hit then
                self.selected = {hit.node}
            end

            self.start = nil
        end
    end,
})
```

## Cloning nodes

`node:clone()` copies a node and its descendants: their names, local state, flags, tags and data. The copy goes under the same parent, or under the parent that the option `parent` names. Listeners are not copied. A node can even be cloned under one of its own descendants, since the clone reads the whole subtree before it adds anything.

The data table of each node is copied as a new table with the same keys and values, so changing a key of the copy leaves the original alone.

```lua
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')

local nodesWorld = nodes.newWorld()
local tree = nodes3d.tree(nodesWorld)
local oak = tree:add({name = 'oak', data = {kind = 'oak'}})
for index = 1, 20 do
    local copy = oak:clone()
    copy.position = m.vec3(index * 4, 0, 0)
end
print(tree.size)
```

## Node handles and events

A `Node3D` value in Lua is a handle: a small reference to a node that lives inside the tree. Several handles can refer to the same node, and they compare equal with `==`. A handle keeps its tree alive.

The method `node:destroy()` removes a node with its whole subtree, deepest nodes first, and `tree:clear()` removes every node. From then on an old handle answers `false` for `valid` and raises `The node was destroyed.` for every other member. A new node may later reuse the place of a destroyed one inside the tree, and the old handle still refuses it, since each handle remembers which node it named.

A node tells listeners what happens to it with `node:on(event, listener, {owner = owner})`. A listener ends with its owner, like every listener of the engine, as the [subscription scopes](../core/lifecycle.md#subscription-scopes) explain. A node that a listener adds to nodes on their way out, such as the next enemy of a spawner that goes itself, goes with them and tells no event.

| Event | When |
| --- | --- |
| `destroyed` | Right before the node goes, so the node still answers with its `data`. An error of the listener reaches the caller of `node:destroy()` and keeps the node in the tree, besides a world that goes, which takes every node. |
| `parentChanged` | After the node moved under another parent. |
| `childAdded` | After a child joined the node, which the listener receives with its data, components and children. |
| `childRemoved` | After a child left the node, by a new parent or its destruction, which the listener receives. |
| `enabledChanged` | After the node turned on or off in the hierarchy, by its own flag, an ancestor or a new parent. |

Each node also has a `data` table for the app, such as the health of a unit. Every handle of the node returns the same table, and the table goes away with the node. A node that C++ made with data, such as a node of a glTF scene with its `extras`, starts its table from that data.

```lua
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')

local tree, crate, lid

scene.push({
    enter = function(self)
        tree = nodes3d.tree(scene.world(self))
        crate = tree:add({name = 'crate', data = {coins = 3}})
        lid = crate:add({name = 'lid'})
        crate:on('childRemoved', function(child) print(child.name .. ' came off.') end, {owner = self})
        crate:on('destroyed', function(node) print('Coins in the crate: ' .. node.data.coins) end, {owner = self})
        lid:reparent(nil)
        crate:destroy()
    end,
})
```

## Components

A component gives a node a part that works on it, such as a body that moves it or an agent that walks it. Each kind of component is a component type with a name. A type says which properties its components take, with their kinds and units, and in which [phases of the frame](#phases-of-components) they run, as `componentTypes()` of [`haylen.nodes`](../lua-api/nodes.md) lists. The properties of a type are the properties of one type of the [type registry](../core/types.md), so tools, saves and Lua read and write them the same way. A node holds at most one component of each type.

- `node:addComponent(type, options)` adds a component from a table of its properties and returns it. A `Vec3` or a `Quat` passes as itself.
- `node:component(type)` returns the component of a type, or `nil`, and `node:components()` lists them all.
- `component:get(name)` and `component:set(name, value)` read and change a property, and `component:remove()` takes the component off. A value that the component refuses, such as a number that is not finite, leaves the property as it was and raises an error that names the property and the type.

The components of a type live in arrays, one set for each tree, and one call runs all of them in a phase, so a thousand components cost one call and no call into Lua. A component goes with its node, a clone of the node gets a copy of it, and it rests while its node is off in the hierarchy. A copy is made from the properties of the component by default. A type whose components hold more than their properties, such as a resource that many share or the state they built up, copies that too, so the clone goes on from where the original was. A tree runs its components while the game is not paused, and its `processMode` changes that, as [pause and process modes](../core/lifecycle.md#pause-and-process-modes) explains for scenes.

`node:saveComponents()` returns the components of a node as a table of the saved properties of each one by its type, and `node:loadComponents(table)` adds them to another node, which is how saved scenes recreate them.

The engine registers these component types:

| Component | What it does | Guide |
| --- | --- | --- |
| `agent3d` | Walks a node over the navigation mesh of its world. | [Navigation](navigation.md#agents-and-obstacles-on-nodes) |
| `animator3d` | Plays clips on a node and the nodes below it. | [Animation](animation.md#animators-on-nodes) |
| `body3d` | Gives a node a rigid body that moves it. | [Physics](physics.md#bodies-made-of-nodes) |
| `boneAttachment3d` | Keeps a node at a bone of an animator, such as a sword in a hand. | [Animation](animation.md#nodes-that-follow-a-bone) |
| `camera3d` | Holds a camera that rides on a node. | [Cameras](cameras.md#cameras-on-nodes) |
| `clipGroup3d` | Cuts everything that a node and the nodes below it show by planes that move with the node. | [Materials](materials.md#clip-groups) |
| `decal3d` | Projects a picture from a node onto the surfaces around it. | [Decals](decals.md#decals-of-nodes) |
| `environment3d` | Gives the world the sky of an environment, turned with its node. | [Environments](environment.md#environments-on-nodes) |
| `fogVolume3d` | Lays smoke, steam or dust around a node. | [Fog](fog.md#volumes-of-nodes) |
| `follow3d` | Keeps a node where another one stands. | [Paths and followers](paths.md#following-another-node) |
| `guiPanel3d` | Shows a panel of GUIs at a node. | [GUIs in the world](world-guis.md#on-nodes) |
| `light3d` | Shines a light at a node. | [Lighting](lighting.md#lights-of-nodes) |
| `lightProbeGrid3d` | Gives the surfaces around a node the light that the place throws back. | [Light probes](light-probes.md#grids-of-nodes) |
| `lines3d` | Shows lines at a node. | [Lines and points](lines-and-points.md#on-nodes) |
| `listener3d` | Hears the sounds of the world from a node. | [`haylen.audio`](../lua-api/audio.md#the-sound3d-component) |
| `lodGroup3d` | Shows the meshes below a node at one level of detail at a time. | [Performance](performance.md#groups-of-levels) |
| `marker3d` | Marks and names a place. | [Paths and followers](paths.md#marking-places) |
| `mesh3d` | Shows a mesh at a node. | [Render worlds](render-worlds.md#meshes-of-nodes) |
| `obstacle3d` | Carves the navigation mesh around a node. | [Navigation](navigation.md#agents-and-obstacles-on-nodes) |
| `particles3d` | Plays a particle effect at a node. | [Particles](particles.md#particles-of-nodes) |
| `path3d` | Gives a node a curve. | [Paths and followers](paths.md#a-path) |
| `pathFollower3d` | Moves a node along a curve. | [Paths and followers](paths.md#moving-along-a-path) |
| `pointCloud3d` | Shows a cloud of millions of points at a node, such as a scan of a place. | [Large point clouds](point-clouds.md) |
| `pointer3d` | Hears the clicks, hovers and drags over what a node and the nodes below it show. | [Pointers over nodes](pointer.md) |
| `points3d` | Shows points at a node. | [Lines and points](lines-and-points.md#on-nodes) |
| `reflectionProbe3d` | Lets the surfaces around a node mirror the place where it stands. | [Reflection probes](reflection-probes.md#probes-of-nodes) |
| `sound3d` | Plays a sound from a node. | [`haylen.audio`](../lua-api/audio.md#the-sound3d-component) |
| `sprite3d` | Shows a picture at a node. | [Billboards](billboards.md#on-nodes) |
| `terrain3d` | Draws a terrain at a node and collides with it. | [Terrain](terrain.md#terrains-of-nodes) |
| `text3d` | Shows a text at a node. | [Billboards](billboards.md#on-nodes) |
| `tileMap3d` | Builds a level at a node out of tiles in the cells of a grid and collides with it. | [Tile maps](tile-maps.md#maps-of-nodes) |
| `timeOfDay3d` | Turns the sun, the moon and the stars of the environment by the hour. | [Environments](environment.md#the-time-of-day) |
| `vehicle3d` | Turns a node and its children into a car, a motorcycle or a tank. | [Physics](physics.md#vehicles-made-of-nodes) |
| `vehicleWheel3d` | Makes a child of a vehicle one of its wheels. | [Physics](physics.md#vehicles-made-of-nodes) |
| `visibility3d` | Tells when a node comes on the screen and leaves it. | [Paths and followers](paths.md#knowing-what-the-screen-shows) |
| `volume3d` | Shows a volume of values at a node, such as a scan. | [Volumes](volumes.md#on-nodes) |

Plugins add component types in C++ through the registry of the nodes plugin, the same way the engine adds its own, as the section [From C++](#from-c) shows, and plugins of every language add them through `haylen.nodes.ComponentTypes` of the contract, whose types receive the nodes of their components as objects of the registered type `Node3D`, as [component types of plugins](../2d/nodes.md#component-types-of-plugins) explains. A plugin or an app of Lua adds a component type with `nodes.addComponentType`, as [component types of Lua](#component-types-of-lua) explains.

### Component types of Lua

A script gives nodes a behavior of its own with [`nodes.addComponentType`](../lua-api/nodes.md#nodesaddcomponenttypetype-options). The type has a name, properties and [hooks](../lua-api/nodes.md#hooks-of-a-type), which each component runs with a table of its own, `self`. The properties live in C++ like those of every type, so saves, prefabs, tweens and the inspector work with them. Everything else that a script keeps in `self` is its own.

```lua
local nodes = require('haylen.nodes')

nodes.addComponentType({
    name = 'door',
    dimensions = {3},
    properties = {speed = {default = 2, range = {min = 0.5, max = 5}, unit = 'meters per second'}},
    start = function(self)
        self.home = self.node.position
        self.open = false
    end,
    update = function(self, seconds)
        local position = self.node.position
        local goal = self.home.y + (self.open and 2.4 or 0)
        local step = self.speed * seconds
        position.y = position.y + math.max(-step, math.min(step, goal - position.y))
        self.node.position = position
    end,
    methods = {
        toggle = function(self) self.open = not self.open end,
    },
    events = {
        pointer3d = {click = function(self) self:toggle() end},
    },
}, {owner = self})
```

- The hook `start` runs once, before the first phase that finds the node on. The hooks `fixedUpdate`, `update`, `lateUpdate` and `afterTransforms` run in the [phase](#phases-of-components) of their name, and `stop` runs once as the component leaves.
- The table `events` hears the events of the node itself, under `node`, and of the other components of the node, such as the contacts of its `body3d`, the clicks of its `pointer3d`, the clips of its `animator3d` and the end of the way of its `pathFollower3d`. The component they come from has to be on the node when the script starts.
- The list `emits` names the events that the type tells itself, which `self.component:emit(event, value)` sends to the hooks of the other components of the node and to every [`component:on`](../lua-api/nodes.md#componentonevent-listener-options), those of C++ and of plugins included.
- Another script reaches the methods through the component: `door:component('door').instance:toggle()`.
- The table `self` is an owner, so the timers, the tweens and the listeners that name it as their `owner` end with the component.

A type that moves thousands of nodes gives the one function `run` instead of a hook. It receives, once for each phase it names, the list of the nodes of its components that are on in every tree, after the types added before it ran:

```lua
local nodes = require('haylen.nodes')
local m = require('haylen.math')

nodes.addComponentType({
    name = 'spinner',
    dimensions = {3},
    phases = {'update'},
    properties = {speed = 1},
    run = function(list, seconds)
        for _, node in ipairs(list) do
            local speed = node:component('spinner'):get('speed')
            node.rotation = node.rotation * m.fromAxisAngle(m.up(), speed * seconds)
        end
    end,
}, {owner = self})
```

#### Performance of components

The engine enters Lua once for each type and phase, however many components the type has, with the hooks as with `run`. A hook then costs one call of a Lua function for each component, and each `self.speed` or `self.node.position` that it reads costs a call into the engine. A type with `run` may keep what it needs in arrays of its own and move all its nodes with one [`tree:writeTransforms`](#moving-many-nodes-at-once), which is worth it from thousands of nodes on. The command `haylen engine bench --suite lua` measures both ways with 10,000 components.

### Phases of components

Every frame runs the components of a [world](../lua-api/nodes.md#world) in four phases, in this order. The phase of a component says what it may read and what it may move.

| Phase | When it runs | What runs there |
| --- | --- | --- |
| `fixedUpdate` | With each fixed step, after the `fixedUpdate` of the scene. | What steps with the physics, and the path followers with `fixedStep`. |
| `update` | Once per frame, before the `update` of the scene. | The animators, whose poses the scene then reads, the path followers, the agents and obstacles of navigation and the behaviors of glTF files. |
| `lateUpdate` | After the `update` of the scene and before its `lateUpdate`. | What moves nodes: the attachments to bones, the bodies and the vehicles, the time of day, which turns the sun, and after every other type the nodes that follow another node. |
| `afterTransforms` | After the `lateUpdate` of the scene and of the autoloads, once the tree placed its nodes in the world. | What follows a node and what it shows: the listeners, the sounds, the lights, the decals, the reflection probes, the grids of light probes, the volumes of fog, the environments, the sprites, the texts, the lines, the points, the volumes, the panels of GUIs, the pointers, the particles, the terrains and the tile maps. |

- In each phase, the types run one after the other in the order they were added, and each type runs in every tree before the next one. So a light on the node of a body stands where the body is in the same frame, whichever component the app added first.
- The `lateUpdate` of a scene sees every node where the bodies and the bones put it in this frame, so a camera that follows a car belongs there.
- A component that moves its node in `afterTransforms` shows the move in the next frame, so a component that moves nodes belongs in `lateUpdate`.
- A component of an app that follows a node, such as a trail behind a car, reads `node.worldPosition` in `afterTransforms`.

```lua
local nodes = require('haylen.nodes')

nodes.addComponentType({
    name = 'trail',
    dimensions = {3},
    phases = {'afterTransforms'},
    properties = {length = 32},
    run = function(list)
        for _, node in ipairs(list) do
            self.trails:addPoint(node, node.worldPosition)
        end
    end,
}, {owner = self})
```

The page of [the frame](../core/architecture.md#a-frame-with-3d) shows where the phases stand among the other steps of a frame.

## Saving and loading nodes

A node saves to a description, a plain table of its local state, its components and its children. The root of a description names its `dimension`, `3` for these nodes, and a `.prefab` file holds the same description as JSON. Descriptions are the same for both dimensions, as the [2D nodes guide](../2d/nodes.md#prefabs-and-descriptions) explains, and [`haylen.nodes`](../lua-api/nodes.md) holds what works on them.

- The method `node:save()` turns a node and its descendants into a description, with the saved properties of their components, whose assets keep the references of their [ids](../content/loading.md#asset-ids) where they have one.
- The method `tree:load(description, {parent = node})` builds a subtree from a table, and `tree:instantiate(prefab, {parent = node, overrides = keys})` builds one from a `Prefab`, whose overrides change its root and the nodes under it.
- A node of a description names a prefab or a model in its key `prefab` and changes what it needs, and an instance saves back as its prefab with what changed, as [prefabs inside prefabs](../2d/nodes.md#prefabs-inside-prefabs) and [models in prefabs](models.md#models-in-prefabs) explain.
- The method `tree:instantiateAsync(prefab, options)` builds a large prefab [over frames](../2d/nodes.md#large-prefabs-over-frames), and the option `onMissing` of the three methods lets a save load whose prefab [lost nodes](../lua-api/nodes.md#nodes-that-a-prefab-lost) in an update.
- A build that fails raises an error that names the node and leaves none of the subtree in the tree.

```lua
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')

local nodesWorld = nodes.newWorld()
local tree = nodes3d.tree(nodesWorld)
local crate = nodes.newPrefab({dimension = 3, name = 'crate', position = {0, 0.5, 0}, children = {{name = 'lid', position = {0, 0.5, 0}}}})
for index = 1, 4 do
    tree:instantiate(crate, {overrides = {name = 'crate' .. index, position = {index * 2, 0.5, 0}}})
end
local saved = tree:find('crate2'):save()
print(saved.position[1], saved.children[1].name)
```

A world made of many prefabs, too large to stand at once, loads them around the player as [world cells](world-cells.md).

## Rolling a tree back

A tree joins the [snapshots](../lua-api/snapshots.md) of a simulation as a part, so a network model takes the whole tree back to a step and plays the steps from there again. The tree saves every node with its key, its parent, its place among its siblings, whether it is on, its name, tags and data, its local transform and visibility, and the properties marked `serialize` of every component. A restore takes away the nodes that came after the step, through the `destroyed` events of their going, brings back the nodes that went with their keys, and gives every other node its state without events. The tree also takes back the slots it hands out, so the nodes that the steps add again take the same keys as before, on every machine.

- A component that went, or that moved in the list of its type, comes back from the defaults of its type with the saved values of its properties. The state that a component keeps beyond its properties joins the snapshots through a part of its own, such as an animator, and the state that a component of Lua keeps in tables joins through `snapshots.addTable`.
- A tree that joins from Lua also keeps the `data` table of every node under the key of the node, so a node that comes back finds its table again and a table that changed after the step takes its values back in place. A `data` table holds what a table of `snapshots.addTable` holds, so a value that a restore cannot make again, such as a node or a function, fails the save with the error of `snapshots.addTable`, whose path starts with the key of the node.
- The state holds the [origin](world-cells.md#worlds-of-many-kilometers) of the tree and the node that it follows. A tree that goes back over a move of the origin tells `originShifted` with `restored` set to `true`, and its physics world, a part of its own, goes back to its bodies at that origin too.
- A tree whose nodes and components stay the same saves and restores without allocating, once its states grew.

```lua
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')
local snapshots = require('haylen.snapshots')

local nodesWorld = nodes.newWorld()
local tree = nodes3d.tree(nodesWorld)
local crate = tree:add({name = 'crate', data = {coins = 3}})
snapshots.add('nodes', tree)
snapshots.save(0)

local spark = tree:add({name = 'spark'})
crate.position = m.vec3(0, 2, 0)
crate.data.coins = 0
snapshots.restore(0)
print(spark.valid, crate.position.y, crate.data.coins)
```

## Moving many nodes at once

Some apps simulate many objects themselves, such as a flock of birds. They can move all the nodes in one call. Write the position and the rotation of each node into a [float buffer](../lua-api/collections.md#float-buffers), seven values per node, `x`, `y`, `z` and the `x`, `y`, `z` and `w` of the rotation, and call `tree:writeTransforms(nodes, buffer)` with a list of the nodes that `tree:newNodeList()` makes and the engine reads in place. To read where they ended up, `tree:readWorldTransforms(nodes, buffer)` fills a buffer with the world positions and rotations in the same layout. The layout is the one of [`world:readTransforms`](../lua-api/physics3d.md#worldreadtransformsbodies-buffer-first-interpolated) of 3D physics, so one buffer carries bodies to nodes.

```lua
local collections = require('haylen.collections')
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')

local nodesWorld = nodes.newWorld()
local tree = nodes3d.tree(nodesWorld)
local birds = tree:newNodeList()
for index = 1, 50 do
    birds:add(tree:add({name = 'bird' .. index}))
end
local places = collections.newFloatBuffer(50 * 7)
for index = 1, 50 do
    places[index * 7 - 6] = index
    places[index * 7 - 5] = 10 + math.sin(index)
    places[index * 7] = 1
end
tree:writeTransforms(birds, places)
```

A plugin of any language makes and moves 3D nodes the same way through the plugin contract, as [nodes from plugins](../2d/nodes.md#nodes-from-plugins) shows.

## Nodes with tweens

The `position`, `x`, `y`, `z`, `rotation` and `scale` of a node and its `worldPosition` and `worldRotation` are native properties. So [`haylen.tween`](../lua-api/tween.md) animates them in C++, without a call into Lua in every frame, and a rotation turns along the shorter arc.

```lua
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')
local tween = require('haylen.tween')

local nodesWorld = nodes.newWorld()
local tree = nodes3d.tree(nodesWorld)
local door = tree:add({name = 'door'})
tween.to(door, 0.8, {rotation = m.fromAxisAngle(m.up(), math.pi / 2)})
```

## Performance

A tree keeps its nodes in contiguous arrays in tree order, so a subtree is one run of the arrays. The state an update reads, the local and world transforms and the flags of each node, sits next to each other, and the names, tags and data sit apart. An update after a few changes sorts the changed nodes and computes their subtrees. An update after many changes scans the order once. Neither allocates once the tree has grown, so a frame that moves nodes allocates nothing in the tree.

The command `haylen engine bench --suite nodes3d` times a tree of 100,000 3D nodes on the headless platform: a thousand roots with 99 children each. It reports the update after every root moved and after one root in a hundred moved, on one thread and on the job system.

These are the numbers of a Linux machine in Release with 32 workers. When one root in a hundred moves, the tree computes only those ten subtrees, so the update costs a few hundredths of a millisecond on one thread as on the job system:

| Scene | Average ms per frame |
| --- | --- |
| Update after every root moved, one thread | 2.513 |
| Update after one root in a hundred moved, one thread | 0.025 |
| Update after every root moved, job system | 0.369 |
| Update after one root in a hundred moved, job system | 0.026 |

## From C++

The same tree is `haylen::nodes3d::NodeTree3D` in `haylen/3d/nodes/NodeTree3D.hpp`. The `nodes::World` of a scene, which `core::Scene::getWorld()` returns, holds the tree that the engine runs, which `getTree<nodes3d::NodeTree3D>()` gives, and `NodeTree3D::create()` makes a tree in a shared pointer that nothing runs. The tree derives from `haylen::nodes::NodeTree` of `haylen/nodes/NodeTree.hpp`, which holds what nodes of every dimension share: the hierarchy, names, tags, data, events, clones and components. A `Node3D` handle derives from `nodes::Node` the same way, watches the tree and reports `isValid()` as `false` from the moment its node or the tree is gone. `Node3D::from(node)` turns a `nodes::Node` that a component or an event hands over into a `Node3D`, and throws for a node of another dimension.

- The struct `NodeProperties3D` describes a new node, with `Inheritance3D` for the parts of the parent it takes and `data` for a JSON value of the app.
- The method `update(jobs)` brings the tree up to date on a job system, and every world read of a `Node3D` brings it up to date.
- Nodes change on the frame thread alone. A change from a job throws, as [threads and async](../core/architecture.md#threads-and-async) explains, so a job computes the new places and its completion writes them.
- The method `nodes::Component::on(event, slot)` hears an event of a component by its name, whatever its type is, with its value as a `core::Variant`, as [events of components](../core/plugins.md#events-of-components) lists. A type names its events in `nodes::ComponentType::getEvents` and tells them with `NodesPlugin::emit`, or hands over the signals that it keeps in `nodes::ComponentType::listen`, as the types of the engine do.
- The method `on(node, event, slot)` and `Node3D::on` call a slot for the `nodes::NodeEvent` of one node. The signals `destroyed`, `parentChanged` and `enabledChanged` of the tree tell of every node.
- The signal `cloned` tells of every node that a clone copied, with its copy, so a system that keeps state for nodes copies its own.
- The methods `save(State&)`, `restore(const State&)` and `computeStateHash()` of `nodes::NodeTree` copy and take back the whole tree, so a tree of either dimension joins the snapshots through `core::StatePart<nodes3d::NodeTree3D>`, as [the network architecture](../network/architecture.md#the-pieces-of-a-network-model) shows.
- The methods `writeTransforms` and `readWorldTransforms` move and read many nodes from spans of floats.
- The classes `nodes::NodeSerializer` and `nodes::Prefab` of `haylen/nodes/` read and write the descriptions of nodes of both dimensions, and `NodesPlugin` loads `.prefab` files as the asset type `prefab`. A plugin whose assets build nodes adds their asset type to `NodesPlugin::getPrefabKinds()`, with the content that `NodesPlugin::createContent` makes from the function that builds them, so descriptions name its assets in `prefab` as they name models.
- A component type derives from `nodes::ComponentType`: it names its phases and the dimensions of the nodes it goes on, and hands its constructor the `core::TypeDescriptor` of the struct of the values of one component, which it registers in `Engine::getTypes()` with a static `describe` next to the struct. The properties of that struct marked `serialize` are the options and the saves of the component, and those marked `inspect` show in the inspector. For each tree the type makes a `nodes::ComponentPool`, which keeps the components of the tree in arrays by index, hands the store the values of each one through `getValues`, checks and takes in new values in `apply` and runs the components in one call per phase with a `nodes::ComponentPool::Batch` of their nodes and of whether each node is on. A plugin creates its types in its `start`, once the engine holds its type registry, and registers them in `nodes::NodesPlugin::getComponentTypes()`, and the plugin runs the components of the trees of every `nodes::World` that is not paused. A type that leaves while the app runs, such as one whose plugin reloads, registers through `nodes::NodesPlugin::addComponentType` with an owner instead, whose `core::Connection` takes the type out of the registry and its components out of every tree. A type whose work spans every tree overrides `nodes::ComponentType::finishPhase`, which the plugin calls once after every tree ran a phase of the type, as the types of Lua do to call their script once. A pool runs no code of the app while it runs a phase, because that code may add or remove components. So a type that needs an answer of the app first gathers its questions in `nodes::ComponentPool::gatherQuestions` and asks them in `nodes::ComponentType::startPhase`, which the plugin calls once before any tree runs the phase, as the animators do to ask their blend nodes for weights. A clone calls `nodes::ComponentPool::copy` once every node of the copy is in the tree, parents first. Its default adds a component and copies every property that can be written, and a pool overrides it to copy state that the values do not carry. A pool whose components move by themselves, such as animators that play, answers `nodes::ComponentPool::isAnimating`, so an app that redraws on change keeps drawing while one of them moves. `nodes::ComponentStore::locate` returns the pool and the index of the component of a node, which is how a typed handle of a type reaches the state of its component. A type of a group, such as `drawable2d` for what a 2D node shows, names the group in `nodes::ComponentType::getGroup`, and a node holds at most one component of each group. `nodes::ComponentStore::getColumn` hands a part that walks the nodes of a tree, such as a drawer, the pool of each type with the index of the component of each node. `nodes::NodesPlugin::forEachTree` visits every tree of the worlds that live, so a plugin carries a change into the components of every tree, as a model whose file reloads does. `Node3D::addComponent` returns a `nodes::Component` handle, and `NodeTree3D::getComponents()` returns the `nodes::ComponentStore` of the tree.

```cpp
#include <memory>

#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Quat.hpp"

class Garage final : public haylen::core::Scene {
  public:
    void enter(haylen::core::Engine&, const haylen::core::Variant&) override {
        haylen::nodes3d::Node3D car = tree->add({.name = "car", .position = {0.0F, 0.0F, -10.0F}, .tags = {"vehicle"}});
        wheel = car.add({.name = "wheel", .position = {0.8F, 0.3F, -1.2F}});
    }

    void update(haylen::core::Engine& engine, float deltaSeconds) override {
        wheel.setRotation(wheel.getRotation() * haylen::math::Quat::fromAxisAngle({1.0F, 0.0F, 0.0F}, deltaSeconds * 6.0F));
        tree->update(&engine.getJobs());
    }

  private:
    std::shared_ptr<haylen::nodes3d::NodeTree3D> tree = haylen::nodes3d::NodeTree3D::create();
    haylen::nodes3d::Node3D wheel;
};
```
