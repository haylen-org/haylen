# 🧠 Behaviors

A glTF file can hold more than shapes. With the extension `KHR_interactivity`, it holds behavior graphs, small programs that open a door, light a lamp or play an animation when something happens. Haylen runs these graphs, so a model that an artist made interactive works in an app as it is. This guide explains what a graph is, how a copy of a model runs it, how an app talks to it, how a person selects and hovers over its nodes and how to add operations of your own.

## What a behavior graph is

A graph is a list of nodes. Each node runs one operation, such as adding two numbers or starting an animation. Two kinds of links join them. A value link brings the result of one node to the input of another. A flow link says which node runs next.

A graph starts from a node that hears something:

- `event/onStart` runs once when the graph starts, and `event/onTick` runs in every update.
- `event/receive` runs when the app or the graph sends an event.
- `event/onSelect`, `event/onHoverIn` and `event/onHoverOut` run when the person selects a node of the model or moves a pointer over it.

From there the graph follows its flows. It branches, loops and waits. It reads and sets variables. It moves nodes, changes materials and plays animations. Artists make these graphs in their modeling tools, and the file keeps them, so an app needs no code for them.

Haylen runs every operation of the review draft of `KHR_interactivity`, with those of `KHR_node_selectability` and `KHR_node_hoverability`.

## How a copy runs its graph

`model:instantiate` gives the root of every copy of a model with graphs a component of the type `behavior3d`. The component runs one graph, the one that the file names as its default. Every copy runs a graph of its own, with its own variables, delays and animations. A door that opens in one copy stays closed in the others.

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')

local tree = nodes3d.tree(scene.world(self))
local house = assets.load('models/house.glb')
local root = house:instantiate(tree)
local behavior = graphics3d.behavior(root:component('behavior3d'))
print(table.concat(house.behaviors, ', '), behavior.graph)
```

The property `behavior.graph` picks another graph of the file, and `behavior:restart()` runs the graph again from its start. Both leave the model as it is, so a door that the graph before opened stays open. The property `behavior.paused` stops the graph with everything that it moves.

Graphs run in every frame after the components of the nodes updated and before the bones of characters take their last pose, so a graph has the last word on a bone that a clip moves too. The graph of a disabled node does not run, and the time of a graph stops with the pause of its world. An app that draws only the frames that change rests while its graphs wait for an event.

The operations of `math` give the same bits on every platform, so graphs that move bodies keep the players of a match with rollback together.

## Events between the app and a graph

An event has a name in the file, such as `door:open`, and values with their own names. The app sends an event with `behavior:emit` and hears one with `behavior:on`.

```lua
behavior:on('door:opened', function(event)
    print('The door opened by', event.height, 'meters')
end, {owner = self})

behavior:emit('door:open', {height = 2.5})
```

The graph hears an event in its next update, so the events that arrive while it is paused or its node is off wait until it runs again. An app that goes on sending to a graph that rests gets an error once thousands of events wait. A value that the app leaves out takes the value that the file gives it. The list `behavior.events` tells every event of the graph with its values and their types, so a tool shows them without knowing the file.

## Variables

A graph keeps its state in variables. The app reads one with `behavior:variable` and sets one with `behavior:setVariable`. Setting a variable ends the motion that the graph started on it.

```lua
if not behavior:variable('open') then
    behavior:setVariable('speed', 4)
end
```

## Objects of the model

A graph names the objects of its file by pointers, which are paths into the file. The app uses the same pointers with `behavior:property` and `behavior:setProperty`.

```lua
local m = require('haylen.math')

behavior:setProperty('/nodes/3/translation', m.vec3(0, 2, 0))
behavior:setProperty('/materials/0/pbrMetallicRoughness/baseColorFactor', m.color(1, 0.4, 0.1))
print(behavior:property('/nodes.length'))
```

| Pointer | What it names |
| --- | --- |
| `/nodes/3/translation`, `rotation`, `scale`, `weights/0` | The place of a node and its morph weights. A bone of a character takes them too. |
| `/nodes/3/matrix`, `globalMatrix` | The transform of a node under its parent and in the space of the copy. They only read. |
| `/nodes/3/extensions/KHR_node_visibility/visible` | Whether a node shows, and in the same way whether it is `selectable` and `hoverable`. |
| `/materials/0/...` | The colors, the factors and the texture transforms of a material, also those of the extensions of materials. |
| `/textures/0/extensions/KHR_texture_video/playhead` | The time in seconds of the video of a texture, and in the same way whether it starts again at its end, its `loop`. |
| `/extensions/KHR_audio_graph/graphs/0/nodes/1/params/gain` | A property of a node of an [audio graph](models.md#sounds-of-gltf), also its `delayTime`, `frequency`, `qualityFactor` and `detune`, and in `/nodes/1/bypass` whether the node lets its sound through unchanged. |
| `/extensions/KHR_audio_emitter/sources/0/extensions/KHR_audio_graph/playbackRate` | How a source of a sound plays, also its `loopStart`, `loopEnd`, `offset`, `when` and `duration`. A duration without an end reads as 0. |
| `/cameras/0/...`, `/extensions/KHR_lights_punctual/lights/0/...` | The lens of a camera, and the color, intensity, range and cone of a light. |
| `/extensions/EXT_lights_image_based/lights/0/intensity` | How bright an image-based light of the file is, and its `rotation`. |
| `/nodes/3/extensions/EXT_lights_ies/multiplier` | How bright the light with a [light profile](lighting.md#light-profiles) on a node is, and its `color`. |
| `/animations/0/extensions/KHR_interactivity/isPlaying` | Whether an animation plays, with its `playhead`, its `virtualPlayhead`, `minTime` and `maxTime`. They only read. |
| `/extensions/KHR_interactivity/activeCamera/position` | Where the camera of the last view of the world stands, with its `rotation` and its lens. They only read. |
| `/nodes.length`, `/nodes/3/children/0`, `/nodes/3/parent` | How the objects of the file hold each other. They only read. |

Places and turns are in the space of the root of the copy, so a graph does the same wherever the app puts the model. A copy whose graph changes a material takes a material of its own, so the other copies keep theirs. A value that a property never takes, such as a roughness that is not a number, leaves the property as it is, and the log says so once.

## Selecting and hovering

A graph hears a press on a node only when something finds the node under the finger. The function `graphics3d.selectNode` casts a ray into a render world, finds the node of a copy that it reaches first and hands that copy the press. The function `graphics3d.hoverNode` does the same for a pointer that rests. The app decides what a press is, such as a click, a tap, a trigger of a gamepad or the hand of a person in XR.

```lua
local graphics3d = require('haylen.graphics3d')
local input = require('haylen.input')
local scene = require('haylen.scene')

function MyScene:update()
    local world = graphics3d.renderWorld(scene.world(self))
    local ray = self.camera:ray(input.mousePosition())
    graphics3d.hoverNode(world, ray)
    if input.pressed('select') then
        local hit = graphics3d.selectNode(world, ray)
        print(hit and hit.node.name)
    end
end
```

The component [`pointer3d`](pointer.md#models-with-behavior-graphs) on the root of the copy does all of this by itself, for the mouse, fingers and pens of the screen and for every aim. A copy with that component needs none of the calls of this section.

Call `graphics3d.hoverNode` in every frame with the ray of the pointer, and with `nil` once the pointer leaves the view. The graph hears only the changes. Each pointer has a number, the option `controller`, so two hands hover over two nodes at once.

A node that `KHR_node_selectability` makes not selectable lets the ray pass, with everything under it, and `KHR_node_hoverability` does the same for a pointer. A glass pane in front of a switch therefore never takes the press of the switch. A press goes to the node that the ray hits and then to each node above it, until a node of the graph stops it. The methods `behavior:select` and `behavior:hover` tell a copy about one of its nodes without a ray, such as from a list of parts in a GUI.

## Graphs with a problem

A graph can break a rule of the extension, such as a node that reads the result of a later node. Such a graph does not run, and the rest of the model shows as always. The property `behavior.problem` holds the sentence that says what is wrong, which the log also reports, and it is `nil` for a graph that runs.

A graph can also loop without end. One update runs a bounded count of operations, and a graph that passes it stops with its problem, so a broken file never freezes the app. The delays, the motions of variables and the motions of properties that wait at once have bounds of their own, which `BehaviorPlayer3D::Options` lists, and past them the graph takes the flow for errors of the operation.

## Operations of your own

A file may use an operation of another extension, such as `spawner/spawn` of `VENDOR_spawner`. An app or a plugin adds that operation with `graphics3d.addBehaviorOperation`, and every graph that uses it runs it. Without it, the node does nothing and its outputs keep their first values.

```lua
graphics3d.addBehaviorOperation('VENDOR_spawner', 'spawner/spawn', {
    inputs = {{id = 'place', type = 'float3'}},
    outputs = {{id = 'count', type = 'int'}},
    entries = {'in'},
    flows = {'out'},
    state = 1,
    run = function(call)
        self:spawn(call:input('place'))
        call:setState(1, call:state(1) + 1)
        call:setOutput('count', call:state(1))
        call:follow('out')
    end,
}, {owner = self})
```

An operation declares its sockets as the file does: `inputs` and `outputs` with their types, `entries` for the flows that reach it and `flows` for the flows that leave it. A node whose file declares other sockets does nothing. An operation whose sockets depend on the node gives the function `sockets` in place of the lists. An operation without `entries` only turns inputs into outputs, and it runs when another node reads them. The number `state` keeps whole numbers for each node of each copy, which survive between its runs.

The `call` works only while `run` runs. It reads the inputs as they were before the run, sets the outputs and follows a flow. The method `call:delay` follows a flow after some seconds, and `call:resume` runs the node again once everything that it started in this update is done.

## From C++

The handle is `haylen::graphics3d::Behavior3D`, whose values are `haylen::nodes3d::BehaviorValue3D`. The functions `Graphics3DPlugin::selectNode` and `hoverNode` route the rays, and `Graphics3DPlugin::getBehaviorOperations` is the registry of the operations.

<!-- example
void example(haylen::core::Engine& engine, haylen::nodes3d::Node3D root)
-->
```cpp
#include "haylen/3d/graphics/Behavior3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"

using haylen::graphics3d::Behavior3D;
using haylen::nodes3d::BehaviorValue3D;

const auto& graphics = engine.getService<haylen::graphics3d::Graphics3DPlugin>();
const Behavior3D behavior(root.findComponent(graphics.getBehaviorType()));
const std::array<Behavior3D::Argument, 1> values{{{.id = "height", .value = BehaviorValue3D::fromFloat(2.5)}}};
behavior.emit("door:open", values);
```

An operation is a class that derives `haylen::nodes3d::BehaviorOperation3D`. Its factory reads the configuration of a node from a `BehaviorSetup3D`, declares the sockets there and returns the operation, or nothing for a node that it leaves without effect. One operation serves every copy, so it keeps its numbers in the state of the call and never in its members.

The parts below the model need no model. `haylen::nodes3d::BehaviorGraph3D` checks and compiles the description of a graph, and `haylen::nodes3d::BehaviorPlayer3D` runs it on any `haylen::nodes3d::BehaviorTarget3D`, the interface that finds properties by their pointers. A C++ app that runs graphs on objects of its own gives the player a target of its own.

## Plugins of any language

A plugin of any language that calls C adds operations through the service `haylen.graphics3d.BehaviorOperations3D` of the plugin contract. It implements the interface `BehaviorOperation3D`: `create` reads the configuration of a node and writes its sockets into a sink, `evaluate` turns inputs into outputs, `activate` runs a node that a flow reached, and `destroy` frees what `create` made. A `create` that answers `unsupported` leaves the node without effect, and one that answers `invalid` stops the graph with its sentence. The page of the [plugin contract](../reference/contract.md) lists every function.

## What a graph costs

A graph compiles once for a model, and every copy shares the compiled form. A copy keeps only its values, its variables and what moves. Running a graph allocates nothing once its lists reached their size, and a node that only computes runs at most once for each node that a flow reaches, however many inputs read it. A graph without `event/onTick` costs nothing while it waits. A press or a pointer costs one ray through the render world, so a scene with many pickable meshes pays for that ray and not for its graphs.
