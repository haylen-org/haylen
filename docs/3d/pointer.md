# 👆 Pointers over nodes

This guide explains how the things of a 3D world hear the mouse, fingers, pens and any other aim of the person: how a node hears clicks and hovers, how it follows a drag, how two fingers pinch it, how the camera and the gameplay share the same input and what it costs.

## Which one to use

| Need | Use |
| --- | --- |
| A thing of the world that the person clicks, hovers over, drags or pinches | The component `pointer3d` of this guide |
| Handles that move, rotate and scale a thing in an editor | A [gizmo](gizmos.md) |
| Buttons, lists and fields on something of the world | A [panel](world-guis.md) |
| What lies under one point, once, without events | [`world:raycast`](render-worlds.md#picking) |
| The graph of a model alone, with a ray of your own | [`graphics3d.selectNode`](behaviors.md#selecting-and-hovering) |

## A node that hears

Add the component `pointer3d` to a node, take its handle with `graphics3d.pointer` and listen. The component hears the pointers over everything that its node and the nodes below it show, so one component on the root of a model serves the whole model.

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')

local chest = assets.load('models/chest.glb'):instantiate(tree)
local pointer = graphics3d.pointer(chest:addComponent('pointer3d'))
pointer:on('enter', function() graphics3d.setOutline(chest, true) end, {owner = self})
pointer:on('leave', function() graphics3d.setOutline(chest, nil) end, {owner = self})
pointer:on('click', function(event)
    print(event.node.name, event.point, event.clicks)
end, {owner = self})
```

The mouse, fingers and pens reach the node through the camera that draws it, without any code:

1. The GUIs of the screen take the pointer first.
2. Then the view on top at that place, among the [canvases of 2D](../2d/pointer.md) and the views of 3D, casts a ray, and the first pickable thing that the ray meets takes it. A wall in front of the chest hides it from the pointer, so make the meshes that should block it `pickable`. The meshes of a model are pickable, and a mesh of your own needs the option `pickable`.
3. The component nearest above the node that the ray met hears the event. A drawer with a `pointer3d` of its own hears its clicks itself, and the chest around it does not.
4. A press stays with its component until the person lets go, also when the pointer slides off it or another button of the mouse goes down and up in the meantime.

The mouse and a pen that hovers bring `enter`, `move` and `leave`, also when the camera or the node moves under a pointer that rests. A finger does not hover, so it brings only presses.

A click is a press and a release on the same component without a move in between. The field `clicks` counts the clicks that follow each other quickly, so `event.clicks == 2` is a double click. A press that rests brings a `longPress` instead of a click to a component that listens to it, while one that does not listen still gets its click. The times come from the [gestures](../input/input.md#gestures) of the app: the `longPressDuration`, the `doubleTapInterval` of a finger and the `doubleClickInterval` of the mouse, which is the one of the system unless the app sets it.

A component hears only while its node is on and the tree of its world runs. One that goes off under a press ends that press with `cancelled = true`.

## Dragging

The property `drag` lets the person move the node:

| Value | The node moves |
| --- | --- |
| `'none'` | Not at all, which is the default. |
| `'view'` | On the plane through the grabbed point that faces the ray of the press. |
| `'axis'` | Along `direction`, such as a drawer or a slider. |
| `'plane'` | On the plane whose normal is `direction`, such as furniture on a floor. |

```lua
local pointer = graphics3d.pointer(chair:addComponent('pointer3d', {drag = 'plane', direction = m.vec3(0, 1, 0), snap = 0.25}))
pointer:on('drag', function(event) self:markFloor(event.point) end, {owner = self})
pointer:on('dragEnd', function(event)
    if not event.cancelled then
        self:saveRoom()
    end
end, {owner = self})
```

The `direction` is one of the world, or one of the node as the drag starts with `space = 'local'`. The `snap` moves in steps of that many meters. With `moves = false` the node stays where it is and the events only tell the `travel`, so your code decides what moves, such as a crane that follows a lever.

A drag starts once the pointer travels past a small slop, so a hand that shakes still clicks. The method `pointer:cancel()` ends it, such as when the person presses Escape, and puts the node back where the drag took it.

## Pinching

With `pinch = true`, two fingers on the component bring `pinchStart`, `pinch` and `pinchEnd`. The event tells the `scale` from where the fingers started, the `rotation` in radians and the `travel` of their middle in meters. The engine changes nothing by itself, so your code applies what it wants:

```lua
pointer:on('pinchStart', function() self.size = globe.scale end, {owner = self})
pointer:on('pinch', function(event) globe.scale = self.size * event.scale end, {owner = self})
```

## Sharing the input with the camera

A component that only listens leaves the pointer to everybody else. A click on the chest reaches it, while an [orbit control](cameras.md#camera-controls) still turns the camera when the person drags from the chest. A component that drags or pinches keeps the pointer, so the camera stays still while the chair moves. The property `capture` keeps it for a component that does neither, such as a thing that your own code turns.

The wheel always stays with the camera, so the person zooms with the pointer over a thing that drags. The gameplay reads who has the pointer from [`input.pointerCaptured()`](../lua-api/input.md#inputpointercaptured) and [`input.scrollCaptured()`](../lua-api/input.md#inputscrollcaptured).

## Other aims

A mouse that the game locks, a gamepad, a remote or a tracked hand aims through `world:point(ray, kind)`, and the nodes hear it like the mouse. A reticle in the middle of the view takes three lines:

```lua
local ray = camera:ray(960, 540)
local kind = input.pressed('interact') and 'down' or input.released('interact') and 'up' or 'move'
world:point(ray, kind)
```

An aim without options is the mouse of the number 0, so it takes the place of a mouse that the game locks. An aim beside a mouse that shows needs a number of its own, the option `id`, and so does each of two hands that press two things at once. The controllers of [XR](../lua-api/graphics3d.md#xrcontrollers3d) do this by themselves.

## Models with behavior graphs

The clicks and hovers of a component also reach the [behavior graph](behaviors.md) of the copy of a model that holds the node, so a model that opens its own doors works with a `pointer3d` on its root and without a call of `graphics3d.selectNode`. The property `feedsBehavior = false` turns this off. The mouse is the controller 0 of the graph, and a finger or a pen is the one of its `id` plus 1.

The marks of a glTF file count with or without a graph. A press goes through a node that `KHR_node_selectability` makes not selectable, and a hover through one that `KHR_node_hoverability` makes not hoverable, so a pane of glass never takes the press of the switch behind it. A node of a graph that does not show still takes them, such as an area of the size of a finger around a small button.

## What it costs

The world casts one ray for each pointer, and only for pointers that move or press. The mouse at rest casts one ray in each frame, to notice what moves under it. The number of components does not matter, since a component does almost nothing until a ray meets what it holds.

## From C++

The class `graphics3d::Pointer3D` is the same handle, for a component of the type that `Graphics3DPlugin::getPointerType` returns:

<!-- example
struct Cellar {
    void example(haylen::core::Engine& engine, haylen::nodes3d::Node3D chest);
    void open(const haylen::nodes3d::Node3D& node);
    haylen::core::Lifetime getLifetime();
};
void Cellar::example(haylen::core::Engine& engine, haylen::nodes3d::Node3D chest)
-->
```cpp
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Pointer3D.hpp"

auto& graphics = engine.getService<haylen::graphics3d::Graphics3DPlugin>();
const haylen::graphics3d::Pointer3D pointer(chest.addComponent(graphics.getPointerType(), {{"drag", "view"}}));
static_cast<void>(pointer.onEvent(haylen::graphics3d::Pointer3D::Kind::Click, [this](const haylen::graphics3d::Pointer3D::Event& event) { open(event.node); }, {.owner = getLifetime()}));
```

A thing of the world that a plugin draws hears pointers as a `RenderWorld3D::Part`, through its methods `takesPointers`, `handlePointer`, `isUsingPointer`, `getCover` and `coversHidden`.
