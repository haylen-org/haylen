# 🎥 3D graphics

This guide maps the 3D graphics of Haylen, the module `haylen.graphics3d` and its C++ classes, and leads to the guide of each part.

## The parts

| Part | What it is | Guide |
| --- | --- | --- |
| Anchors | GUIs of `haylen.ui` placed over points of the world as a camera sees them, scaled by the distance, kept to the edge of the view and hidden or faded behind surfaces. | [Anchors](anchors.md) |
| Billboards, sprites and text | Flat pictures, frames of sprite sheets and texts in the world, which stay as they are placed, face each camera or keep their size on the screen, and words that run along a curve. | [Billboards](billboards.md) |
| Cameras | A point of view with its projection, viewport, layers and exposure, which turns points of the world into points of a destination and back. | [Cameras](cameras.md) |
| Camera controls | Orbit, map, arcball, trackball, fly, first-person, follow and rail controls that move a camera from every input device, with shakes and transitions. | [Cameras](cameras.md#camera-controls) |
| Gizmos | The transform gizmo that moves, rotates and scales a thing with handles drawn through the renderer, and the view gizmo in a corner that turns an orbit to an axis. The gizmo itself, `haylen::graphics::Gizmo`, knows no dimension, and `Gizmo3D` draws it. | [Gizmos](gizmos.md) |
| Lines and points | Lines with joints, caps and dashes and clouds of points that face the camera, as wide as points of the screen or meters say. | [Lines and points](lines-and-points.md) |
| Large point clouds | Scans of millions of points, of which each view draws only those that it can tell apart, with the points left in their file until a view needs them. | [Large point clouds](point-clouds.md) |
| Lights | Directional, point, spot, ambient, hemisphere, rectangle and disk lights of a render world in physical units, which light every lit surface of it. | [Render worlds](lighting.md#the-lights-of-a-world) |
| Shadows | The shadows of directional lights through cascades and of spot and point lights, drawn into one shadow atlas before each view. | [Rendering](lighting.md#how-a-view-draws-shadows) |
| Materials | How a surface draws: its base color, its texture, how it reflects light and its alpha mode, shared by every instance that names it. | [Render worlds](materials.md#what-a-material-says) |
| Meshes | Triangles in meters with the attributes of their vertices, submeshes and levels of detail, checked on the CPU and kept in buffers of the GPU. | [Meshes](meshes.md) |
| Models | The glTF files that load as the asset `model3d`, with their meshes, materials and textures shared by every copy, which place themselves in trees of 3D nodes with their skeletons and animations. | [Models](models.md) |
| Primitives and mesh tools | Generators of boxes, spheres, extrusions, tubes, surfaces and other shapes, and tools that join, weld, simplify, subdivide, bend, unwrap, quantize and sculpt meshes on the CPU and finish the lightmaps of a bake. | [Meshes](meshes.md#primitives) |
| Render worlds | The mesh instances and lights that the renderer draws, placed in meters, with handles that outlive removals and the changes that reach the GPU. | [Render worlds](render-worlds.md) |
| Picking | Rays against the triangles of the pickable meshes of a render world, in their pose, and picks through the GPU, which find the instance and the point under the pointer. | [Render worlds](render-worlds.md#picking) |
| Draw distances and levels of detail | How far each instance draws and the simpler level of its mesh that draws when it is small on the screen. | [Render worlds](performance.md#draw-distances-and-levels-of-detail) |
| Renderer | Draws a render world through a camera into a view of the frame, among the canvases of 2D, lit in linear light with depth. | [Rendering](rendering.md) |
| Effects of the lens | Bloom, lens flares, light shafts, depth of field, motion blur, radial blur and the marks of a lens and film, which run on the light of a view. | [Rendering](post-processing.md#effects-of-the-lens) |
| Plugins of any language | The materials, passes, post materials and tone mappings that plugins of every language add through the plugin contract. | [Rendering](rendering.md#plugins-of-any-language) |

## Where the parts live

Every part keeps one name in C++ and in Lua. The C++ classes live in the namespace `haylen::graphics3d` with their headers in `haylen/3d/graphics/`, such as `haylen::graphics3d::Camera3D` in `haylen/3d/graphics/Camera3D.hpp`, and Lua makes them through `haylen.graphics3d`, such as `graphics3d.newCamera`, whose values are of the type `haylen.Camera3D`. The [`haylen.graphics3d` reference](../lua-api/graphics3d.md) lists every function and property.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 1.6, 4), target = m.vec3(0, 1, 0)})
print(camera.forward)
```

The 3D graphics use the tree of triangles of `haylen::spatial3d` to pick meshes, the skinning of `haylen::animation3d` to pose meshes in the mesh tools and the curves of `haylen::math` for the rail of a camera and the surfaces of the primitives, and neither of those modules uses the graphics. They depend on no physics, navigation or tree of nodes, so any of those can use them without a cycle.
