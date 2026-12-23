# 🎥 3D graphics

This guide maps the 3D graphics of Haylen, the module `haylen.graphics3d` and its C++ classes, and leads to the guide of each part.

## The parts

| Part | What it is | Guide |
| --- | --- | --- |
| Anchors | GUIs of `haylen.ui` placed over points of the world as a camera sees them, scaled by the distance, kept to the edge of the view and hidden or faded behind surfaces. | [Anchors](anchors.md) |
| Billboards, sprites and text | Flat pictures, frames of sprite sheets and texts in the world, which stay as they are placed, face each camera or keep their size on the screen, and words that run along a curve. | [Billboards](billboards.md) |
| Camera controls | Orbit, map, arcball, trackball, fly, first-person, follow and rail controls that move a camera from every input device, with shakes and transitions. | [Cameras](cameras.md#camera-controls) |
| Cameras | A point of view with its projection, viewport, layers and exposure, which turns points of the world into points of a destination and back. | [Cameras](cameras.md) |
| Decals | Pictures that a world projects onto its surfaces inside a box, such as stains, posters and puddles, without a mesh of their own. | [Decals](decals.md) |
| Draw distances and levels of detail | How far each instance draws and the simpler level of its mesh that draws when it is small on the screen. | [Performance](performance.md#draw-distances-and-levels-of-detail) |
| Effects of the lens | Bloom, lens flares, light shafts, depth of field, motion blur, radial blur and the marks of a lens and film, which run on the light of a view. | [Post-processing](post-processing.md#effects-of-the-lens) |
| Effects of the screen | Ambient occlusion, contact shadows, reflections and bounced light, which a view works out from the surfaces that it shows. | [Post-processing](post-processing.md#effects-of-the-screen) |
| Environments | The sky around a world or a camera, with the light and the reflections that it gives to the surfaces. | [Environments](environment.md) |
| Fog | Fog by distance and by height, the light that shines through it and volumes of smoke, steam and dust. | [Fog](fog.md) |
| Gizmos | The transform gizmo that moves, rotates and scales a thing with handles drawn through the renderer, and the view gizmo in a corner that turns an orbit to an axis. The gizmo itself, `haylen::graphics::Gizmo`, knows no dimension, and `Gizmo3D` draws it. | [Gizmos](gizmos.md) |
| GUIs of the world | GUIs of `haylen.ui` on flat and curved panels sized in meters, and captions. | [GUIs and captions in the world](world-guis.md) |
| Light probes and lightmaps | The light that the walls of a place throw back onto the surfaces in it, captured while the app runs or baked into images. | [Light probes](light-probes.md) and [lightmaps](lightmaps.md) |
| Lights | Directional, point, spot, ambient, hemisphere, rectangle and disk lights of a render world in physical units, which light every lit surface of it. | [Lighting](lighting.md#the-lights-of-a-world) |
| Lines and points | Lines with joints, caps and dashes and clouds of points that face the camera, as wide as points of the screen or meters say. | [Lines and points](lines-and-points.md) |
| Large point clouds | Scans of millions of points, of which each view draws only those that it can tell apart, with the points left in their file until a view needs them. | [Large point clouds](point-clouds.md) |
| Materials | How a surface draws: its base color, its texture, how it reflects light and its alpha mode, shared by every instance that names it. | [Materials](materials.md#what-a-material-says) |
| Meshes | Triangles in meters with the attributes of their vertices, submeshes and levels of detail, checked on the CPU and kept in buffers of the GPU. | [Meshes](meshes.md) |
| Model atlases | Models drawn into the cells of a texture, which a game of 2D shows as sprites. | [Model atlases](model-atlases.md) |
| Models | The glTF files that load as the asset `model3d`, with their meshes, materials and textures shared by every copy, which place themselves in trees of 3D nodes with their skeletons and animations. | [Models](models.md) |
| Path tracing | Views that follow the light through their world and gather an image over many frames. | [Path tracing](path-tracing.md) |
| Picking | Rays against the triangles of the pickable meshes of a render world, in their pose, and picks through the GPU, which find the instance and the point under the pointer. | [Render worlds](render-worlds.md#picking) |
| Plugins of any language | The materials, passes, post materials and tone mappings that plugins of every language add through the plugin contract. | [Rendering](rendering.md#plugins-of-any-language) |
| Pointers | The clicks, hovers, drags and pinches that the things of a world hear through the `pointer3d` component. | [Pointers over nodes](pointer.md) |
| Primitives and mesh tools | Generators of boxes, spheres, extrusions, tubes, surfaces and other shapes, and tools that join, weld, simplify, subdivide, bend, unwrap, quantize and sculpt meshes on the CPU and finish the lightmaps of a bake. | [Meshes](meshes.md#primitives) |
| Reflection probes | What the surfaces of a room mirror in place of the sky. | [Reflection probes](reflection-probes.md) |
| Render worlds | The mesh instances and lights that the renderer draws, placed in meters, with handles that outlive removals and the changes that reach the GPU. | [Render worlds](render-worlds.md) |
| Renderer | Draws a render world through a camera into a view of the frame, among the canvases of 2D, lit in linear light with depth. | [Rendering](rendering.md) |
| Shaders | Surface shaders, raw shaders, material graphs and post materials, which give an app a look of its own. | [Shaders](shaders.md) |
| Shadows | The shadows of directional, spot and point lights, through the shadow atlas, through stencil volumes or flat on a plane. | [Lighting](lighting.md#lights-that-cast-shadows) |
| Volumes | Boxes of values that rays march through, such as scans, heat and fire, with colors by value, cuts and light. | [Volumes](volumes.md) |

## Where the parts live

Every part keeps one name in C++ and in Lua. The C++ classes live in the namespace `haylen::graphics3d` with their headers in `haylen/3d/graphics/`, such as `haylen::graphics3d::Camera3D` in `haylen/3d/graphics/Camera3D.hpp`, and Lua makes them through `haylen.graphics3d`, such as `graphics3d.newCamera`, whose values are of the type `haylen.Camera3D`. The [`haylen.graphics3d` reference](../lua-api/graphics3d.md) lists every function and property.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 1.6, 4), target = m.vec3(0, 1, 0)})
print(camera.forward)
```

The 3D graphics build on other modules that know nothing of them: the trees of nodes of `haylen::nodes3d`, whose components show meshes, lights, decals and the other parts, the files of `haylen::gltf`, the lights of `haylen::lighting3d`, the skeletons and clips of `haylen::animation3d`, the generators of `haylen::procedural3d`, the tree of triangles of `haylen::spatial3d`, which picks meshes, and the curves of `haylen::math`, for the rail of a camera and the surfaces of the primitives. They depend on no physics, navigation, particles or terrain, so any of those can use them without a cycle.
