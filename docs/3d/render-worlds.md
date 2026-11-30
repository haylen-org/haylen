# 🌍 3D render worlds

This guide explains what the 3D renderer draws: render worlds, the mesh instances that place meshes in them, the materials that say how each surface draws, how instances keep their handles, how a world tells the renderer what changed and how to move many instances in one call. The [`haylen.graphics3d` reference](../lua-api/graphics3d.md#graphics3dnewrenderworld) lists every function and property.

## What a render world is

A render world holds mesh instances. An instance places one [mesh](meshes.md) in the world with a world matrix in meters and draws each submesh of the mesh with a material. A world knows nothing of nodes, physics or lights, so an app fills it directly, and a tree of nodes keeps it through its components. Views draw a world through their [cameras](cameras.md), as the [rendering guide](rendering.md) explains.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local world = graphics3d.newRenderWorld()
local mesh = graphics3d.newMesh({positions = {m.vec3(-1, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0)}})
local red = graphics3d.newMaterial({baseColor = {r = 1, g = 0.2, b = 0.2, a = 1}})
local marker = world:add({mesh = mesh, materials = {red}, transform = m.compose({0, 0, -5})})
```

## Materials

A material says how a surface draws. Its base color, in sRGB like every color of an app, multiplies its base color texture, the colors of the vertices of the mesh and the tint of the instance. Its alpha mode picks how the alpha draws:

| Mode | Use | How it draws |
| --- | --- | --- |
| `'opaque'` | Most surfaces. | The alpha is ignored and the surface hides what lies behind it. |
| `'mask'` | Leaves, fences and grass. | The surface draws only where its alpha reaches `alphaCutoff`, with hard edges, and hides what lies behind it there. |
| `'blend'` | Glass, smoke and fading objects. | The surface draws over what lies behind it, and the renderer sorts these surfaces from back to front. |

A material is a shared handle. Every instance that names one material draws with it, so a change to the material shows on all of them from the next frame, which is how an app flashes every enemy at once. Make another material for a surface that must look different.

The materials of an instance follow the submesh slots of its mesh: the first material draws the slot 1, the second the slot 2, and the last material draws every slot past the list, so an instance with one material draws its whole mesh with it.

## Instances and their handles

The function `world:add` returns a `MeshInstance3D`, whose properties read and write the world. The handle stays valid until the instance is removed. A removed instance reads `valid` as `false`, and its other properties raise an error. A later instance never takes the handle of a removed one, so a handle that an app kept by mistake never moves another object. An instance keeps its world alive, and a world takes only its own instances.

```lua
marker.tint = {r = 1, g = 1, b = 0.5, a = 1}
marker.visible = false
world:remove(marker)
print(marker.valid) -- false
```

The `layers` of an instance pick the cameras that see it: a camera draws the instances whose `layers` share a bit with its own, so an app can keep a view model or a minimap marker out of the main view.

## What a world keeps

A world keeps its instances in contiguous arrays, one entry for each instance at the same place in every array, so the renderer walks them without chasing pointers. A removal moves the last instance into the place it leaves, so the arrays stay packed. Each instance also keeps the sphere around it in the world, which the renderer reads to skip what a camera cannot see.

The renderer keeps the data of every instance on the GPU between frames. A world lists the places whose transform or tint changed since the renderer last took them, each place once, so a frame where nothing moved sends nothing to the GPU, and a frame where ten instances moved sends ten.

## Moving many instances

An app that moves many instances each frame, such as a crowd or a field of debris, moves them in one call with `world:setTransforms`, which reads 16 floats for each instance from a `FloatBuffer`, its world matrix by columns. One call crosses from Lua into the engine once, instead of once for each instance. Nothing moves when an instance or a matrix is refused, so a mistake never leaves half of a crowd moved.

```lua
local collections = require('haylen.collections')

local rocks = {}
local buffer = collections.newFloatBuffer(16 * 64)
for index = 1, 64 do
    rocks[index] = world:add({mesh = mesh, materials = {red}})
    local base = (index - 1) * 16
    buffer[base + 1], buffer[base + 6], buffer[base + 11], buffer[base + 16] = 1, 1, 1, 1
    buffer[base + 13] = index
end
world:setTransforms(rocks, buffer)
```

## From C++

`graphics3d::RenderWorld3D` holds the same instances with `graphics3d::MeshInstance3D` handles, and `graphics3d::Material3D` the same materials. The function `RenderWorld3D::setTransforms` takes a span of `math::Mat4` or a span of floats, and `RenderWorld3D::getInstances` gives the arrays that a renderer of a plugin reads.

```cpp
#include "haylen/3d/graphics/RenderWorld3D.hpp"

haylen::graphics3d::RenderWorld3D world;
const haylen::graphics3d::MeshInstance3D crate = world.add({.mesh = mesh, .materials = {haylen::graphics3d::Material3D::create()}});
world.setTint(crate, haylen::math::Color{.r = 0.8F, .g = 0.6F, .b = 0.4F, .a = 1.0F});
```
