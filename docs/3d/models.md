# 🗿 Models

This guide explains models, the glTF files that Haylen turns into meshes, materials and nodes that draw. It covers how a model loads, what it holds, how it places itself in a tree of 3D nodes with its skeleton and animations, how the materials of glTF become materials of Haylen and what a model draws. The [glTF guide](gltf.md) explains the reader underneath, and the [`haylen.graphics3d` reference](../lua-api/graphics3d.md#model3d) lists every property and function.

## What a model is

A model is the asset `model3d` of a `.glb` or `.gltf` file. It holds the meshes, materials and textures of the file on the GPU, the nodes of the scene that the file shows, and the skeleton, skins and clips that move them. A model never changes once it is made, and every load of one file shares it, so a forest of a thousand trees keeps one copy of the meshes and textures of a tree.

A model is not in a world by itself. The app places it in a tree of 3D nodes as often as it wants, and each placement builds nodes with the `mesh3d` components that draw its meshes in the [render world](render-worlds.md#meshes-of-nodes) of the tree.

```lua
local assets = require('haylen.assets')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')

local ship = assets.load('models/ship.glb')
local tree = nodes3d.tree(scene.world(self))
for index = 1, 3 do
    ship:instantiate(tree, {name = 'ship' .. index, position = m.vec3(index * 12, 0, 0)})
end
```

The number of triangles of a model decides on which devices it runs. The guide of the performance gives [budgets for slow devices](performance.md#models-for-slow-devices) and says how a low-poly model keeps its look.

## Loading a model

A model loads like every asset, by its path in the content folder, and the extensions `.glb` and `.gltf` pick the type `model3d`. The load reads the file, checks it and decodes its images on the workers of the asset manager, and only the buffers and textures reach the GPU on the frame thread, one texture, material or mesh at a time within the [upload budget](../lua-api/assets.md#assetssetuploadbudgetseconds) of each frame, so a large model reaches the GPU over the frames that follow without a long frame, and its load finishes once the last of them is there. The pixels of a texture and the vertices of a mesh leave the memory of the processor as soon as the GPU holds them, so a model with many textures never lies in both at once. The function `assets.loadAsync` loads it without holding a frame, and the files beside a `.gltf` file come onto the device first, as [content delivery](../content/content.md) brings every asset.

A model of bytes in memory, such as a file that the app downloads, comes from `graphics3d.newModelAsync`, which reads a GLB file, or a `.gltf` file whose buffers and images are all `data:` URIs, on the workers. Its option `name` names the model in messages and in its property `file`. Both ways of loading take the option `limits`, the most that a file may ask for, which an app that opens files of other people lowers, as the [glTF guide](gltf.md#limits) explains.

An app that makes its meshes itself puts them together as a model with [`graphics3d.newModel`](../lua-api/graphics3d.md#graphics3dnewmodeloptions), a list of nodes with their places, meshes and materials. Such a model goes into trees and prefabs as one of a file does, so one call places all of its parts:

```lua
local lamp = graphics3d.newModel({
    name = 'lamp',
    nodes = {
        {name = 'pole', mesh = pole, materials = {iron}},
        {name = 'head', parent = 1, position = m.vec3(0, 3, 0), mesh = head, materials = {iron, glass}},
    },
})
lamp:instantiate(tree)
```

The data of a model leaves the CPU once its meshes are on the GPU. An app that reads the vertices later, or exports the model with changes of its own, loads it with the option `keepData = true`, which both ways of loading take, and pays for it with about as much memory as the meshes take on the GPU. Each primitive of a mesh in the file becomes a submesh with only the vertices that its triangles draw, so the vertices that `mesh:data()` gives back may be fewer than those of the file and stand in another order. The option `barycentrics = true` gives the meshes the coordinates that the [wireframe](materials.md#wireframes) of a material reads, and `edgeAngle` leaves out the edges of flat faces. The option `anisotropy` sets how many samples sharpen the textures of the model where the camera sees them at a flat angle, such as a floor, and a small number saves time on a weak GPU, while the default is the most that the device takes.

### Streaming a model

A large model takes most of its memory for detail that shows only from close by. The option `stream = true` loads a model by its levels instead: the load reads the file by its ranges, leaves the detail in it and finishes with the small levels, and the larger ones arrive as the model comes near the camera. Two parts of a model stream, both within the one budget that [streaming](../graphics/rendering.md#streaming) shares:

- **Textures.** The images that are KTX2 textures with mip levels, as the [profiles of models](#images) write them, start with their small mip levels. Images of other formats load whole.
- **Meshes.** A mesh with [levels of detail](#levels-of-detail-of-gltf) starts with its coarsest level. A view that wants a finer one draws the finest level that the mesh holds until the one that it wants arrives, which then [fades in](performance.md#how-a-level-changes) as every change of a level does. A mesh of one level loads whole.

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')

graphics.setStreaming({budget = 384 * 1024 * 1024})
local city = assets.load('models/city.glb', nil, {stream = true})
city:instantiate(tree)
```

The shadows, the picks of the GPU, the captures and every pass draw the level that the view draws, so nothing of a frame shows two shapes of one mesh. The box and the sphere of a mesh and the colliders come from the whole mesh from the start and never change as levels come and go. The bounds of a skinned mesh in a pose hold the vertices of every level that has arrived so far, so they grow the first time that a finer level brings a joint that the coarse one leaves out, such as a finger, and never shrink. A mesh stays whole when the app needs all of it on the CPU: with `keepData`, for the [behavior graphs](#behavior-graphs-of-gltf) that pick its triangles, and when its levels hold different attributes. The properties [`mesh.streamed` and `mesh.loadedLevel`](../lua-api/graphics3d.md#mesh3d) tell what it does, and [`mesh:requestLevel`](../lua-api/graphics3d.md#meshrequestlevellevel) asks for a level ahead, such as before a camera cuts to it.

The levels that a modeling tool or the [profiles of models](#meshes) write often share the vertices of the finest level, so the first read still brings all of them. The key `stream` of a profile gives each level vertices of its own, and the first read then takes the coarsest level alone:

```json
{
  "models": {
    "profiles": {"buildings": {"weld": true, "optimize": true, "compress": "meshopt", "levels": [0.4, 0.1], "stream": true}},
    "rules": [{"match": "models/city/**", "profile": "buildings"}]
  }
}
```

The file grows by the vertices of the coarser levels, about half of the vertices of the mesh for the levels above, which is why the key is off by default. A level that shares its vertices still leaves the GPU, so a model without the key saves the same memory there.

### Joining the meshes that never move

A scene of many small meshes that never move, such as the walls, the shelves and the crates of a warehouse, costs a draw for each of them. The option `mergeStatic = true`, which both ways of loading take too, joins them while the file loads into meshes of up to 65535 vertices, one for each scene, material and set of vertex attributes. The parts of a joined mesh lie near each other, so the camera still skips the ones it does not see.

```lua
local assets = require('haylen.assets')

local warehouse = assets.load('models/warehouse.glb', nil, {mergeStatic = true})
warehouse:instantiate(tree)
```

Each joined mesh draws at a node of its own at the root of its scene, named `merged` with its number, such as `merged 0`, and the nodes that it draws for stay with their names, places, lights and data, without a mesh. Moving or hiding such a node from code therefore moves no triangles, so load a model whose parts the app moves by itself without the option. A mesh stays with its node when:

- a clip or physics moves the node or one above it, or the node is a bone, is hidden or cannot be selected or hovered,
- it has a skin, morph targets, levels of detail of its own, copies, points, lines or gaussian splats, or more than 65535 vertices,
- its material blends, lets light through, shows the views of an impostor or changes with the variants of the file,
- several nodes draw it, since they share one draw already, or several scenes show its node,
- no other mesh shares its material and its attributes.

A model with [behavior graphs](behaviors.md) keeps every mesh, since its graphs name them.

```lua
local async = require('async')
local graphics3d = require('haylen.graphics3d')

local Showroom = {}

function Showroom.show(tree, bytes)
    async.spawn(function()
        local chair, message = graphics3d.newModelAsync(bytes, {name = 'chair.glb'}):await()
        if not chair then
            print(message)
            return
        end
        chair:instantiate(tree)
    end)
end

return Showroom
```

A file that a model cannot draw fails its load with a sentence that names the file and what to change in the tool that made it, such as a texture without an image that Haylen reads or a material whose textures read three sets of texture coordinates.

## Models of other formats

The engine reads glTF alone. A model of another format becomes a GLB file on the machine that builds the app, through Blender run without a window. The tooling reads FBX, OBJ, STL, PLY, USD, USDZ, Alembic, Blender files and BVH, and writes meters with `+Y` up. A PLY file that holds points without faces, such as a scan, becomes a glTF mesh of points with their colors.

There are two ways to bring such a model into an app:

- **Save it in the content.** Every build converts it, and a development run converts it again as soon as it is saved. The app keeps the file of the artist alone, and each machine that builds the app needs Blender.
- **Import it once.** The command `haylen app import` writes a GLB file into the content, so the app builds on machines without Blender.

Both run Blender 4.2 or later, and the command `haylen doctor` shows the one that they find.

### Models in the content

Save `content/models/ship.fbx`, and the package carries `models/ship.glb` in its place. The app loads that path:

```lua
local assets = require('haylen.assets')

-- The file in the content is "models/ship.fbx".
local ship = assets.load('models/ship.glb')
ship:instantiate(tree)
```

The profiles and rules of the section `models` of `haylen.json` match the path of the file that you saved, such as `models/ship.fbx`. Two keys of a profile belong to the conversion:

| Key | What it does |
| --- | --- |
| `scale` | Gives the meters of one unit, such as `0.01` for an OBJ file in centimeters. FBX, USD and Blender files know their unit, so there it is a factor on their meters. |
| `convert` | With `false`, keeps the model as it is, for an app that reads the file itself. |

```json
{
  "models": {
    "profiles": {
      "scans": {"scale": 0.01, "weld": true, "optimize": true},
      "sources": {"convert": false}
    },
    "rules": [
      {"match": "models/scans/*.obj", "profile": "scans"},
      {"match": "models/sources/**", "profile": "sources"}
    ]
  }
}
```

The converted files lie in the import cache of the app, the folder `imported/` of its build folder. A model converts again only when it, its scale, Blender or a file that it reads changed, such as a texture or the `.mtl` file of an OBJ model. The materials of an OBJ model stay out of the package. An image beside a model is a file of the app like any other, so it reaches the package besides the copy inside the GLB file. Keep the images that only the model reads outside `content`, or import the model with the command.

A glTF file converts too when it requires `KHR_materials_pbrSpecularGlossiness`, an archived extension that the engine does not read. Two files that would become the same GLB file, such as `ship.fbx` beside `ship.glb`, stop the build with both names, and so does a model on a machine without Blender. A development run prints the problem and keeps the last model that converted.

A page of a web editor runs no Blender, so it plays the GLB files that a build made. A plugin that loads a format at run time names its files in an [`assetFormat`](../reference/plugin-json.md#types-of-the-core) contribution, and the package then carries them as they are. A [tool extension](../tools/extensions.md) that imports a format takes its files before Blender does.

### Importing a model once

```sh
haylen app import --model art/ship.fbx --output models/ship.glb
haylen app import --model art/rock.obj --scale 0.01 --license CC0-1.0 --author "Ana Lima"
haylen app export --model models/ship.glb --format usdz --output exports/ship.usdz
haylen app export --model models/ship.glb --format stl --scale 1000 --output exports/ship.stl
```

The source stays outside `content`, since a model inside it converts in the build. The option `--scale` is the `scale` of a profile. The command `haylen app export` writes a model of the app in the formats of Blender, such as USDZ for the previews of augmented reality and STL for 3D printing, whose programs read millimeters, so its `--scale` is 1000. The [command reference](../reference/commands.md#app-import) lists their options.

### What a conversion keeps

- Meshes, materials with their textures, skeletons, shape keys and the motion of objects and bones, with the motion that constraints make.
- The modifiers of a Blender file, applied to the meshes. A mesh with shape keys keeps the keys and leaves out its other modifiers, and the build says so.
- Where the model came from, in the [metadata](#source-and-license) of the GLB file: its path or the option `--source`, its license and its author.

Cameras and lights stay out. A mesh whose vertices move by a cache, as Alembic files hold for cloth and water, keeps the shape of its first frame, since glTF holds no such animation, and the build says so. The build also names each texture and each material file that the model asks for and that does not exist.

## Preparing a model

A file exported from a modeling tool is rarely ready for a GPU. Its vertices repeat, its images take 4 bytes for each pixel, and its animations hold a key for every frame. The profiles of the section `models` of `haylen.json` name what to improve, and every build of the app prepares the models for its platform:

```json
{
  "textures": {
    "profiles": {
      "surfaces": {"formats": {"ios": ["astc", "none"], "windows": ["bc", "none"]}, "maxSize": 2048}
    }
  },
  "models": {
    "profiles": {
      "props": {"weld": true, "optimize": true, "quantize": true, "compress": "meshopt", "levels": [0.5, 0.25], "textures": "surfaces"},
      "people": {
        "weld": true,
        "textures": "surfaces",
        "animation": {
          "clips": [{"name": "walk", "start": 0, "end": 1.2}, {"name": "wave", "start": 1.2, "end": 3}],
          "maxError": 0.001,
          "quantize": true,
          "rootMotion": false
        }
      }
    },
    "rules": [
      {"match": "models/raw/**"},
      {"match": "models/people/**", "profile": "people"},
      {"match": "models/**", "profile": "props"}
    ]
  }
}
```

A rule gives the models whose asset paths match its pattern a profile, and the first rule that matches a model decides. The pattern reads as in the [delivery settings](../content/content.md#delivery). The suffix of a file matches in any case, so `*.glb` also takes `Ship.GLB`. The build names a rule that fits no file of the app. A rule without a profile keeps its models as they are. A model that no rule matches gains [levels of detail](#levels-of-detail-that-a-build-adds) where they help and an octree for a [large cloud of points](#clouds-of-points), and stays as it is otherwise. A model of [another format](#models-in-the-content) converts first, and its profile then prepares the GLB file.

A prepared model keeps the path of its file, so no code changes when a profile does:

```lua
local assets = require('haylen.assets')
local animation3d = require('haylen.animation3d')

-- The build cut the one animation of the file into the clips "walk" and "wave".
local guide = assets.load('models/people/guide.glb'):instantiate(tree)
animation3d.animator(guide:component('animator3d')).clip = 'walk'
```

The prepared models lie in the folder `prepared/<platform>/` of the build folder of the app, and the folder of the app keeps the files of the modeling tool alone. A model is prepared again only when it, its profile or the model tool changed. The development server prepares a model again as soon as it is saved. When a part of a model stays as it was, the build says which part and why.

A preparation keeps the data of an extension that Haylen does not read, such as the one of another program. It leaves the extension out, with a warning that names it, when its data holds a whole number, since that number may name a part of the file that moved. A file that requires such an extension does not load at all.

A `.glb` file stays one file. A `.gltf` file gets one buffer beside it, named after the model, such as `ship.gltf.bin` for `ship.gltf`. The buffers that the file named before leave the package, unless another `.gltf` file of the package still reads them. So a delivery rule that names single files of a `.gltf` model names `ship.gltf.bin` too, while a pattern such as `models/**` needs no change.

### Meshes

Each step but `levels` is off until the profile asks for it:

| Key | What it does |
| --- | --- |
| `weld` | Joins the vertices that hold the same values, whose positions lie within a tenth of a millimeter, or within a ten-thousandth of the size of a mesh smaller than a meter. |
| `optimize` | Orders the triangles and vertices for the caches of the GPU. |
| `quantize` | Keeps the normals, tangents, texture coordinates, colors and weights in fewer bits, through `KHR_mesh_quantization`. |
| `compress` | With `"meshopt"`, compresses the buffers through `KHR_meshopt_compression`. |
| `tangents` | Gives the meshes without tangents those of their normal maps. |
| `lightmapUvs` | Gives the meshes without a second set of texture coordinates the coordinates of a lightmap, as [lightmap coordinates](#lightmap-coordinates) explains. |
| `levels` | The coarser [levels of detail](#levels-of-detail-that-a-build-adds) of the meshes. The value `true` finds them by the geometry of each mesh, as every build does without the key, `false` adds none, and a list adds one for each share of the triangles, such as `[0.5, 0.25]`. |
| `stream` | Gives each of those levels vertices of its own, so a [streamed model](#streaming-a-model) reads its coarse levels alone. The file grows by the vertices of those levels. |

Each level of a list becomes a mesh of its own on a node that `MSFT_lod` names, with the share of the screen below which it draws, half the side of the view of the level before it. Positions and the offsets of morph targets keep their full precision, so a mesh never moves or cracks.

A mesh of `EXT_mesh_manifold`, a closed solid that an app reads through `haylen.gltf`, stays closed. Its vertices weld only where every value is the same. Its manifold follows the prepared vertices with the merges that join the vertices of each position, the indices of its primitives share one buffer view as the extension asks, and its levels of detail are plain meshes.

A mesh that the tool cannot keep exactly as it was stays as it is. Such a mesh draws points or lines, has no triangle with an area, holds an attribute that the meshes of Haylen do not keep or has a manifold that keeps apart vertices at one position.

### Lightmap coordinates

With `"lightmapUvs": true`, the charts of each mesh fill a square image of 1024 texels on a side, with 2 texels between them. An object in place of `true` changes that:

```json
{
  "models": {
    "profiles": {
      "rooms": {"lightmapUvs": {"density": 16, "padding": 4, "resolution": 2048}}
    },
    "rules": [{"match": "models/rooms/**", "profile": "rooms"}]
  }
}
```

| Key | Default | What it does |
| --- | --- | --- |
| `resolution` | `1024` | The longest side of the image in texels, from 64 to 8192. |
| `padding` | `2` | The texels between the charts, from 0 to 64. A lightmap that shrinks into smaller levels needs more of them. |
| `density` | Absent | The texels that a meter of the surface takes, up to 4096. Each mesh then gets an image as small as it needs, whose sides reach up to `resolution`. Without it, every mesh fills the whole square, whatever its size in meters. |

A mesh whose charts do not fit stops the build with a sentence that names the mesh and the key to change. The model tool reports the size of the image of each mesh.

### Clouds of points

A mesh of more than 100,000 points gains an [octree](gltf.md#points-with-an-octree), so the model draws it as a [large point cloud](point-clouds.md), of which a view draws only the points that it can tell apart. A model that loads with `stream = true` also leaves the points in the file until a view needs them. The build does so for every glTF file of the content that no rule matches or whose rule names a profile. The key `octree` changes that:

| Value | What it does |
| --- | --- |
| Absent | Splits the clouds of more than 100,000 points. |
| `true` | Splits every cloud of the model. |
| `false` | Leaves every cloud as it is. |

```json
{
  "models": {
    "profiles": {"scans": {"octree": true}},
    "rules": [{"match": "scans/**", "profile": "scans"}]
  }
}
```

The octree changes the order of the points. It also places them in a fine grid, whose cells are about half a millionth of the longest side of the cloud wide, and points that share a cell become one. Normals keep one byte for each axis and colors at most 16 bits for each channel, while colors stored as floats that go below 0 or above 1 stay floats. The points stay plain in the file under every value of `compress`, since the octree reads a part of them at a time. Points that a skin or morph targets move stay as they are. A mesh that holds triangles or lines beside its clouds keeps them as they are too, and the build says why.

### Images

The key `textures` names a profile of the section `textures`, which encodes the images inside the file, as [encoding textures](../graphics/rendering.md#encoding-textures) explains. The profile gives the formats of each platform, the quality and the largest size. The materials decide the rest: base colors and emissions encode as sRGB colors, normal maps keep their directions and every other map keeps plain values, each with its mip levels.

An image in a file beside the model takes the profile that a rule of `textures` gives its own path. Some images inside a model stay as they are:

- An image that is a KTX2 texture already.
- The maps of the layers of a material, such as a clearcoat or a sheen, the images of an image-based light and the images of textures with a video, since the engine reads their pixels.

The materials name the encoded images through `KHR_texture_basisu`. Haylen reads every format of a texture profile there, while other programs expect only the formats of Basis Universal, `uastc` and `etc1s`. Give a model those formats when it leaves the app for another program.

### Procedural graphs

The key `proceduralShaders` compiles the [procedural graphs](#procedural-textures-of-gltf) of the materials into surface shaders. A painted texture has a fixed number of texels, so it blurs once the camera comes close enough. A shader computes the graph again for every pixel, so its edges stay sharp at any distance, with the same colors that the texture would show:

```json
{
  "models": {
    "profiles": {
      "walls": {"optimize": true, "proceduralShaders": true}
    },
    "rules": [{"match": "models/walls/**", "profile": "walls"}]
  }
}
```

The build turns each material with procedural graphs into one [material graph](material-graphs.md), which reads the graphs, the images, the factors and the vertex colors of the material, and compiles it into a package beside the model, such as `ship.glb.material-0.shader` for the first material of `ship.glb`. The material names its package through the extension `HAYLEN_material_shader`. The app loads the model as before, the device compiles no graph, and `proceduralSize` has no effect on what a shader draws. The slots of the material keep their graphs and images, so another program that reads the file shows them.

A shader costs more than a texture, so ask for it only where the camera comes close:

- **Build.** Each material becomes a package of its own, with a variant for each mix of the [features of 3D](rendering.md#features-of-3d) that the app draws with. A lit material of an app that leaves out no feature compiles thousands of variants for every shader language, so its first build takes minutes. List in `graphics3d.features` what the app draws with, and the package holds those variants alone. A material that did not change compiles nothing again.
- **Size.** The package of every such material ships with the app, while a painted texture ships as a few kilobytes of the graph.
- **Drawing.** The GPU computes the graph for every pixel in every frame. A checker costs little, while a noise of many octaves or scattered cells costs far more than reading a texture.

Some graphs stay textures that the engine paints as the model loads, and the build names each one with the reason:

| What stays painted | Why |
| --- | --- |
| The graph of a normal map | A shader reads the slopes of a normal map from the texels of a texture. |
| A graph with an image that shows one color past its edges, the address mode `constant` | No sampler of a shader does that on every device. |
| A graph whose octaves, stops of a ramp, kind of noise, style of cells, channel to extract or `staggered` come from other nodes | A shader needs one value of them for the whole surface. |
| A graph that computes with a constant that is no number, such as a division by zero | A shader has no way to write it. |
| A graph that needs more than the five textures that a material graph reads | The other graphs of the material still compile. |
| A graph that reads another set of texture coordinates than the first | A material graph reads the first set alone. |
| Every graph of a material with a clear coat, a specular layer, a sheen, an iridescence, an anisotropy, a transmission, a volume, a diffuse transmission, a scatter, a retroreflection or the views of an impostor | No material graph draws those layers. |
| Every graph of a material that an animation or a behavior graph changes | They move the values of the material, which its shader holds as constants. |

A graph that the engine cannot paint either, such as one that reads the position of the surface or the time, keeps its image.

### Clips

The object `animation` prepares the animations of the file, in the order of this table. A [behavior graph](behaviors.md) starts an animation by its place in the file, so a file with graphs stops the build when `clips` cut its animation or `tracks` leave one of its animations empty.

| Key | What it does |
| --- | --- |
| `clips` | Cuts the one animation of the file into named clips, each with its `start` and `end` in seconds. A file with several animations stops the build. |
| `tracks` | Keeps only the tracks of these transforms, `"translation"`, `"rotation"` or `"scale"`. The weights of morph targets always stay. |
| `rootMotion` | With `false`, the clips play in place: the joint that carries each skeleton keeps its height and its turns, and no longer walks across the ground. |
| `sampleRate` | Gives every track that interpolates this number of keys in a second. |
| `maxError` | Drops the keys that the others bring back within this error, in meters and radians. The keys of cubic splines stay unless `sampleRate` replaces them. |
| `quantize` | With `true`, keeps the rotations and the weights of morph targets in 16-bit steps, half the bytes of floats in the file and in memory. |

A file holds many more rotations than any other key, one for every joint, so `quantize` takes about half the bytes of a clip. The steps and the dropped keys share `maxError`, and a track that asks for less than the steps leave keeps its floats. The steps turn a joint by at most 0.00013 radians, so rotations take them from a `maxError` of 0.00025 on, and without `maxError` always. Every other track keeps its floats, and so do cubic splines, whose tangents leave the range of the steps.

The same keys prepare the clips of the [models of other formats](#models-in-the-content). A motion capture in a BVH file becomes a GLB file with its skeleton and its clip, which the rule of the BVH file then prepares:

```json
{
  "models": {
    "profiles": {
      "captures": {
        "scale": 0.01,
        "animation": {"clips": [{"name": "idle", "start": 0, "end": 4}, {"name": "jump", "start": 4, "end": 5.5}], "sampleRate": 30, "maxError": 0.001, "quantize": true, "rootMotion": false}
      }
    },
    "rules": [{"match": "models/captures/*.bvh", "profile": "captures"}]
  }
}
```

The times of `clips` are those of the source: a BVH file starts at zero and counts its frames by its own frame time, and an FBX file keeps the times of its keys.

Turn `rootMotion` off when the code of the app moves the character, such as a character controller, and keep it on for [root motion](animation.md#root-motion), which moves the character by its clip.

### Source and license

A prepared model keeps where it came from and under which license, in the metadata of `KHR_xmp_json_ld`. The term `dc:source` holds the origin that the file names in `asset.extras.source`, as many exporters write it, or the path of the file in the app. The term `dc:rights` holds its license, from `asset.extras.license` or `asset.copyright`, and `dc:creator` its `asset.extras.author`. A term that the file already has stays as it is.

### Trying a profile on one file

The model tool `haylen-model` of the desktop SDK does the preparation, and its command `prepare` runs it on one model of an app:

```sh
haylen-model prepare --app . --model models/rock.glb --output build/rock.glb --weld --optimize --quantize --compress meshopt --levels 0.5,0.25
haylen-model prepare --app . --model models/people/guide.glb --output build/guide.glb --clips walk:0:1.2,wave:1.2:3 --in-place --max-error 0.001 --quantize-clips
```

The option `--model` takes an asset path, and `--output` a path on the disk, or the model itself without it. The other options carry the keys of a profile: `--weld`, `--optimize`, `--quantize`, `--compress`, `--tangents`, `--lightmap-uvs` with `--lightmap-resolution`, `--lightmap-padding` and `--lightmap-density`, `--levels` or `--automatic-levels` and `--stream` for the meshes, `--octree-above` with a count of points for the clouds of more points than it, `--procedural-shaders` for the materials, `--texture-formats`, `--texture-quality` and `--texture-max-size` for the images, and `--clips`, `--tracks`, `--in-place`, `--sample-rate`, `--max-error` and `--quantize-clips` for the animations. The option `--source` names the origin of a model that a conversion made. The tool prints the vertices and triangles of each mesh before and after, the nodes of each octree, and what became of each image and of each material with procedural graphs. With `--procedural-shaders` it writes the material graphs beside the model, such as `rock.glb.material-0.materialgraph`, and leaves their compilation to the build of the app.

An extension that the reader of Haylen does not know stops the tool, since it could name data that the preparation moves.

## Placing a model in a tree

The function `model:instantiate(parent, properties)` builds the nodes of a model under a node, or at the root of a tree when `parent` is the tree, and returns the root node of the model. The root takes the properties of [`tree:add`](../lua-api/nodes3d.md#treeaddproperties), such as its name, place, turn and scale, and its name is the file name of the model by default. The nodes of the scene of the file sit under the root with the names, transforms, hierarchy and `extras` of the file, each node with a mesh holds a `mesh3d` component with the materials of each submesh of its mesh, and the cameras and lights of the file become components of their nodes, as [cameras and lights of a file](#cameras-and-lights-of-a-file) explains.

A model with a skeleton or animations gives its root an `animator3d` component of [`haylen.animation3d`](../lua-api/animation3d.md) that holds its skeleton and every clip of the file, each named after its animation, or `animation` with its place in the file for an animation without a name or with the name of one before it. The bones of the skeleton, the joints of the skins and the nodes above them, live in the animator and are not nodes of the tree, so a character with a hundred bones costs one node and one animator. A skinned mesh is a node under the root that bends with the pose of the animator above it, and a node of the file that hangs from a bone, such as a sword in a hand, sits under the root with a `boneAttachment3d` component that keeps it on the place and turn of its bone.

```lua
local animation3d = require('haylen.animation3d')
local assets = require('haylen.assets')
local m = require('haylen.math')
local hero = assets.load('characters/hero.glb'):instantiate(tree, {position = m.vec3(0, 0, 4)})
local animator = animation3d.animator(hero:component('animator3d'))
animator.clip = 'Walk'
local sword = hero:find('Sword')
```

A skinned vertex follows up to four joints of the set `JOINTS_0` of the file. A mesh with a second set of joints, such as a face or a hand with many bones, keeps the eight largest influences of each vertex, whose weights add up to one again.

A file may hold several scenes of the same nodes, such as a room by day and by night or the parts of a kit. The property `scenes` of a model lists their names and `scene` names the one that the file shows, which `model:instantiate` places by default. The key `scene` of the properties places another one, and each copy keeps its scene when hot reload reads the file again.

```lua
local room = assets.load('models/room.glb')
print(table.concat(room.scenes, ', '), room.scene)
local night = room:instantiate(tree, {name = 'Room at night', scene = 'Night'})
```

A copy keeps its model while its root lives, so an app that keeps only the root still plays the clips, runs the [behavior graphs](#behavior-graphs-of-gltf) and picks the [variants](#materials-of-gltf) of the file, and the model leaves the memory with the last of its copies and handles.

The morph weights of a mesh start from the weights of its node, or of its mesh where the node gives none. The weights of a node then change through [`graphics3d.setMorphWeights`](../lua-api/graphics3d.md#graphics3dsetmorphweightscomponent-weights) of its `mesh3d` component, and the tracks of weights of the animations of the file replace them while they play.

## Models in prefabs

A [description of nodes](../lua-api/nodes.md#descriptions) places a model by its path in the key `prefab`. So a level is a `.prefab` file that names its models and changes their nodes, and the app places all of it with one call. The option `scene` of `prefabOptions` picks a scene of the file by its name.

```json
{
    "dimension": 3,
    "name": "street",
    "children": [
        {"prefab": "models/house.glb", "position": [0, 0, -6]},
        {"prefab": "models/house.glb", "prefabOptions": {"scene": "Night"}, "name": "corner", "position": [9, 0, -6], "nodes": {
            "Chimney": false,
            "Door": {"components": {"mesh3d": {"castsShadows": false}}, "children": [{"prefab": "models/lantern.glb", "position": [0.6, 1.8, 0.1]}]}
        }}
    ]
}
```

```lua
local assets = require('haylen.assets')
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')

local tree = nodes3d.tree(nodes.newWorld())
local street = tree:instantiate(assets.load('levels/street.prefab'))
print(street:find('corner').prefab) -- models/house.glb
```

The nodes of the file take changes by their paths of names, and `false` takes one away. The place of the node of the instance is the place of the root of the model, whose name is the file name unless the instance names it. Everything else is a copy as `model:instantiate` places it, with its materials, its animator and its videos. Such an instance saves as its path with what changed, while a copy of `model:instantiate` saves its nodes without their meshes, since those belong to the file. So build what you want to save from a description.

A model that changes while the app runs changes the copies that stand, as the next section explains. An instance still compares with the file that it was built from, so build it again before you save it after such a change.

## Changing a model while the app runs

In development, a saved `.glb` or `.gltf` file changes its model in place, and so does a buffer or an image that a `.gltf` file reads beside it. When a tool writes all of them at once, the model reloads once. Every value of the model that the app holds shows the new file, and every copy of it in a tree takes the new meshes, materials and skins, while a material that the app gave a mesh stays. An animator that holds the skeleton or the clips of the model takes the new skeleton and the new clips of the same names. Each copy matches its nodes to the nodes of the new file by their paths of names from the root of the file, such as `Body/Wheel`. A node that stays keeps its transform, the components and children that the app gave it and its camera and light, which the app may have changed, and takes its new mesh. What the app removed from it, such as a light, stays away. A node that the file lost goes with everything under it, and a node that the file gained joins the copy where the file puts it. The log names the few changes that a copy cannot follow, such as a node that turned into a bone or a new node under a node that the app removed.

```lua
local assets = require('haylen.assets')

local Garage = {}

-- Saving "cars/kart.glb" in the modeling tool repaints this kart on the next frame, and its wheels keep turning.
function Garage.show(tree)
    local kart = assets.load('cars/kart.glb')
    return kart:instantiate(tree)
end

return Garage
```

## Showing a model in a GUI

A screen of an app often shows one model on its own, such as a product, a character to pick or a file in a browser. The UI kind [`modelView3d`](../lua-api/ui.md#uimodelview3dproperties) does that without a scene: it loads the model into a world of its own with a sky, a ground light and a sun, frames it whole and lets the person turn and zoom it. The sounds of the file stay silent there. A [`filePreview`](../lua-api/ui.md#uifilepreviewproperties) uses the same view for every `.glb` and `.gltf` file.

```lua
local ui = require('haylen.ui')

ui.mount(ui.column{gap = 8,
    ui.modelView3d{model = 'models/ship.glb', width = 360, height = 240, accessibilityLabel = 'Ship'},
    ui.label{text = 'Drag to turn the ship.'},
})
```

## Materials of glTF

Each material of the file becomes a [`Material3D`](materials.md#what-a-material-says) with the metallic and roughness model of glTF. The colors of glTF are linear and become the sRGB colors of a material, the base color and emissive textures read as sRGB and the others as linear data, and a texture of a sampler of the file takes its filters near, far and between its mipmaps, and its wrap on each axis, while a texture without a sampler filters linearly with mipmaps and repeats. Textures with one image, one sampler and one color space are made once for the whole model.

The extensions of materials become the options of the same names: the layers of clearcoat, specular, sheen, iridescence, anisotropy, diffuse transmission and retroreflection with their maps, which share one map texture for each material, the scatter of the draft `KHR_materials_scatter` as the `transmissionScatter` options, which light a volume as a thin wall, `KHR_materials_dispersion`, `KHR_materials_emissive_strength`, `KHR_materials_ior`, `KHR_materials_transmission`, and `KHR_materials_volume`, whose thickness bends the light through a round body and whose zero thickness makes a thin surface. An `ior` of 0 in a file makes a surface that reflects its whole specular color from every side, and a clip that animates that `ior` leaves it so. A material of `KHR_materials_unlit` shows its base color without light. `KHR_texture_transform` moves the coordinates of each texture, and the textures of one material read any two of the sets of texture coordinates of its meshes, `TEXCOORD_0` and `TEXCOORD_3` for example, which become the first and the second texture coordinates of the mesh, as the [materials guide](materials.md#layers-of-materials) explains. A texture of `EXT_texture_webp` reads its WebP image in place of its fallback.

A file of `KHR_materials_variants` names variants of its materials, such as the colors and fabrics that a sofa comes in, and lists them in the `materialVariants` of the model. Each copy shows the materials of the file until [`graphics3d.setMaterialVariant`](../lua-api/graphics3d.md#graphics3dsetmaterialvariantroot-name) picks a variant for it, so two copies of one sofa show two fabrics while they share every mesh and material, and a copy keeps its variant when hot reload reads the file again.

```lua
local sofa = assets.load('models/sofa.glb')
local left = sofa:instantiate(tree, {position = m.vec3(-1, 0, 0)})
local right = sofa:instantiate(tree, {position = m.vec3(1, 0, 0)})
graphics3d.setMaterialVariant(right, 'Velvet')
```

The materials keep their names of the file, so an app repaints one part of a copy without knowing its number. The function [`model:findMaterialSlot`](../lua-api/graphics3d.md#modelfindmaterialslotmesh-name) finds the slot of a mesh by the name of its material, and the copy takes the list of its materials with another one in that slot. The other copies keep the materials of the file.

```lua
local car = assets.load('models/car.glb')
local taxi = car:instantiate(tree)
local slots = car:meshMaterials(1)
slots[car:findMaterialSlot(1, 'Paint')] = graphics3d.newMaterial({baseColor = '#F4C20D', roughness = 0.3})
graphics3d.setMesh(taxi:find('Body'):component('mesh3d'), car.meshes[1], slots)
```

A primitive without a material draws with the default material of glTF, white, fully metallic and fully rough. The variants of the shaders that a model draws with follow the materials and meshes of the file, so an app whose `graphics3d.features` of `haylen.json` lists its features keeps `skinning` for skinned meshes, `morphTargets` for morph targets, `materialTextures` and `materialExtensions` for textures and layers of materials and `transmission` for materials that let light through, as the [features of 3D](rendering.md#features-of-3d) say.

## Videos of glTF

A texture of `KHR_texture_video` plays a video on the surfaces that show it, such as the screen of a television or a sign whose picture moves. The video lies inside the file or beside it, and it plays like any [video of an app](../graphics/video.md), in the material slots of the base color, the light the surface gives off, the normals, the metallic and roughness values and the occlusion. The texture shows its image until the first frame arrives.

- **Copies.** The video opens when the app places the first copy of the model and closes when the last one leaves. Every copy shows the same video at the same time, so a wall of screens decodes it once.
- **Playing.** The file says at which time the video starts, whether it plays by itself and whether it starts again at its end. The function [`graphics3d.modelVideos`](../lua-api/graphics3d.md#graphics3dmodelvideosroot) returns the videos of a copy, so the app plays, pauses and seeks them.
- **Sound.** Videos of models start muted. Set `muted` to `false` to hear one through the bus of its `bus` option, `music`.
- **Animations.** An animation or a [behavior graph](behaviors.md) may move the playhead. The video then follows that time. When several copies move it, the video follows the copy that moved it first, until that copy stops.

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')

local television = assets.load('models/television.glb'):instantiate(tree)
local screen = graphics3d.modelVideos(television)[1]
screen.muted = false
screen.volume = 0.6
screen:play()
```

A video plays only the [formats of the platform](../graphics/video.md#formats-and-platforms). Where one does not play, the texture keeps its image and the log says why, so give every texture with a video an image too. The maps of the layers of a material, such as its clear coat, share one texture, so they show the image of the texture and the log counts them. A material of the model that the app uses without placing a copy shows the image as well.

## Sounds of glTF

A file of `KHR_audio_emitter` carries sounds, such as the hum of a machine, the music of a radio or the birds around a house. A sound that belongs to a node comes from the place of that node and follows it, and one that belongs to the scene is heard everywhere. The copies of the model play them by themselves, through the mixer that plays every [sound of the app](../audio/audio.md).

- **Sources.** A source is one sound of the file with its gain, its loop and whether it plays from the start. The function [`graphics3d.modelSounds`](../lua-api/graphics3d.md#graphics3dmodelsoundsroot) gives the sounds of a copy, which play, pause and stop each source by its name. Every copy has its own, so one radio plays while the other is off.
- **Distance.** The file says how each emitter fades with the distance in meters and which way it faces, and its cone and its falloff stay those of the file whatever the app chose for its other sounds. The listener hears them as it hears any other [sound of a 3D scene](../audio/spatial.md#voices-in-a-3d-world), from the camera or from a node with a `listener3d` component.
- **Volume.** The sounds of a copy play through the bus `sfx`. The properties `volume` and `bus` of the sounds change both for the whole copy.
- **Nodes.** A disabled node pauses its sound, and the sound goes on once the node is enabled again.

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')

local kitchen = assets.load('models/kitchen.glb'):instantiate(tree)
local sounds = graphics3d.modelSounds(kitchen)
sounds.volume = 0.6
if sounds:state('Radio') ~= 'playing' then
    sounds:play('Radio')
end
```

A file of `KHR_audio_graph` sends its sources through a graph of small steps before they are heard, such as a lowpass that muffles a voice behind a door, a delay that echoes or two sounds that mix into one. The steps are oscillators, gains, delays, waveshapers, the eight filters, and splitters, mergers and mixers of channels. An [animation](animation.md#clips-of-gltf-files) or a [behavior graph](behaviors.md#objects-of-the-model) moves the gain, the delay, the frequency, the quality factor and the detune of a node, turns a node off with its `bypass`, and changes the loop, the start and the speed of a source.

The workers make the sound of a graph about 0.2 seconds ahead, so no graph holds up a frame or the sound of the device. A change of a source or of a node is therefore heard up to 0.2 seconds later, while the volume, the bus and the place of a copy change at once.

Some parts of the two extensions play in a simpler way:

- An oscillator with the waveform `custom` plays a sine, and a gain with the interpolation `custom` moves in a straight line, since the drafts do not say what each one holds.
- A delay lasts 10 seconds at most, and a graph carries up to 8 channels.
- The mixer takes the priority of a source as the emitter starts to sound.
- A pointer to the `state` of a source moves nothing, since a behavior graph holds no text. The app plays and stops a source by its name instead.

A sound plays in the [formats of the app](../audio/audio.md#sounds), those of the engine and those of its plugins. A sound that does not decode stays silent and the log names it, and so does a graph that breaks a rule of the extension, whose emitters then play their own sources.

## Procedural textures of glTF

A file of `KHR_texture_procedurals` describes a texture as a graph of small steps instead of an image, such as the noise of marble, the rows of a brick wall or a checker. A tool of materials writes such a graph, and the file stays a few kilobytes however sharp the texture is. Haylen paints each graph into an image as the model loads, and from then on it is a texture like any other, with mip levels, in every slot and every layer of a material.

- **Size.** A file names no size, so the option `proceduralSize` of the load gives the texels of one repeat of the texture along each side, 1024 by default and from 16 to 2048. Take fewer for a small prop and more for a surface that the camera comes close to.
- **Repeats.** A graph that comes back to the same colors after one repeat of the texture coordinates paints that repeat alone, and its texture repeats. Any other graph, such as a noise over a whole wall, paints everything that the surfaces of the material show, up to 2048 texels along each side of the whole texture.
- **Time.** The painting runs off the frame thread with the rest of an asynchronous load, as the decoding of images does, and every worker thread takes a share of its rows. A plain `assets.load` does all of it inside the call, so load a model with large graphs through `assets.loadAsync`. A web page has one thread, so there the painting holds the page while the model loads: take a smaller `proceduralSize` on the web, or give the file baked images. A graph that would take too long paints with half the texels along each side until it fits, and one that fits at no size keeps its image. The log names each graph that paints with fewer texels than the load asks for, with both numbers.
- **Nodes.** The nodes are those of version 1.39 of the node library that the extension names: images, constants, the texture coordinates, noises, cells, ramps, patterns, shapes, math, adjustments, blends and conditions, besides the node types that the file defines itself. An image reads between its texels linearly where the graph asks for a cubic filter.

```lua
local assets = require('haylen.assets')

local wall = assets.loadAsync('models/brick-wall.glb', nil, {proceduralSize = 2048}):await()
wall:instantiate(tree)
```

A texture that the camera comes very close to blurs, whatever its size. The key [`proceduralShaders`](#procedural-graphs) of the profile of a model compiles its graphs into shaders, which stay sharp at any distance.

A texture is painted once and knows nothing of the surface or of the moment it shows. So a graph that reads the position, the normal or another property of the surface, or the time, paints nothing, and neither does an animation of an input of a graph change what was painted. The textures of such a graph show the image that the file gives them besides, which tools write as a baked copy or as one plain color, and the log says which graph it is and why. The values of a texture lie between 0 and 1, so an emissive graph shines past 1 through `KHR_materials_emissive_strength`.

## Visibility and metadata of a file

A node that `KHR_node_visibility` hides is placed hidden, with its descendants, and the app shows it by making its node visible, as the start of a door that opens later or a part that a configurator adds. The flags of `KHR_node_selectability` and `KHR_node_hoverability` say whether a person may select a node and hover over it. The [behavior graphs](behaviors.md#selecting-and-hovering) of a model follow them, and they are in the nodes of the document of [`haylen.gltf`](../lua-api/gltf.md#nodes) and in `ModelData3D::Node` for the picking of the app. The packet of metadata of `KHR_xmp_json_ld` that the asset of the file names, such as its title, author and license, is the `metadata` of the model, so a viewer shows the credits of a model that it loads.

```lua
local boxes = assets.load('models/boxes.glb')
print(boxes.metadata['dc:title'], boxes.metadata['xmpRights:UsageTerms'])
local placed = boxes:instantiate(tree)
placed:find('Hidden').visible = true
```

## Animated materials of glTF

A channel of `KHR_animation_pointer` that animates a property of a material, such as the base color of a lamp that glows or the offset of the texture of a conveyor belt, plays on the copies of the model that the app places. The first update of a clip that animates a material gives each copy a material of its own in the place of the material of the file, in every slot of the copy that shows it, so two copies that play at different times keep their own colors. The base color, the emissive color and the other colors come from the linear colors of the file, and the offset, rotation and scale of a texture transform reach the texture or the map of a layer that reads that texture. The curve between two keys may pass the values that a property takes, such as a spline that swings past a roughness of 1, and the material then takes the nearest one. A key of the file outside those values plays the same way, and the log names the file, the property and its values once as the clip is made. A material keeps the last values that its clip gave it, and a copy shows the materials of the file again once it shows another variant of its materials or hot reload reads the file again.

```lua
local sign = assets.load('models/neon-sign.glb'):instantiate(tree)
local animator = animation3d.animator(sign:component('animator3d'))
animator.clip = 'flicker'
```

A crossfade into a clip that does not animate a property of a material blends it back toward its value in the material of the file, which the track of materials reports as the rest of the property, as every [track of a plugin](animation.md#tracks-and-blend-nodes-of-plugins) blends toward its rest.

## Behavior graphs of glTF

A file with `KHR_interactivity` holds behavior graphs, which open a door or play an animation when something happens. The root of every copy of such a model has a `behavior3d` component that runs the graph of the file in that copy alone, and the app talks to it with events, variables and pointers, as the [behaviors guide](behaviors.md) explains.

```lua
local house = assets.load('models/house.glb'):instantiate(tree)
graphics3d.behavior(house:component('behavior3d')):emit('door:open')
```

## Levels of detail that a build adds

Far from the camera, the triangles of a mesh shrink until each covers less than a pixel, and the GPU then shades the same pixel again for every one of them. So every build of an app gives its models levels of detail by itself: simpler versions of each mesh that take its place as it gets smaller on the screen. An app writes nothing for them.

The build decides by the geometry of each mesh:

- A mesh of fewer than 400 triangles gains none, since it has little to save.
- The build goes down the sizes that a mesh takes on the screen. At each one it draws small images of the mesh and of a simpler shape from six sides, with their colors and with three lights, and compares them. The shape becomes a level only when no more than 2.5 percent of the pixels change. This is what the outline of a model of 160 pixels gives when it moves by half a pixel. So nobody sees a level come, and a color or a part never goes missing.
- Each level keeps half to three quarters of the triangles of the one before it, down to a few dozen. It knows the largest size at which it hides, and it never draws above that size.
- The edges between two materials, two colors or two parts of a texture stay, and so do the vertices that a morph target moves. No crack opens, and a face keeps its expressions. No loose part of a mesh, such as a board of a crate, ever leaves. A mesh with a skin is compared bent at every joint as well as at rest, so an elbow keeps the rings that it bends with. A mesh with a skin or morph targets is also compared at twice its size, since a clip moves its vertices further than any pose that the build knows.
- A mesh whose simpler shapes all show keeps the triangles that it has. The build tells once for each model when these are still more than 1,000, since only a lighter model helps then.
- A mesh that already has levels, that Draco holds or that draws lines, points or strips stays as it is. So does a file that requires an extension that only the code of the app reads.

The levels bring only the corners of their triangles and share the vertices of the mesh, so a model grows by the indices of its levels. The rest of the file stays as the modeling tool wrote it, also the extensions that Haylen does not read. The colliders, the picks and the bounds of the model keep using the whole mesh.

When a view changes a level is a value of the [quality](rendering.md#quality), `levels.trianglePixels`, as [performance](performance.md#draw-distances-and-levels-of-detail) explains. The key `levels` of a profile takes over for some models or turns the levels off:

```json
{
  "models": {
    "profiles": {
      "whole": {"levels": false},
      "scenery": {"levels": [0.4, 0.1]}
    },
    "rules": [
      {"match": "models/statues/**", "profile": "whole"},
      {"match": "models/scenery/**", "profile": "scenery"}
    ]
  }
}
```

The levels of a list change by their share of the view alone, half the side of the view of the level before each, whatever their error is.

## Levels of detail of glTF

A node of a file that uses `MSFT_lod` names the nodes of its lower levels of detail, each simpler than the one before it, and the `MSFT_screencoverage` of its `extras` gives the share of the screen below which each level gives way to the next. Such a node draws one mesh with all of its levels: its mesh is the first level and the mesh of each lower node a [level of detail](meshes.md) of it, with the materials of that node. A level takes the square root of its share of the screen as its `screenSize`, the share of the narrower side of the view, since the file measures the area of the screen and the renderer one side of the view. A share past the lower levels, such as the last of `[0.25, 0.04, 0.0025]` for two lower levels, makes a last level that draws nothing, so a far rock disappears instead of drawing a few pixels, and a last share of 0 keeps the lowest level at any distance. The mesh of a lower level takes the place of the mesh of the node, so the transform of a lower node counts for nothing, and a lower node with children, copies, a camera, a light or another skin than the node fails to load with a sentence that names it. A material with lower levels of `MSFT_lod` follows the levels of the node: each level of detail draws its primitives with the level of the same place of their material, or its lowest level past its levels, so a far rock draws with a lighter material too, while the model loads every material before it draws. A level draws a material that the mesh of the node also draws in the same material slot, so the materials that an app gives the model reach every level. A node without `MSFT_screencoverage` draws its first level at every distance with the full materials, since the file gives no share to switch at. So does a node whose shares are too few or too many, out of order or not below 1, and the log then names the file, the node and why its shares were left out. The extension `HAYLEN_lod_errors` of the node, which a build writes, gives each level its error as a share of the diameter of the sphere around the mesh, and such levels change by the pixels of the view in place of the shares. The mesh with its levels takes the place of the mesh of the node in the `meshes` of the model, and the meshes that draw only as lower levels leave that list, so an app that goes through it finds each shape once. The levels stay in the `lods`, `lodCoverages` and `lodErrors` of the node and the `lods` of the material in the document of [`haylen.gltf`](../lua-api/gltf.md#nodes).

```lua
local gltf = require('haylen.gltf')
local rock = gltf.read('models/rock.glb').nodes[1]
print(#rock.lods, rock.lodCoverages[1])
```

## Image-based light of glTF

A file that uses `EXT_lights_image_based` lights its scene with an image-based light, the light of a studio or a sky around a product, as a cube of six faces of its reflection and nine spherical harmonics of the light it gives diffuse surfaces. The light of the scene that the model shows becomes the `environment` of the model, an [`Environment3D`](../lua-api/lighting3d.md#environment3d) with a sky of `faces` and an ambient light of `harmonics`, which the app hands a world or a camera to light the model as its artist saw it. The faces are those of the sharp level of the reflection, as linear light: a JPEG face holds colors as they are, and a PNG face with alpha holds light brighter than white as RGBD, its color divided by its alpha. The renderer filters the reflection by roughness itself, so the rougher levels of the file are read by the reader and left out of the model. The harmonics of the file hold irradiance, so the model divides each band by its cosine lobe into the radiance that the environment takes. The intensity of the light scales both, and the rotation of the light becomes the `rotation` of the environment as it is, a tilt as well as a turn around the up axis, which the sky, its reflections and its ambient light all follow. A face that is not a square of the `specularImageSize` of the light fails to load with a sentence that names it. The light stays in the `imageLights` of the document of [`haylen.gltf`](../lua-api/gltf.md#image-lights), with the `imageLight` of its scene.

```lua
local assets = require('haylen.assets')
local shoe = assets.load('models/shoe.glb')
if shoe.environment then
    camera.environment = shoe.environment
end
shoe:instantiate(tree)
```

## Copies of a mesh

A node of a file that uses `EXT_mesh_gpu_instancing` draws its mesh once for each copy that the extension lists, as the trees of an orchard, the posts of a fence or the grass of a field, in one draw call. Each copy is its `TRANSLATION` times its `ROTATION` times its `SCALE` in the space of the node, so moving the node moves every copy, and the mesh never draws at the node itself. The copies become the batch of the `mesh3d` component of the node, which [`graphics3d.batch`](../lua-api/graphics3d.md#graphics3dbatchcomponent) reads and [`graphics3d.setBatch`](../lua-api/graphics3d.md#graphics3dsetbatchcomponent-copies-tints) changes, and the attributes of the app, such as `_ID`, stay in the `instanceAttributes` of the node in the document of [`haylen.gltf`](../lua-api/gltf.md#nodes). A node of more copies than the 65536 of one batch fails to load with a sentence that says to split them over several nodes.

```lua
local orchard = assets.load('models/orchard.glb'):instantiate(tree)
local trees = orchard:find('Apple Trees'):component('mesh3d')
print(#graphics3d.batch(trees) / 16)
```

## Cameras and lights of a file

Each camera of the file becomes a `camera3d` component of its node and each light of the `KHR_lights_punctual` extension a `light3d` component, so the camera of an architect walking through a house or the lamps that an artist placed in a room come with the model. A camera of the file keeps the camera that the app starts its cameras from and takes the projection of the file: its vertical field of view or the height of an orthographic view, which is twice the `ymag` of glTF, and its near and far planes, with a far plane at infinity for a perspective without one, while the width of the view follows the aspect of the view that draws it. A light keeps the units of glTF, which are those of the render world, candela for a point or spot light and lux for a directional one, with its linear color turned into sRGB, and a point or spot light without a range reaches as far as it gives a surface that faces it 0.01 lux, the light of a dim night. The point and spot lights of a file shine from a single point, as glTF defines them, so their `sourceRadius` is 0, and an app that wants a wider highlight or a softer shadow sets the [`sourceRadius`](lighting.md) of the light.

A light of the `EXT_lights_ies` extension shines by the IES file of its profile, which the file holds in a buffer view, in a file beside it or in a `data:` URI, as a point light with a [light profile](lighting.md#light-profiles) along the negative z axis of its node: its intensity is the one of the brightest direction of the profile times the `multiplier` of the node, its linear color turns into sRGB, its `sourceRadius` is 0 and it reaches as far as a light without a range. A node that places a light of both extensions keeps the light of `KHR_lights_punctual` and places the light of its profile on a child node of its own, named after it with ` profile` after it, such as `Desk Lamp profile`. A profile whose text is no IES file that Haylen reads fails the model with a sentence that names the profile.

```lua
local house = assets.load('models/house.gltf'):instantiate(tree)
local tour = house:find('Tour'):component('camera3d')
local camera = graphics3d.newCamera()
house:find('Hall Lamp'):component('light3d'):set('intensity', 80)

function Scene:render()
    graphics3d.render(world, graphics3d.camera(tour, camera))
end
```

## Gaussian splats of glTF

A primitive of points with the extension `KHR_gaussian_splatting` holds a cloud of gaussian splats, whose attributes `KHR_gaussian_splatting:ROTATION`, `KHR_gaussian_splatting:SCALE`, `KHR_gaussian_splatting:OPACITY` and `KHR_gaussian_splatting:SH_DEGREE_<l>_COEF_<n>` give each point its turn, its size, its opacity and its spherical harmonics. A model joins the splat primitives of each mesh into one `Splats3D`, at the highest degree of harmonics among them, and the property `splats` of the model lists the cloud of each mesh, or `false` for a mesh without splats. A mesh of splats alone draws only its cloud, so its entry of `meshes` is `false`, and a mesh that holds triangles and splats keeps its triangles and gives its cloud to a mesh of its own at the end of the list, which a child node named after the node and `splats` places under every node of the mesh. The splat primitives of one mesh share one color space, and a mesh that mixes them fails to load with a sentence that names it. The [rendering guide](rendering.md#gaussian-splats) explains how a cloud draws.

A primitive with `KHR_gaussian_splatting_compression_spz_2` keeps its splats as one compressed [file of SPZ](rendering.md#files-of-splats) in a buffer view, about a tenth of the size of the attributes, and the worker that reads the model unpacks it into the same cloud. Its accessors then only describe the count and the types of the attributes and hold no data, and a file whose splats are not as many as its accessors say fails to load.

```lua
local assets = require('haylen.assets')

local scan = assets.load('scans/room.glb')
for index, splats in ipairs(scan.splats) do
    if splats then
        print('Mesh ' .. index .. ' holds ' .. splats.count .. ' splats.')
    end
end
```

## Writing nodes into a GLB file

An app writes what a person built or changed in it, such as a chair in the fabric they picked or a room they furnished, into a GLB file that Haylen and the programs that read glTF 2.0 open. The function [`graphics3d.encodeModelAsync`](../lua-api/graphics3d.md#graphics3dencodemodelasyncnodes-options) returns the bytes of the file, for a share sheet or an upload, and [`graphics3d.writeModelAsync`](../lua-api/graphics3d.md#graphics3dwritemodelasyncnodes-path-options) writes it into the storage of the app. Both take a node or a list of nodes and write them with everything below them.

```lua
local assets = require('haylen.assets')
local async = require('async')
local graphics3d = require('haylen.graphics3d')

local Showroom = {}

function Showroom.save(scene, tree)
    local chair = assets.load('models/chair.glb', nil, {keepData = true})
    local placed = chair:instantiate(tree)
    graphics3d.setMaterialVariant(placed, 'Walnut')
    async.spawn(function()
        graphics3d.writeModelAsync(placed, 'exports/chair.glb', {images = 'jpeg', owner = scene}):await()
    end)
end

return Showroom
```

The file holds the nodes as they are in the frame of the call. What each part of a node becomes in the file:

| In the tree | In the file |
| --- | --- |
| The name, the transform, the visibility and the `data` of a node | The name, the transform, `KHR_node_visibility` and the `extras` of the node. A node that you pass keeps the transform that it has under its parent. A node whose file gave it no name is named by its place, such as `/nodes/3`, so it takes the name of its place in the new file. |
| A mesh with its submeshes, morph targets and skin | A mesh with a primitive for each submesh, its morph targets with the weights they have now, and a skin. |
| The levels of detail of a mesh | The levels of `MSFT_lod`, each on a node of its own. |
| The copies of a batch | `EXT_mesh_gpu_instancing`, with the tints and the values of the copies in attributes of the app. A hidden copy stays out. |
| A material | A material with metallic and roughness, or an unlit one, with the extensions of glTF for what it adds, such as a clear coat, a sheen or a transmission. |
| A texture | An image inside the file, as the option `images` says. A texture that plays a video keeps the picture that it shows now. |
| A camera and a light | A camera, and a light of `KHR_lights_punctual`. |
| [Baked light](lightmaps.md) | The lightmap of a material with its directions and its shadow mask, the place of each mesh and each copy in it, and the channel of the mask that a light reads. |
| [Light probes](light-probes.md) and a [reflection probe](reflection-probes.md) that hold baked light | The probes of the grid and the six faces of the cube, each with the box of its node and the scale of its light. |
| An animator | The bones of its skeleton as nodes, in the pose that they have now, and its clips as animations. |

A mesh leaves the CPU once it is on the GPU, so the meshes that you export come with the option `keepData = true`, which [`graphics3d.newMesh`](../lua-api/graphics3d.md#graphics3dnewmeshoptions) and both ways of loading a model take. An export of a mesh without its data raises an error that names the node.

A glTF file does not hold everything that Haylen draws, such as the shaders of the app, clouds of splats, texts, decals, the cookies of lights, ambient, hemisphere, rectangle and disk lights and lights that take light away. The export also writes no sounds of the models that it takes, and no light probes and reflection probes that the renderer captures, since their light lives on the GPU and the renderer captures it again. The export leaves such a part out and writes one line about each kind of it in the log.

The baked light lies in the extensions `HAYLEN_lightmap`, `HAYLEN_light_probes` and `HAYLEN_reflection_probe`, the ones that [`haylen app bake lightmaps`](lightmaps.md) writes. The file names them only in `extensionsUsed`, so another program opens it and shows it without that light. A model that loads from the file has the same light as the nodes. The images of baked light hold numbers and not colors, so they stay PNG files with `images = 'jpeg'` too. A few settings are choices of the app that the file does not hold: the `priority`, the `layers` and the `normalBias` of a grid or a probe take their defaults in the model that loads.

Three ways make the file smaller. With `quantize = true`, the vertices keep their normals and tangents in bytes, their texture coordinates and colors in 16 bits and their weights in bytes, while the positions keep their exact numbers. With `compress = 'meshopt'`, the vertices, the triangles and the keys lie in compressed streams that lose nothing. With `compress = 'draco'`, the vertices and the triangles take the least room, and many programs open such a file. Draco stores the values in steps: 14 bits for each number of a position over the size of its mesh, 10 for a normal and 12 for a texture coordinate, while joints and values in integers keep every bit. The morph targets and the keys stay plain, and a mesh without morph targets gets its vertices and its triangles in another order. A file made with these options names the extensions `KHR_mesh_quantization`, `KHR_meshopt_compression` and `KHR_draco_mesh_compression` as required, so leave them out for a program that does not read them.

```lua
graphics3d.writeModelAsync(room, 'exports/room.glb', {quantize = true, compress = 'meshopt', images = 'jpeg'})
```

The encoder of Draco is code that most apps never use, so it lives in the [optional built-in plugin](../core/plugins.md#optional-built-in-plugins) `haylen.gltf.draco`, which is off by default. An app that exports with Draco adds it in `haylen.json` and grows by [its size](../tools/build.md#the-size-of-the-encoder-of-draco), while an app that only reads such files needs nothing:

```json
{
    "engine": {
        "add": ["haylen.gltf.draco"]
    }
}
```

The call lists the nodes, and the frames after it read the images from the GPU one after another. The workers encode the images, the vertices and the keys, so a large scene holds up no frame. The nodes may change once the call returns.

## What a model draws

A model draws the triangles of a file, with their strips and fans, and its points and lines, as [lines and points of the world](lines-and-points.md#lines-and-points-of-gltf-files), and points with an octree as [large point clouds](point-clouds.md). The points and lines of a mesh with a skin, morph targets, levels of detail or copies stay out, and the property `skippedPrimitives` counts them, which the log also reports once when the model is made. The clips of a model move the places, turns and scales of its bones and nodes and everything that the [pointers of its animations](animation.md#clips-of-gltf-files) name, and the property `skippedChannels` counts the channels that its clips do not play, which the log also reports, and the materials take their transmission and volume from their factors. The document of [`haylen.gltf`](../lua-api/gltf.md) holds the cameras and lights of a file with every other object of it, for an app that reads them itself. A model reads the extensions that Haylen knows, while an extension that an app adds with [`gltf.addExtension`](../lua-api/gltf.md#gltfaddextensionname-options) belongs to the documents of `haylen.gltf` that the app reads itself.

## From C++

The model is `haylen::graphics3d::Model3D` of `haylen/3d/graphics/Model3D.hpp`, a shared handle whose copies are one model. The asset type `model3d` reads a file into a `ModelData3D` on a worker and makes the model on the frame thread, and `Graphics3DPlugin::instantiate` places it in a tree. The function `Graphics3DPlugin::getSounds` gives the sounds of a copy, and `Model3D::getEnvironment` gives the environment of the image-based light of the file, or none.

<!-- example
void example(haylen::core::Engine& engine, haylen::nodes3d::NodeTree3D& tree)
-->
```cpp
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Model3D.hpp"

const haylen::graphics3d::Model3D ship = engine.getAssets().load<haylen::graphics3d::Model3D>("model3d", "models/ship.glb");
haylen::graphics3d::Graphics3DPlugin& graphics = engine.getService<haylen::graphics3d::Graphics3DPlugin>();
const haylen::nodes3d::Node3D root = graphics.instantiate(ship, tree, {}, {.name = "ship", .position = {0.0F, 0.0F, -10.0F}});
graphics.setMaterialVariant(root, "Racing");
const haylen::nodes::Component posts = root.find("Fence").findComponent(graphics.getMeshType());
const std::span<const haylen::math::Mat4> copies = graphics.getBatch(posts);
```

The function `Graphics3DPlugin::encodeModel` writes nodes into the bytes of a GLB file with the options of `haylen/3d/graphics/ModelExport3D.hpp`, and hands them to a callback on the frame thread:

<!-- example
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
haylen::core::Lifetime getLifetime();
void example(haylen::core::Engine& engine, haylen::graphics3d::Graphics3DPlugin& graphics, const haylen::nodes3d::Node3D& root)
-->
```cpp
#include "haylen/3d/graphics/ModelExport3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/storage/UserStorage.hpp"

const auto keep = [&engine](haylen::core::Result<std::vector<std::uint8_t>> file) {
    if (!file.isOk()) {
        haylen::core::Log::error("{}", file.getFailure().message);
        return;
    }

    engine.getStorage().writeAsync("exports/ship.glb", std::move(file).getValue(), [](const haylen::core::Result<void>& result) {
        if (!result.isOk()) {
            haylen::core::Log::error("{}", result.getFailure().message);
        }
    });
};
graphics.encodeModel(engine, std::span(&root, 1), {.images = haylen::graphics3d::ModelExport3D::Images::Jpeg}, keep, getLifetime());
```

The function `ModelData3D::fromGltf` builds the data of any `gltf::GltfDocument3D` with the options of `ModelData3D::Options`, `contours`, `keepData`, `mergeStatic`, `barycentrics`, `proceduralSize`, `anisotropy`, `soundDecoders`, the decoders of the audio that read its sounds, `jobs`, the job system whose workers share the painting of its procedural graphs, and `limits`, the [limits](gltf.md#limits) of what the model may make of the document, so a tool or a plugin that reads a file itself, such as a file that it converts from another format, makes a model of it with `Graphics3DPlugin::createModel` on the frame thread, which takes the data over, so the code hands it in with `std::move`. The function `Model3D::fromParts` makes a model of meshes and materials that the code already holds.
