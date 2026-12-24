# 🔺 3D meshes

This guide explains the meshes of 3D: the vertices and triangles that describe a shape, the attributes of each vertex, indices of 16 and 32 bits, submeshes and levels of detail, the checks a mesh passes, the normals and tangents it generates, how it reaches the GPU, how a dynamic mesh changes, meshes on the CPU, the primitives that make common shapes and the tools that change meshes. The [`haylen.graphics3d` reference](../lua-api/graphics3d.md#graphics3dnewmeshoptions) lists every option.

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
| `barycentric` | `barycentrics` | `Vec3` | The place of the vertex in its triangles, which the [wireframes](materials.md#wireframes) of materials read, as `meshTools.addBarycentrics` gives it. |

A mesh has an attribute for every vertex or for none of them.

## Attributes from lists and from bytes

An attribute comes as a list of one value for each vertex, or as bytes of 32-bit floats one after another, such as a [data view](../lua-api/bridge.md#data-views) or a string. Bytes suit data that a file or native code produced. Interleaved bytes, where each vertex holds all its attributes in turn, come through `vertices` with the bytes from one vertex to the next and the offset of each attribute.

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

Levels of detail are simpler versions of the mesh for when it is small on the screen. Each level after the first names a `screenSize`, the share of the narrower side of the view below which it draws, and submeshes of its own over the same indices. The screen sizes run from 0 to below 1, each below the one before it, and a last level at 0 never takes the place of the level before it. The last level may have no submeshes, so the mesh draws nothing and casts no shadow while it covers less than its screen size.

## The checks of a mesh

A mesh is checked when it is made, and every mistake raises a sentence that names it: no positions, an attribute of another count than the positions, a number that is not finite, triangles that are not whole, an index past the last vertex, a submesh past the indices and levels out of order. The option `removeDegenerateTriangles` takes out the triangles that repeat a vertex or whose corners lie on one line, which draw nothing, and keeps the order of the others, so the same mesh always gives the same result.

## Normals and tangents

A mesh without normals generates them with `generateNormals`, the smoothing angle in radians. Each corner takes the normals of the faces around its position whose directions lie within that angle of its own face, each weighted by the angle of its corner there, so a smooth surface stays smooth and an edge sharper than the angle stays sharp. A vertex whose corners take different normals splits: it keeps its number with the first of them, and a new vertex after the last one takes each other normal, which is why a cube made of eight vertices comes out with twenty-four. A new vertex has the other values of the vertex it came from, its joints, its weights and its morph targets too. The angle `math.pi` smooths everything, and `0` shades every face flat.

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

A normal map needs tangents, and `generateTangents` computes them from the positions, the normals and the first texture coordinates in the MikkTSpace convention, the convention that the tools that bake normal maps use, so the details of the map land where the tool baked them. The tangent runs along the first texture coordinate and the bitangent up the image, against the second coordinate, which runs down the image as in glTF, so the handedness in `w` is 1 for a mapping that is not mirrored. A vertex whose corners take different tangents splits too. Triangles that take one point of the texture have no direction in it, so their vertices take a tangent across their normal with a handedness of 1. Generate the normals first, since generating normals drops the tangents, which follow them.

## Displacement

A height image can move the vertices of mesh data on the CPU with `displace`, which changes the shape itself, so the silhouette, the depth, the shadows and the collisions of the mesh show the relief, as a terrain from a height map or the stones of a wall need. Each vertex moves along its normal by the red of the image at its texture coordinates, read between the four nearest pixels and repeated past the edges: `scale` meters for white, minus the `midlevel`, the height that leaves a vertex in place. The vertices at one position move together, along the mean of their normals and by the mean of their heights, so the edges where a box or a seam of the texture splits its vertices stay closed. The faces turn, so the normals and tangents go, and a mesh that draws lit generates them again. The relief follows the vertices, so a flat plane needs enough segments to show it. A height map of a material shows small relief without more vertices, as the [materials guide](materials.md#relief-details-and-baked-light) explains.

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')

local ground = graphics3d.primitives.plane({size = m.vec2(40, 40), widthSegments = 128, depthSegments = 128})
ground:displace(graphics.decodeImage(assets.bytes('terrain/heights.png')), {scale = 6, midlevel = 0.5})
ground:generateNormals(math.pi)
ground:generateTangents()
local mesh = graphics3d.newMesh(ground)
```

## On the GPU

`graphics3d.newMesh` takes the mesh to the GPU. The vertex buffers hold the positions, normals, tangents, texture coordinates and colors as 32-bit floats. With `layout` set to `'interleaved'`, the default, one buffer holds every attribute of each vertex in turn. With `'separatePositions'`, the positions live in a buffer of their own, which a pass that reads only positions, such as a pass of depth or of shadows, reads alone. A skin and morph targets reach the GPU too, as [skinned and morphed meshes](#skinned-and-morphed-meshes) explains. `graphics3d.newMeshAsync` takes the same arguments and runs the steps and the checks of the data on the workers, so a large mesh that generates its normals and tangents holds no frame, and its promise resolves with the mesh once its buffers reached the GPU.

A mesh keeps a box and a sphere around its vertices, `mesh.box` and `mesh.sphere`, which culling reads. A `drawRange` draws only part of the indices, such as a trail that grows. A mesh made with `pickable = true` also keeps its triangles on the CPU, so rays find the exact point under the pointer, as [picking](render-worlds.md#picking) explains, and one made with `keepData = true` keeps everything it was made of, which `mesh:data()` gives back.

## Many different meshes

Copies of one mesh already draw together, as [render worlds](render-worlds.md) explain. A level also holds hundreds of different meshes, such as rocks, plants and props, and each mesh with buffers of its own takes a draw of its own. A mesh pool puts them into the same buffers, so the meshes that share a material draw together too.

```lua
local graphics3d = require('haylen.graphics3d')
local scene = require('haylen.scene')
local primitives = graphics3d.primitives

local props = graphics3d.newMeshPool()
local stone = graphics3d.newMaterial({roughness = 0.9})
local world = graphics3d.renderWorld(scene.world(self))
for size = 1, 200 do
    local rock = graphics3d.newMesh(primitives.icosphere({radius = size * 0.01}), {pool = props})
    world:add({mesh = rock, materials = {stone}})
end
```

The meshes stay ordinary meshes. Each one has its own instances, bounds, culling, levels of detail, `drawRange` and picking, and a dynamic one still updates, so an app only adds the option `pool` to the meshes it makes. A mesh leaves its pool once nothing holds it, and the next mesh that fits takes its place. The pool grows as it needs, and its sizes only save the copies of that growth.

The renderer groups the meshes of a pool by their material. On a device with indirect draws whose records start at any instance, each group takes one draw for each pass, whatever the count of its meshes. Any other device draws each mesh alone and saves only the changes of buffers between them, with the same image. The table of the [indirect draws](../graphics/rhi.md#indirect-draws) tells what each graphics API does. Blended surfaces always draw one at a time, from back to front, surfaces that draw in shells keep a draw of their own too, and both eyes of an XR view draw each mesh alone.

A pool holds the position, normal, tangent and uv0 of its meshes, which every primitive makes, and each mesh of the pool brings exactly the attributes of the pool. An app that wants smaller vertices names its attributes, such as `newMeshPool({attributes = {'position', 'normal', 'uv0'}})` for primitives made with `tangents = false`, since only normal maps, anisotropy and hair read the tangents. Meshes of other attributes go into another pool, and a mesh with a skin or morph targets keeps buffers of its own.

## Dynamic meshes

A mesh made with `dynamic = true` changes after it is made. `mesh:updateVertices` writes the attributes of a range of vertices, and `mesh:updateIndices` writes a range of indices, and only those bytes travel to the GPU. Vertices that move out of the bounds of the mesh need new bounds through `mesh:setBounds`, so culling keeps seeing them. An instance with a [batch](surfaces.md#batches) measures all of its copies again each time the bounds of its mesh change. For such a mesh, one roomy box that holds the whole motion, set once, is cheaper than a tight box in every frame.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local wave = graphics3d.newMesh({positions = {m.vec3(0, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0)}, dynamic = true})
wave:updateVertices({positions = {m.vec3(0, 1.5, 0)}, first = 3})
wave:setBounds(m.box3d({0, 0, 0}, {1, 1.5, 0}))
```

### Vertices that the GPU writes

A compute program can move the vertices of a mesh, so nothing travels from the CPU. A mesh made with `dynamic = true` and `written = true` gives its vertex buffers to a [dispatch](../lua-api/graphics.md#graphicsdispatchprogram-options) as storage buffers. The CPU never sees those vertices, so the option `bounds` names the box around every place that they reach. A box that is too small makes the mesh vanish at the edge of the view. Each frame that writes the vertices calls `mesh:markWritten()`, so the shadows follow:

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')

local Cloth = {}

function Cloth.load(cloth, data)
    cloth.program = graphics.newComputeProgram(assets.shader('shaders/cloth.shader'), 'move')
    cloth.mesh = graphics3d.newMesh(data, {dynamic = true, written = true, bounds = m.box3d({-2, -2, -2}, {2, 2, 2})})
end

function Cloth.update(cloth)
    graphics.dispatch(cloth.program, {groups = {cloth.mesh.vertexCount // 64 + 1}, bindings = {cloth_vertices = cloth.mesh.vertexBuffers[1]}})
    cloth.mesh:markWritten()
end
```

The attributes of a vertex lie one after another in the order of `mesh.attributes`, in 32-bit floats: three for a position and a normal, four for a tangent and a color, and two for texture coordinates. A device without compute programs, such as WebGL2, refuses the option, so such a mesh needs another way there.

A program that fills only a part of the mesh, such as a surface that grows and shrinks, also writes how much of it draws. Bind `mesh.drawArguments` as a storage buffer of `uint` and write the count of the indices, three for each triangle, into its first place. Leave the four places after it as they are. The GPU then draws that many, and the CPU never waits for the count. Several copies of the mesh, the views of both eyes of a headset, a mesh with a `drawRange` and a device without `indirectBuffers` draw every triangle instead, so make one mesh with one copy for each surface, and give the three corners of each triangle past the count one place, where it covers nothing.

When the GPU loses its content, the mesh comes back with the vertices that it was made with and with all its triangles. Dispatch the program again after the event [`graphicsRestored`](../lua-api/graphics.md#events), or the mesh keeps that first shape. A program that runs in every frame needs nothing more.

The [metaballs](procedural.md#balls-that-melt) work this way and bring the other way too.

### Motion of the vertices

Temporal antialiasing, motion blur and the other effects that gather their samples over the frames need to know where each surface lay in the frame before. The renderer knows it for an instance that travels, a skin and morph targets. A dynamic mesh whose vertices move, such as a jelly or a rope, tells it with the option `motion`, or temporal antialiasing leaves trails behind its bends and motion blur keeps them sharp:

```lua
self.jelly = graphics3d.newMesh(data, {dynamic = true, motion = true})
```

Every `mesh:updateVertices` then notes how far it moved its vertices, and several updates of a frame add up. A frame without an update has no motion. A mesh that jumps to another shape calls `mesh:clearMotion()` after that update, so no effect takes the jump for motion. The notes cost nothing until a view with such an effect draws the mesh, whose first frame has no motion yet.

A mesh of the option `written` takes its motion from the program that moves it. The library `haylen/3d/motion3d.glsl` holds the block `haylen_motion3d`, whose function `haylen_write_motion(vertex, vertices, back)` writes for each of the vertices the way back from its new place to its old one, in the space of the mesh. The program names the binding of the image in `HAYLEN_MOTION_BINDING` and writes every vertex of the mesh. This one moves vertices of a position and a normal:

```glsl
@include haylen/3d/motion3d.glsl

@cs move_cs
#define HAYLEN_MOTION_BINDING 0
@include_block haylen_motion3d
layout(local_size_x=64) in;

layout(binding=0) uniform move_params {
    ivec4 move_counts;
};

layout(binding=0) buffer cloth_vertices {
    float values[];
};

void main() {
    uint vertex = gl_GlobalInvocationID.x;
    uint count = uint(move_counts.x);
    if (vertex >= count) {
        return;
    }

    vec3 step = vec3(0.0, 0.0, sin(float(vertex)) * 0.001);
    values[vertex * 6u + 2u] += step.z;
    haylen_write_motion(vertex, count, -step);
}
@end

@program move move_cs
```

The image of `mesh:beginMotion()` goes into the dispatch under the name `haylen_motion`. The function returns `nil` while no view follows the motion, so the app dispatches a program that writes none then. The buffer `self.counts` holds the count of the vertices. When several dispatches of a frame move the vertices, the last one writes the way of the whole frame:

```lua
local motion = self.mesh:beginMotion()
local program = motion and self.moveWithMotion or self.move
graphics.dispatch(program, {groups = {self.mesh.vertexCount // 64 + 1}, bindings = {move_params = self.counts, cloth_vertices = self.mesh.vertexBuffers[1], haylen_motion = motion}})
self.mesh:markWritten()
```

The motion draws through the shaders of morph targets, so the option needs the feature `morphTargets` of [`graphics3d.features`](rendering.md). A surface shader of the app without the feature `morph` draws such a mesh as any other, without the motion of its vertices, and so do the copies of a [batch that a compute program writes](surfaces.md#batches-written-by-compute-programs).

## Skinned and morphed meshes

A skinned mesh bends with the joints of a skeleton, such as a character that walks, and a mesh with morph targets moves its vertices toward shapes of its own, such as a face that smiles. The GPU does both in the vertex stage, so the vertex buffers keep the shape that the mesh was made in and each [instance](render-worlds.md#skinned-and-morphed-instances) of the mesh in a world takes a pose of its own. The morph targets move a vertex first, and the skin then bends the result.

A mesh gets a skin from the keys `joints` and `weights`, a list with the four joints of each vertex, counted from 0 as model files count them, and a list with the `Vec4` of their weights, or from `skinWeights`, the [`SkinWeights3D`](../lua-api/animation3d.md#skinweights3d) of a glTF file, which also holds eight joints for each vertex. The weights of each vertex add up to one once the mesh is made, so only weights that add up to 0 are refused. It gets morph targets from the targets of a `MeshData3D` or from `morphTargets`, the [`MorphTargets3D`](../lua-api/animation3d.md#morphtargets3d) of a glTF file. A mesh takes no limit on its joints and its targets but the images of the device: the skin and the targets live in an image of floats, 1024 texels wide, whose rows the device must hold, and each target keeps only the vertices it moves, so a face of fifty targets that each move a small part of it stays small. The properties `jointCount`, `influenceCount` and `morphTargetCount` read what the mesh holds, `jointCount` being one more than the last joint that a vertex names.

```lua
local animation3d = require('haylen.animation3d')
local gltf = require('haylen.gltf')
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')

local document = gltf.read('models/knight.glb')
local primitive = document.meshes[1].primitives[1]
local skeleton = animation3d.skeletonFromGltf(document, document.skins[1])
local skin = animation3d.skinFromGltf(document, document.skins[1], skeleton)
local weights = animation3d.skinWeightsFromGltf(document, document.meshes[1], skin, {influences = 8})
local targets = animation3d.morphTargetsFromGltf(document, document.meshes[1])

local function readVectors(accessor)
    local numbers = document:readAccessor(accessor)
    local vectors = {}
    for vertex = 1, #numbers / 3 do
        vectors[vertex] = m.vec3(numbers[vertex * 3 - 2], numbers[vertex * 3 - 1], numbers[vertex * 3])
    end

    return vectors
end

local positions = readVectors(primitive.attributes.POSITION)
local indices = document:readUnsigned(primitive.indices)
for place = 1, #indices do
    indices[place] = indices[place] + 1
end
local knight = graphics3d.newMesh({positions = positions, indices = indices, generateNormals = math.rad(40), skinWeights = weights, morphTargets = targets})
print(knight.jointCount, knight.influenceCount, knight.morphTargetCount)
```

A mesh made from lists takes its skin the same way, here two joints that share each vertex:

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local bar = graphics3d.newMesh({
    positions = {m.vec3(0, 0, 0), m.vec3(0.2, 0, 0), m.vec3(0, 1, 0), m.vec3(0.2, 1, 0)},
    indices = {1, 2, 3, 3, 2, 4},
    joints = {{0, 1, 0, 0}, {0, 1, 0, 0}, {1, 0, 0, 0}, {1, 0, 0, 0}},
    weights = {m.vec4(1, 0, 0, 0), m.vec4(1, 0, 0, 0), m.vec4(0.6, 0.4, 0, 0), m.vec4(0.6, 0.4, 0, 0)},
})
print(bar.jointCount) -- 2
```

A dynamic mesh takes no skin and no morph targets, since its updates would move its vertices away from them, and a device that samples no images of four floats draws none, which the mesh tells with a sentence when it is made. The shaders that bend and move meshes are the features `skinning` and `morphTargets` of [`graphics3d.features`](rendering.md#features-of-3d), so an app that lists its features lists them to draw such meshes.

## Meshes on the CPU

A [`MeshData3D`](../lua-api/graphics3d.md#meshdata3d) is a mesh that lives only on the CPU. The function `graphics3d.newMeshData` makes one from the same keys that `graphics3d.newMesh` takes, the primitives and the mesh tools return one, and `graphics3d.newMesh(data, options)` takes it to the GPU. Work on the CPU while a shape still changes, such as while the app generates it, joins pieces of it or simplifies it, and take it to the GPU once it is ready, so the GPU receives one finished mesh instead of every step. The data reads the values of each attribute with `data:attribute`, the corners of its triangles with `data:indices`, and generates its normals and tangents in place. A list with a value for each vertex is easy to read but slow for a large mesh, so `data:values` gives an attribute as the numbers of a [`FloatBuffer`](../lua-api/collections.md#floatbuffer), `data:setAttribute` takes them back, and `data:indexView` and `data:setIndices` do the same for the indices with a data view.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local data = graphics3d.primitives.box({size = m.vec3(2, 1, 1)})
print(data.vertexCount, #data:indices())
local mesh = graphics3d.newMesh(data, {pickable = true})

local numbers = data:values('position')
for place = 2, #numbers, 3 do
    numbers[place] = numbers[place] * 1.5
end
data:setAttribute('position', numbers)
data:recomputeBounds()
```

## Primitives

The table [`graphics3d.primitives`](../lua-api/graphics3d.md#primitives) makes the meshes of common shapes in one call, so a scene never writes vertices by hand for the boxes, spheres, cylinders and planes it starts from. Its generators fall in three groups:

- Shapes with a size: the box and the rounded box, the sphere and the icosphere, the capsule, the cylinder and the cone, the prism, the plane, the quad, the ring and the disc, the torus and the torus knot, the four regular solids besides the cube, a polyhedron of any faces and the teapot of shading tests.
- Shapes from outlines: a flat `shape` with holes, an `extrude` with a bevel, such as a letter with depth, the `text` of a font and the shapes of an SVG document, `vectorImage`, raised the same way, and a `lathe`, which turns an outline around the vertical axis, such as a vase or a bottle.
- Shapes along curves and grids: a `tube` and a `sweep` that carry a circle or a profile along a [`Spline3D`](../lua-api/math.md#spline3d), such as a cable or a road with its curb, a `loft` through profiles, such as the hull of a boat, a `surface` through a grid of points, a `parametric` surface from a function and the tessellation of a [`NurbsSurface`](../lua-api/math.md#nurbssurface).

Every primitive stands at the origin in meters with normals, texture coordinates and tangents, so a material with a normal map draws on it at once, and `tangents = false` saves their memory where no normal map draws. More segments make a rounder shape for more vertices. A closed primitive, such as a sphere, a capsule, a capped cylinder, a torus or an icosphere, gives the vertices of its seams, where its texture coordinates or normals split, the very same positions, so the mesh tools see one closed surface: a simplified level of detail keeps it closed, without a crack along the seam. The texture coordinates of a shape, an extrusion and a sweep are meters, so a brick texture keeps the size of its bricks however long the wall is.

The function of a `parametric` surface runs once for the whole grid, with one buffer that holds the coordinates of every point and one buffer that it fills with their positions, so a grid of thousands of points crosses into Lua once. The functions `primitives.edges` and `primitives.wireframe` turn a mesh into lines: the edges where the surface folds, as in a technical drawing, or every edge of its triangles. The function `primitives.lineBox` gives the edges of a box, split into segments.

The function `primitives.text` lays a text out as the [text guide](../graphics/text.md#layout) describes, turns its letters into outlines and extrudes them, so the lines, the alignment, the synthetic bold and the underlines of the style reach the mesh. The option `size` says how many meters the letters take. A bevel cuts into the letters, so keep `bevelSize` below half of the thinnest stroke of the font. A character that only the fonts of the system hold arrives later, so make the mesh of such a text again once its font is there, or ship a font that holds it. The function `primitives.vectorImage` raises each color of a logo as a part of its own, and its second result gives the colors for the materials:

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local scene = require('haylen.scene')

local title = graphics3d.newMesh(graphics3d.primitives.text(graphics2d.defaultFont(), 'Haylen', {size = 0.5, depth = 0.08, bevelSize = 0.01, bevelThickness = 0.01}))
local data, colors = graphics3d.primitives.vectorImage(assets.vectorImage('images/logo.svg'), {scale = 0.005, depth = 0.05})
local materials = {}
for slot, color in ipairs(colors) do
    materials[slot] = graphics3d.newMaterial({baseColor = color, roughness = 0.4})
end

local world = graphics3d.renderWorld(scene.world(self))
world:add({mesh = title, materials = {graphics3d.newMaterial({roughness = 0.4})}})
world:add({mesh = graphics3d.newMesh(data), materials = materials})
```

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')
local primitives = graphics3d.primitives

local ball = graphics3d.newMesh(primitives.sphere({radius = 0.25}))
local column = graphics3d.newMesh(primitives.cylinder({topRadius = 0.3, bottomRadius = 0.35, height = 4, radialSegments = 24}))
local cable = graphics3d.newMesh(primitives.tube(m.spline3d({{0, 3, 0}, {2, 2, 0}, {4, 3, 0}}), {radius = 0.02}))
local letter = graphics3d.newMesh(primitives.extrude({{m.vec2(0, 0), m.vec2(0.6, 0), m.vec2(0.6, 0.2), m.vec2(0.2, 0.2), m.vec2(0.2, 1), m.vec2(0, 1)}}, {depth = 0.15, bevelSize = 0.02, bevelThickness = 0.02}))
```

## Mesh tools

The table [`graphics3d.meshTools`](../lua-api/graphics3d.md#mesh-tools) changes meshes of the CPU. Each tool returns new data and keeps the data it reads as it was, except `sculpt`, which changes the data in place. This table says which tool fits which task:

| Task | Tools |
| --- | --- |
| Join many pieces into one mesh, such as the walls of a room, so the pieces of one material [draw at once](#join-many-pieces). | `merge` |
| Clean a mesh: join vertices that repeat, give each corner a vertex of its own or share them again, split it by material and turn a strip into a list. | `weld`, `deindex`, `reindex`, `splitSubmeshes`, `stripToList` |
| Take a mesh apart into the pieces that do not touch, such as the wheels of a car or the stones of a wall, so each one moves, breaks or takes a collider of its own. | `separate` |
| Make a mesh cheaper to draw: fewer triangles, levels of detail, an order of triangles that the GPU reads faster and the clusters of mesh shaders. | `simplify`, `generateLods`, `optimize`, `buildMeshlets` |
| Make a mesh rounder or finer. | `subdivide`, `tessellate` |
| Give the triangles the coordinates of a [wireframe](materials.md#wireframes), as the last step, since the tools that make other triangles take them out. | `addBarycentrics` |
| Place things on a surface, such as grass on a hill or rocks on a beach. | `samplePoints` |
| Wrap points in a solid, such as the collider of a rock. | `convexHull` |
| Shape a mesh: bend it along a curve, such as a pipe or a road, or sculpt it with brushes. A mesh that moves along its curve bends on the GPU instead, with the [bend surface](surfaces.md#bending-along-a-curve). | `bend`, `sculpt`, `undo` |
| Bake: freeze the pose of a skin and its morph targets, unwrap a lightmap and finish its light, quantize the vertices or lay them out for native code and measure the memory. | `pose`, `unwrap`, `dilateLightmap`, `stitchLightmap`, `encodeLightmap`, `interleave`, `byteSize` |

A tool takes time that grows with the triangles of the mesh. The versions whose names end in `Async`, such as `simplifyAsync` and `generateLodsAsync`, run on a copy of the data on the job system and answer a promise, so the frame never waits for them, which suits the levels of detail of a large model or a mesh that the app builds while it loads.

```lua
local async = require('async')
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')
local tools = graphics3d.meshTools

async.spawn(function()
    local hill = tools.subdivide(graphics3d.primitives.plane({size = m.vec2(40, 40), widthSegments = 32, depthSegments = 32}), {scheme = 'catmullClark'})
    local cheaper = tools.generateLodsAsync(hill, {levels = 3, ratio = 0.4}):await()
    world:add({mesh = graphics3d.newMesh(cheaper), materials = {grass}})
end)
```

### Join many pieces

Instances of one mesh and one material already draw together. Pieces of different shapes that share a material draw together from a [mesh pool](#many-different-meshes) where the device has indirect draws, and one by one everywhere else, so there a house of 500 stones, each cut a little differently, costs 500 draws. The tool `merge` joins pieces that never move apart into one mesh, which draws in few draws on every device. Each part names the material slots that it takes in the joined mesh, and the triangles that share a slot draw at once:

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local parts = {}
for index = 1, 500 do
    local column, row = (index - 1) % 25, (index - 1) // 25
    local size = m.vec3(0.36 + 0.03 * math.sin(index * 7), 0.18, 0.2)
    parts[index] = {mesh = graphics3d.primitives.box({size = size}), transform = m.compose({column * 0.4, 0.1 + row * 0.2, 0}), slots = {1}}
end
parts[501] = {mesh = graphics3d.primitives.box({size = m.vec3(1, 2, 0.24)}), transform = m.compose({5, 1, 0}), slots = {2}}

local wall = graphics3d.meshTools.merge(parts)
print(#wall.submeshes) -- 2, one draw for the stones and one for the door
world:add({mesh = graphics3d.newMesh(wall), materials = {stone, wood}})
```

A part without `slots` gets slots of its own, after those of the parts before it, so its materials follow theirs in the list `materials` and it draws by itself. A joined mesh is one instance: the camera skips it only when all of it is out of the view, so join what stands together, such as a wall or a house, and not a whole town.

A stroke of `sculpt` moves the vertices under a brush, pulling, smoothing, flattening, inflating or pinching them, and returns what `undo` needs to put them back, so an editor keeps a list of strokes to step back through. To show each stroke, keep the mesh on the GPU dynamic and write the changed attributes with `mesh:updateVertices`.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')
local tools = graphics3d.meshTools

local clay = graphics3d.primitives.icosphere({subdivisions = 5, tangents = false})
local mesh = graphics3d.newMesh(clay, {dynamic = true, pickable = true})
local strokes = {}

local function press(point)
    strokes[#strokes + 1] = tools.sculpt(clay, {brush = 'inflate', center = point, radius = 0.15, strength = 0.02})
    mesh:updateVertices({positions = clay:attribute('position'), normals = clay:attribute('normal'), uv0 = clay:attribute('uv0')})
end
```

### Quantized vertices

A vertex of full floats with a normal and texture coordinates takes 32 bytes. The tool `interleave` writes smaller vertices when an attribute names a format, a way to store its numbers in fewer bits, so a mesh takes less room in a file, in a message of the network or in the buffers of a renderer of a plugin. This table lists the formats:

| Format | What it stores | Attributes that take it |
| --- | --- | --- |
| `'full'` | Floats of 32 bits, and the joints in 16 bits. | Every one |
| `'half'` | Floats of 16 bits, with about three digits of precision. | `position`, `uv0`, `uv1`, `color` |
| `'short'` | Integers of 16 bits over the range from 0 to 1, or from -1 to 1 for a normal and a tangent. | `normal`, `tangent`, `uv0`, `uv1`, `color`, `weights` |
| `'byte'` | Integers of 8 bits over the same ranges, and joints up to 255. | `normal`, `tangent`, `color`, `joints`, `weights` |
| `'packed'` | Three numbers of 10 bits and one of 2 bits in 4 bytes. | `normal`, `tangent` |
| `'octahedral'` | A direction folded onto a square, two integers of 16 bits in 4 bytes, the most precise normal of this size. | `normal` |

The function `graphics3d.newMesh` reads the same formats back in its option `vertices`, and the mesh keeps full floats on the GPU, since every surface shader reads them. A renderer of a plugin that uploads quantized bytes as they are reads the integers through the vertex formats of its GPU device, and its shader takes a `'packed'` value back from 0 to 1 to -1 to 1 and unfolds an `'octahedral'` normal.

```lua
local graphics3d = require('haylen.graphics3d')

local rock = graphics3d.primitives.icosphere({radius = 2, subdivisions = 4, tangents = false})
local vertices = graphics3d.meshTools.interleave(rock, {
    {attribute = 'position', format = 'half'},
    {attribute = 'normal', format = 'octahedral'},
    {attribute = 'uv0', format = 'half'},
})
print(vertices.stride) -- 16
local mesh = graphics3d.newMesh({vertices = vertices, indices = rock:indices()})
```

### Baking a lightmap

The command `haylen app bake lightmaps` bakes a whole scene of a glTF file, also with [meshes from code](lightmaps.md#tile-maps-and-meshes-from-code), and [`graphics3d.bakeLightmapAsync`](lightmaps.md#baking-while-the-app-runs) bakes a mesh of a world while the app runs, as the [lightmaps guide](lightmaps.md) explains. This section is for an app that computes the light itself. A lightmap is an image of the light that reaches a mesh that never moves, which the app computes once, such as while it loads or in a tool of its own. The tool `unwrap` gives the mesh the texture coordinates `uv1`, where every triangle has a place of its own in the image, and tells the `width` and `height` of that image. The app then computes the light of each texel that a triangle covers. Three tools finish that light:

1. The tool `dilateLightmap` spreads the light of each chart, a piece of the mesh in the image, over the empty texels around it. A sampler blends neighbors, so without this step black lines show at the borders of the charts.
2. The tool `stitchLightmap` makes both sides of a seam sample the same light. A seam is an edge of the mesh whose two sides lie in different charts, and their texels never match by themselves.
3. The tool `encodeLightmap` packs the light, which may be brighter than white, into the image that the [light map of a material](materials.md#relief-details-and-baked-light) takes.

The light is a table of `width`, `height` and `light`, a [`FloatBuffer`](../lua-api/collections.md#floatbuffer) of four numbers for each texel, the same table that [`graphics.readTargetLightAsync`](../lua-api/graphics.md#graphicsreadtargetlightasynctarget-options) reads from a render target. The first two tools change it in place.

```lua
local graphics3d = require('haylen.graphics3d')
local tools = graphics3d.meshTools

local function finishRoom(room, bake)
    local unwrapped = tools.unwrap(room, {resolution = 512, padding = 4})
    local data = unwrapped.mesh
    local light = bake(data, unwrapped.width, unwrapped.height)
    tools.dilateLightmap(data, light, 4)
    tools.stitchLightmap(data, light)

    local maps = graphics3d.newMapTexture({tools.encodeLightmap(light, 8)})
    local material = graphics3d.newMaterial({mapTexture = maps, lightMap = {layer = 1, texCoord = 1}, lightMapRange = 8})
    return graphics3d.newMesh(data), material
end
```

## From C++

The mesh of the CPU is `haylen::graphics3d::MeshData3D` in `haylen/3d/graphics/MeshData3D.hpp`, a struct of arrays with `validate`, `removeDegenerateTriangles`, `generateNormals`, `generateTangents`, `recomputeBounds`, and `readVertices` and `readIndices` for bytes. `haylen::graphics3d::Mesh3D` of `haylen/3d/graphics/Mesh3D.hpp` takes it to the GPU with `Mesh3D::create` on the `graphics::Device` of the engine, and its accessors give the vertex buffers, their strides, the attributes with their offsets and formats and the index buffer, which renderers bind. The option `pool`, a pointer to a `haylen::graphics3d::MeshPool3D` of `haylen/3d/graphics/MeshPool3D.hpp`, lays the mesh in the buffers of the pool, where `getFirstIndex` tells the first of its indices. The `joints` and `weights` of the data, or the `skinWeights` and `morphTargets` of `Mesh3D::Options`, pointers to the `animation3d::SkinWeights3D` and `animation3d::MorphTargets3D` that the mesh reads while it is made, give it a skin and morph targets, and `isSkinned`, `hasMorphTargets` and `getDeformation` tell what it holds. Those of the options hold a value for each vertex of the data, so for data that splits its vertices, pass them through their `gather` with the sources that `generateNormals` and `generateTangents` return, the vertex that each vertex came from.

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

The primitives are the static functions of `haylen::graphics3d::Primitives3D` in `haylen/3d/graphics/Primitives3D.hpp`, each with a struct of options, such as `Primitives3D::sphere({.radius = 1.0F})`, and the tools are the static functions of `haylen::graphics3d::MeshTools3D` in `haylen/3d/graphics/MeshTools3D.hpp`. Both throw `std::invalid_argument` with the sentence of a mistake, keep no state and touch no GPU, so a job of `core::JobSystem` runs them on any thread while the frame thread draws. The function `MeshTools3D::interleave` takes the attributes with their `MeshData3D::Format`, `MeshData3D::getVertexFormat` names the `gpu::Device::VertexFormat` of each one, `dilateLightmap` and `stitchLightmap` change the floats of the caller through a `MeshTools3D::Lightmap`, and `encodeLightmap` only reads them, so it takes the width, the height and the floats.

```cpp
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Device.hpp"

class Boulder final {
  public:
    explicit Boulder(haylen::core::Engine& engine) {
        using haylen::graphics3d::MeshTools3D;
        using haylen::graphics3d::Primitives3D;

        const haylen::graphics3d::MeshData3D rough = Primitives3D::icosphere({.radius = 0.8F, .subdivisions = 2});
        const haylen::graphics3d::MeshData3D smooth = MeshTools3D::subdivide(rough, MeshTools3D::Subdivision::Loop, 1);
        const haylen::graphics3d::MeshData3D detailed = MeshTools3D::generateLods(smooth, {.levels = 3});
        mesh = haylen::graphics3d::Mesh3D::create(engine.getGraphics(), detailed, {.pickable = true});
    }

  private:
    haylen::graphics3d::Mesh3D mesh;
};
```
