# 👆 Pointers over nodes

This guide explains how the objects of a 2D game hear the mouse, fingers, pens and any other aim of the person: how a node hears clicks and hovers, which node wins where several lie over each other, how a node follows a drag, how two fingers pinch it, how the gameplay shares the same input and what it costs. The component `pointer2d` uses the same words as the [`pointer3d`](../3d/pointer.md) of 3D.

## Which one to use

| Need | Use |
| --- | --- |
| An object of the game that the person clicks, hovers over, drags or pinches, such as a card, a unit or a lever | The component `pointer2d` of this guide |
| Buttons, lists and fields | A GUI of [`haylen.ui`](../ui/ui.md) |
| Gestures anywhere on the screen, such as a pinch that zooms the camera | The [gestures](../input/input.md#gestures) of the input |
| The bodies under a point, once, without events | [`world:pick`](../lua-api/physics2d.md) of the physics |
| Many objects without nodes | A [spatial index](spatial.md) |

## A node that hears

Add the component `pointer2d` to a node, take its handle with `graphics2d.pointer` and listen. The component hears the pointers over everything that its node and the nodes below it draw, so one component on the root of a character serves the whole character.

```lua
local graphics2d = require('haylen.graphics2d')
local nodes2d = require('haylen.nodes2d')
local scene = require('haylen.scene')

local Table = {}

function Table.enter(self)
    self.camera = graphics2d.newCamera()
    self.tree = nodes2d.tree(scene.world(self))
    self.card = self.tree:add({name = 'card', components = {sprite2d = {texture = 'images/card.png'}, pointer2d = {}}})
    local pointer = graphics2d.pointer(self.card:component('pointer2d'))
    pointer:on('enter', function() self.card.scale = {1.1, 1.1} end, {owner = self})
    pointer:on('leave', function() self.card.scale = {1, 1} end, {owner = self})
    pointer:on('click', function(event) print(event.node.name, event.point, event.clicks) end, {owner = self})
end

function Table.render(self)
    graphics2d.beginWorld(self.camera)
    self.tree:draw()
end

return Table
```

The mouse, fingers and pens reach the node through the canvas that draws its tree, without any code. The camera may move, zoom and turn, and a tree under a pushed transform or a clip hears where it shows:

1. The GUIs of the screen take the pointer first.
2. Then the canvas or the view of 3D on top at that place looks for a component under the pointer, and the ones under it follow while none takes it. A canvas that draws into a render target is on no screen, so its trees hear none.
3. Of the components under the pointer, the one that draws over the others hears the event. The layers, the depth and the y that the canvas sorts by decide it, and then the order of the tree, the same way as for the draws. Two trees of one canvas lie over each other in the order they draw in.
4. A press stays with its component until the person lets go, also when the pointer slides off it.

A node without a `pointer2d` above it lets the pointer through, so a cloud or a light over the board never takes a click. A node that should block what lies behind it takes a `pointer2d` of its own without listeners.

A component below another one hears its own nodes itself. A door with a `pointer2d` hears its clicks, and the house around it does not.

The mouse and a pen that hovers bring `enter`, `move` and `leave`, also when the camera or the node moves under a pointer that rests. A finger does not hover, so it brings only presses.

A click is a press and a release on the same component without a move in between. The field `clicks` counts the clicks that follow each other quickly, so `event.clicks == 2` is a double click. A press that rests brings a `longPress` instead of a click to a component that listens to it, while one that does not listen still gets its click. The times come from the [gestures](../input/input.md#gestures) of the app.

A component hears only while its node is on and the tree of its world runs. One that goes off under a press ends that press with `cancelled = true`.

## The shape that hears

The property `shape` says what a pointer meets:

| Value | The pointer meets |
| --- | --- |
| `'content'` | What the node and the nodes below it draw, the rectangle of each sprite, text, frame and skeleton in the space of its node, without its glow and its shadow. This is the default. |
| `'rect'` | A rectangle of the `size` around the `offset` in the space of the node. |
| `'circle'` | A circle whose diameter is the `x` of the `size`, around the `offset`. |
| `'body'` | The shapes of the [`body2d`](physics.md#bodies-made-of-nodes) of the node, its sensors included. |

Without a choice the shape is `'content'`, so what the person sees is what they touch. A component whose node and the nodes below it draw nothing takes no pointer, and neither does a node that is hidden or whose component is off. Particles have no content, so a node that shows only particles needs a shape of its own.

Give a small coin a circle larger than its picture, so a finger finds it.

```lua
coin:addComponent('pointer2d', {shape = 'circle', size = {96, 96}})
crate:addComponent('pointer2d', {shape = 'body'})
```

A component with a shape of its own stands where its node stands among the draws, or where the highest draw of its nodes stands.

## Dragging

The property `drag` lets the person move the node:

| Value | The node moves |
| --- | --- |
| `'none'` | Not at all, which is the default. |
| `'view'` | Wherever the pointer goes. |
| `'axis'` | Along `direction`, such as a drawer or a slider. |

```lua
local pointer = graphics2d.pointer(tile:addComponent('pointer2d', {drag = 'view', snap = 32}))
pointer:on('drag', function(event) self:markCell(event.point) end, {owner = self})
pointer:on('dragEnd', function(event)
    if not event.cancelled then
        self:saveBoard()
    end
end, {owner = self})
```

The `direction` is one of the world, or one of the node as the drag starts with `space = 'local'`. The `snap` moves in steps of that many units of the world. With `moves = false` the node stays where it is and the events only tell the `travel`, so your code decides what moves, such as a slingshot that stretches.

A drag starts once the pointer travels past a small slop, so a hand that shakes still clicks. The method `pointer:cancel()` ends it, such as when the person presses Escape, and puts the node back where the drag took it.

## Pinching

With `pinch = true`, two fingers on the component bring `pinchStart`, `pinch` and `pinchEnd`. The event tells the `scale` from where the fingers started, the `rotation` in radians, clockwise as the `rotation` of a node, and the `travel` of their middle. The engine changes nothing by itself, so your code applies what it wants:

```lua
pointer:on('pinchStart', function()
    self.size, self.angle = photo.scaleX, photo.rotation
end, {owner = self})
pointer:on('pinch', function(event)
    photo.scale = {self.size * event.scale, self.size * event.scale}
    photo.rotation = self.angle + event.rotation
end, {owner = self})
```

## Sharing the input with the gameplay

A component that only listens leaves the pointer to everybody else, so a click on a tower reaches it while the game still pans the map from the same press. A component that drags or pinches keeps the pointer, and the property `capture` keeps it for one that does neither. The gameplay reads who has the pointer from [`input.pointerCaptured()`](../lua-api/input.md#inputpointercaptured). The wheel always stays with the game.

## Other aims

The cursor of a gamepad or a mouse that the game locks aims through [`graphics2d.point`](../lua-api/graphics2d.md#graphics2dpointtree-position-kind-options), and the nodes hear it like the mouse:

```lua
local kind = input.pressed('interact') and 'down' or input.released('interact') and 'up' or 'move'
graphics2d.point(self.tree, self.cursor, kind)
```

An aim without options is the mouse of the number 0. An aim beside a mouse that shows needs a number of its own, the option `id`. Tell the kind `'leave'` when the cursor goes away.

## What it costs

A tree without the component costs nothing. A tree with it walks its nodes once for each pointer that moves or presses over it, and once in each frame for a mouse that rests over it, to notice what moves there. The walk tests only the nodes with a component above them, so put the component on what the person touches and not on the root of a large world.

## From C++

The class `graphics2d::Pointer2D` is the same handle, for a component of the type that `Graphics2DPlugin::getPointerType` returns:

<!-- example
struct Table {
    void example(haylen::core::Engine& engine, haylen::nodes2d::Node2D card);
    void flip(const haylen::nodes2d::Node2D& node);
    haylen::core::Lifetime getLifetime();
};
void Table::example(haylen::core::Engine& engine, haylen::nodes2d::Node2D card)
-->
```cpp
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/graphics/Pointer2D.hpp"

auto& graphics = engine.getService<haylen::graphics2d::Graphics2DPlugin>();
const haylen::graphics2d::Pointer2D pointer(card.addComponent(graphics.getPointerType(), {{"drag", "view"}}));
static_cast<void>(pointer.onEvent(haylen::graphics2d::Pointer2D::Kind::Click, [this](const haylen::graphics2d::Pointer2D::Event& event) { flip(event.node); }, {.owner = getLifetime()}));
```

A plugin takes part through these classes:

- A pool of drawables, `graphics2d::DrawablePool2D`, tells its content with `getBounds` and its place among the draws with `getStanding`.
- A pool that derives from `nodes2d::ShapePool2D` gives a node the shape that `'body'` names, such as the bodies of another physics.
- A renderer with a canvas or a view of its own adds a `nodes::PointerView` in each frame to the service `nodes::ScreenPointers`, and the pointers of the screen reach its `nodes::PointerWorld` in the order of what the person sees.
