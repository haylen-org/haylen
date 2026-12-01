# 🔺 3D meshes

This guide explains the meshes of 3D: the vertices and triangles that describe a shape, the attributes of each vertex, indices of 16 and 32 bits, submeshes and levels of detail, the checks a mesh passes, the normals and tangents it generates, how it reaches the GPU and how a dynamic mesh changes. The [`haylen.graphics3d` reference](../lua-api/graphics3d.md#graphics3dnewmeshoptions) lists every option.

## What a mesh is

A mesh is a set of triangles in meters. Its vertices hold attributes, and its indices name the three vertices of each triangle, so triangles that meet share their vertices. A triangle whose corners run counter-clockwise when you look at it shows its front face, as the [conventions of 3D](coordinates.md#triangles) say. A mesh without indices takes its vertices three by three in order.

| Attribute | Key | Value | Meaning |
| --- | --- | --- | --- |
| `position` | `positions` | `Vec3` | Where the vertex lies, in meters. Every mesh has positions. |
| `normal` | `normals` | `Vec3` | The direction the surface faces at the vertex, which light reads. |
| `tangent` | `tangents` | `Vec4` | The direction of the first texture coordinate along the surface, with the handedness of the bitangent in `w`, which normal maps read. |
| `uv0` | `uv0` | `Vec2` | The first texture coordinates, from `(0, 0)` at the top-left of a texture. |
| `uv1` | `uv1` | `Vec2` | The second texture coordinates, such as those of a light map. |
| `color` | `colors` | `Color` | A linear color for each vertex. |

A mesh has an attribute for every vertex or for none of them.

## Attributes from lists and from bytes

An attribute comes as a list of one value for each vertex, or as bytes of 32-bit floats one after another, such as a [data view](../lua-api/platform.md#data-views) or a string. Bytes suit data that a file or native code produced. Interleaved bytes, where each vertex holds all its attributes in turn, come through `vertices` with the bytes from one vertex to the next and the offset of each attribute.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local quad = graphics3d.newMesh({
    positions = {m.vec3(0, 0, 0), m.vec3(1, 0, 0), m.vec3(1, 1, 0), m.vec3(0, 1, 0)},
    uv0 = {m.vec2(0, 1), m.vec2(1, 1), m.vec2(1, 0), m.vec2(0, 0)},
    indices = {1, 2, 3, 1, 3, 4},
})

local bytes = string.pack('<fffff', 0, 0, 0, 0, 1) .. string.pack('<fffff', 1, 0, 0, 1, 1) .. string.pack('<fffff', 0, 1, 0, 0, 0)
local triangle = graphics3d.newMesh({vertices = {data = bytes, stride = 20, attributes = {position = 0, uv0 = 12}}})
```

A list of indices counts the vertices from 1, as Lua lists do. Bytes of indices count them from 0, as files and native code write them, in 32 bits or in 16 bits when `indexType` is `'uint16'`.

## Indices of 16 and 32 bits

On the GPU, indices take 16 bits while the mesh has at most 65536 vertices, which halves their memory, and 32 bits otherwise. The option `indexType` asks for a size, and 16 bits for more vertices than they reach raises an error. The property `indexType` of a mesh tells which size it took.

## Submeshes and levels of detail

A mesh draws in submeshes, ranges of its indices that each draw with the material of their slot, such as the body and the glass of a car. A mesh that names no submesh is one submesh over every index with the first slot. A submesh starts at a whole triangle and takes whole triangles.

Levels of detail are simpler versions of the mesh for when it is small on the screen. Each level after the first names a `screenSize`, the share of the height of the view below which it draws, and submeshes of its own over the same indices. The screen sizes run from above 0 to below 1, each below the one before it.

## The checks of a mesh

A mesh is checked when it is made, and every mistake raises a sentence that names it: no positions, an attribute of another count than the positions, a number that is not finite, triangles that are not whole, an index past the last vertex, a submesh past the indices and levels out of order. The option `removeDegenerateTriangles` takes out the triangles that repeat a vertex or whose corners lie on one line, which draw nothing, and keeps the order of the others, so the same mesh always gives the same result.

## Normals and tangents

A mesh without normals generates them with `generateNormals`, the smoothing angle in radians. Each corner takes the normals of the faces around its position whose directions lie within that angle of its own face, each weighted by the angle of its corner there, so a smooth surface stays smooth and an edge sharper than the angle stays sharp. A vertex whose corners take different normals splits in two, which is why a cube made of eight vertices comes out with twenty-four. The angle `math.pi` smooths everything, and `0` shades every face flat.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local box = graphics3d.newMesh({
    positions = {
        m.vec3(-0.5, -0.5, -0.5), m.vec3(0.5, -0.5, -0.5), m.vec3(0.5, 0.5, -0.5), m.vec3(-0.5, 0.5, -0.5),
        m.vec3(-0.5, -0.5, 0.5), m.vec3(0.5, -0.5, 0.5), m.vec3(0.5, 0.5, 0.5), m.vec3(-0.5, 0.5, 0.5),
    },
    indices = {5, 6, 7, 5, 7, 8, 2, 1, 4, 2, 4, 3, 6, 2, 3, 6, 3, 7, 1, 5, 8, 1, 8, 4, 8, 7, 3, 8, 3, 4, 1, 2, 6, 1, 6, 5},
    generateNormals = math.rad(40),
})
print(box.vertexCount) -- 24
```

A normal map needs tangents, and `generateTangents` computes them from the positions, the normals and the first texture coordinates in the MikkTSpace convention, the convention that the tools that bake normal maps use, so the details of the map land where the tool baked them. The tangent runs along the first texture coordinate and the bitangent up the image, against the second coordinate, which runs down the image as in glTF, so the handedness in `w` is 1 for a mapping that is not mirrored. A vertex whose corners take different tangents splits too. Generate the normals first, since generating normals drops the tangents, which follow them.

## On the GPU

`graphics3d.newMesh` takes the mesh to the GPU. The vertex buffers hold the positions, normals, tangents, texture coordinates and colors as 32-bit floats. With `layout` set to `'interleaved'`, the default, one buffer holds every attribute of each vertex in turn. With `'separatePositions'`, the positions live in a buffer of their own, which a pass that reads only positions, such as a pass of depth or of shadows, reads alone. The skin and the morph targets of a mesh stay on the CPU, and they reach the GPU with the skinning and the morphs of the renderer.

A mesh keeps a box and a sphere around its vertices, `mesh.box` and `mesh.sphere`, which culling reads. A `drawRange` draws only part of the indices, such as a trail that grows.

## Dynamic meshes

A mesh made with `dynamic = true` changes after it is made. `mesh:updateVertices` writes the attributes of a range of vertices, and `mesh:updateIndices` writes a range of indices, and only those bytes travel to the GPU. Vertices that move out of the bounds of the mesh need new bounds through `mesh:setBounds`, so culling keeps seeing them.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local wave = graphics3d.newMesh({positions = {m.vec3(0, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0)}, dynamic = true})
wave:updateVertices({positions = {m.vec3(0, 1.5, 0)}, first = 3})
wave:setBounds(m.box({0, 0, 0}, {1, 1.5, 0}))
```

## From C++

The mesh of the CPU is `haylen::graphics3d::MeshData3D` in `haylen/3d/graphics/MeshData3D.hpp`, a struct of arrays with `validate`, `removeDegenerateTriangles`, `generateNormals`, `generateTangents`, `recomputeBounds`, and `readVertices` and `readIndices` for bytes. `haylen::graphics3d::Mesh3D` of `haylen/3d/graphics/Mesh3D.hpp` takes it to the GPU with `Mesh3D::create` on the `graphics::Device` of the engine, and its accessors give the vertex buffers, their strides, the attributes with their offsets and formats and the index buffer, which renderers bind.

```cpp
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/math/Math.hpp"

class Terrain final {
  public:
    explicit Terrain(haylen::core::Engine& engine) {
        haylen::graphics3d::MeshData3D data;
        data.positions = {{0.0F, 0.0F, 0.0F}, {10.0F, 0.0F, 0.0F}, {0.0F, 0.0F, -10.0F}};
        data.generateNormals(haylen::math::Math::kPi);
        data.recomputeBounds();
        mesh = haylen::graphics3d::Mesh3D::create(engine.getGraphics(), data);
    }

  private:
    haylen::graphics3d::Mesh3D mesh;
};
```
