# 🎥 3D graphics

This guide maps the 3D graphics of Haylen, the module `haylen.graphics3d` and its C++ classes, and leads to the guide of each part.

## The parts

| Part | What it is | Guide |
| --- | --- | --- |
| Cameras | A point of view with its projection, viewport, layers and exposure, which turns points of the world into points of a destination and back. | [Cameras](cameras.md) |
| Meshes | Triangles in meters with the attributes of their vertices, submeshes and levels of detail, checked on the CPU and kept in buffers of the GPU. | [Meshes](meshes.md) |

## Where the parts live

Every part keeps one name in C++ and in Lua. The C++ classes live in the namespace `haylen::graphics3d` with their headers in `haylen/3d/graphics/`, such as `haylen::graphics3d::Camera3D` in `haylen/3d/graphics/Camera3D.hpp`, and Lua makes them through `haylen.graphics3d`, such as `graphics3d.newCamera`, whose values are of the type `haylen.Camera3D`. The [`haylen.graphics3d` reference](../lua-api/graphics3d.md) lists every function and property.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 1.6, 4), target = m.vec3(0, 1, 0)})
print(camera.forward)
```

The 3D graphics depend on no other 3D module, such as physics, navigation or the trees of nodes, so any of those can use them without a cycle.
