# 🌳 Nodes

This guide explains node trees of the module `haylen.nodes2d`, whose 2D objects the engine keeps from one frame to the next. It is for developers who build objects made of parts, such as a tank with a turret, a hero with a sword or a unit with a health bar over its head. It covers when to use a tree, how a tree updates and draws, how to save and load parts of a tree, and how nodes work with physics, tweens, animation and particles. The [`haylen.nodes2d` reference](../lua-api/nodes2d.md) lists every function, option and error.

## What a node tree is

A node tree holds nodes. A node is one part of an object. It has a parent, or none when it sits at the root of the tree, and it can have children. A child moves with its parent: when a tank turns, its turret turns with it, and the turret can still turn on its own.

Each node has a local transform: a position `x` and `y`, a `rotation` in radians and a scale `scaleX` and `scaleY`. The local transform is relative to the parent. The tree combines it with the transforms of all the ancestors into a world transform, which places the node in the world.

What a node shows comes from its components: a sprite, a block of text, a nine-slice frame, a skeleton or particles. A node shows at most one of them. A node that shows nothing still groups its children, so a whole object can move as one.

```lua
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')

local nodesWorld = nodes.newWorld()
local tree = nodes2d.tree(nodesWorld)
local tank = tree:add({name = 'tank', x = 400, y = 300, components = {sprite2d = {texture = 'units/tank.png'}}})
local turret = tank:add({name = 'turret', components = {sprite2d = {texture = 'units/turret.png', pivot = {0.2, 0.5}}}})
tank.rotation = 0.5
turret.rotation = -0.2
```

## When to use a tree

Haylen has several ways to draw 2D objects. Pick the one that fits what you draw:

| Need | Use |
| --- | --- |
| Things that change shape every frame, such as a debug line or an aiming arc. | The draw functions of [`haylen.graphics2d`](../lua-api/graphics2d.md), called in every frame. |
| Many separate sprites of one texture, such as bullets, coins or grass. | A [sprite batch](../lua-api/graphics2d.md#spritebatch2d), or an animated batch of [`haylen.animation2d`](animation.md) when they animate. |
| Objects made of parts that move together, such as vehicles, characters with equipment and units with labels. | A node tree. |

A tree keeps its objects from one frame to the next. You change only what moved, and the tree does the rest in C++. However many nodes it holds, a tree costs one call from Lua per frame: `tree:draw()`.

## What a node passes to its children

A node passes more than its transform to its descendants:

- Its `color` multiplies the colors of its descendants. A root with the color `'#80FFFFFF'` fades the whole object to half.
- Its `visible` hides the node and every descendant when it is `false`.
- Its `layer` adds to the layers of its descendants, so a whole object can rise above another.

The results are the world values `worldColor`, `worldLayer` and `worldVisible` of each node.

```lua
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')

local nodesWorld = nodes.newWorld()
local tree = nodes2d.tree(nodesWorld)
local ghost = tree:add({name = 'ghost', color = '#80FFFFFF', layer = 2})
local eyes = ghost:add({name = 'eyes', layer = 1, components = {text2d = {text = 'o o'}}})
print(eyes.worldColor.a, eyes.worldLayer)
ghost.visible = false
print(eyes.worldVisible)
```

## What a node shows

A node shows what its component of the group `drawable2d` draws. The engine registers five such component types, and a node holds at most one of them:

| Type | What it draws |
| --- | --- |
| `sprite2d` | A sprite of a texture, with its `source`, `size`, `pivot`, `color`, `flash` and flips. |
| `text2d` | A block of text in a font, with its size, colors, outline, shadow, wrapping and anchor. It keeps the layout of its text, so a frame lays out only the texts that changed. |
| `frame2d` | A nine-slice frame of a texture, cut by its `borders`, at a `size` around its `pivot`. |
| `skeleton2d` | The pose of a skeleton that the `animator2d` component of the node plays, in the space of the node. |
| `particles2d` | The particles of a `.particles2d` effect file, or of an emitter that code gives it. |

Two more types carry the light of a [lit canvas](lighting.md#lights-of-nodes). They belong to no group, so a node holds them next to what it shows:

| Type | What it does |
| --- | --- |
| `light2d` | A light at the node, which moves, turns and scales with it. |
| `occluder2d` | An outline that blocks the lights that cast shadows, which moves with the node. |

The options of a component are its properties, which the [reference](../lua-api/nodes2d.md#components-of-2d-nodes) lists. A component names its texture, font or effect by its path in the package, so a description saves it as plain data. To show a texture, a font, a sprite or particles made in code, hand them to the component through the functions of [`haylen.graphics2d`](../lua-api/graphics2d.md#components-of-nodes) and [`haylen.particles2d`](../lua-api/particles2d.md#particles-of-nodes).

The node places what it shows. A sprite keeps its own `position`, `rotation` and `scale`, which offset it from the node. Text and frames sit on the node itself. The world transform of the node then places the result. The world color of the node multiplies the color of the component. Its world layer adds to the `layer` of the component, and its `depth` and `sortOffset` add to those of the component, as the [draw order](graphics.md#draw-order) uses them.

Sprites, text and frames take the rotation and the scale of the world transform. A parent that is turned and scaled more along one axis than the other makes a shear, a slant that would turn a rectangle into a parallelogram. A component never shows that shear, so a sprite under such a parent stays a rectangle.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')

local nodesWorld = nodes.newWorld()
local tree = nodes2d.tree(nodesWorld)
local badge = tree:add({name = 'badge', components = {sprite2d = {size = {48, 48}, color = '#FFC040'}}})
graphics2d.setTexture(badge:component('sprite2d'), graphics.whiteTexture())
local label = badge:add({name = 'label', y = 40, components = {text2d = {text = 'Gold', size = 18}}})
label:component('text2d'):set('text', 'Silver')
```

Plugins add component types of their own to the group `drawable2d`, which draw in tree order with the built-in ones. A plugin of any language gives each component a draw list, as [drawings of components](#drawings-of-components) shows, and one of C++ may draw through a pool of its own, as the section [From C++](#from-c) shows.

## Other components

Components do more than draw. The component `listener2d` places the listener of the audio at its node, so the sounds of the app pan and fade around it, such as a camera that follows a hero. It turns with its node and measures the speed of the node for the Doppler effect, unless its option `doppler` is `false`. A tree places the listener from one node in a frame, the first node whose listener is on.

```lua
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')

local nodesWorld = nodes.newWorld()
local tree = nodes2d.tree(nodesWorld)
local hero = tree:add({name = 'hero', x = 200, y = 300, components = {listener2d = {}}})
```

The component `agent2d` walks a node over the navigation mesh of its world, and `obstacle2d` carves that mesh around a node, as [agents and obstacles on nodes](navigation.md#agents-and-obstacles-on-nodes) shows.

The component `pointer2d` lets a node hear the clicks, hovers, drags and pinches of the person over what it and the nodes below it draw, as [Pointers over nodes](pointer.md) shows.

The component `body2d` gives a node a rigid body of 2D physics. Once the world of the tree has a physics world, which `physics2d.world(world)` gives it, each body builds where its node stands. A falling crate then carries its node and the sprites under it, while a kinematic platform follows the node that a tween moves, as [Bodies made of nodes](physics.md#bodies-made-of-nodes) explains.

```lua
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local tree = nodes2d.tree(nodesWorld)
local crate = tree:add({name = 'crate', x = 0, y = 0, components = {body2d = {size = {48, 48}, density = 2}}})
crate:add({name = 'art', components = {sprite2d = {texture = 'props/crate.png', size = {48, 48}}}})
```

The registry of component types, the component handles and the saves of components are those of every dimension, as the [3D nodes guide](../3d/nodes.md#components) explains, and [`haylen.nodes`](../lua-api/nodes.md) lists the types that the app has.

## Updating and drawing

Call `tree:draw()` in the render of your scene.

- The world state of a node is always current. When you change a node and then read a world value, the tree first computes the world state of that node through the changed nodes above it. Nodes that did not change cost almost nothing, so a still scene is cheap.
- Every frame, after the scenes updated, the engine brings the 2D tree of each [world](../lua-api/nodes.md#world) up to date and runs the components that follow its nodes, such as the particles that nodes show, unless the world is paused. The [phases of components](../3d/nodes.md#phases-of-components) list what runs when. Call `tree:update()` to bring it up to date earlier, such as in the middle of the update of a scene that moved many nodes and then reads them.
- The draw brings the tree up to date, so a node you move after the update still draws in its new place. Then it draws every visible node into the open canvas.

Nodes draw in tree order: parents before their children, and siblings in the order you added them. A node that comes later draws on top of the nodes before it, unless their layers say otherwise.

The draw leaves out every node whose bounds lie outside [the area that the draw may show](../lua-api/graphics2d.md#graphics2ddrawbounds), through the clips and transforms around it. This is called culling. The draw returns how many components it drew and how many it left out. Particles are left out by where they flew and not by where their node is, while those that simulate on the GPU always draw, since the CPU never reads them.

The components of a tree rest while the game is paused unless its `processMode` says otherwise, as the [3D nodes guide](../3d/nodes.md#components) explains. To raise a whole tree above other draws, wrap its draw in [`graphics2d.pushLayerOffset`](../lua-api/graphics2d.md#graphics2dpushlayeroffsetoffset).

```lua
local graphics2d = require('haylen.graphics2d')
local nodes2d = require('haylen.nodes2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local tree, sign

scene.push({
    enter = function(self)
        tree = nodes2d.tree(scene.world(self))
        sign = tree:add({name = 'sign', components = {text2d = {text = 'Shop'}}})
    end,
    update = function(self, dt)
        sign.rotation = sign.rotation + dt
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        graphics2d.pushLayerOffset(10)
        local drawn, culled = tree:draw()
        graphics2d.popLayerOffset()
    end,
})
```

## Local and world points

Use `node:toWorld(point)` to turn a point of a node into a point of the world, such as the tip of a gun barrel. Use `node:toLocal(point)` for the other way, such as a mouse click on a part. The property `node.worldTransform` holds the whole world transform as a `Transform2D`, and `worldPosition`, `worldRotation` and `worldScale` hold its parts. You can also set the world position and the world rotation, and the tree sets the local position or rotation that gives it and changes nothing else of the node.

A node takes finite numbers alone. A division by zero or an endless number raises an error where it is written, with the path of the node and the name of the property, whether a script, a tween, an animation or a physics body writes it, so the mistake never travels to a later part of the frame.

```lua
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')

local nodesWorld = nodes.newWorld()
local tree = nodes2d.tree(nodesWorld)
local tank = tree:add({x = 100, y = 100, rotation = math.pi / 2})
local barrel = tank:add({x = 40})
local muzzle = barrel:toWorld(m.vec2(20, 0))
print(muzzle.x, muzzle.y)
```

## Finding and moving nodes

Give nodes a `name` to find them later. A path joins the names from a root with slashes, such as `'tank/turret'`.

- `tree:find(path)` searches from the roots, and `node:find(path)` searches below a node. Both return `nil` when no node has that path.
- `tree:roots()` and `node:children()` return lists of nodes in order.
- `node.path` gives the path of a node, and `node.parent` its parent.

Tags group nodes across the tree, wherever they sit, and `tree:findTagged(tag)` returns every node with a tag. The method `node:clone()` copies a node with its descendants, their components and their data, as the [3D nodes guide](../3d/nodes.md#cloning-nodes) explains for every dimension.

To move a node and its subtree under another parent, call `node:reparent(parent)`, with `nil` to move the node to the root. The node keeps its local transform, so it takes the same place relative to its new parent. Call `node:reparent(parent, {keepWorld = true})` to keep its place in the world instead.

```lua
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')

local nodesWorld = nodes.newWorld()
local tree = nodes2d.tree(nodesWorld)
local hero = tree:add({name = 'hero', children = {{name = 'hand', x = 20}}})
local chest = tree:add({name = 'chest', x = 300})
local sword = chest:add({name = 'sword'})
sword:reparent(tree:find('hero/hand'))
print(sword.path)
```

## Node handles

A `Node2D` value in Lua is a handle: a small reference to a node that lives inside the tree. Several handles can refer to the same node, and they compare equal with `==`. A handle keeps its tree alive.

A node goes away with `node:destroy()`, which also destroys its descendants, deepest first, or with `tree:clear()`. After that, every member of an old handle raises `The node was destroyed.`, except `valid`, which turns `false`. Code that keeps a node too long fails at once instead of drawing a stale object.

To clean up your own state when a node goes, listen to its `'destroyed'` event. The listener runs right before the node goes, so the node still answers there with its `data`, and an error that it raises reaches the caller of `node:destroy()` and keeps the node in the tree. A world that goes, such as the one of a scene that unloads, takes every node also when a listener fails. A node that a listener adds to nodes on their way out, such as the next enemy of a spawner that goes itself, goes with them and tells no event. The listener ends with its owner, like every listener of the engine, as the [subscription scopes](../core/lifecycle.md#subscription-scopes) explain. Nodes of 2D report the same events as nodes of 3D, which the [3D nodes guide](../3d/nodes.md#node-handles-and-events) lists.

Each node also has a `data` table for the app, such as the health of a unit. Every handle of the node returns the same table, and the table goes away with the node.

```lua
local nodes2d = require('haylen.nodes2d')
local scene = require('haylen.scene')

local tree, crate

scene.push({
    enter = function(self)
        tree = nodes2d.tree(scene.world(self))
        crate = tree:add({name = 'crate', data = {coins = 3}})
        crate:on('destroyed', function(node) print('The crate held ' .. node.data.coins .. ' coins.') end, {owner = self})
        crate:destroy()
        print(crate.valid)
    end,
})
```

## Prefabs and descriptions

A description is a plain table that describes a node: its local state, its components and its children. The root of a description names its `dimension`, `2` for these nodes. A `.prefab` file holds the same description as JSON. With descriptions, levels and editors keep their objects as data instead of code. Descriptions are the same for both dimensions, so [`haylen.nodes`](../lua-api/nodes.md) holds what works on them.

- The function `assets.load('prefabs/tank.prefab')` reads a `.prefab` file and checks it on a worker thread. The result is a `Prefab`, a description that is known to be valid.
- The function `nodes.newPrefab(description)` of `haylen.nodes` makes a `Prefab` from a table.
- The method `tree:instantiate(prefab, {parent = node, overrides = keys})` builds a new subtree from a prefab. The overrides change its root, such as its place and its name, and the nodes under it.
- The method `tree:instantiateAsync(prefab, options)` builds the same subtree over many frames, for a prefab that is too large for one frame.
- The method `tree:load(description, {parent = node})` builds a subtree straight from a table.
- The method `node:save()` turns a node and its descendants back into a description.

A saved description holds only the values that differ from their defaults, the options of a component included, since a new component starts from the default of every property of its type, which `types.describe` lists. A description names its assets by their paths in the package, such as `'units/tank.png'`, or by the references of their [ids](../content/loading.md#asset-ids), such as `'id:tank'`, which a saved description writes for every asset that has an id, so it finds the asset after it moves. A texture, a font or particles that code made, a view of a texture included, have no path, so a saved description leaves them out. A build that fails, such as on an asset that does not load, raises an error that names the node and leaves none of the subtree in the tree.

```json
{
    "dimension": 2,
    "name": "tank",
    "components": {"sprite2d": {"texture": "units/tank.png", "filter": "linear"}},
    "children": [
        {"name": "turret", "y": -8, "components": {"sprite2d": {"texture": "units/turret.png", "filter": "linear", "pivot": [0.2, 0.5]}}},
        {"name": "label", "y": -60, "components": {"text2d": {"text": "Tank", "size": 18, "anchor": [0.5, 1]}}}
    ]
}
```

```lua
local assets = require('haylen.assets')
local json = require('json')
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')

local nodesWorld = nodes.newWorld()
local tree = nodes2d.tree(nodesWorld)
local tank = assets.load('prefabs/tank.prefab')
for index = 1, 3 do
    tree:instantiate(tank, {overrides = {name = 'tank' .. index, x = index * 160, y = 300}})
end
print(json.encode(tree:find('tank2'):save()))
```

### Prefabs inside prefabs

A level is made of things that repeat. So a node of a description may name another prefab in its key `prefab` instead of describing everything again. That node is an instance: the file builds it, and its other keys say what this one changes.

- A key of the node, such as `x`, `name` or `tags`, replaces the one of the prefab. The options of a component replace those of the same names, and the others stay.
- The key `children` adds nodes after those of the prefab.
- The key `nodes` changes the nodes inside the prefab by their paths, such as `turret/barrel`, and `false` takes one away.
- A file whose root names another prefab is a variant of it, such as a tank with a heavier gun.

```json
{
    "dimension": 2,
    "name": "camp",
    "children": [
        {"prefab": "prefabs/tank.prefab", "x": 100, "y": 300},
        {"prefab": "prefabs/tank.prefab", "name": "boss", "x": 400, "y": 300, "scaleX": 2, "scaleY": 2, "nodes": {
            "label": {"components": {"text2d": {"text": "Boss"}}}
        }}
    ]
}
```

A change of `prefabs/tank.prefab` reaches every tank of every level, besides what a level changed. An instance keeps this link while the app runs: the property `node.prefab` tells its file, and `node:save()` writes the instance back as its prefab with what changed since. So an editor, or a game that lets the player build, saves a level that still follows its prefabs.

A player may load a save from before an update of your app, and the update may have renamed a node of a prefab or taken it away. The option `onMissing` of `tree:load`, `tree:instantiate` and `tree:instantiateAsync` lets such a save load without those changes, and your function hears of each one, so you can move the change to another node or tell the player. Without the option the load fails with an error that names the node, which is what you want for the files of your app. The reference shows [an example](../lua-api/nodes.md#nodes-that-a-prefab-lost).

In development, a `.prefab` file that you save reaches the next instances of it and of every prefab that names it. The instances that stand keep their nodes, so a level shows the change once it builds again.

The reference lists [every key and rule](../lua-api/nodes.md#prefabs-inside-a-description).

### Large prefabs over frames

A whole level in one prefab may hold thousands of nodes, and one frame has little time for them. The method `tree:instantiateAsync` returns a promise of the root and does the work in this order:

1. The prefabs, the models and the assets of the components load in the background.
2. The nodes join the tree a few at a time, within a time budget for each frame that `nodes.setBuildBudget` sets.
3. The root turns on once the last node stands, so no half of a level ever moves or draws.

Give the call an `owner`, such as the scene. When the owner ends in the middle, the nodes that joined go away, and nothing of the build stays behind.

```lua
local assets = require('haylen.assets')
local async = require('async')
local nodes2d = require('haylen.nodes2d')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        async.spawn(function()
            local camp = assets.loadAsync('prefabs/camp.prefab', nil, {owner = self}):await()
            local root = camp and nodes2d.tree(scene.world(self)):instantiateAsync(camp, {owner = self}):await()
            if root then
                root:find('boss').x = 500
            end
        end)
    end,
})
```

## Nodes with tweens and animation

The number properties of a node and its `color` are native properties. So [`haylen.tween`](../lua-api/tween.md) animates them in C++, without a call into Lua in every frame.

A sprite animator of [`haylen.animation2d`](animation.md) made with `animation2d.newSpriteAnimator(component)` shows its frames on the sprite of a `sprite2d` component, as on any sprite.

The component `animator2d` plays the clips of a skeleton on a pose of its own in the update phase of the tree, with layers that mix more clips over it, and the component `skeleton2d` of the same node draws that pose, so the node moves, turns, scales and tints the character. The handle that `animation2d.animator(component)` returns sets its skeleton, layers and listeners, as [Skeletons](animation.md#skeletons) explains.

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')

local nodesWorld = nodes.newWorld()
local tree = nodes2d.tree(nodesWorld)
local knight = tree:add({name = 'knight', x = 200, y = 300, components = {skeleton2d = {layer = 2}, animator2d = {clip = 'walk'}}})
local animator = animation2d.animator(knight:component('animator2d'))
animator.skeleton = assets.load('characters/knight.skeleton2d')
```

```lua
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')
local tween = require('haylen.tween')

local nodesWorld = nodes.newWorld()
local tree = nodes2d.tree(nodesWorld)
local door = tree:add({name = 'door', components = {text2d = {text = 'Door'}}})
tween.to(door, 0.5, {x = 120, color = '#FFFFC040'})
```

## Smooth motion of the fixed step

The code in `fixedUpdate` runs at a fixed rate, such as 60 times in a second, while a display may draw 144 frames in that second. A node that only moves in the steps then stands still in some frames and jumps in others, which the eye sees as a shake.

Set `interpolate` on such a node. Each frame then draws it between the place where the last step found it and the place where the step left it, by the time that passed since. The motion is even at any frame rate, and the node shows at most one step behind.

- The local transform, such as `position` and `rotation`, always holds what the step gave it, so the steps compute the same at every frame rate. The world state, such as `worldPosition`, holds the drawn place outside the steps, and the children of the node follow it.
- A part that something changes between the steps, such as in `update` or by a tween, shows at once. So does a scale that changes its sign in a step, such as `node.scaleX = -1` of a character that turns around.
- The method `node:resetInterpolation()` draws the node where it stands until the next step begins. Call it when a step puts the node somewhere else instead of moving it there, such as at the start of a new round, so no frame draws it on the way.
- A node that a physics body moves needs no `interpolate`, since the `body2d` of a world that interpolates places its node between the steps itself.

```lua
local nodes2d = require('haylen.nodes2d')
local scene = require('haylen.scene')

local Race = {}

function Race.load(self)
    self.car = nodes2d.tree(scene.world(self)):add({name = 'car', interpolate = true, components = {sprite2d = {texture = 'images/car.png'}}})
end

function Race.fixedUpdate(self, step)
    self.car.x = self.car.x + 240 * step
    if self.car.x > 1280 then
        self.car.x = 0
        self.car:resetInterpolation()
    end
end
```

## Nodes with particles

A node shows particles of [`haylen.particles2d`](particles.md) through a `particles2d` component, whose `effect` is the package path of a `.particles2d` file. The functions `particles2d.setEffect(component, effect)` and `particles2d.setEmitter(component, options)` play an effect or one emitter that code made instead. The node places the particles. They spawn where the node is, turned, scaled and mirrored with it, and the engine advances them every frame while their node is on, so you do not update them yourself. A clone of the node plays particles of its own.

```lua
local graphics = require('haylen.graphics')
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')
local particles2d = require('haylen.particles2d')

local nodesWorld = nodes.newWorld()
local tree = nodes2d.tree(nodesWorld)
local ship = tree:add({name = 'ship', x = 300, y = 200})
ship:add({name = 'exhaust', x = -30, components = {particles2d = {effect = 'effects/exhaust.particles2d'}}})
local sparks = ship:add({name = 'sparks', components = {particles2d = {}}})
particles2d.setEmitter(sparks:component('particles2d'), {texture = graphics.whiteTexture(), rate = 40})
```

## Rolling a tree back

A 2D tree joins the [snapshots](../lua-api/snapshots.md) as a part with `snapshots.add(name, tree)`, the same way a 3D tree does: a restore takes the nodes, their keys, their components, their `data` tables and their local state back to a step, as [rolling a 3D tree back](../3d/nodes.md#rolling-a-tree-back) explains. The local state of a 2D node is its position, rotation, scale, color, layer, depth, sort offset and visibility.

```lua
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')
local snapshots = require('haylen.snapshots')

local nodesWorld = nodes.newWorld()
local tree = nodes2d.tree(nodesWorld)
local coin = tree:add({name = 'coin', x = 40})
snapshots.add('nodes', tree)
snapshots.save(0)
coin.x = 90
snapshots.restore(0)
print(coin.x)
```

## Moving many nodes at once

Some apps simulate many objects themselves, such as a flock of birds. They can move all the nodes in one call. Write the `x`, `y` and `rotation` of each node into a [float buffer](../lua-api/collections.md#float-buffers), three values per node, and call `tree:writeTransforms(nodes, buffer)` with a list of the nodes that `tree:newNodeList()` makes and the engine reads in place. The method `tree:readWorldTransforms(nodes, buffer)` copies the world positions and rotations back the same way. Both take the position of the first value in the buffer as a third argument, so one buffer holds several groups.

```lua
local collections = require('haylen.collections')
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')

local nodesWorld = nodes.newWorld()
local tree = nodes2d.tree(nodesWorld)
local birds = tree:newNodeList()
for index = 1, 50 do
    birds:add(tree:add({name = 'bird' .. index}))
end
local places = collections.newFloatBuffer(150)
for index = 1, 50 do
    places[index * 3 - 2] = index * 12
    places[index * 3 - 1] = math.sin(index) * 40
end
tree:writeTransforms(birds, places)
```

## Performance

A tree keeps its nodes in contiguous arrays in tree order and walks them in order. An update touches only the nodes that changed and their descendants. A change of 4096 nodes or more runs on the worker threads of the job system, while the frame thread does its share.

A draw records every node in C++ without a call from Lua per node, and a culled node costs only a test of its bounds. The draw joins neighboring sprites of one texture and draw order into one batch, as the [rendering guide](graphics.md#node-trees) explains. So a tree of the sprites of one atlas costs a few draw items however deep it is.

The command `haylen engine bench --suite nodes2d` times a tree of 100,000 sprite nodes on the headless platform: a thousand roots with 99 children each. It reports the update after every root moved and after one root in a hundred moved, on one thread and on the job system, and the draw with every node in view and with most of them culled.

## Component types of plugins

A plugin of any language adds a component type through `haylen.nodes.ComponentTypes` of the [plugin contract](../tools/contract.md). Its components go on nodes, saves and prefabs by its name like the built-in types, such as `{"spinner2d": {"speed": 2}}` in the `components` of a node. The plugin registers the type of the values of one component with `haylen.core.Types`, and the properties marked `serialize` are the options of a component. The object of the type makes and destroys the values of each component, and the engine calls its `run` once for each tree in each phase that the type names, with the values of the components whose nodes are on and their nodes. Each node arrives as an object of the registered type `Node2D`, whose properties, such as `position`, `rotation`, `scale`, `color`, `visible`, `layer`, `worldPosition` and `worldRotation`, the plugin reads and writes through `haylen.core.Types`. A 3D type receives objects of the type `Node3D` the same way. The type answers `isAnimating` for an app that redraws on change, and it leaves with its owner, which takes its components off the nodes of every world.

<!-- example
class Spinner;
void example(const haylen::nodes::ComponentTypesClient& componentTypes, std::uint32_t spinType, Spinner& spinner, HaylenOwner owner)
-->
```cpp
#include <array>
#include <cstdint>
#include <deque>
#include <span>

#include "haylen/core/TypesClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/nodes/ComponentTypeProvider.hpp"
#include "haylen/nodes/ComponentTypesClient.hpp"

// Turns the node of each spinner at its speed in radians per second.
class Spinner final : public haylen::nodes::ComponentTypeProvider {
  public:
    struct Spin {
        double speed = 1.0;
    };

    Spinner(haylen::core::TypesClient typesClient, std::uint32_t spinType) noexcept : types(typesClient), type(spinType) {}

    HaylenInstance create(const haylen::nodes::ComponentTypeClient::Component&) override {
        spins.emplace_back();
        return {.type = type, .pointer = &spins.back()};
    }

    void run(haylen::nodes::Phase, const haylen::nodes::ComponentTypeClient::Batch& batch) override {
        for (std::size_t index = 0; index < batch.components.size(); ++index) {
            const HaylenInstance node = batch.nodes[index];
            const std::uint32_t rotation = types.findProperty(node.type, "rotation");
            const double speed = static_cast<const Spin*>(batch.components[index].pointer)->speed;
            const double turned = types.read(node, rotation).getNumber() + speed * batch.seconds;
            types.write(node, rotation, haylen::core::Variant::fromNumber(turned));
        }
    }

    bool isAnimating(std::span<const HaylenInstance> components) noexcept override {
        return !components.empty();
    }

  private:
    haylen::core::TypesClient types;
    std::uint32_t type = 0;
    std::deque<Spin> spins;
};

// In the start of the plugin, once the type of the values of a spinner is registered as "spinType", with the client "componentTypes" of the registry.
const std::array<std::uint32_t, 1> dimensions{2};
const std::array<std::uint32_t, 1> phases{static_cast<std::uint32_t>(haylen::nodes::Phase::Update)};
const HaylenHandle handle = componentTypes.add("spinner2d", {.type = spinType, .dimensions = dimensions, .phases = phases}, spinner.getClient(), owner);
```

The engine calls `destroy` once the component is gone, and its node too when the node goes. So `destroy` may change the tree, such as to destroy the parent of the node or to add a component to another one.

An editor lists the types that nodes take now, those of the engine, of plugins and of scripts, with `listTypes` of `haylen.nodes.ComponentTypes`, each with its registered type, its dimensions and its group, while `listKinds` of `haylen.ui.ComponentKinds` does the same for the kinds of the UI.

A type tells events too. It names them in the `events` of its description, and `emit` of `haylen.nodes.ComponentTypes` tells one of them for the component of a node, with a map of its fields. The hooks of scripts, `component:on` and the plugins that listen all hear it, as [events of components](../core/plugins.md#events-of-components) explains. This `run` tells that a spinner made a whole turn, for a type that names the event `turned`:

```cpp
#include "haylen/core/TypesClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/nodes/ComponentTypesClient.hpp"

void tellTurn(const haylen::nodes::ComponentTypesClient& componentTypes, const haylen::core::TypesClient& types, HaylenInstance node, std::int64_t turns) {
    const auto tree = static_cast<std::uint64_t>(types.read(node, types.findProperty(node.type, "tree")).getInteger());
    const auto key = static_cast<std::uint64_t>(types.read(node, types.findProperty(node.type, "key")).getInteger());
    componentTypes.emit(tree, key, "spinner2d", "turned", haylen::core::Variant::fromMap({{"turns", haylen::core::Variant::fromInteger(turns)}}));
}
```

A script adds its own component types with [`nodes.addComponentType`](../lua-api/nodes.md#nodesaddcomponenttypetype-options), whose values the engine keeps. Its hooks, such as `start`, `update` and `stop`, run for each component with a `self` of its own, or its one function `run` runs once for each phase with every node, as [component types of Lua](../3d/nodes.md#component-types-of-lua) explains for both dimensions.

### Drawings of components

A component type of a plugin that names the group `drawable2d` shows what the plugin draws, such as a character of a runtime of skeletons or an effect, between the sprites of the app. The plugin records a [draw list](../2d/graphics.md#draw-lists-of-plugins-of-any-language) in the space of the node and hands it to the component once with `setDrawing` of `haylen.graphics2d.Drawables2D`, by the values that its `create` makes. From then on the tree replays the list in the order of its nodes, under their transforms and colors, and no frame calls the plugin to draw. When what the component shows changes, such as in the setter of a property, the plugin clears the list and records it again, and the next draw shows it.

A drawing starts from `getDefaultDrawing` and holds these values:

- The field `list` is the list, or 0 for a component that shows nothing.
- The field `content` is the area that a pick of the tools and a [`pointer2d`](pointer.md) take, such as the body of a character without its shadow. An empty one takes neither.
- The field `drawn` is the area that the list paints, which the tree compares with the view to leave the component out. The engine works it out from the list, so a plugin gives it only for a list whose paths or streams move past what it recorded.
- The field `order` moves the component to another layer, depth or place of the sort than its node, and says how it takes light.

The engine calls `create` for every component that comes to life: one of a new node, of a copy, of a prefab and of a tree that [rolls back](#rolling-a-tree-back), and then hands the setters the values that the component takes. So a plugin that gives the drawing in `create` never leaves a hole, while `run` waits for the next phase, which a paused world or a node that is off does not have.

```cpp
#include "haylen/2d/graphics/DrawLists2DClient.hpp"
#include "haylen/2d/graphics/Drawables2DClient.hpp"
#include "haylen/contract/HaylenContract.h"

using haylen::graphics2d::Drawables2DClient;
using haylen::graphics2d::DrawLists2DClient;

// Gives the values that "create" just made their list, whose character stands with its feet at the node.
HaylenHandle showCharacter(const Drawables2DClient& drawables, const DrawLists2DClient& lists, HaylenInstance component, HaylenOwner owner) {
    Drawables2DClient::Drawing drawing = drawables.getDefaultDrawing();
    drawing.list = lists.create(owner, {.capacity = 32});
    drawing.content = {-24.0F, -96.0F, 48.0F, 96.0F};
    drawables.setDrawing(component, drawing);
    return drawing.list;
}
```

## Nodes from plugins

A plugin of any language makes, finds, moves and destroys nodes of 2D and 3D through `haylen.nodes.Trees` of the [plugin contract](../tools/contract.md). It names a tree and a node by their keys, which are whole numbers. The service `haylen.scenes.Scenes` gives the key of the tree of a scene, where the scene `0` is the one on top. The properties `tree` and `key` of the registered types `Node2D` and `Node3D` hold the keys of a node that a script hands over. A key never names another node: the key of a node that was destroyed fails with `stale`, and a key that the tree never gave fails with `notFound`.

The object of `getNode` holds what a node is, such as its `name`, `position` and `enabled`. The plugin reads and writes these properties through `haylen.core.Types`. The components of a node take their options and properties by the names that saved scenes use.

<!-- example
void example(const haylen::scenes::ScenesClient& scenes, const haylen::nodes::TreesClient& trees, const haylen::core::TypesClient& types)
-->
```cpp
#include <cstdint>

#include "haylen/core/TypesClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/TreesClient.hpp"
#include "haylen/scenes/ScenesClient.hpp"

// Adds a tank with a turret to the 2D tree of the scene on top and moves it, with the clients "scenes", "trees" and "types" of the plugin.
const std::uint64_t tree = scenes.getTree(0, 2);
const std::uint64_t tank = trees.add(tree, 0, "Tank");
const std::uint64_t turret = trees.add(tree, tank, "Turret");
const HaylenInstance node = trees.getNode(tree, tank);
types.write(node, types.findProperty(node.type, "position"), haylen::core::Variant::fromVec2({120.0F, 40.0F}));

// The turret hears the sounds of the scene, as a node with the component "listener2d" does.
trees.addComponent(tree, turret, "listener2d", haylen::core::Variant());
trees.setComponentProperty(tree, turret, "listener2d", "doppler", haylen::core::Variant::fromBool(false));

// A path finds a node again, and a node goes with everything under it.
if (trees.find(tree, 0, "Tank/Turret") == turret) {
    trees.destroy(tree, tank);
}
```

A plugin that moves many nodes in a frame, such as a flock, keeps their keys and one [data view](../platform/platform-bridge.md) of floats and moves them with `writeTransforms`. The floats of each node are its place under its parent: `x`, `y` and the rotation in 2D, and the position and the quaternion, seven floats, in 3D. The function `readWorldTransforms` reads where the nodes stand in the world in the same floats. The first call makes its room, and the next ones with as many nodes allocate no memory. The function `update` brings the places in the world up to date at once for a plugin that reads them in the same frame.

```cpp
trees.writeTransforms(tree, birds, places.handle());
trees.update(tree);
trees.readWorldTransforms(tree, birds, places.handle());
```

A node that jumps to a new place calls `resetInterpolation`, as [the smooth motion of the fixed step](#smooth-motion-of-the-fixed-step) explains. The function `listen` calls a plugin when a node is destroyed, changes its parent, gains or loses a child or turns on or off.

A plugin that needs nodes beside those of the scenes, such as those of a view that shows a small scene of its own, makes a world with `haylen.nodes.Worlds`. The world ends with its nodes once the plugin releases it or its owner ends. A paused world runs no component of its nodes. A plugin pauses only the worlds that it made, since a scene pauses its own world while another scene covers it. The function `fromInstance` shares a world that a script hands over, such as the world of its scene, and `getInstance` hands a world to a script, which receives it as the same object that `nodes.newWorld` makes.

<!-- example
#include "haylen/nodes/TreesClient.hpp"
void example(const haylen::nodes::WorldsClient& worlds, const haylen::nodes::TreesClient& trees, HaylenOwner owner)
-->
```cpp
#include "haylen/nodes/WorldsClient.hpp"

// A world of its own with one 3D node, with the clients "worlds" and "trees" and the owner of the plugin.
const HaylenHandle world = worlds.create(owner, {.paused = false});
const std::uint64_t stage = worlds.getTree(world, 3);
const std::uint64_t statue = trees.add(stage, 0, "Statue");
```

### Prefabs from plugins

A plugin builds prefabs through `haylen.nodes.Prefabs`. The path names a `.prefab` file, a model or any other asset that builds nodes. The function `instantiate` builds it at once and returns the key of its root. The function `instantiateAsync` builds it over many frames, as [large prefabs over frames](#large-prefabs-over-frames) explains, and returns a handle. Its callback always hears once how the build ended: `completed`, `failed` with a message, or `cancelled` when the plugin called `cancel`, its owner ended or the tree went away. A build that does not complete leaves no node.

<!-- example
struct CampPlugin {
    std::uint64_t camp = 0;
    void example(const haylen::nodes::PrefabsClient& prefabs, std::uint64_t tree, std::uint64_t place, HaylenOwner owner);
};
void CampPlugin::example(const haylen::nodes::PrefabsClient& prefabs, std::uint64_t tree, std::uint64_t place, HaylenOwner owner)
-->
```cpp
#include "haylen/core/ContractCallback.hpp"
#include "haylen/nodes/BuildOutcome.hpp"
#include "haylen/nodes/PrefabsClient.hpp"

// Builds a camp under the node "place", with the client "prefabs" and the owner of the plugin.
using Built = haylen::nodes::PrefabsClient::Built;
// clang-format off
const HaylenHandle build = prefabs.instantiateAsync(tree, {.path = "prefabs/camp.prefab", .parent = place}, owner, haylen::core::ContractCallback::make<Built>([this](const Built& built) {
    if (built.outcome == haylen::nodes::BuildOutcome::Completed) {
        camp = built.root;
    }
}));
// clang-format on
```

A plugin whose assets hold nodes, such as the levels of an editor of its own, adds a kind of prefab for its asset type through `haylen.nodes.PrefabKinds`. The kind answers the dimension of the nodes and builds them under the parent that it receives, as one root with everything else below it. Such an asset then works wherever a prefab works: descriptions name it in `prefab` and change its nodes, an instance saves only what it changed, and a file that changes in development reaches the next instances. The kind makes the same nodes in the same order every time, because the engine finds the nodes of each instance by their place. The guide of the plugins has [an example in C](../core/extending.md#nodes-of-a-scene).

## From C++

The same tree is `haylen::nodes2d::NodeTree2D` in `haylen/2d/nodes/NodeTree2D.hpp`. It derives from `haylen::nodes::NodeTree`, which holds what nodes of every dimension share: the hierarchy, names, tags, data, events, clones and components, as the [3D nodes guide](../3d/nodes.md#from-c) describes. The `nodes::World` of a scene, which `core::Scene::getWorld()` returns, holds the tree whose components the engine runs, which `getTree<nodes2d::NodeTree2D>()` gives, and `NodeTree2D::create()` makes a tree that nothing runs. Its `Node2D` handles derive from `nodes::Node` and watch the tree, so a handle reports `isValid()` as `false` once its node or its tree is gone.

- The struct `NodeProperties2D` describes a new node.
- The method `graphics2d::Graphics2DPlugin::drawTree` draws a tree into the open canvas through `graphics2d::NodeDrawer2D`, and its methods `setTexture`, `setFont`, `getSprite` and `setSprite` hand a component what code made.
- The class `animation2d::Animator2D` of `haylen/2d/animation/Animator2D.hpp` is the handle of an `animator2d` component, and its static `findPose` gives the pose that the animator of a node plays, which the `skeleton2d` component draws.
- The classes `nodes::NodeSerializer` and `nodes::Prefab` of `haylen/nodes/` read and write descriptions of both dimensions, and `nodes::NodesPlugin::instantiateAsync` builds a prefab over frames.
- A component type that a 2D node draws names the group `graphics2d::DrawablePool2D::kGroup`, and its pool derives from `graphics2d::DrawablePool2D`, which gives the drawer the bounds of each component at the world state of its node and draws it there. The bounds hold two areas. `drawn` is all that the component draws, with its glow, outline and shadow, and the drawer leaves the component out when it lies outside the view. `content` is the sprite or the block of text itself, which a pick takes. The drawer calls `flush` when the next node draws through another pool, so a pool joins neighboring components into one batch.
- A component type that takes part in the light of a lit canvas belongs to no group, and its pool derives from `graphics2d::LitPool2D`, whose `draw` the drawer calls for each visible node of a lit canvas alone, with the area that the canvas shows.

```cpp
#include <memory>

#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/nodes/NodesPlugin.hpp"

class Garage final : public haylen::core::Scene {
  public:
    void enter(haylen::core::Engine& engine, const haylen::core::Variant&) override {
        haylen::nodes::NodesPlugin& nodes = engine.getService<haylen::nodes::NodesPlugin>();
        tree = getWorld()->getTree<haylen::nodes2d::NodeTree2D>();
        const haylen::nodes2d::Node2D tank = tree->add({.name = "tank", .position = {400.0F, 300.0F}});
        turret = tank.add({.name = "turret", .position = {0.0F, -8.0F}});
        static_cast<void>(turret.addComponent(nodes.getComponentTypes().find("text2d"), {{"text", "Turret"}}));
    }

    void update(haylen::core::Engine&, float deltaSeconds) override {
        turret.setRotation(turret.getRotation() + deltaSeconds);
    }

    void render(haylen::core::Engine& engine) override {
        engine.getService<haylen::graphics2d::Renderer2D>().beginWorld(camera);
        static_cast<void>(engine.getService<haylen::graphics2d::Graphics2DPlugin>().drawTree(*tree));
    }

  private:
    std::shared_ptr<haylen::nodes2d::NodeTree2D> tree;
    haylen::nodes2d::Node2D turret;
    haylen::graphics2d::Camera2D camera;
};
```
