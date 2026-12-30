# 🕸️ Material graphs

This guide explains material graphs: materials of 3D made of nodes and links in place of code. It covers the file of a graph, its nodes, parameters and outputs, how a graph becomes a shader, and how a tool or an editor inside an app builds a graph and saves it while the app runs. The [materials guide](materials.md) covers the options that every material has, and the [surface shaders guide](surfaces.md) the shaders that a person writes by hand.

A graph is a `.materialgraph` file under `content/shaders/`. Each node does one small step, such as reading a texture or multiplying two values, and the links carry the value of a node into the inputs of others. The last node is the output, such as a surface. The shader compiler turns the file into a `.shader` package, just as it does with a `.glsl` source, so a graph costs what the same shader written by hand costs and the app never compiles anything on the device of the person.

## A first graph

The file is one JSON object. Its `parameters` are the values that the app sets, and its `nodes` hold every node under its id:

```json
{
  "parameters": {
    "tint": {"type": "vec3", "color": true, "group": "Look"},
    "albedo": {"type": "texture"}
  },
  "nodes": {
    "color": {"type": "texture", "texture": "albedo"},
    "tinted": {"type": "multiply", "inputs": {"a": {"node": "color", "channels": "rgb"}, "b": {"parameter": "tint"}}},
    "out": {"type": "surface", "inputs": {"baseColor": {"node": "tinted"}, "roughness": 0.6}}
  }
}
```

Saved as `content/shaders/tinted.materialgraph`, it reaches the app as the shader `shaders/tinted.shader`, and a material sets its parameters by their names:

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')

local material = graphics3d.newMaterial({shader = assets.shader('shaders/tinted.shader')})
material:set('tint', {r = 1, g = 0.6, b = 0.3, a = 1})
material:set('albedo', assets.texture('textures/crate.png'))
```

An input takes a number, a list of 2 to 4 numbers, the value of a node, `{"node": "color"}`, or the value of a parameter, `{"parameter": "tint"}`. A link picks parts of the value with `channels`, such as `"rgb"` or `"x"`, and names the `output` it reads of a node that gives several values. An input that the graph leaves out takes its default.

## Nodes and outputs

The compiler has nodes for math, textures, patterns and noise, coordinates, the time, the view and the scene behind a surface, and a march of rays through shapes. The page [material graphs of the shader compiler](https://github.com/haylen-org/haylen-shader-compiler/blob/main/docs/material-graphs.md) lists every kind with its inputs, their defaults and the stages it runs in. A graph also holds two things of its own:

- A function in `functions` is a few lines of the [Haylen shader language](../graphics/shaders.md#the-haylen-shader-language) that a node calls by its name, for what no node does.
- A subgraph in `subgraphs` is a group of nodes that the graph uses as one node, such as a pattern that appears twice.

Every graph has exactly one output, which decides what the graph is:

| Output | What it makes |
| --- | --- |
| `surface` | A surface lit like the material of the engine, with its base color, metal, roughness, normal, emission, transmission and vertices that move. |
| `unlit` | A surface that shows its color as it is. |
| `toon` | A surface lit in flat steps. |
| `hair` | Strands with two highlights across them. |
| `particle` | The look of the particles of 3D. |
| `sky` | A sky around the camera. |
| `fog` | A volume of fog inside a box. |
| `post` | A [post material](post-processing.md#post-materials), which changes the image of a view. |

## Compiling and reloading

The tooling compiles every graph with the shaders of the app, as [compiling](../graphics/shaders.md#compiling) explains, and leaves out the variants of the features that `graphics3d.features` of `haylen.json` leaves out. The package takes the name of the graph, so a graph and a `.glsl` source of one folder never share a name, and the tooling stops with a sentence that names both when they do. A graph compiles alone, so a change to one graph compiles only that graph.

The output decides how long the first build of a graph takes. The outputs `particle`, `sky`, `fog` and `post` compile in a few variants, which takes seconds. The outputs `surface`, `toon`, `hair` and `unlit` compile in every variant that the features of the app keep, which takes many minutes for an app that keeps them all. [The features of a graph](#the-features-of-a-graph) make that time short. Later builds read what did not change from the cache.

A mistake names the file, the line and the node:

```text
content/shaders/tinted.materialgraph:9:53: error: The input "emission" of the node "out" takes a vec3, while its value is a vec2.
```

In development, a saved graph compiles again and its new package reaches the running app, whose materials draw with it from the next frame and keep their values. A graph that does not compile shows its mistake on the error screen and in the terminal of `haylen app run`. The app keeps the last program that worked and resumes once the graph compiles.

## The features of a graph

A graph draws in many situations, such as with shadows, on a skinned mesh or behind an effect of the screen, and each one is a variant that the build compiles. Three things decide which variants a graph compiles:

- **The nodes of the graph.** A graph that never reads the texture coordinates, the tangents or the vertex colors of the mesh compiles no variant for them. A normal map reads the tangents and the texture coordinates, and a function reads what its code names. Nobody has to list this.
- **The features of the app.** The list [`graphics3d.features`](rendering.md#features-of-3d) of `haylen.json` holds for every graph of the app.
- **The features of the graph.** The optional key `features` of a graph takes the same words and keeps fewer of them for this graph alone. A graph without the key takes the list of the app.

This graph glows, takes shadows and draws on skinned meshes, and compiles nothing else:

```json
{
  "features": ["shadows", "skinning"],
  "parameters": {
    "glow": {"type": "vec3", "color": true}
  },
  "nodes": {
    "out": {"type": "surface", "inputs": {"emission": {"parameter": "glow"}}}
  }
}
```

An empty list keeps only the plain surface. Add a word when a draw asks for it: a draw that needs a feature the graph leaves out fails at its first draw with a sentence that names the feature and the graph, and names `haylen.json` too when the list of the app lacks the feature as well. It never draws another variant. A graph with a normal map needs `materialTextures` on a mesh with tangents, and a graph that reads the vertex colors needs `vertexColors` on a mesh that has them. A graph that names a feature the app leaves out, or a word that is no feature of 3D, stops the build with the name of the graph.

## Graphs that an app builds

A tool or an editor that runs as a Haylen app builds graphs with [`graphics3d.newMaterialGraph`](../lua-api/graphics3d.md#materialgraph3d), or with `graphics3d::MaterialGraph3D` in C++. The method `problems` lists the mistakes that need no compiler, each with its node, so an editor marks the node at once:

```lua
local async = require('async')
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')

local graph = graphics3d.newMaterialGraph()
graph:addParameter('tint', {type = 'vec3', color = true})
graph:addParameter('albedo', {type = 'texture'})
local color = graph:addNode('texture', {texture = 'albedo'})
local tinted = graph:addNode('multiply', {inputs = {a = {node = color, channels = 'rgb'}, b = {parameter = 'tint'}}})
graph:addNode('surface', {id = 'out', inputs = {baseColor = {node = tinted}, roughness = 0.6}})

for _, problem in ipairs(graph:problems()) do
    print(problem.node, problem.message)
end

async.spawn(function()
    local saved, message, failure = graph:saveAsync('shaders/tinted.materialgraph'):await()
    if saved then
        material = graphics3d.newMaterial({shader = assets.shader('shaders/tinted.shader')})
    elseif failure.code == 'shaderFailed' then
        print('Line ' .. failure.data.line .. ' does not compile. ' .. message)
    end
end)
```

<!-- example
void report(const haylen::core::Result<void>& saved);
void example(haylen::core::Engine& engine, haylen::core::Lifetime owner)
-->
```cpp
#include "haylen/3d/graphics/MaterialGraph3D.hpp"

using haylen::graphics3d::MaterialGraph3D;

MaterialGraph3D graph;
graph.addParameter("tint", {.type = MaterialGraph3D::ValueType::Vec3, .color = true});
graph.addNode("surface", {.id = "out", .inputs = {{"baseColor", MaterialGraph3D::Link{.parameter = "tint"}}, {"roughness", 0.6F}}});
if (MaterialGraph3D::canSave(engine)) {
    graph.save(engine, "shaders/tinted.materialgraph", [](const haylen::core::Result<void>& saved) { report(saved); }, owner);
}
```

Saving is part of development. The app sends the graph to the development server of `haylen app run`, which writes it into the folder of the app on the machine of the developer, compiles it and pushes the new package. Only then does the save end, so the shader is ready to load. The server writes nothing but `.materialgraph` files under `content/shaders/`. The function `canSave` tells whether the server is in reach now, such as for the button of an editor. An app that ships has no server and no compiler, so its save fails with the code `unsupported`. The text of a graph, `graph.text`, is always there, for an editor that keeps its files elsewhere.
