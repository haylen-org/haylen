# 📖 `haylen.nodes2d`

The module `haylen.nodes2d` keeps retained trees of 2D nodes, for objects made of parts that move together. The [nodes guide](../2d/nodes.md) explains how a tree works, when to use one and how nodes work with components, tweens, animation and particles. The descriptions, prefabs and components that trees of both dimensions share belong to [`haylen.nodes`](nodes.md).

```lua
local nodes2d = require('haylen.nodes2d')
```

## Functions

The module has these functions. Each one is described in the section of what it makes.

| Function | Returns | Section |
| --- | --- | --- |
| [`nodes2d.tree(world)`](#nodes2dtreeworld) | The 2D tree of a world | [NodeTree2D](#nodetree2d) |

### Descriptions of 2D nodes

A [description](nodes.md#descriptions) of 2D nodes names the `dimension` `2` at its root, and its nodes take these keys of their local state, besides the keys that every description takes:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `x`, `y` | number | `0` | The position relative to the parent. |
| `rotation` | number | `0` | The rotation in radians. |
| `scaleX`, `scaleY` | number | `1` | The scale. |
| `color` | color | `'#FFFFFFFF'` | The color, which multiplies the colors of the descendants. |
| `visible` | boolean | `true` | Whether the node and its descendants show. |
| `layer` | integer | `0` | Added to the layers of the ancestors. |
| `depth`, `sortOffset` | number | `0` | Added to the depth and the sort offset of what the node shows. |
| `interpolate` | boolean | `false` | Whether the frames draw the node between the fixed steps, for a node that `fixedUpdate` moves, as [smooth motion of the fixed step](../2d/nodes.md#smooth-motion-of-the-fixed-step) explains. |

```json
{
    "dimension": 2,
    "name": "tank",
    "components": {"sprite2d": {"texture": "units/tank.png", "filter": "linear", "pivot": [0.5, 0.7]}},
    "children": [
        {"name": "turret", "y": -8, "components": {"sprite2d": {"texture": "units/turret.png", "filter": "linear", "pivot": [0.2, 0.5]}}},
        {"name": "label", "y": -60, "components": {"text2d": {"text": "Tank", "size": 18, "anchor": [0.5, 1]}}},
        {"name": "smoke", "x": -30, "components": {"particles2d": {"effect": "effects/smoke.particles2d"}}}
    ]
}
```

### Components of 2D nodes

The engine registers these [component types](nodes.md#component) for 2D nodes. The first five belong to the group `drawable2d` of what a node shows, so a node holds at most one of them. A texture, a font and an effect load by their package paths, and the functions of [`haylen.graphics2d`](graphics2d.md#components-of-nodes) and [`haylen.particles2d`](particles2d.md#particles-of-nodes) hand a component what code made.

#### sprite2d

A sprite placed at its node, whose world transform turns, scales and moves it, whose world color multiplies its color and whose world layer adds to its own.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `texture` | string | `''` | The package path of the texture, empty for a texture that code gave. |
| `filter`, `wrap` | string or nil, string | `nil`, `'clamp'` | The filter and the wrap of the texture. A `filter` of `nil` is the filter of the app. |
| `source` | Vec4 | all of the texture | The `x`, `y`, `width` and `height` in texture pixels, all of the texture when its size is `0`. |
| `position` | Vec2 | `(0, 0)` | The offset of the sprite in its node. |
| `size` | Vec2 | the size of the source | The size, the size of the source when it is `0`. |
| `scale` | Vec2 | `(1, 1)` | The scale in its node. |
| `pivot` | Vec2 | `(0.5, 0.5)` | The point of the sprite at its position, from `0` to `1`. |
| `rotation` | number | `0` | The rotation in its node, in radians. |
| `color`, `flash` | color | white, transparent | The color, and the color that the sprite flashes toward. |
| `flipHorizontal`, `flipVertical` | boolean | `false` | Whether the sprite mirrors. |
| `layer` | integer | `0` | The layer, which the world layer of the node adds to. |

#### text2d

A block of text in a font at its node, whose world color multiplies the colors of the text, its outline and its shadow. The properties have the meanings of the [text style](graphics2d.md#graphics2ddrawtextfont-text-x-y-style).

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `font` | string | `''` | The package path of the font, which draws what it lacks with the fonts of the system, or `''` for the family `default`. |
| `text` | string | `''` | The text. |
| `size` | number | `32` | The size of the font. |
| `color`, `outlineColor`, `shadowColor` | color | white, black, transparent | The colors of the text, its outline and its shadow. |
| `outlineWidth`, `shadowBlur` | number | `0` | The width of the outline and the blur of the shadow. |
| `shadowOffset` | Vec2 | `(0, 0)` | The offset of the shadow. |
| `align` | string | `'start'` | The alignment of the lines. |
| `maxWidth`, `maxHeight` | number | `0` | The box that the text wraps and fits in, none for `0`. |
| `minScale` | number | `1` | The smallest scale that fits the text into its box. |
| `wrap` | boolean | `true` | Whether the text wraps at `maxWidth`. |
| `lineSpacing` | number | `1.2` | The spacing of the lines. |
| `lineHeight` | string | `'natural'` | The height of the lines, `'natural'` or `'uniform'`. |
| `anchor` | Vec2 | `(0, 0)` | The point of the block at the node, from `0` to `1`. |
| `layer` | integer | `0` | The layer, which the world layer of the node adds to. |

#### frame2d

A nine-slice frame of a size around its pivot, whose pieces turn and scale with its node. A size below `0` or a border scale that is not positive raises `A frame component needs a size of at least 0 and a positive border scale.`, borders that do not fit the source raise the error of [`graphics2d.newNineSlice`](graphics2d.md#nineslice2d), and pieces that are not nine raise `The pieces of a frame component are nine rectangles, row by row from the top-left corner.`.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `texture` | string | `''` | The package path of the texture, empty for a texture that code gave. |
| `filter`, `wrap` | string or nil, string | `nil`, `'clamp'` | The filter and the wrap of the texture. A `filter` of `nil` is the filter of the app. |
| `source` | Vec4 | all of the texture | The part of the texture that the borders cut. |
| `borders` | Vec4 | `(0, 0, 0, 0)` | The `left`, `top`, `right` and `bottom` borders in texture pixels. |
| `pieces` | list of Vec4 | `{}` | Nine rectangles of `x`, `y`, `width` and `height`, row by row from the top-left corner, such as the pieces that an atlas packs apart, which take the place of `source` and `borders` when the list is not empty. |
| `fill` | string | `'stretch'` | How the middle fills, `'stretch'` or `'tile'`. |
| `size` | Vec2 | `(0, 0)` | The size of the frame. |
| `pivot` | Vec2 | `(0.5, 0.5)` | The point of the frame at its node. |
| `color` | color | white | The color. |
| `borderScale` | number | `1` | The scale of the borders. |
| `layer` | integer | `0` | The layer, which the world layer of the node adds to. |

#### skeleton2d

Draws the pose of the [`animator2d`](#animator2d) of its node in the space of the node, whose world transform turns, scales and moves it, whose world color multiplies its color and whose world layer adds to its own. A node without an animator, or with one without a skeleton, draws nothing.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `color` | color | white | Multiplies the color of every slot. |
| `layer` | integer | `0` | The layer, which the world layer of the node adds to. |

#### particles2d

The particles of an effect or of one emitter, born at the place of their node, turned, scaled and mirrored with it, which advance after the scenes update while their node is on. The draw leaves them out while all of them lie outside the view, wherever their node is. A clone of the node plays particles of its own.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `effect` | string | `''` | The package path of the `.particles2d` effect file, empty for particles that code gave. |
| `pauseOffscreen` | boolean | `true` | Whether endless particles pause while no view shows them, as [Particles that nobody sees](../2d/particles.md#particles-that-nobody-sees) explains. With `false` they always run. |

#### light2d

A light at its node, which `tree:draw()` draws into a [lit canvas](../2d/lighting.md#a-lit-canvas) and leaves out of any other canvas. The world transform of the node places and turns it, the size of the world scale stretches it, and the world color of the node multiplies its color. A node keeps its light next to what it shows, such as a torch with its sprite. A light whose reach is outside the view is left out. The properties have the meanings of a [`Light2D`](lighting2d.md#light2d), and a value out of its range raises the errors of a [`Light2D`](lighting2d.md#errors).

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `type` | string | `'point'` | `'point'`, `'spot'` or `'directional'`. |
| `color` | color | white | The color. |
| `intensity` | number | `1` | How strong the light is. |
| `radius` | number | `160` | How far a point or spot light reaches, in units of the node. |
| `innerConeAngle`, `outerConeAngle` | number | `0.25`, `0.5` | The angles from the direction of a spot light where it is full and where it ends, in radians. |
| `height` | number | `0` | The height above the surface, for normal maps. |
| `texture` | string | `''` | The package path of the texture that shapes the light, empty for one that code gave with [`graphics2d.setTexture`](graphics2d.md#graphics2dsettexturecomponent-texture) or for none. |
| `filter`, `wrap` | string | `'linear'`, `'clamp'` | The filter and the wrap of the texture. |
| `blend` | string | `'add'` | How the light joins the ones before it. |
| `itemMask` | integer | `1` | The draws that the light reaches, by their light mask. |
| `layerMin`, `layerMax` | integer | every layer | The layers of the draws that the light reaches. |
| `castsShadows` | boolean | `false` | Whether occluders block the light. |
| `shadowFilter`, `shadowSmoothness` | string, number | `'none'`, `0` | How soft the edges of the shadows are. |
| `shadowColor` | color | black | The light that shadowed points still get. |
| `shadowMask` | integer | `1` | The occluders that block the light, by their mask. |
| `visible` | boolean | `true` | Whether the light shines. |

#### occluder2d

An outline that blocks the lights with `castsShadows` of the lit canvas that `tree:draw()` draws into. It moves, turns, scales and mirrors with its node, so nothing copies the place of the node to it. An occluder without points blocks nothing, and too few points raise `An occluder needs at least 2 points, and 3 when it is closed.`.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `points` | list of Vec2 | `{}` | The points of the outline in the space of the node. |
| `closed` | boolean | `true` | Whether an edge joins the last point to the first one. |
| `cull` | string | `'disabled'` | The edges that cast no shadow, as in an [`Occluder2D`](lighting2d.md#occluder2d). |
| `mask` | integer | `1` | The lights that the occluder blocks, by their `shadowMask`. |

The occluders of visible nodes always draw, also outside the view, because a wall outside the view still shades what the view shows. So the count of drawn components does not fall for them.

```lua
local graphics2d = require('haylen.graphics2d')
local nodes2d = require('haylen.nodes2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local tree, hero

scene.push({
    enter = function(self)
        tree = nodes2d.tree(scene.world(self))
        hero = tree:add({name = 'hero', components = {sprite2d = {texture = 'units/knight.png'}}})
        hero:add({name = 'torch', x = 14, y = -10, components = {light2d = {radius = 260, color = '#FFFFC080', castsShadows = true}}})
        tree:add({name = 'wall', x = 120, components = {occluder2d = {points = {{-20, -60}, {20, -60}, {20, 60}, {-20, 60}}}}})
    end,
    update = function(self, dt)
        hero.x = hero.x + 20 * dt
    end,
    render = function(self)
        graphics2d.beginWorld(camera, {ambientLight = '#FF141824'})
        graphics2d.drawRect({-600, -400, 1200, 800}, '#FF6A6A62', {layer = -1})
        tree:draw()
    end,
})
```

#### pointer2d

Hears the pointers over what its node and the nodes below it draw, up to those with a `pointer2d` of their own, as the [guide of pointers over nodes](../2d/pointer.md) explains. The function [`graphics2d.pointer`](graphics2d.md#graphics2dpointercomponent) returns the [`Pointer2D`](graphics2d.md#pointer2d) that tells its events.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `interactive` | boolean | `true` | Whether it hears pointers. While it is `false`, the nearest `pointer2d` above it hears them. |
| `capture` | boolean | `false` | Whether it keeps the pointer from the gameplay, which a component that drags or pinches does by itself. |
| `shape` | string | `'content'` | What a pointer meets: `'content'`, what the nodes draw, `'rect'` or `'circle'` around the `offset`, or `'body'`, the shapes of the `body2d` of the node. |
| `offset` | Vec2 | `(0, 0)` | The middle of the rectangle or the circle, in the space of the node. |
| `size` | Vec2 | `(32, 32)` | The size of the rectangle, whose `x` is the diameter of the circle. |
| `drag` | string | `'none'` | How a drag moves the node: `'none'`, `'view'`, wherever the pointer goes, or `'axis'`, along `direction`. The left button of the mouse, a finger and a pen drag. |
| `direction` | Vec2 | `(1, 0)` | The axis of a drag, of any length above 0. |
| `space` | string | `'world'` | Whether `direction` is one of the `'world'` or of the node as the drag starts, `'local'`. |
| `snap` | number | `0` | The steps of a drag in units of the world, or 0 for none. |
| `moves` | boolean | `true` | Whether a drag moves the node, or only tells how far it travelled. |
| `pinch` | boolean | `false` | Whether two fingers pinch it. |

A `direction` without a length raises `The direction of a "pointer2d" component must be a finite vector with a length.`, a `snap` below 0 raises `The "snap" of a "pointer2d" component must be a finite number of units of 0 or more.`, a `size` of 0 or less raises `The "size" of a "pointer2d" component must be a finite vector above 0 on both axes.`, and an `offset` that is not finite raises `The "offset" of a "pointer2d" component must be a finite vector.`.

#### listener2d

Places the listener of the audio at the world position of its node after the scenes update, with its right along the world rotation of the node, where a node that a negative scale mirrors keeps left and right as they were, whichever mixer the app plays through. A tree places the listener from one node in a frame, the first whose listener is on. The engine registers it when the app has audio.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `doppler` | boolean | `true` | Whether the listener measures the speed of its node for the Doppler effect. |

```lua
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')

local nodesWorld = nodes.newWorld()
local tree = nodes2d.tree(nodesWorld)
local hero = tree:add({name = 'hero', x = 200, y = 300, components = {listener2d = {}}})
local sword = hero:add({name = 'sword', x = 24, components = {sprite2d = {texture = 'items/sword.png', pivot = {0, 0.5}}}})
sword:component('sprite2d'):set('flipHorizontal', true)
```

#### body2d

A rigid body of 2D physics at its node, which builds in the physics world of the world of its tree and moves its node or follows it. The engine registers it with the 2D physics, and [`haylen.physics2d`](physics2d.md#the-body2d-component) lists its properties and finds the body that it built.

#### animator2d

An animator of the clips of a skeleton at its node, which poses the pose that the [`skeleton2d`](#skeleton2d) of the node draws in the update phase of the tree. The engine registers it with the 2D animation, and [`haylen.animation2d`](animation2d.md#animator2d) lists its properties and its handle, which plays clips and layers.

## NodeTree2D

A `NodeTree2D` holds the 2D nodes of a [`World`](nodes.md#world), which [`nodes2d.tree`](#nodes2dtreeworld) returns. The engine runs its components and updates it after the scenes update. Two tree values compare equal with `==` when they refer to the same tree. A tree is a part of [`snapshots.add`](snapshots.md#snapshotsaddname-part-options), as [rolling a tree back](../2d/nodes.md#rolling-a-tree-back) explains.

### nodes2d.tree(world)

Returns the [`NodeTree2D`](#nodetree2d) of the [`World`](nodes.md#world) `world`, which the world makes empty the first time it is asked for, so every call returns the same tree. Its components run while the world is not paused, its bodies build in the 2D physics world of the same world. The tree ends with its world, and a destroyed world raises the sentence of [`World`](nodes.md#world).

```lua
local graphics2d = require('haylen.graphics2d')
local m = require('haylen.math')
local nodes2d = require('haylen.nodes2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local tree, tank, turret

scene.push({
    enter = function(self)
        tree = nodes2d.tree(scene.world(self))
        tank = tree:add({name = 'tank', components = {sprite2d = {texture = 'units/tank.png'}}})
        turret = tank:add({name = 'turret', x = 10, components = {sprite2d = {texture = 'units/turret.png', pivot = {0, 0.5}}}})
    end,
    update = function(self, dt)
        tank.rotation = tank.rotation + dt * 0.3
        turret.rotation = turret.rotation - dt
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        tree:draw()
        local tip = turret:toWorld(m.vec2(60, 0))
        graphics2d.drawCircle(tip.x, tip.y, 4, '#FFFFFF40')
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

Adds a node at the root, after the roots the tree already has, and returns its [`Node2D`](#node2d). The table `properties` takes these keys, all optional:

| Key | Type | Meaning |
| --- | --- | --- |
| `name`, `x`, `y`, `rotation`, `scaleX`, `scaleY`, `color`, `visible`, `layer`, `depth`, `sortOffset`, `interpolate` | | The local state, as in a [description](#descriptions-of-2d-nodes). |
| `enabled` | boolean | Whether the node and its descendants are on, `true` by default. |
| `tags` | list of strings | The tags of the node, which [`tree:findTagged`](#treefindtaggedtag) finds. |
| `components` | table | The options of each [component](#components-of-2d-nodes) by the name of its type. |
| `data` | table | The table that [`node.data`](#node2d) returns. |
| `children` | list | Properties tables of children, added in order. |

These errors can come up:

- Any other key raises `Unknown option "<key>".`
- A number or a color that is not finite raises the sentence of [`Node2D`](#node2d) with the path of the node that would join, and the node is not added.
- A component that the node cannot take raises the errors of [`node:addComponent`](nodes.md#nodeaddcomponenttype-options), and the node is not added.
- A tree holds at most 16,777,216 nodes, and one more raises `A node tree holds at most 16777216 nodes.`

```lua
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')

local nodesWorld = nodes.newWorld()
local tree = nodes2d.tree(nodesWorld)
local unit = tree:add({
    name = 'knight',
    x = 300,
    y = 200,
    tags = {'unit'},
    components = {sprite2d = {texture = 'units/knight.png', pivot = {0.5, 1}}},
    data = {health = 10},
    children = {
        {name = 'bar', y = -90, components = {frame2d = {texture = 'ui/panel.png', borders = {12, 12, 12, 12}, size = {64, 14}}}},
        {name = 'name', y = -110, components = {text2d = {text = 'Knight', size = 18, anchor = {0.5, 1}}}},
        {name = 'dust', components = {particles2d = {effect = 'effects/dust.particles2d'}}},
    },
})
print(unit.data.health, tree.size)
```

### tree:load(description, options)

Builds a node and its descendants from a [description](nodes.md#descriptions) whose `dimension` is `2`, as [`tree:load`](nodes.md#treeloaddescription-options) of `haylen.nodes` describes.

### tree:instantiate(prefab, options)

Builds the subtree of a [`Prefab`](nodes.md#prefab) of 2D nodes, as [`tree:instantiate`](nodes.md#treeinstantiateprefab-options) of `haylen.nodes` describes.

### tree:instantiateAsync(prefab, options)

Builds the subtree of a [`Prefab`](nodes.md#prefab) of 2D nodes over frames and returns a promise of its root, as [`tree:instantiateAsync`](nodes.md#treeinstantiateasyncprefab-options) of `haylen.nodes` describes.

### tree:find(path)

Returns the node at a path of names from the roots, separated by slashes, such as `'tank/turret'`, or `nil` when no node has that path.

### tree:findByKey(key)

Returns the node whose `key` is the number, or `nil` once that node is gone, such as a node that an app keeps by its key in a save or a message.

### tree:findTagged(tag)

Returns a list of every node with the tag, in no particular order, or an empty list.

### tree:roots()

Returns the nodes at the root, in order.

```lua
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')

local nodesWorld = nodes.newWorld()
local tree = nodes2d.tree(nodesWorld)
local key = tree:add({name = 'tank', tags = {'vehicle'}, children = {{name = 'turret'}}}).key
tree:add({name = 'sky'})
print(tree:find('tank/turret').path, tree:findByKey(key).name, #tree:findTagged('vehicle'), #tree:roots())
```

### tree:update()

Computes the world state of every node whose local state changed, and of its descendants, on the worker threads of the job system when 4096 nodes or more changed. The engine runs it for every tree after the scenes update, and reads of world state and draws are current without it, so a call suits a scene that moves many nodes and reads them in the same update.

### tree:draw()

Draws every visible node into the open canvas, parents before their children, through the component of the group `drawable2d` of each node, and leaves out the nodes whose bounds lie outside [the area that the draw may show](graphics2d.md#graphics2ddrawbounds). It returns how many components it drew and how many it left out. Wrap it in [`graphics2d.pushLayerOffset`](graphics2d.md#graphics2dpushlayeroffsetoffset) to raise the whole tree above other draws.

```lua
local graphics2d = require('haylen.graphics2d')
local nodes2d = require('haylen.nodes2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local tree

scene.push({
    enter = function(self)
        tree = nodes2d.tree(scene.world(self))
        tree:add({components = {text2d = {text = 'Hello'}}})
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        graphics2d.pushLayerOffset(10)
        local drawn, culled = tree:draw()
        graphics2d.popLayerOffset()
        print(drawn, culled)
    end,
})
```

### tree:clear()

Destroys every node, deepest first, and calls their listeners. The nodes that a listener adds meanwhile go too, without an event.

### tree:on(event, listener, options)

Listens to the event `'destroyed'` of every node of the tree, which calls the listener with each node right before it goes, descendants before their parents and before the listeners of the node itself, and returns a `Connection`. The optional table `options` takes `owner`, which ends the listener with its owner. Without one, the listener takes the default owner. Another event raises `The node tree has no event "<event>". Its only event is "destroyed".`.

```lua
local nodes2d = require('haylen.nodes2d')
local scene = require('haylen.scene')

local tree

scene.push({
    enter = function(self)
        tree = nodes2d.tree(scene.world(self))
        tree:add({name = 'crate', children = {{name = 'lid'}}})
        tree:on('destroyed', function(node) print(node.path .. ' is gone.') end, {owner = self})
        tree:clear()
    end,
})
```

### tree:newNodeList(nodes)

Returns a new [`NodeList2D`](#nodelist2d) of the tree, filled with the nodes of the Lua array `nodes` in order, or empty without it. The calls `tree:writeTransforms` and `tree:readWorldTransforms` take such a list, which they read in place, so moving thousands of nodes walks no Lua table and allocates nothing.

```lua
local units = tree:newNodeList()
units:add(tree:add({}))
```

### tree:writeTransforms(nodes, buffer, first)

Sets the `x`, `y` and `rotation` of each node of the [`NodeList2D`](#nodelist2d) `nodes` from three values of the [`FloatBuffer`](collections.md#float-buffers), in order, from the position `first`, 1 unless the call names another. It moves many nodes in one call.

- A list of another tree raises `This list of nodes belongs to another 2D node tree.`, and a node of the list that was destroyed raises `The node was destroyed.`, and a place that is not finite raises the sentence of [`Node2D`](#node2d), before any node moves.
- A buffer without three values for each node from `first` raises `The transforms of 2D nodes take three floats for each node: x, y and rotation.`.
- A `first` outside the buffer raises an error about that argument.

### tree:readWorldTransforms(nodes, buffer, first)

Copies the world position and rotation of each node of the list into three values of the buffer, in the layout of [`tree:writeTransforms`](#treewritetransformsnodes-buffer-first), with its errors.

```lua
local collections = require('haylen.collections')
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')

local nodesWorld = nodes.newWorld()
local tree = nodes2d.tree(nodesWorld)
local units = tree:newNodeList()
for index = 1, 100 do
    units:add(tree:add({}))
end
local places = collections.newFloatBuffer(300)
for index = 1, 100 do
    places[index * 3 - 2] = index * 20
end
tree:writeTransforms(units, places)
local world = collections.newFloatBuffer(300)
tree:readWorldTransforms(units, world)
print(world[298])
```

## NodeList2D

A `NodeList2D`, named `haylen.NodeList2D` in messages, is an ordered list of nodes of one tree, which [`tree:newNodeList`](#treenewnodelistnodes) makes. The engine reads it in place, so `tree:writeTransforms` and `tree:readWorldTransforms` walk no Lua table and a frame that moves thousands of nodes runs no Lua for each one. A list reads like a Lua array, and `ipairs` walks it.

| Member | Meaning |
| --- | --- |
| `list[index]` | The node at the position, or `nil` past the ends. |
| `#list` | The number of nodes. |
| `list[index] = node` | Replaces the node at the position, or adds one at `#list + 1`. |
| `list:add(node)` | Adds the node after the last one. |
| `list:remove(index)` | Takes the node at the position out, or the last one without a position, moves the later ones down and returns it. |
| `list:clear()` | Takes every node out. |

- A node of another tree raises `This 2D node belongs to another 2D node tree.`.
- A node that was destroyed raises `The 2D node was destroyed.` when it joins. A node that the list holds when it is destroyed stays in the list until the app takes it out, and the calls that read the list raise `The node was destroyed.` for it.
- A position outside `1` to `#list + 1` raises `The list holds <count> values, so a value goes at a position from 1 to <count + 1>.`, and `nil` raises `A list holds no nil. Take a value out with "remove".`.
- A position that `remove` does not hold raises `The list holds <count> values, so it has no position <index> to remove.`, and an empty list raises `The list is empty, so it has nothing to remove.`.

```lua
local units = tree:newNodeList()
for index = 1, 10 do
    units:add(tree:add({}))
end
units:remove():destroy() -- Takes the last node out and destroys it.
```

## Node2D

A `Node2D` is a handle to a node of a tree, which `tree:add`, `node:add`, `tree:find` and the other functions of a tree return. It keeps its tree alive. Every member of a destroyed node raises `The node was destroyed.`, except `valid`. Two node values compare equal with `==` when they refer to the same node.

### Properties

The properties `position`, `x`, `y`, `rotation`, `scale`, `scaleX`, `scaleY`, `color`, `depth`, `worldPosition` and `worldRotation` are native properties, so [tweens](tween.md) animate them without running Lua. The world properties are always current: a read first computes what changed.

A node holds finite numbers alone, so a value such as `0 / 0` or `math.huge` raises an error at the line that writes it, which names the node, the property and the value, such as `The property "position" of the node "tank/gun" takes finite numbers, while it was given (nan, 1.5).`, and the node keeps the value that it has.

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `name` | string | read and write | The name in paths. |
| `x`, `y`, `rotation`, `scaleX`, `scaleY` | number | read and write | The local transform. |
| `position`, `scale` | Vec2 | read and write | The local position and scale. |
| `color` | Color | read and write | The local color. |
| `visible` | boolean | read and write | Whether the node and its descendants show. |
| `enabled` | boolean | read and write | Whether the node and its descendants are on. A node that is off is hidden too, and its components rest. |
| `layer` | integer | read and write | Added to the layers of the ancestors. |
| `depth`, `sortOffset` | number | read and write | Added to the depth and the sort offset of what the node shows. |
| `interpolate` | boolean | read and write | Whether the frames draw the node between the fixed steps, as [smooth motion of the fixed step](../2d/nodes.md#smooth-motion-of-the-fixed-step) explains. The local transform always holds what the step gave it. |
| `worldTransform` | Transform2D | read | The transform that places the node in the world. |
| `worldPosition` | Vec2 | read and write | The position in the world. |
| `worldRotation` | number | read and write | The rotation in the world. |
| `worldScale` | Vec2 | read | The scales of the chain combined. |
| `worldColor`, `worldLayer`, `worldVisible`, `worldEnabled` | Color, integer, boolean, boolean | read | The state that the node inherits. |
| `parent` | Node2D or nil | read | The parent, or `nil` at the root. The method [`node:reparent`](#nodereparentparent-options) moves the node under another parent. |
| `childCount` | integer | read | The number of children. |
| `path` | string | read | The names from the root, such as `'tank/turret'`. |
| `tags` | list of strings | read | The tags of the node. |
| `data` | table | read | A table for the app, the same for every handle of the node, which goes with the node. |
| `key` | integer | read | A number that names the node among every node its tree has held. |
| `valid` | boolean | read | Whether the node exists. |

```lua
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')
local tween = require('haylen.tween')

local nodesWorld = nodes.newWorld()
local tree = nodes2d.tree(nodesWorld)
local door = tree:add({name = 'door', components = {text2d = {text = 'Door'}}})
door.data.locked = true
local hinge = door:add({name = 'hinge', x = -20, depth = 1, sortOffset = 4})
hinge.position = {-24, 0}
hinge.scaleX, hinge.scaleY = 1, 2
hinge.layer = 1
print(hinge.worldColor, hinge.worldLayer, hinge.worldVisible, hinge.worldPosition)
tween.to(door, 0.5, {x = 120, color = '#FFFFC040'})
print(door.data.locked, door.valid, door.key)
```

### node:add(properties)

Adds a child after the children the node already has, with the keys of [`tree:add`](#treeaddproperties), and returns it. A node of a tree of 3D nodes raises `This "add" builds nodes of 2D, so it needs a tree or a node of that dimension.`.

### node:find(path)

Returns the descendant at a path of names below the node, or `nil`.

### node:children()

Returns the children of the node, in order.

```lua
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')

local nodesWorld = nodes.newWorld()
local tree = nodes2d.tree(nodesWorld)
local menu = tree:add({name = 'menu', children = {{name = 'play'}, {name = 'quit'}}})
print(menu:find('quit').name, #menu:children(), menu.childCount)
```

### node:reparent(parent, options)

Moves the node and its subtree under `parent`, a node of the same tree, or to the root with `nil`, after the children the parent has. Under the parent that it has, it becomes the last child without an event. The node keeps its local transform, so it takes the same place relative to its new parent, unless the optional table `options` sets `keepWorld`, which keeps the place of the node in the world instead. A move under itself or one of its descendants raises `A node cannot move under itself or under one of its descendants.` before anything changes.

### node:clone(options)

Copies the node and its descendants with their names, local state, flags, tags, data and components, and returns the copy of the node. The copy goes under the parent of the node unless the optional table `options` names another `parent`, a node of the tree or `false` for the root. Listeners are not copied.

### node:addTag(tag)

Adds the tag to the node. A tag the node has already changes nothing.

### node:removeTag(tag)

Removes the tag from the node. A tag the node lacks changes nothing.

### node:hasTag(tag)

Returns whether the node has the tag.

### node:toWorld(point)

Returns the `Vec2` of the world where a point of the node lies, through its world transform.

### node:toLocal(point)

Returns the point of the node at a `Vec2` of the world. A node whose world transform squashes the plane flat, such as one with a scale of zero, has no inside, and the call raises `The transform has no inverse, because it squashes the plane flat and its determinant is zero.`.

```lua
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')

local nodesWorld = nodes.newWorld()
local tree = nodes2d.tree(nodesWorld)
local base = tree:add({x = 100, rotation = math.pi / 2})
local tip = base:add({x = 50})
print(tip:toWorld(m.vec2(0, 0)))
print(tip:toLocal(m.vec2(100, 50)))
print(tip.worldTransform:apply(m.vec2(0, 0)))
```

### node:save()

Returns the [description](nodes.md#descriptions) of the node and its descendants, as [`node:save`](nodes.md#nodesave) of `haylen.nodes` describes.

### Components of a node

The methods `node:addComponent`, `node:component`, `node:components`, `node:removeComponent`, `node:saveComponents` and `node:loadComponents` add, find, remove, save and load the [components](nodes.md#component) of a node, as `haylen.nodes` describes.

### node:resetInterpolation()

Draws a node with `interpolate` where it stands until the next fixed step begins, for a step that puts the node somewhere else instead of moving it there. It does nothing for a node without `interpolate`.

### node:destroy()

Destroys the node and its descendants, deepest first, and calls their listeners. The nodes that a listener adds under it meanwhile go with it, without an event.

### node:on(event, listener, options)

Listens to an event of the node and returns a `Connection`, as [`node:on`](nodes3d.md#nodeonevent-listener-options) of 3D nodes describes with its events: `destroyed`, `parentChanged`, `childAdded`, `childRemoved` and `enabledChanged`. The optional table `options` takes `owner`, which ends the listener with its owner.

```lua
local nodes2d = require('haylen.nodes2d')
local scene = require('haylen.scene')

local tree, crate

scene.push({
    enter = function(self)
        tree = nodes2d.tree(scene.world(self))
        crate = tree:add({name = 'crate', children = {{name = 'lid'}}})
        crate:on('destroyed', function(node) print(node.name .. ' broke.') end, {owner = self})
        crate:destroy()
    end,
})
```

### Animating nodes

A sprite animator that [`animation2d.newSpriteAnimator(component)`](animation2d.md#animation2dnewspriteanimatorsprite) makes for a `sprite2d` component shows its frames on the sprite of the component, and the [`animator2d`](#animator2d) component plays the clips of a skeleton that the `skeleton2d` component of its node draws.

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local nodes2d = require('haylen.nodes2d')
local scene = require('haylen.scene')

local sheet = assets.texture('units/warrior.png')
local tree, warrior, animator

scene.push({
    enter = function(self)
        tree = nodes2d.tree(scene.world(self))
        warrior = tree:add({components = {sprite2d = {texture = 'units/warrior.png'}}})
        animator = animation2d.newSpriteAnimator(warrior:component('sprite2d'))
        animator:add('run', animation2d.fromGrid(sheet, {frameWidth = 32, frameHeight = 32, framesPerSecond = 12}))
        animator:play('run')
    end,
    update = function(self, dt)
        animator:update(dt)
    end,
})
```

## Errors

| Message | Cause |
| --- | --- |
| `A frame component needs a size of at least 0 and a positive border scale.` | Raised by [frame2d](#frame2d), as its section explains. |
| `The pieces of a frame component are nine rectangles, row by row from the top-left corner.` | Raised by [frame2d](#frame2d), as its section explains. |
| `Unknown option "<key>".` | Raised by `tree:add`, as its section explains. |
| `The property "<property>" of the node "<path>" takes finite numbers, while it was given <values>.` | Raised by the properties of a [`Node2D`](#node2d), `tree:add` and `tree:writeTransforms` for a value that is not finite. A property of one number reads `takes a finite number` and a color reads `takes a color of finite numbers`. |
| `A node tree holds at most 16777216 nodes.` | Raised by `tree:add`, as its section explains. |
| `The node tree has no event "<event>". Its only event is "destroyed".` | Raised by `tree:on`, as its section explains. |
| `The node was destroyed.` | Raised by `tree:writeTransforms`, as its section explains. |
| `This list of nodes belongs to another 2D node tree.` | Raised by `tree:writeTransforms` and `tree:readWorldTransforms`, as their section explains. |
| `This 2D node belongs to another 2D node tree.` | Raised when a node joins a `NodeList2D`, as its section explains. |
| `The 2D node was destroyed.` | Raised when a destroyed node joins a `NodeList2D`, as its section explains. |
| `The transforms of 2D nodes take three floats for each node: x, y and rotation.` | Raised by `tree:writeTransforms`, as its section explains. |
| `This "add" builds nodes of 2D, so it needs a tree or a node of that dimension.` | Raised by `node:add`, as its section explains. |
| `A node cannot move under itself or under one of its descendants.` | Raised by `node:reparent`, as its section explains. |
| `The transform has no inverse, because it squashes the plane flat and its determinant is zero.` | Raised by `node:toLocal`, as its section explains. |
