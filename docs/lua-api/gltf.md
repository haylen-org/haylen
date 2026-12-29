# 📖 `haylen.gltf`

The module `haylen.gltf` reads glTF 2.0 files of the package into a read-only `GltfDocument3D`, without making anything to draw, and writes a document as one GLB file. Use it in tools and in apps that read what a model holds, such as its node names, its animations or its `extras`. The [glTF guide](../3d/gltf.md) explains the two forms of a file, where their resources come from, the rules that the reader checks and its limits.

```lua
local gltf = require('haylen.gltf')
```

## Functions

### gltf.addExtension(name, options)

Adds an extension of glTF that the code of the app reads itself and returns its [`Connection`](signal.md#connection). From then on `gltf.read` and `gltf.readAsync` read a file that requires it, which fails otherwise, and the document keeps the extension as a table in the `extensions` of each object that carries it. The extension leaves when its connection disconnects or its owner ends. The [glTF guide](../3d/gltf.md#extensions) explains the extensions that Haylen knows.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | The owner that the extension ends with. |
| `read` | function or nil | `nil` | The reader `function(data, object, document)` of the extension, which runs after every read of a document that uses it. |

The reader runs once for each object that carries the extension, before `gltf.read` returns and before the promise of `gltf.readAsync` resolves: first the document itself, then the objects of the lists of the [document](#gltfdocument3d) in the alphabetical order of the lists, from `accessors` to `videos`, each followed by the objects inside it, such as its texture slots, its primitives or its channels and samplers. It receives the data of the extension, the object, which is the document for the extensions of the document, and the document. A value that it returns takes the place of the data in the table of extensions, and `nil` keeps the data. The `pbrExtensions` of a material and the `targetExtensions` of a channel count as tables of extensions too. An error of the reader is the error of `gltf.read`, or the rejection of the promise of `gltf.readAsync`, whose awaiters all receive the one document that the readers read. A reader that unpacks bytes reads them with [`document:readBufferView`](#documentreadbufferviewbufferview) and hands them to the document with [`document:addBufferView`](#documentaddbufferviewbytes-options) and [`document:setAccessorView`](#documentsetaccessorviewaccessor-bufferview-byteoffset).

```lua
local gltf = require('haylen.gltf')

gltf.addExtension('VENDOR_wind', {owner = self, read = function(data, object)
    return {strength = math.min(data.strength, 1), node = object.name}
end})
local tree = gltf.read('models/tree.glb')
local wind = tree.nodes[1].extensions.VENDOR_wind
print(wind.node, wind.strength)
```

### gltf.read(path, limits)

Reads the `.glb` or `.gltf` file at a path of the content folder, with the files beside it, and returns its `GltfDocument3D`. It runs on the frame thread, so it suits small files and tools. It fails for a file that is not on the device yet, and so does it for a file beside the document, since a synchronous read never waits for a download. The optional table `limits` bounds what one file may ask the reader to hold, as [limits](#limits) lists.

```lua
local gltf = require('haylen.gltf')

local document = gltf.read('models/ship.glb')
for _, node in ipairs(document.nodes) do
    print(node.index, node.name)
end
```

### gltf.readAsync(path, options)

Reads the same as `gltf.read` off the frame thread and returns a promise of the `GltfDocument3D`. It first brings the file onto the device, then the files beside it that the document names, opens and loads them on the I/O pool and checks the data on the task pool. A file that could not be brought or read rejects the promise with a code of [`assets.loadAsync`](assets.md#assetsloadasyncpath-type-options), such as `notFound`, `download` or `unreadable`, and a document that the reader refuses with the code `failed` and the sentence of the reader.

The optional table `options` takes:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

The options also take the keys of [limits](#limits).

```lua
local async = require('async')
local gltf = require('haylen.gltf')

async.spawn(function()
    local document, failure = gltf.readAsync('models/ship.gltf'):await()
    if not document then
        print(failure)
        return
    end
    print(document.asset.generator)
end)
```

### gltf.decode(name, bytes, limits)

Reads a document from bytes that the app holds, such as a model that the app downloaded or that the person picked, and returns its `GltfDocument3D`. The bytes are a string, a view of [`dataview`](https://github.com/varn-org/varn/blob/main/docs/lua-api/dataview.md) or a float buffer, and they hold a GLB file or a `.gltf` file whose buffers and images are `data:` URIs, since bytes in memory have no files beside them. The `name` stands for the path of the file in the messages and in the `file` of the document. Bytes from outside the app may be hostile, so the optional table `limits` bounds them, as [limits](#limits) lists.

```lua
local gltf = require('haylen.gltf')
local storage = require('haylen.storage')

local document = gltf.decode('downloads/ship.glb', storage.readText('downloads/ship.glb'), {maxBufferBytes = 16 * 1024 * 1024})
print(document.file, #document.meshes)
```

### gltf.decodeAsync(name, bytes, options)

Reads the same as `gltf.decode` on the task pool and returns a promise of the `GltfDocument3D`. The bytes are copied once, so the app may change its own bytes at once. The options take the `owner` and the `cancel` of [`gltf.readAsync`](#gltfreadasyncpath-options) and the keys of [limits](#limits).

```lua
local async = require('async')
local gltf = require('haylen.gltf')
local storage = require('haylen.storage')

async.spawn(function()
    local bytes, problem = storage.readTextAsync('downloads/ship.glb'):await()
    if not bytes then
        print(problem)
        return
    end

    local document, failure = gltf.decodeAsync('downloads/ship.glb', bytes, {maxObjects = 100000}):await()
    print(document and #document.nodes or failure)
end)
```

### gltf.encode(document)

Returns the bytes of a [document](#gltfdocument3d) as one GLB file, in a string. The file holds the buffers, the images and the light profiles of the document, also those that came from files beside it, while a video or a sound that lies in a file of its own stays there, and the file names it. The [glTF guide](../3d/gltf.md#writing-files) explains what the file keeps. It runs on the frame thread, so it suits small files and tools.

```lua
local gltf = require('haylen.gltf')

local bytes = gltf.encode(gltf.read('models/ship.gltf'))
print(#bytes, 'bytes in one file')
```

### gltf.encodeAsync(document, options)

Encodes the same as `gltf.encode` on the task pool and returns a promise of the bytes. The options take the `owner` and the `cancel` of [`gltf.readAsync`](#gltfreadasyncpath-options).

```lua
local haylen = require('haylen')
local gltf = require('haylen.gltf')

haylen.spawn(function()
    local document = gltf.readAsync('models/ship.gltf'):await()
    local bytes = gltf.encodeAsync(document, {owner = self}):await()
    self.upload:send(bytes)
end, {owner = self})
```

### gltf.write(document, path)

Writes a document as one GLB file at a path of the [storage](storage.md) of the app. It encodes and writes on the frame thread, so it suits small files and tools.

```lua
local gltf = require('haylen.gltf')

gltf.write(gltf.read('models/ship.gltf'), 'exports/ship.glb')
```

### gltf.writeAsync(document, path, options)

Writes the same as `gltf.write` without holding a frame up: the file encodes on the task pool and the storage writes it on the I/O pool. The promise resolves with `true` once the file is whole and rejects with the reason of a write that failed. The options take the `owner` and the `cancel` of [`gltf.readAsync`](#gltfreadasyncpath-options).

```lua
local async = require('async')
local gltf = require('haylen.gltf')

async.spawn(function()
    local document = gltf.readAsync('models/ship.gltf'):await()
    local written, failure = gltf.writeAsync(document, 'exports/ship.glb'):await()
    print(written and 'Exported.' or failure)
end)
```

### gltf.parsePointer(pointer)

Tells which property a JSON pointer of `KHR_animation_pointer` names, such as the `pointer` of a [channel](#animations), and returns `{object, index, property, texture, graph}`, or nil for a pointer that names no property that the reader knows, such as one of an extension of another vendor. The `object` is the kind of the object, `index` its place in its list counted from zero, `property` the property, and `texture` the texture of a property of a texture transform, which is nil for every other property. The `graph` is the place of the audio graph of a node of `KHR_audio_graph`, which is nil for every other object. The [enum names](#enum-names) list the names of the three.

```lua
local gltf = require('haylen.gltf')

local target = gltf.parsePointer('/materials/2/pbrMetallicRoughness/baseColorTexture/extensions/KHR_texture_transform/offset')
print(target.object, target.index, target.property, target.texture)
```

### Limits

Every read takes the most that one file may ask the reader to hold, so a hostile file never runs out the memory or the time of the app. A file past a limit fails with a sentence that names the limit it passed, its value and how to raise it. The [guide](../3d/gltf.md#limits) shows when to change them. The option `limits` of a load of the asset type [`model3d`](assets.md#asset-types) and of [`graphics3d.newModelAsync`](graphics3d.md#graphics3dnewmodelasyncbytes-options) takes a table of the same keys.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `maxJsonBytes` | integer | 67108864 | The bytes of the JSON of the document. |
| `maxJsonDepth` | integer | 128 | How deep the objects and arrays of the JSON nest. |
| `maxNodeDepth` | integer | 256 | How deep the nodes nest, with the root and the deepest node counted. |
| `maxJointSets` | integer | 32 | The sets of joints and weights of the vertices of one primitive, with four joints in each set. |
| `maxBufferBytes` | integer | 1073741824 | The bytes of every buffer of the file together. |
| `maxValueBytes` | integer | 4294967296 | The bytes of the values that the read decodes and checks, and of those that a model then holds. |
| `maxDataUriBytes` | integer | 33554432 | The bytes of one `data:` URI. |
| `maxImageBytes` | integer | 268435456 | The bytes of one image. |
| `maxAudioBytes` | integer | 268435456 | The bytes of one sound of `KHR_audio_emitter`. |
| `maxLightProfileBytes` | integer | 16777216 | The bytes of one light profile of `EXT_lights_ies`. |
| `maxShaderBytes` | integer | 67108864 | The bytes of the shader package of one material of `HAYLEN_material_shader`. |
| `maxFileBytes` | integer | 4294967296 | The bytes of the images, sounds, light profiles and shaders in files beside the document together, a file once for each time that the document names it. |
| `maxObjects` | integer | 2097152 | The objects of every list of the document together. |

### Enum names

| Field | Names |
| --- | --- |
| `componentType`, `indicesComponentType` | `'byte'`, `'unsignedByte'`, `'short'`, `'unsignedShort'`, `'unsignedInt'`, `'float'`, `'double'` |
| `type` of an accessor | `'scalar'`, `'vec2'`, `'vec3'`, `'vec4'`, `'mat2'`, `'mat3'`, `'mat4'` |
| `colorSpace` of a `gaussianSplatting` | `'srgbRec709Display'`, `'linRec709Display'` |
| `mode` | `'points'`, `'lines'`, `'lineLoop'`, `'lineStrip'`, `'triangles'`, `'triangleStrip'`, `'triangleFan'` |
| `magFilter`, `minFilter` | `'nearest'`, `'linear'`, `'nearestMipmapNearest'`, `'linearMipmapNearest'`, `'nearestMipmapLinear'`, `'linearMipmapLinear'` |
| `wrapS`, `wrapT` | `'clampToEdge'`, `'mirroredRepeat'`, `'repeat'` |
| `alphaMode` | `'opaque'`, `'mask'`, `'blend'` |
| `type` of a camera | `'perspective'`, `'orthographic'` |
| `type` of a light | `'directional'`, `'point'`, `'spot'` |
| `path` | `'translation'`, `'rotation'`, `'scale'`, `'weights'`, `'pointer'` |
| `interpolation` | `'step'`, `'linear'`, `'cubicSpline'` |
| `object` of a pointer | `'node'`, `'mesh'`, `'camera'`, `'light'`, `'material'`, `'texture'`, `'audioNode'`, `'audioSource'` |
| `property` of a pointer | `'translation'`, `'rotation'`, `'scale'`, `'weights'`, `'visible'`, `'selectable'`, `'hoverable'`, `'orthographicXmag'`, `'orthographicYmag'`, `'orthographicZnear'`, `'orthographicZfar'`, `'perspectiveAspectRatio'`, `'perspectiveYfov'`, `'perspectiveZnear'`, `'perspectiveZfar'`, `'color'`, `'intensity'`, `'range'`, `'spotInnerConeAngle'`, `'spotOuterConeAngle'`, `'baseColorFactor'`, `'metallicFactor'`, `'roughnessFactor'`, `'alphaCutoff'`, `'emissiveFactor'`, `'normalScale'`, `'occlusionStrength'`, `'emissiveStrength'`, `'ior'`, `'dispersion'`, `'transmissionFactor'`, `'thicknessFactor'`, `'attenuationDistance'`, `'attenuationColor'`, `'clearcoatFactor'`, `'clearcoatRoughnessFactor'`, `'clearcoatNormalScale'`, `'specularFactor'`, `'specularColorFactor'`, `'sheenColorFactor'`, `'sheenRoughnessFactor'`, `'iridescenceFactor'`, `'iridescenceIor'`, `'iridescenceThicknessMinimum'`, `'iridescenceThicknessMaximum'`, `'anisotropyStrength'`, `'anisotropyRotation'`, `'diffuseTransmissionFactor'`, `'diffuseTransmissionColorFactor'`, `'scatterStrengthFactor'`, `'multiscatterColorFactor'`, `'scatterAnisotropy'`, `'retroreflectionFactor'`, `'textureOffset'`, `'textureRotation'`, `'textureScale'`, `'videoPlayhead'`, `'videoLoop'`, `'audioGain'`, `'audioDelayTime'`, `'audioFrequency'`, `'audioQualityFactor'`, `'audioDetune'`, `'audioBypass'`, `'audioLoopStart'`, `'audioLoopEnd'`, `'audioOffset'`, `'audioWhen'`, `'audioDuration'`, `'audioPlaybackRate'` |
| `texture` of a pointer | `'baseColor'`, `'metallicRoughness'`, `'normal'`, `'occlusion'`, `'emissive'`, `'clearcoat'`, `'clearcoatRoughness'`, `'clearcoatNormal'`, `'specular'`, `'specularColor'`, `'sheenColor'`, `'sheenRoughness'`, `'iridescence'`, `'iridescenceThickness'`, `'anisotropy'`, `'diffuseTransmission'`, `'diffuseTransmissionColor'`, `'scatterStrength'`, `'multiscatterColor'`, `'transmission'`, `'thickness'`, `'retroreflection'` |
| `target` | `'arrayBuffer'`, `'elementArrayBuffer'` |
| `storage` | `'glb'`, `'file'`, `'dataUri'`, `'bufferView'`, `'decoded'`, `'extension'` |
| `mode` of the `compression` of a buffer view | `'attributes'`, `'triangles'`, `'indices'` |
| `filter` | `'none'`, `'octahedral'`, `'quaternion'`, `'exponential'`, `'color'` |

## GltfDocument3D

A read-only glTF document. Its properties are Lua tables that form one graph: a reference between objects is the table of the object itself, so `document.nodes[1].mesh.primitives[1].material` is a material table of `document.materials`. The graph builds once, the first time a property is read, and every read returns the same tables. Every object table holds `index`, its place in its list of the file counted from zero, as the file and the messages of the reader count it, so `document.nodes[1].index` is `0`. Objects keep the `name`, the `extras` and the `extensions` that the file gives them, as Lua values, and a field the file leaves out is nil. Enums are the names that the [enum names](#enum-names) list.

### Document properties

| Property | Type | Meaning |
| --- | --- | --- |
| `file` | string | The path the document was read from. |
| `asset` | table | `{version, minVersion, generator, copyright, extras, extensions}` of the file. |
| `scene` | table or nil | The scene to show when the app names none. |
| `scenes` | list | Scenes, each `{index, name, nodes, imageLight, audioEmitters}` with its root nodes, the [image light](#image-lights) of `EXT_lights_image_based` around it, or nil, and the list of the [audio emitters](#audio-emitters) that sound everywhere in it. |
| `nodes` | list | [Nodes](#nodes). |
| `meshes` | list | [Meshes](#meshes) with their primitives. |
| `materials` | list | [Materials](#materials). |
| `textures` | list | Textures, each `{index, name, sampler, source, image, video}`, where `source` is the PNG or JPEG image of the texture and `image` is the one it shows: its KTX2 image of `KHR_texture_basisu`, else its WebP image of `EXT_texture_webp`, else its `source`. The `video` of `KHR_texture_video` is `{source, playhead, autoplay, loop}`, the [video](#videos) that plays in place of the image, the time in seconds that it starts at, whether it plays by itself and whether it starts again at its end. Each of them may be nil. |
| `samplers` | list | Samplers, each `{index, name, magFilter, minFilter, wrapS, wrapT}`, with nil filters that the renderer chooses. |
| `images` | list | Images, each `{index, name, storage, bufferView, uri, path, mimeType}`. The `uri` and `path`, the path in the content folder, are those of an image in a file beside the document. |
| `cameras` | list | [Cameras](#cameras). |
| `lights` | list | [Lights](#lights) of `KHR_lights_punctual`. |
| `imageLights` | list | [Image lights](#image-lights) of `EXT_lights_image_based`. |
| `lightProfiles` | list | [Light profiles](#light-profiles) of `EXT_lights_ies`. |
| `videos` | list | [Videos](#videos) of `KHR_texture_video`. |
| `audioClips` | list | [Audio clips](#audio-clips) of `KHR_audio_emitter`. |
| `audioSources` | list | [Audio sources](#audio-sources) of `KHR_audio_emitter`. |
| `audioEmitters` | list | [Audio emitters](#audio-emitters) of `KHR_audio_emitter`. |
| `audioGraphs` | list | [Audio graphs](#audio-graphs) of `KHR_audio_graph`. |
| `skins` | list | Skins, each `{index, name, inverseBindMatrices, skeleton, joints}`, with an accessor, a node and a list of nodes. |
| `animations` | list | [Animations](#animations). |
| `accessors` | list | [Accessors](#accessors). |
| `bufferViews` | list | Buffer views, each `{index, name, buffer, byteOffset, byteLength, byteStride, target, compression}`. The `compression` of a view whose bytes decode from a stream of `EXT_meshopt_compression` or `KHR_meshopt_compression` is `{extension, buffer, byteOffset, byteLength, byteStride, count, mode, filter}`, the range of the stream and the elements it decodes into. The views of the accessors of meshes of Draco come after the views of the file. |
| `buffers` | list | Buffers, each `{index, name, storage, uri, path, byteLength}`. A fallback buffer of compressed streams has the storage `'decoded'`, as does the buffer after the buffers of the file that holds the meshes of Draco, and a buffer that the reader of an [added extension](#gltfaddextensionname-options) unpacked has the storage `'extension'`. |
| `variants` | list | The names of the variants of the materials of `KHR_materials_variants`, empty for a file without them. |
| `xmpPackets` | list | The packets of metadata of `KHR_xmp_json_ld`, each a table of JSON-LD such as `{['dc:title'] = 'Boxes', ['xmpRights:UsageTerms'] = 'MIT License'}`. An object names its packet by its place, counted from zero, in `extensions.KHR_xmp_json_ld.packet`, so `document.xmpPackets[document.asset.extensions.KHR_xmp_json_ld.packet + 1]` is the metadata of the file, and a packet that the file lacks fails to read. |
| `extensionsUsed` | list | The names of the extensions the file uses. |
| `extensionsRequired` | list | The names of the extensions the file needs. |
| `extras` | any | The `extras` of the document. |
| `extensions` | table or nil | The `extensions` of the document. |

### Nodes

A node is `{index, name, children, parent, camera, light, profileLight, audioEmitter, mesh, skin, matrix, translation, rotation, scale, localMatrix, weights, instanceAttributes, lightMapPlace, shadowMask, lightProbes, reflectionProbe, lods, lodCoverages, lodErrors, visible, selectable, hoverable}`. The `children` are node tables and `parent` the one node whose children list it, and `light` is the light of `KHR_lights_punctual` that the node places. The `profileLight` is the light of `EXT_lights_ies` that the node places, `{profile, multiplier, color}` with the table of its [light profile](#light-profiles), the factor of its candela values and its linear color as a `Vec3`, or nil. The `audioEmitter` is the [audio emitter](#audio-emitters) that sounds from the node, or nil. The `matrix`, a `Mat4`, is there only when the file gives one, and `translation` and `rotation`, a `Vec3` and a `Quat`, and `scale` always hold the transform, split from the matrix when the file gives one. The `localMatrix` is the transform relative to the parent, and `weights` the morph weights that replace those of the mesh, empty when the node keeps them. The `instanceAttributes` map the names of the attributes of the copies of `EXT_mesh_gpu_instancing` to their accessor tables, such as `TRANSLATION`, `ROTATION`, `SCALE` and the attributes of the app that start with an underscore, such as `_ID`, and are empty for a node without copies. The `lightMapPlace` is the part of the light map of its material that holds the light of the node, a `Vec4` of its corner and its size from `HAYLEN_lightmap`, and nil without it, as the [lightmaps guide](../3d/lightmaps.md#one-material-for-many-copies) explains. The `shadowMask` is the channel of the shadow mask of the materials that holds the baked shadows of the light of the node, from 0 for red to 3 for alpha, and nil for a light without them. The `lightProbes` are the baked light probes of `HAYLEN_light_probes` around the node, `{size, counts, blendDistance, harmonics, weights}`: the size of their box and the counts along its axes, each a `Vec3`, the meters past the box over which their light fades out, the accessor of the harmonics, nine for each probe, and the accessor of the weights, nil where all the probes count. The `reflectionProbe` is the baked reflection of `HAYLEN_reflection_probe`, `{size, captureOffset, blendDistance, resolution, faces, intensity}`: the size of its box and the place of its eye from the middle as `Vec3` values, the meters past the box over which it fades out, the side of a face in pixels, the list of the tables of its six images and the scale of their light. Both are nil for a node without them, and the [lightmaps guide](../3d/lightmaps.md#light-for-what-moves) explains how a bake makes them. The `lods` are the node tables of the lower levels of detail of `MSFT_lod`, each simpler than the one before it, `lodErrors` the errors of `HAYLEN_lod_errors`, one for each lower level as a share of the diameter of the sphere around the mesh, and `lodCoverages` the shares of the screen of `MSFT_screencoverage` in its `extras`, the share below which each level gives way to the next and one more below which the lowest gives way to nothing, both empty without the extension, and the shares also where their count or order gives no level a place, which the log says. The booleans `visible`, `selectable` and `hoverable` say whether the node and its descendants show, as `KHR_node_visibility` gives it, and whether a person may select the node and hover over it, as `KHR_node_selectability` and `KHR_node_hoverability` give them, each `true` without its extension.

### Meshes

A mesh is `{index, name, primitives, weights, manifold}`, with the default morph `weights`, and the `manifold` of `EXT_mesh_manifold` is `{primitive, mergeIndices, mergeValues}`, the primitive of triangles that joins its faces into a closed solid and the accessors of its merges, each nil when the file gives none, or nil for a mesh without the extension, as the [glTF guide](../3d/gltf.md#solid-meshes) explains. Each primitive is `{attributes, indices, material, mode, targets, draco, variantMaterials, gaussianSplatting, octree, extras, extensions}`: `attributes` maps each attribute name, such as `POSITION` or `TEXCOORD_1`, to its accessor, `indices` is an accessor or nil, `material` a material or nil for the default material, and `targets` a list of morph targets, each mapping attribute names to accessors. The `draco` of a primitive that `KHR_draco_mesh_compression` compresses is `{bufferView, attributes}`, the buffer view of its Draco data and the id that the data gives each attribute name, and its accessors read the decoded values. The `variantMaterials` of a primitive of `KHR_materials_variants` is a list of `{material, variants, name}`, the material that the primitive draws with in the variants whose names `variants` lists, while it keeps its `material` in the variants that no mapping names, and a primitive that maps one variant to two materials fails to read. The `gaussianSplatting` of a primitive of points of `KHR_gaussian_splatting` is `{colorSpace, degree, spzBufferView}`, the color space of its spherical harmonics, their highest degree, from 0 to 3, which the attributes `KHR_gaussian_splatting:SH_DEGREE_<l>_COEF_<n>` of the primitive hold, and the buffer view of the compressed splats of `KHR_gaussian_splatting_compression_spz_2`, nil for splats that the attributes hold, or nil for a primitive without the extension, and a primitive whose splat attributes are missing or of the wrong type fails to read. The `octree` of a primitive of points of `HAYLEN_point_octree` is `{bufferView, corner, size}`, the buffer view of the table of its nodes, and the lowest corner, a `Vec3`, and the side of the cube of its root, as the [glTF guide](../3d/gltf.md#points-with-an-octree) explains, or nil for a primitive without the extension.

### Materials

A material is `{index, name, baseColorFactor, baseColorTexture, metallicFactor, roughnessFactor, metallicRoughnessTexture, normalTexture, normalScale, occlusionTexture, occlusionStrength, emissiveTexture, emissiveFactor, alphaMode, alphaCutoff, doubleSided, lods, pbrExtras, pbrExtensions}`. The `lods` are the material tables of the lower levels of detail of `MSFT_lod`, each simpler than the one before it, and empty without the extension. The `baseColorFactor` is a `Vec4` and the `emissiveFactor` a `Vec3`, both linear. Each texture, nil when the material has none, is `{texture, texCoord, transform, extras, extensions}`, where `texCoord` names the set of texture coordinates it reads at and `transform`, nil without `KHR_texture_transform`, is `{offset, rotation, scale, texCoord}` with the `offset` and the `scale` as `Vec2` values, the `rotation` in radians and a `texCoord` that the transform reads in place of the one of the texture, or nil.

A material also holds the layers of the extensions of materials it has, each nil without its extension, with the defaults of its specification and its factors linear: `clearcoat` of `KHR_materials_clearcoat` is `{factor, texture, roughnessFactor, roughnessTexture, normalTexture, normalScale}`, `specular` of `KHR_materials_specular` is `{factor, texture, colorFactor, colorTexture}`, `sheen` of `KHR_materials_sheen` is `{colorFactor, colorTexture, roughnessFactor, roughnessTexture}`, `iridescence` of `KHR_materials_iridescence` is `{factor, texture, ior, thicknessMinimum, thicknessMaximum, thicknessTexture}`, `anisotropy` of `KHR_materials_anisotropy` is `{strength, rotation, texture}`, `diffuseTransmission` of `KHR_materials_diffuse_transmission` is `{factor, texture, colorFactor, colorTexture}`, `scatter` of `KHR_materials_scatter` is `{strengthFactor, strengthTexture, multiscatterColorFactor, multiscatterColorTexture, anisotropy}`, `retroreflection` of `KHR_materials_retroreflection` is `{factor, texture}`, the share of the reflection of the base that goes back toward the light and the texture whose red channel scales it, `transmission` of `KHR_materials_transmission` is `{factor, texture}`, `volume` of `KHR_materials_volume` is `{thicknessFactor, thicknessTexture, attenuationDistance, attenuationColor}`, and `dispersion` of `KHR_materials_dispersion`, `emissiveStrength` of `KHR_materials_emissive_strength` and `ior` of `KHR_materials_ior` are numbers. The colors are `Vec3` values. The `impostor` of `HAYLEN_impostor` is `{views, hemisphere, center, radius, normalDepthTexture}`, the views along each side of the square grid that the textures of the material hold, whether they look from above the horizon alone, the middle as a `Vec3` and the radius of the sphere of the model that they show, and the texture of its normals with its depths in alpha, as the [guide of surfaces](../3d/surfaces.md#impostors) explains. The `lightMap` of `HAYLEN_lightmap` is `{texture, range, directionTexture, shadowMaskTexture, bicubic}`, the image of the baked light and the brightest light it holds, the images of its directions and of the shadows of the mixed lights, each nil when the file gives none, and whether the light blends its texels by a cubic curve, as the [lightmaps guide](../3d/lightmaps.md) explains. The `shader` of `HAYLEN_material_shader` is `{uri, path, textures}`, the address of the package as the file writes it, its path in the content folder and a list of the textures that the shader reads, each `{name, color, texture}` with the name of its parameter, whether it holds colors and its texture, as [procedural graphs](../3d/models.md#procedural-graphs) explain. The field `unlit` is `true` for a material of `KHR_materials_unlit`, which shows its base color without light, and `false` otherwise. These layers and their maps become the options of a [`Material3D`](graphics3d.md#material3d) of the same names, as the [materials guide](../3d/materials.md#layers-of-materials) shows, and a [model](../3d/models.md) makes those materials for the app.

### Cameras

A camera is `{index, name, type}` with `perspective = {aspectRatio, yfov, zfar, znear}`, whose `aspectRatio` and `zfar` may be nil, or `orthographic = {xmag, ymag, zfar, znear}`. Distances are in meters and `yfov` in radians.

### Lights

A light is `{index, name, type, color, intensity, range}`, with `spot = {innerConeAngle, outerConeAngle}` for a spot light. It shines along negative `z` of its node. The `color` is a linear `Vec3`, the `intensity` of a directional light is in lux and that of a point or spot light in candela, `range` in meters is nil for a light without an end, and the angles of the cone are in radians from the direction of the light.

### Image lights

An image light is `{index, name, rotation, intensity, irradianceCoefficients, specularImageSize, specularImages}`, the light around a scene of `EXT_lights_image_based`. The `rotation` is a `Quat` that turns the light, `irradianceCoefficients` the nine `Vec3` of the spherical harmonics of its irradiance in the order of their bands, `specularImageSize` the side in pixels of the faces of its sharp level, a power of two, and `specularImages` a list of its levels from the sharpest, each a list of six image tables in the order +X, -X, +Y, -Y, +Z and -Z. A [model](../3d/models.md#image-based-light-of-gltf) gives the light of its scene as its `environment`.

### Light profiles

A light profile is `{index, name, storage, bufferView, uri, path}`, the IES file of `EXT_lights_ies` that the point lights of nodes shine by, whose text lies in a buffer view, a file beside the document or a `data:` URI. The `uri` and `path`, the path in the content folder, are those of a profile in a file beside the document, which the reader reads with the buffers and the images. The function [`document:readLightProfile`](#documentreadlightprofileprofile) gives its text, which [`lighting3d.newLightProfile`](lighting3d.md#lighting3dnewlightprofiletext-name) reads.

### Videos

A video is `{index, name, storage, bufferView, uri, path, mimeType}`, a file of `KHR_texture_video` that textures play, whose bytes lie in a buffer view, a file beside the document or a `data:` URI. The `uri` and `path`, the path in the content folder, are those of a video in a file beside the document. The reader only checks that the package holds that file, since a video streams while it plays, so [`video.load`](video.md#videoloadfile-options) takes the `path`. The function [`document:readVideo`](#documentreadvideovideo) gives the bytes of any other video. The `mimeType` may name the codecs, such as `'video/webm;codecs=vp9'`.

### Audio clips

An audio clip is `{index, name, storage, bufferView, uri, path, mimeType}`, an encoded sound of the `audio` list of `KHR_audio_emitter`, whose bytes lie in a buffer view, a file beside the document or a `data:` URI. The `uri` and `path`, the path in the content folder, are those of a sound in a file beside the document, which the reader reads with the buffers and the images. The function [`document:readAudioClip`](#documentreadaudioclipclip) gives its bytes.

### Audio sources

An audio source is `{index, name, clip, gain, loop, autoPlay, state, loopStart, loopEnd, offset, when, duration, playbackRate, priority, channelInterpretation}`, which plays a `clip` of `document.audioClips`. The `state` that it starts in is `'playing'`, `'paused'` or `'stopped'`, the one of `KHR_audio_graph` or else the one that `autoPlay` gives. The other fields are those of `KHR_audio_graph`: the loop from `loopStart` to `loopEnd` in seconds, which spans the whole sound while its end is not past its start, the second of the sound that the source starts at, the seconds that it waits before, the longest that it plays, or nil for a source without an end, the speed that it plays at, its priority from 0, the highest, to 256, and how it changes its count of channels, `'speakers'` or `'discrete'`.

### Audio emitters

An audio emitter is `{index, name, gain, sources, positional}`, which sounds the list of its `sources`, or what the audio graphs that name it make in their place. The field `positional` is nil for an emitter that sounds everywhere, and `{coneInnerAngle, coneOuterAngle, coneOuterGain, distanceModel, refDistance, rolloffFactor, maxDistance}` for one that sounds from its node. The angles are in radians and the distances in meters, `distanceModel` is `'linear'`, `'inverse'` or `'exponential'`, and `maxDistance` is nil for an emitter that fades without an end.

### Audio graphs

An audio graph is `{index, name, problem, nodes, connections, inputs, outputs}`. A graph that breaks a rule of `KHR_audio_graph` has no nodes and says why in `problem`, which is nil for every other one.

- A node is `{index, kind, label, bypass}` with the values of its kind, as the table below lists.
- A connection is `{from, output, to, input}`, the nodes that it joins with the places of their outputs and inputs, counted from zero.
- An input is `{source, to, input}`, an [audio source](#audio-sources) that feeds a node.
- An output is `{from, output, emitter}`, a node that feeds an [audio emitter](#audio-emitters).

| Kind | Fields |
| --- | --- |
| `'oscillator'` | `waveform`, `'sine'`, `'square'`, `'triangle'`, `'sawtooth'` or `'custom'`, `frequency` in hertz, `detune` in cents and `pulseWidth`, the share of its period that a square wave stays up. |
| `'gain'` | `gain`, `interpolation`, `'linear'` or `'custom'`, and `duration`, the seconds that a change of the gain takes. |
| `'delay'` | `delayTime` and `maxDelayTime` in seconds. |
| `'waveshaper'` | `amount`, `oversample`, which is 1, 2 or 4, and `curve`, a list of numbers from -1 to 1, or nil. |
| `'lowpass'`, `'highpass'`, `'bandpass'`, `'notch'`, `'allpass'` | `frequency` in hertz and `qualityFactor`. |
| `'lowShelf'`, `'highShelf'`, `'peak'` | `frequency`, `qualityFactor` and `gain` in decibels. |
| `'channelSplitter'`, `'channelMerger'` | `channelInterpretation`, `'speakers'` or `'discrete'`. |
| `'channelMixer'` | `outputChannels` and `channelInterpretation`. |
| `'audioMixer'` | None. |

### Animations

An animation is `{index, name, duration, samplers, channels}`. Its `duration` is the latest time of its samplers in seconds. Each sampler is `{index, input, output, interpolation}`, with the accessors of the times and of the values. Each channel is `{sampler, node, path, pointer, extras, extensions, targetExtras, targetExtensions}`, where `sampler` is a sampler table of the same animation and `node` nil when an extension names the target. A channel of `KHR_animation_pointer` has the path `'pointer'` and holds in `pointer` the JSON pointer of the property it animates, such as `'/materials/0/pbrMetallicRoughness/baseColorFactor'`, which is nil for the other channels.

### Accessors

An accessor is `{index, name, bufferView, byteOffset, componentType, normalized, count, type, min, max, sparse}`, where `min` and `max` are lists of numbers or nil. A sparse accessor has `sparse = {count, indicesBufferView, indicesByteOffset, indicesComponentType, valuesBufferView, valuesByteOffset}`.

### document:readAccessor(accessor)

Reads an accessor table of the document as a `FloatBuffer` of [`haylen.collections`](collections.md), with every component of every element in order, matrices by columns, the values of a sparse part in place and normalized integers turned into floats. An accessor of more values than a float buffer takes raises `The accessor holds more values than a float buffer takes, so read it from C++.`.

```lua
local gltf = require('haylen.gltf')

local document = gltf.read('models/ship.glb')
local positions = document:readAccessor(document.meshes[1].primitives[1].attributes.POSITION)
print(#positions / 3)
```

### document:readDoubles(accessor)

Reads an accessor table of the document as a list of numbers in double precision, in the order of `document:readAccessor`, so the doubles of a file that requires `KHR_accessor_float64`, such as the positions of a large world, keep every digit that a float would lose.

```lua
local gltf = require('haylen.gltf')

local document = gltf.read('maps/city.glb')
local positions = document:readDoubles(document.meshes[1].primitives[1].attributes.POSITION)
print(positions[1], positions[2], positions[3])
```

### document:readUnsigned(accessor)

Reads an accessor of unsigned integers that are not normalized, such as indices or joints, as a list of integers. Another accessor raises `The function that reads unsigned integers takes an accessor of unsigned integers that are not normalized.`.

```lua
local gltf = require('haylen.gltf')

local document = gltf.read('models/ship.glb')
local indices = document:readUnsigned(document.meshes[1].primitives[1].indices)
print(#indices / 3)
```

### document:readBufferView(bufferView)

Returns a copy of the bytes of a buffer view of `document.bufferViews` as a data view of the module [`dataview`](https://github.com/varn-org/varn/blob/main/docs/lua-api/dataview.md), whose `read` gives them as a string.

```lua
local gltf = require('haylen.gltf')

local document = gltf.read('models/ship.glb')
local bytes = document:readBufferView(document.bufferViews[1])
print(#bytes)
```

### document:addBufferView(bytes, options)

Adds a copy of the bytes that the reader of an [added extension](#gltfaddextensionname-options) unpacked, a string, a data view or a `FloatBuffer`, and returns the new table of `document.bufferViews` that holds them all, after the buffer views of the file. Only a reader calls it, while it runs. The buffers of the document together hold at most the `maxBufferBytes` of the [limits](#limits) of the read.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `byteStride` | integer | `0` | How many bytes apart the elements start, a multiple of 4 up to 252, or 0 for elements that follow each other. |

```lua
local collections = require('haylen.collections')
local gltf = require('haylen.gltf')

gltf.addExtension('STUDIO_ramp', {read = function(data, accessor, document)
    local values = collections.newFloatBuffer(accessor.count)
    for index = 1, accessor.count do
        values[index] = (index - 1) * data.step
    end
    document:setAccessorView(accessor, document:addBufferView(values))
end})
```

### document:setAccessorView(accessor, bufferView, byteOffset)

Gives an accessor the bytes of a buffer view, from the offset `byteOffset` in bytes, 0 by default, in place of the bytes that it had. Only the reader of an added extension calls it, while it runs. The elements of the accessor must fit in the view, and once every reader ran, their values are checked by the rules of glTF, whose failure is the failure of the read.

```lua
gltf.addExtension('STUDIO_packed_points', {read = function(data, primitive, document)
    local packed = document:readBufferView(document.bufferViews[data.bufferView + 1])
    document:setAccessorView(primitive.attributes.POSITION, document:addBufferView(Points.unpack(packed, data.scale)))
end})
```

### document:readLightProfile(profile)

Returns the text of the IES file of a light profile of the document as a string, for a profile of `document.lightProfiles`.

```lua
local lighting3d = require('haylen.lighting3d')

local profile = document.lightProfiles[1]
local light = lighting3d.newLightProfile(document:readLightProfile(profile), profile.name)
```

### document:readVideo(video)

Returns the encoded bytes of a video of the document as a string, for a video of `document.videos`. A video in a file beside the document has no bytes in it and gives an empty string.

```lua
local assets = require('haylen.assets')
local video = require('haylen.video')

local source = document.videos[1]
local clip = video.load(assets.decode('screen.webm', document:readVideo(source), 'video'), {autoplay = true})
```

### document:readAudioClip(clip)

Returns the encoded bytes of a sound of the document as a string, for a clip of `document.audioClips`.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local clip = document.audioClips[1]
audio.play(assets.decode('horn.ogg', document:readAudioClip(clip), 'sound'))
```

### document:decodeImage(image, options)

Decodes an image table of the document into an `Image` of [`haylen.graphics`](graphics.md) on the frame thread. The option `maxSize`, from 1 to the largest side of an image, refuses an image longer on a side before a pixel is allocated, and the message of a failure names the image and the file, such as `image 0 of models/ship.glb`.

```lua
local gltf = require('haylen.gltf')

local document = gltf.read('models/ship.glb')
local image = document:decodeImage(document.images[1], {maxSize = 1024})
print(image.width, image.height)
```

### document:decodeImageAsync(image, options)

Decodes the same as `document:decodeImage` on the task pool and returns a promise of the `Image`.

The options also take two keys of the call, which `document:decodeImage` does not take:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local async = require('async')
local gltf = require('haylen.gltf')

async.spawn(function()
    local document = gltf.read('models/ship.glb')
    local image = document:decodeImageAsync(document.images[1]):await()
    print(image.width)
end)
```

## Errors

A file that breaks a rule of glTF 2.0 raises the sentence of the reader, which names the file, the object in words and the rule, and says what to do, such as `The glTF file "models/ship.glb" is not valid, since the key "indices" of primitive 1 of mesh 0 names accessor 9, which the file lacks. Export the model again from the tool that made it, so it follows glTF 2.0.`. The [rules](../3d/gltf.md#the-rules-it-checks) and the [limits](../3d/gltf.md#limits) of the guide list what it checks. These errors also happen:

- A file that the package lacks raises `The glTF file "<path>" is not in the content folder of the package. Check the path of the model, which is relative to the content folder.`.
- A file that is not on the device yet raises `The asset "<path>" is not on the device yet, since it downloads when the app asks for it. Load it with "loadAsync" or a preload group, which bring it first.`, which `gltf.readAsync` avoids.
- A file that requires an extension that the reader lacks and that no code added raises `The glTF file "<path>" requires the extension "<name>", which Haylen does not support. Export the model again without that extension.`.
- A model or an emitter that loads a file whose data only the `read` function of an extension unpacks raises `The glTF file "<path>" holds data that only the "read" function of the extension "<name>" unpacks, which runs for the functions of "haylen.gltf" alone. Read the file with "gltf.read", or add the extension with a reader in the engine part of a plugin, which runs for models too.`.
- A document with an image that is no PNG, JPEG, WebP or KTX2 image raises `The image <index> of the model "<path>" is in a format that a glTF file cannot hold. Use a PNG, JPEG, WebP or KTX2 image.` from the functions that encode and write.
- A document of more than 4 GB, the most that a GLB file holds, raises `The model takes <bytes> bytes, more than the 4 GB that a GLB file holds. Split it into smaller models.` from the functions that encode and write.
- An empty name for `gltf.addExtension` raises `A glTF extension needs a name, such as "EXT_lights_area".`.
- An extension that the reader knows raises `Haylen already reads the glTF extension "<name>", so it needs no adding.`, and `EXT_texture_avif` raises `The glTF extension "EXT_texture_avif" holds images in the AVIF format, which Haylen does not read. Export the textures of the model as PNG, JPEG or WebP images.`.
- An extension that is already added raises `The glTF extension "<name>" is already added. Disconnect it before adding it again.`.
- An unknown option of `gltf.addExtension` raises `Unknown option "<key>".`.
- A call of `document:addBufferView` or `document:setAccessorView` outside a reader raises `A document takes bytes only while the function "read" of an extension that "gltf.addExtension" added reads it.`.
- No bytes for `document:addBufferView` raise `A buffer view needs at least one byte.`, and a stride that glTF does not allow raises `The stride of a buffer view is a multiple of 4 up to 252 within its bytes, or 0 for elements without a gap, but got <stride>.`.
- A `read` option that is no function raises `The option "read" of "gltf.addExtension" takes a function.`.
- A table that is not an object of the list that a method takes, or that belongs to another document, raises `The argument 2 is not a table of the list "<list>" of this document.`.
- An accessor of more numbers than the reader holds from one accessor, which only a file of a buffer near the limit of its bytes holds, raises `The accessor <index> of the glTF file "<path>" gives more values than the <bytes> bytes of numbers that the reader holds from one accessor. Split the model into smaller files.` from `document:readAccessor`, `document:readDoubles` and `document:readUnsigned`.
- An accessor of doubles that holds a number beyond the range of a float raises `The accessor <index> of the glTF file "<path>" holds a double beyond the range of a float, which the GPU takes. Keep its values within the range of a float, about 3.4e38, or read the accessor with "readDoubles".` from `document:readAccessor`.
