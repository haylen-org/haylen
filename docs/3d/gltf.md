# 📦 glTF

This guide explains how Haylen reads and writes glTF 2.0 files, the one model format of the engine. It covers the two forms of a file, where their buffers and images come from, the document that the reader makes, the rules it checks, the limits that keep a hostile file harmless, the extensions it knows and what reading costs. The reader makes CPU-side data only, so a renderer, physics or a tool takes what it needs from it, and a [model](models.md) turns a file into meshes, materials and nodes that draw. The [`haylen.gltf` reference](../lua-api/gltf.md) lists every function, field and error of the Lua side.

## The two forms of a file

glTF 2.0 is the open format for 3D models and scenes. A file holds scenes of nodes, the meshes, cameras and lights that nodes place, the materials and textures of the meshes, skins and animations, all in meters. It comes in two forms, which hold the same objects:

- **A GLB file** (`.glb`) is binary. A header of twelve bytes, with the magic `glTF`, the version `2` and the length of the file, comes first. Then comes a JSON chunk with the objects, and at most one binary chunk with the geometry, the animations and the images. One file holds the whole model, so GLB is the form to ship.
- **A `.gltf` file** is the JSON as text. Its buffers and images lie in files beside it, named by relative URIs such as `ship.bin` or `../textures/wood.png`, or inside the JSON as `data:` URIs in Base64.

Every 3D tool exports glTF, and the reader takes a file as the tool wrote it, with nothing to prepare first.

```lua
local gltf = require('haylen.gltf')

local document = gltf.read('models/ship.glb')
print(#document.meshes, document.asset.generator)
```

## Files inside the package

A model reads from the content folder of the package like every asset, so its path has no `content/` prefix. A `.gltf` file names the files beside it relative to its own folder, with reserved characters percent-encoded, such as `%20` for a space. The reader refuses any URI that leaves the package: one with a scheme, such as `https://`, an absolute path such as `/etc/ship.bin`, and a path whose `..` climbs out of the content folder. Each refusal says that a glTF file reads only files inside its package.

```text
content/
  models/
    ship.gltf        names "ship.bin" and "../textures/hull.png"
    ship.bin
  textures/
    hull.png
```

Bytes in memory, such as a model that the app downloads, read as a GLB file or as a `.gltf` file whose resources are all `data:` URIs. A file beside bytes in memory does not exist, so a `.gltf` file that names one fails with the sentence that says to send a GLB file.

## Reading in three steps

A read runs in three steps, so the files beside a document can come onto the device between them, as [content delivery](../content/content.md) brings assets that download on demand:

1. **Open** reads the container and the JSON, and checks the shape of every object and the links between objects. It lists the files beside the document that its buffers, images, videos, sounds, light profiles and shaders name.
2. **Load** reads the bytes of the document: the binary chunk of a GLB file by range, the files beside the document, and the `data:` URIs. A video in a file beside the document stays there until it plays. It checks that each image holds the format it names.
3. **Finish** decodes the compressed buffer views and meshes, checks the data of every accessor in one pass and hands the document out.

Opening and loading read files, so they belong on the I/O pool, and finishing is CPU work for the task pool. The function `gltf.readAsync` of Lua runs the steps that way. It brings the file onto the device and opens it on the I/O pool. The files beside it that are not on the device come down together, and then it opens and loads the document on the I/O pool and finishes it on the task pool. Its promise resolves on the frame thread. The function `gltf.read` runs the steps at once on the frame thread, and fails for a file that is not on the device yet, as a synchronous load always does.

```lua
local async = require('async')
local gltf = require('haylen.gltf')

async.spawn(function()
    local document, failure = gltf.readAsync('models/ship.gltf'):await()
    if not document then
        print(failure)
        return
    end
    print(document.meshes[1].name)
end)
```

## The document

A document holds every object of the file by its index in the file: scenes, nodes, meshes with their primitives, materials, textures, samplers, images, cameras, the lights of `KHR_lights_punctual`, skins, animations, accessors, buffer views and buffers. Each object keeps its `extras`, the data that the tool of the artist added, and its `extensions` as JSON. The document keeps the lists `extensionsUsed` and `extensionsRequired`, the `asset` with the version, the generator and the copyright, and the default `scene`.

- **Nodes** form trees. Each node knows its parent and its children, and gives its transform as a matrix or as translation, rotation and scale. The reader fills both forms, so a matrix also reads as its three parts.
- **Primitives** draw one material each, in one of the seven modes of glTF, from points to triangle fans, with or without indices. A primitive without a material draws with the default material of the specification, which a default `GltfMaterial3D` is.
- **Materials** follow the metallic-roughness model: a base color factor and texture, metalness and roughness with their texture, a normal texture with its scale, an occlusion texture with its strength, an emissive texture and factor, the alpha mode with its cutoff and both faces. Each texture names the set of texture coordinates it reads at.
- **Skins** name their joints, their skeleton and their inverse bind matrices, and a primitive has as many sets of joints and weights as it needs.
- **Morph targets** move positions, normals and tangents, with default weights in the mesh and the weights of each node.
- **Animations** move the translation, the rotation, the scale and the morph weights of nodes, with the interpolations step, linear and cubic spline, and through `KHR_animation_pointer` any property that a JSON pointer names, such as the color of a material or the intensity of a light.
- **Cameras** are perspective, with or without a far plane, or orthographic.

An accessor reads as the numbers it stands for. Its elements follow the stride of its buffer view, the padding of the columns of small matrices is left out, the values of its sparse part replace the elements they name, and normalized integers turn into floats between `-1` or `0` and `1`. Images stay encoded until a decode asks for them, which goes through the image decoder of the engine with a largest side that the caller names.

```lua
local gltf = require('haylen.gltf')

local document = gltf.read('models/ship.glb')
local primitive = document.meshes[1].primitives[1]
local positions = document:readAccessor(primitive.attributes.POSITION)
local indices = document:readUnsigned(primitive.indices)
local image = document:decodeImage(primitive.material.baseColorTexture.texture.source, {maxSize = 2048})
print(#positions / 3, #indices / 3, image.width)
```

## The rules it checks

A file that breaks a rule of glTF 2.0 is not valid, and the reader says so instead of loading something wrong. It checks every rule that the specification states as a must, with the checks of the official validator of glTF as its list:

- **The container**: the magic, the version, the declared length, the order, the sizes and the alignment of the chunks.
- **The shape of each object**: the keys it needs, the type, the range and the enum of each value, whole numbers, unique lists, and indices that name objects of the file.
- **The links**: buffer views inside their buffers with a valid stride, accessors inside their buffer views on the boundaries of their components, the formats that each use of an accessor takes, and buffer views that hold one kind of data.
- **Meshes, nodes, skins and animations**: attribute names, sets of texture coordinates without gaps, a set in each primitive for every texture that its material and the extensions of the material read, joints that pair with weights, vertex counts that the mode joins, morph targets that match, node trees without cycles, scenes of roots, matrices that split into translation, rotation and scale, skins whose joints share one hierarchy, and unique targets of animations.
- **The data**: finite floats, bounds that match the data, unit normals, tangents and rotations, colors within their range, indices that name a vertex and never restart a strip, inverse bind matrices without projection, times that grow from zero, sparse indices that grow, and weights that sum to one on unique joints of the skin. The bounds of compressed data tell of the values before the compression, so the reader does not compare them, and the colors and the weights of a mesh that Draco compressed may differ by the steps that it stores them in. The tolerances of the lengths and the sums are those of the validator.

Every refusal names the file, the object in words and the rule, and says what to do, such as `The glTF file "models/ship.glb" is not valid, since the key "indices" of primitive 1 of mesh 0 names accessor 9, which the file lacks. Export the model again from the tool that made it, so it follows glTF 2.0.`. Indices count from zero, as the file counts them. In C++ the failure is a `gltf::GltfReadError3D`, whose `getProblem()` tells the rule apart.

## Limits

The reader treats every byte as hostile. It checks every offset, size and count in 64 bits before it uses them, and refuses a file that asks for more than its limits. The limits, `gltf::GltfLimits3D` in C++, are:

| Limit | Default | What it bounds |
| --- | --- | --- |
| `maxJsonBytes` | 64 MiB | The JSON of the file. |
| `maxJsonDepth` | 128 | How deep objects and arrays of the JSON nest, so nothing that walks it recurses without bound. |
| `maxNodeDepth` | 256 | How deep the nodes nest, with the root and the deepest node counted, so nothing that walks a tree of nodes recurses without bound. |
| `maxJointSets` | 32 | The sets of joints and weights of the vertices of one primitive, with four joints in each set. |
| `maxBufferBytes` | 1 GiB | The bytes of every buffer together, and the values that one accessor gives when it is read. |
| `maxValueBytes` | 4 GiB | The bytes of the values that one read decodes and checks. Many accessors may share the same bytes or hold zeros, and compressed data unpacks into more than it holds, so the values of a small file can add up far past its size. |
| `maxDataUriBytes` | 32 MiB | The bytes of one `data:` URI, checked before it decodes. |
| `maxImageBytes` | 256 MiB | The encoded bytes of one image in a file beside the document. |
| `maxAudioBytes` | 256 MiB | The encoded bytes of one sound in a file beside the document. |
| `maxLightProfileBytes` | 16 MiB | The text of one light profile of `EXT_lights_ies` in a file beside the document. |
| `maxShaderBytes` | 64 MiB | The shader package of one material of `HAYLEN_material_shader` in a file beside the document. |
| `maxFileBytes` | 4 GiB | The images, sounds, light profiles and shaders in files beside the document together. A file that the document names many times counts each time. |
| `maxObjects` | 2 Mi | The objects of every list of the document together. |

The values of an accessor that several primitives share count once, so a mesh with many materials over one set of vertices costs what it holds. The models that people make stay far below these numbers: of the official sample models of glTF, none decodes 40 MiB of values, reads 50 MiB from files beside it or gives a vertex more than one set of joints. A file past a limit fails with a sentence that names the limit and its value, such as `The glTF file "models/city.glb" gives too many bytes of values in its accessors and its compressed data, past the limit "maxValueBytes" of 4294967296. Split the model into smaller files, or raise "maxValueBytes" in the limits that it reads with.`

A load of a model counts what the model itself holds against `maxValueBytes` too, on its own. Each primitive and each channel of an animation keeps values of its own, also where the file shares them, so a small file whose parts all share one accessor could otherwise fill the memory.

An app that trusts its files raises a limit for one read, and an app that reads files of other people lowers it:

```lua
local gltf = require('haylen.gltf')

local scan = gltf.read('models/museum.glb', {maxValueBytes = 8 << 30})
local picked = gltf.decode('picked.glb', bytes, {maxBufferBytes = 64 << 20, maxValueBytes = 128 << 20})
```

A load of a [model](models.md#loading-a-model) takes the same table in its option `limits`:

```lua
local assets = require('haylen.assets')

local museum = assets.load('models/museum.glb', nil, {limits = {maxValueBytes = 8 << 30}})
```

The reads of `haylen.gltf`, the asset type `model3d` and `graphics3d.newModelAsync` are the ones that take limits. Everything else that reads a glTF file reads it with the defaults of the table above, such as the asset type `splats3d`, `graphics3d.bakeVertexAnimationAsync` and the models of particle effects.

In C++, the same names are the fields of the `gltf::GltfLimits3D` that `GltfReader3D::read` and the `limits` of `ModelData3D::Options` take, and the keys of the object `limits` in the options of a load of `model3d`:

```cpp
const gltf::GltfDocument3D scan = gltf::GltfReader3D::read(package, "models/museum.glb", {.maxValueBytes = std::uint64_t{8} << 30U});
```

## Extensions

Extensions add to glTF. The list `extensionsUsed` of a file names every extension it uses, and `extensionsRequired` names the ones it cannot load without. The reader knows the extensions of compressed geometry `EXT_meshopt_compression`, `KHR_meshopt_compression` and `KHR_draco_mesh_compression`, which [compressed meshes](#compressed-meshes) explains, `KHR_mesh_quantization`, whose attributes hold integers where the core of glTF holds floats, `KHR_accessor_float64` in its review draft, whose accessors hold doubles wherever the core of glTF holds floats, `KHR_animation_pointer`, whose channels animate the properties of nodes, meshes, cameras, lights, materials, the videos of textures and the audio graphs that their JSON pointers name, as the [clips of glTF files](animation.md#clips-of-gltf-files) explain, the extensions `EXT_texture_webp` and `KHR_texture_basisu`, whose texture names a WebP image or a KTX2 image of Basis Universal besides its fallback, `KHR_texture_video` in its draft, whose texture plays a [video](models.md#videos-of-gltf) in place of its image, `KHR_texture_procedurals` with the nodes of `EXT_texture_procedurals_mx_1_39`, both in their drafts, whose graphs [paint textures](models.md#procedural-textures-of-gltf) as the model loads, `KHR_audio_emitter` with `KHR_audio_graph`, both in their drafts, whose [sounds](models.md#sounds-of-gltf) the nodes and the scenes of a file play, `KHR_texture_transform`, whose offset, rotation and scale move the texture coordinates of a texture, the extensions of the layers of materials `KHR_materials_clearcoat`, `KHR_materials_specular`, `KHR_materials_sheen`, `KHR_materials_iridescence`, `KHR_materials_anisotropy`, `KHR_materials_dispersion`, `KHR_materials_diffuse_transmission`, `KHR_materials_retroreflection` and `KHR_materials_scatter` in its draft, which a material uses beside neither `KHR_materials_diffuse_transmission` nor `KHR_materials_unlit`, which become the layers of a material as the [materials guide](materials.md#layers-of-materials) explains, the extensions of the surface of materials `KHR_materials_emissive_strength`, `KHR_materials_ior`, `KHR_materials_transmission`, `KHR_materials_volume` and `KHR_materials_unlit`, the extension of gaussian splats `KHR_gaussian_splatting`, whose primitives of points become the [clouds of splats of a model](models.md#gaussian-splats-of-gltf), with its compressed form `KHR_gaussian_splatting_compression_spz_2`, whose buffer view holds the splats as a file of SPZ, the extension `KHR_materials_variants`, whose variants of the materials the copies of a [model](models.md#materials-of-gltf) pick by name, the extension of the lights `KHR_lights_punctual`, whose directional, point and spot lights the nodes place, the extension of image-based lights `EXT_lights_image_based`, whose light around a scene becomes the [environment of a model](models.md#image-based-light-of-gltf), the extension of light profiles `EXT_lights_ies`, whose IES files the point lights of the nodes shine by, as the [lights of a model](models.md#cameras-and-lights-of-a-file) explain, the extension of copies `EXT_mesh_gpu_instancing`, whose translations, rotations and scales draw the mesh of a node many times as the batch of a [model](models.md#copies-of-a-mesh) in one draw call, the extensions of nodes `KHR_node_visibility`, `KHR_node_selectability` and `KHR_node_hoverability`, the extension of behavior graphs `KHR_interactivity` in its review draft, whose graphs the copies of a model run as the [behaviors guide](behaviors.md) explains, the extension of metadata `KHR_xmp_json_ld`, whose packets the objects of a file name, the extension of solids `EXT_mesh_manifold`, whose manifold primitive joins the faces of a mesh into a closed solid for tools that cut, join or measure solids, as [solid meshes](#solid-meshes) explains, the extension of levels of detail `MSFT_lod`, whose lower levels of a node become the [levels of its mesh](models.md#levels-of-detail-of-gltf), with the extension of Haylen `HAYLEN_lod_errors`, which tells how far each of them moves the surface, the extension of Haylen `HAYLEN_impostor`, whose material shows a far model by the views that [`haylen app bake impostors`](surfaces.md#impostors) baked, the extension of Haylen `HAYLEN_lightmap`, whose material reads the light that [`haylen app bake lightmaps`](lightmaps.md) baked and whose nodes name their parts of it, the extensions of Haylen `HAYLEN_light_probes` and `HAYLEN_reflection_probe`, whose nodes hold the [light probes and the reflections](lightmaps.md#light-for-what-moves) that the same command baked for a room, the extension of Haylen `HAYLEN_material_shader`, whose material draws with the surface shader that the build compiled from its [procedural graphs](models.md#procedural-graphs), the extension of Haylen `HAYLEN_point_octree`, whose primitive of points holds the [octree](#points-with-an-octree) of a large cloud, and the extensions of physics `KHR_physics_rigid_bodies` and `KHR_implicit_shapes` in the drafts of 20 January 2026, whose bodies, shapes and joints the [3D physics](physics.md#physics-of-gltf-files) adds to a world. glTF 2.1 makes those shapes a part of the core of the format, and the reader takes them there once glTF 2.1 is released. A file that requires any other extension fails with a sentence that names it, and a file that requires `EXT_texture_avif` fails with a sentence that names the AVIF image format, which Haylen does not read. An extension that a file uses without requiring it keeps its JSON in the `extensions` of each object, where an app reads it.

An app or a plugin that reads an extension itself adds its name with [`gltf.addExtension`](../lua-api/gltf.md#gltfaddextensionname-options), and from then on a file that requires it reads like any other, with the JSON of the extension in the `extensions` of each object that carries it. The name leaves when its owner ends, so the files that require it fail again. An extension of AVIF images cannot be added, since no image of it would decode. A plugin that turns the JSON of its extension into objects of its own gives the extension a reader, which runs after every read for each object that carries it, so the app finds those objects in the document and never parses the JSON itself. An extension that packs data in a form of its own [unpacks it](#extensions-that-hold-packed-data) in its reader.

```lua
local gltf = require('haylen.gltf')

gltf.addExtension('VENDOR_wind', {owner = self})
local document = gltf.read('models/tree.glb')
for _, node in ipairs(document.nodes) do
    local wind = node.extensions and node.extensions.VENDOR_wind
    if wind then
        print(node.name, wind.strength)
    end
end
```

### Extensions that hold packed data

An extension may keep the vertices, the triangles or the keyframes of a file in a form that only its author knows, such as a compression of a studio. The accessors of such a file name no buffer view, or one with a plain copy, and the data of the extension names the buffer view of the packed bytes. The reader of the extension reads those bytes, unpacks them, adds the result to the document as a new buffer view and gives it to the accessor. The buffer behind it has the storage `extension`, and the added bytes count toward the limit `maxBufferBytes` of the read. Once every reader ran, the reader of the engine checks the values of the accessors by the rules of glTF, like the data of any file:

```lua
local gltf = require('haylen.gltf')

gltf.addExtension('STUDIO_packed_points', {read = function(data, primitive, document)
    local packed = document:readBufferView(document.bufferViews[data.bufferView + 1]):read()
    local floats = {}
    for index = 1, #packed do
        floats[index] = string.pack('<f', string.unpack('<b', packed, index) * data.scale)
    end
    local view = document:addBufferView(table.concat(floats))
    document:setAccessorView(primitive.attributes.POSITION, view)
end})
local document = gltf.read('models/rock.glb')
```

A reader of Lua runs on the frame thread and only for the functions of `haylen.gltf`, so a model or an emitter that loads a file which requires the extension and holds accessors without bytes fails with a sentence that says so. A plugin with an engine part adds its extension to the registry `haylen.gltf.Extensions3D` of the [plugin contract](../tools/contract.md) from any language that calls C. Its reader runs on the thread that reads the file, for `haylen.gltf`, for the models that load as the asset type `model3d` or that `graphics3d.newModelAsync` makes and for the meshes that emitters of particles name. The interface `ExtensionReader3D` has the one function `read`, which receives the name of the extension, the JSON pointer of the object that carries it, such as `/meshes/0/primitives/1`, the data and an `ExtensionDocument3D`. That document gives the bytes of a buffer view, what an accessor holds and the attributes and the indices of a primitive. It takes the unpacked bytes with `addBufferView` and `setAccessorView`, and a value in place of the data with `setData`. Several files may be read at once, so a reader keeps no state of a file:

<!-- example
struct PackedPrimitive {
    int bufferView = 0;
    int accessor = 0;

    static PackedPrimitive parse(std::string_view pointer, const haylen::core::Variant& data);
    std::vector<float> unpack(std::span<const std::byte> bytes) const;
};
class PackedPoints;
extern PackedPoints packedPoints;
extern HaylenObject extensionsObject;
extern HaylenOwner owner;
struct StudioPlugin {
    void start(haylen::core::Engine& engine);
};
-->
```cpp
#include "haylen/3d/gltf/ExtensionReader3DProvider.hpp"
#include "haylen/3d/gltf/Extensions3DClient.hpp"
#include "haylen/core/Engine.hpp"

class PackedPoints final : public haylen::gltf::ExtensionReader3DProvider {
  public:
    void read(const haylen::gltf::ExtensionReader3DClient::Use& use, haylen::gltf::ExtensionDocument3DClient document) override {
        const PackedPrimitive packed = PackedPrimitive::parse(use.pointer, use.data);
        const std::vector<float> points = packed.unpack(document.getBytes(packed.bufferView));
        const std::uint64_t view = document.addBufferView(std::as_bytes(std::span(points)), 0);
        document.setAccessorView(packed.accessor, view, 0);
    }
};

void StudioPlugin::start(haylen::core::Engine&) {
    const haylen::gltf::Extensions3DClient extensions(extensionsObject);
    extensions.add("STUDIO_packed_points", packedPoints.getClient(), owner);
}
```

A file that an extension with such a reader packs loads whole, since only the reader knows which bytes its data names. A failure of a reader fails the read with a sentence that names the file, the extension and the object and ends with the words of the reader.

### Images

Images are PNG and JPEG files as glTF 2.0 defines them. A file that uses `EXT_texture_webp` adds WebP images, which decode like the others through the decoders of images, those of plugins included. A file that uses `KHR_texture_basisu` adds KTX2 images of Basis Universal, which a model reads in place of the fallback and transcodes to the best compressed format that the device samples, as the [rendering guide](../graphics/rendering.md#textures-of-basis-universal) explains. A map of a layer of a material, such as a clearcoat map, packs the pixels of its images into one texture array, so its KTX2 image transcodes to its pixels.

## Compressed meshes

A mesh of many vertices takes much less room when its file compresses it, and the reader decodes it in the finishing step, on the task pool, so the document holds the same accessors that an uncompressed file gives:

- **Streams of meshoptimizer.** The extensions `EXT_meshopt_compression` and `KHR_meshopt_compression` compress the bytes of a buffer view, its vertices, its triangles or a sequence of indices, through the codecs of meshoptimizer and filters that store normals, rotations, colors and other values in fewer bits. The stream lies in another buffer view, and the bytes it decodes into usually lie in a fallback buffer, which the file gives a length and no bytes. The reader loads no bytes of a fallback buffer and decodes every stream into its place. `KHR_meshopt_compression` adds version 1 of the codec of vertices and the color filter.
- **Meshes of Draco.** The extension `KHR_draco_mesh_compression` compresses the attributes and the triangles of a primitive together. The reader decodes the Draco data of each buffer view once and writes the values into one new buffer after the buffers of the file, with a buffer view for each accessor, so the indices of the file stay what they were. Tools often write one accessor for the indices of several meshes with the same triangles, though the data of each mesh orders its vertices anew, so every other mesh gets a copy of the accessor after the accessors of the file. A primitive drawn as a strip of triangles becomes a list, since Draco keeps its triangles one by one. Draco stores the values of an attribute in steps of its quantization, so its colors and its weights may differ from the values that the file was made from by one step, the range of the attribute divided by the steps of its bits.
- **Quantized attributes.** The extension `KHR_mesh_quantization` lets positions, normals, tangents and texture coordinates hold bytes and shorts, normalized or not. Their values read as the numbers they store, and the bounds of the file name those numbers too, so the transform of the node scales them back to meters.

A file that lists `KHR_accessor_float64` in `extensionsRequired` may store doubles, the component type `5130`, in every accessor where glTF takes floats: attributes, morph targets, inverse bind matrices and the keyframes of animations. A file that stores doubles without requiring the extension fails with a sentence that names it, as the draft asks. The function `document:readDoubles` in Lua and `gltf::AccessorReader3D::readDoubles` in C++ read every digit, such as the positions of a large world that an app places around its camera, while the meshes of a model and the clips of its animations take floats, since the GPU and the animators of Haylen work in floats, so an accessor of doubles that holds a number beyond the range of a float fails to load as a model.

The `min` and `max` of an accessor that decodes from a stream or a Draco mesh name the values that the file was made from. The compression rounds the values, orders the vertices anew and drops triangles without area, so the decoded data may lie a little past them, and Haylen measures the bounds of a mesh from its decoded vertices.

A buffer that holds decoded bytes has the storage `decoded`, a buffer view keeps its stream in `compression` and a primitive keeps its Draco data in `draco`. A stream or a Draco mesh that breaks a rule of its extension or does not decode fails like any broken file, with the buffer view or the primitive it belongs to. A few bytes of Draco data can name billions of triangles, so the reader compares what they name with the accessors of the primitives and with `maxBufferBytes` before it makes room for the mesh:

```lua
local gltf = require('haylen.gltf')

local document = gltf.read('models/city.glb')
local primitive = document.meshes[1].primitives[1]
if primitive.draco then
    print('Draco data in buffer view ' .. primitive.draco.bufferView.index)
end
for _, view in ipairs(document.bufferViews) do
    if view.compression then
        print(view.index, view.compression.mode, view.compression.filter)
    end
end
```

## Solid meshes

A mesh that draws on the GPU splits a vertex wherever its normal, its texture coordinates or its material change, so the faces of a cube hold 24 vertices for its 8 corners and no longer join at their edges. The extension `EXT_mesh_manifold` keeps the solid: its manifold primitive draws the same triangles over the positions of the mesh with indices that join every edge of a triangle to the same edge of exactly one other triangle, run the other way, as a closed surface does, which tools that cut, join or measure the volume of solids need. The merges of the extension, `mergeIndices` and `mergeValues`, name the places of the indices of the primitives, taken one after another, and the vertex that takes each place, and the manifold indices usually store them as a sparse accessor over the indices of the primitives.

The reader checks every rule of the extension: the primitives of the mesh draw indexed triangles whose indices share one buffer view and whose attributes of one name share one accessor, the manifold draws triangles over those positions alone without a material or morph targets, every edge of its triangles pairs with one edge the other way, and its merges join vertices at one position into its indices. A file that breaks one fails with a sentence that names the mesh, and a surface that does not close fails with the problem `gltf::GltfReadError3D::Problem::NotManifold` in C++. The model of a file draws the primitives, and the manifold stays in the `manifold` of the mesh in the document:

```lua
local gltf = require('haylen.gltf')

local document = gltf.read('models/bracket.glb')
local manifold = document.meshes[1].manifold
if manifold then
    local corners = document:readUnsigned(manifold.primitive.indices)
    print(#corners / 3 .. ' triangles of a closed solid')
end
```

## Points with an octree

A scan of a street holds tens of millions of points, far more than a view can draw or a phone can hold. An octree splits such a cloud into nodes. The root holds a few points spread over the whole cloud, and each of the up to eight children of a node holds more of them in one octant of the cube of its parent. A program that draws the root and only the nodes near its camera shows the cloud as dense as its distance asks for. The models of Haylen draw such a cloud that way, as a [large point cloud](point-clouds.md), and with the option `stream` the points of a node load only when a view needs them.

The extension `HAYLEN_point_octree` stores that octree on a primitive of points. The build writes it for a large cloud, as [preparing a model](models.md#clouds-of-points) explains:

```json
{
  "mode": 0,
  "attributes": {"POSITION": 0, "NORMAL": 1, "COLOR_0": 2},
  "extensions": {"HAYLEN_point_octree": {"bufferView": 3, "corner": [-50.0, 0.0, -50.0], "size": 100.0}}
}
```

| Key | What it holds |
| --- | --- |
| `bufferView` | The table of the nodes, four bytes for each one. |
| `corner` | The corner of the cube of the root with the lowest coordinates, in the space of the primitive. |
| `size` | The length of each side of that cube, above 0. |

The nodes stand level by level from the root, and the points of the attributes stand in the order of the nodes. So the points of a node follow those of the node before it, and the children of a node follow those of the node before it. The four bytes of a node are these:

| Byte | What it holds |
| --- | --- |
| 0 | The octants that hold a child, one bit for each. The number of the bit is `x + 2y + 4z`, where each of `x`, `y` and `z` is 1 for the upper half of the cube. |
| 1 | The level of the grid of the points, from 0 to 21. The cube of the root splits into `2^level` cells along each axis, and the node holds at most one point in each cell. |
| 2 and 3 | The count of the points, from 1 to 4096, the lower byte first. |

The primitive draws points without indices and morph targets. A program that does not know the extension draws every point, since the attributes stay plain glTF. In C++, `gltf::GltfReader3D::InPlace::points` leaves the points in their file, and the `source` of the octree then reads the points of one node at a time.

## From C++

The reader lives in `haylen::gltf` in `haylen/3d/gltf/`, which the renderer, physics and tools include.

```cpp
#include "haylen/3d/gltf/AccessorReader3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/assets/Manager.hpp"

haylen::gltf::GltfReader3D reader = haylen::gltf::GltfReader3D::open(engine.getPackage(), "models/ship.gltf");
for (const std::string& file : reader.getExternalFiles()) {
    engine.getAssets().requireLocal(file);
}

reader.loadResources();
const haylen::gltf::GltfDocument3D document = reader.finish();
const std::vector<float> positions = haylen::gltf::AccessorReader3D::readFloats(document, *document.meshes[0].primitives[0].findAttribute("POSITION"));
```

The function `GltfReader3D::read` runs the three steps at once, from a package or from bytes in memory. The opening step and `GltfReader3D::read` take the limits and then the set of the extensions that the code of the caller reads, which a file may require. The engine keeps them in the `gltf::GltfExtensions3D` of `gltf::Gltf3DPlugin`, whose `add` takes a name with its owner and a `gltf::ExtensionReader3D`, or none for an extension whose JSON stays as it is, and returns its `core::Connection`. Its `getSet` hands the `gltf::ExtensionSet3D` of the moment to any thread. An `ExtensionReader3D` returns the value that takes the place of the data, or nothing, and adds the bytes that it unpacks through the `gltf::ExtensionDocument3D` of the call:

<!-- example
haylen::core::Lifetime getLifetime();
-->
```cpp
#include "haylen/3d/gltf/Gltf3DPlugin.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"

haylen::gltf::GltfExtensions3D& extensions = engine.getService<haylen::gltf::Gltf3DPlugin>().getExtensions();
const haylen::core::Connection wind = extensions.add("VENDOR_wind", getLifetime());
const haylen::gltf::GltfDocument3D document = haylen::gltf::GltfReader3D::read(engine.getPackage(), "models/tree.glb", {}, extensions.getSet());
```

`AccessorReader3D` reads an accessor as floats with `readFloats`, as doubles with `readDoubles` or as whole unsigned numbers with `readUnsigned`. It checks a document again, since code may change a document after the reader read it, and refuses what the document gives wrong with a `GltfReadError3D` that names the file and the accessor: a buffer view or a buffer that the document lacks (`InvalidIndex`), a buffer view outside its buffer (`BufferViewOutOfRange`), an accessor outside its buffer view (`AccessorOutOfRange`), a sparse part whose indices pass the count, do not grow or are not integers (`InvalidSparseIndices` or `AccessorFormat`), more values than the reader holds from one accessor (`LimitExceeded`) and, for `readFloats`, a double beyond the range of a float (`InvalidValue`). An accessor that the document lacks is a wrong call, which throws `std::out_of_range`.

## Writing files

A document writes back as one GLB file, which holds the data that the document loaded. The buffers, images and light profiles of a `.gltf` file that lie beside it, or in its `data:` URIs, move into the binary chunk, so the result needs no other file besides those of its videos and its sounds. Use it to join a model of several files into one, to send a model over the network or to export what a tool of your app changed:

```lua
local async = require('async')
local gltf = require('haylen.gltf')

async.spawn(function()
    local document = gltf.readAsync('models/ship.gltf'):await()
    gltf.writeAsync(document, 'exports/ship.glb'):await()
end)
```

The file reads as the same document, and other tools read it as any GLB file:

- **Every object** keeps its place in its list, its name, its `extras` and its extensions, those that Haylen does not know included.
- **Every number** keeps its value, written with the fewest digits that read as the same float.
- **Compressed data** stays as it was compressed. The streams of meshoptimizer and the meshes of Draco are copied as they are, so nothing loses quality twice.
- **Behavior graphs** keep every node, and a graph that an app changed or built in C++ is written as the app left it. A graph with a problem stays as the file had it.
- **Images** keep their bytes. A texture whose image is WebP or KTX2 names it through `EXT_texture_webp` or `KHR_texture_basisu`, so an image that the build of the app encoded into KTX2 takes the second one. The file requires the extension for a texture without a PNG or JPEG fallback, and a texture shows the same image as before.
- **Videos** keep their bytes, and a video in a file beside the document stays in that file, which the written file names by the same URI. The file requires `KHR_texture_video` for a texture that has a video and no image.
- **Sounds** keep their bytes, and a sound in a file beside the document stays in that file as a video does. The audio graphs keep every node and link. A graph with a problem stays as the file had it.
- **The lists of extensions** name what the file uses, so an extension that no object carries any more leaves them.

Four things differ from the file that was read. An animation without channels is left out, since glTF has no such animation. Several buffers become one, whose name and `extras` are those of the first. The shader that a build made for a material through `HAYLEN_material_shader` stays out, since it is a file of that build, while the [procedural graphs](models.md#procedural-graphs) that it came from stay. A value that a reader of `gltf.addExtension` made exists only in the tables of Lua, so the file keeps the JSON of the extension, while the value of a reader of C++ or of the contract takes the place of that JSON in the file. The bytes that a reader added are written like those of any buffer.

In C++, an app changes the document or builds one of its own before `gltf::GltfWriter3D` writes it. The writer trusts the document, so read the result once in a tool to check it against the rules of glTF:

```cpp
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/3d/gltf/GltfWriter3D.hpp"
#include "haylen/storage/UserStorage.hpp"

haylen::gltf::GltfDocument3D document = haylen::gltf::GltfReader3D::read(engine.getPackage(), "models/ship.glb");
document.nodes[0].name = "Hull";
engine.getStorage().write("exports/ship.glb", haylen::gltf::GltfWriter3D::write(document));
```

## Performance

The model benchmark, `haylen engine bench --suite models3d`, reads a skinned grid of a million vertices with normals, tangents, texture coordinates, joints and weights and two million triangles, a GLB file of 88 MiB in memory, and times each step on its own. On a Linux machine with an Intel Xeon Platinum 8488C, in the Release build:

| Step | Time |
| --- | --- |
| Open: the container, the JSON, the shape and the links | 0.03 ms |
| Open and load the buffers, which copies the binary chunk once | 46 ms |
| The rules of the data, one pass over a million vertices | 91 ms |
| Read the positions as floats | 4.3 ms |

So the rules of the data cost one linear pass, which runs on the task pool and never on the frame thread.

The benchmark also loads the file as a `model3d` asset: cold, which reads the file and makes its buffers, warm, while a handle still holds the model, and in the background. The background row times the frames that go on while the model loads, and the slowest of them is the hitch that a player would feel.

## Testing

The test files of the reader live in `engine/tests/data/gltf/content/`, made for the project by the module `haylen_art.gltf_fixtures` of `tools/haylen_art`: a cube in each of the three forms, a cylinder, an icosphere, a hierarchy with a mirrored node and instances, a skinned character, morph targets, cameras with a light, lamps of light profiles with the IES file of a desk lamp, a grid of 7 by 7 materials, scaled nodes and a mesh of points for collision shapes, a cube of glass that the alpha of its texture cuts, a texture of a WebP image and one of a KTX2 image of Basis Universal, the cube compressed by the streams of each extension of meshoptimizer and by Draco, from the streams in `engine/tests/data/gltf/streams/` that the encoders of meshoptimizer and Draco made, the cube of quantized attributes, the bodies, colliders, triggers and joints of glTF physics, one file for each part of the core and the broken files under `invalid/`. The command `uv run python -m haylen_art.gltf_fixtures --check` fails when a file differs from what the tool writes. The GPU tests draw every file of the core on one page and compare it on each graphics API, as [the GPU tests](../tools/testing.md#the-gpu-tests) describe. The fuzzer `haylen-gltf-fuzzer` of `haylen engine fuzz` starts from these files and also fuzzes the binary chunk and the `data:` URIs of documents whose shape is fixed.
