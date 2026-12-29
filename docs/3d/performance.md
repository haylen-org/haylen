# ⚡ 3D performance

This guide explains what a frame of 3D costs and how an app draws more in the same time: how to find what holds a frame up, what the debug views show, which tool fits which problem, what a view skips by itself, how far instances draw, how surfaces hide others, how thousands of instances move in one call, how a world gets ready before it shows and what reaches the GPU. The [developer tools guide](../tools/developer-tools.md) shows the statistics, the profiler and the captures of the GPU, and the [benchmarks](../tools/benchmarks.md) measure each part of the engine.

## Finding what holds a frame up

Measure before you change anything, on the slowest device that the app supports and in a Release build, since a Debug build runs the code of the engine and the app slower. The time of the frame thread and the time of the GPU tell apart the two kinds of slow frames, because they work side by side and the slower one sets the pace.

- When the GPU time is the larger one, draw the same scene at half the resolution scale. If the frame gets faster, its pixels cost too much: look at the effects of the camera, the resolution, blended surfaces that cover each other and the layers of materials. If it stays the same, its vertices or its shadows cost too much: look at levels of detail, draw distances and the lights that cast shadows.
- When the frame thread is the slower one, open the profiler. A long `update` is work of the app, such as a loop that moves instances one by one, and a long `render` is work of the views, such as thousands of materials that split the draws.

The counters of [`graphics3d.stats`](../lua-api/graphics3d.md#graphics3dstats) say what the views did, so a readout of the app shows them next to the time.

```lua
local graphics3d = require('haylen.graphics3d')

local stats = graphics3d.stats()
print(string.format('%d instances drew, %d lay outside the views and %d behind others.', stats.instances, stats.culled, stats.occlusionCulled))
print(string.format('%d draw calls with %d triangles and %d changes of pipeline.', stats.drawCalls, stats.triangles, stats.pipelineChanges))
print(string.format('%d tiles of shadows drew %d instances.', stats.shadowTiles, stats.shadowCasters))
```

## Seeing why with a debug view

A debug view shows one value of the surfaces in place of their light, such as how many surfaces cover each pixel or which level of detail a mesh draws. It answers in one look what the counters only add up. The function [`graphics3d.setDebugView`](../lua-api/graphics3d.md#graphics3dsetdebugviewname) picks one for every view, the field `debugView` of a camera picks one for that camera alone, and the console command `debugView` picks one while the app runs, such as `debugView overdraw`.

```lua
local graphics3d = require('haylen.graphics3d')

-- Every view shows how many surfaces cover each pixel.
graphics3d.setDebugView('overdraw')

-- This camera shows its triangles, whatever the other views show.
camera.debugView = 'wireframe'

-- The views show their light again.
graphics3d.setDebugView('none')
```

In C++, `Renderer3D::setDebugView` and `Camera3D::debugView` do the same.

| Name | What it shows | Features that it needs |
| --- | --- | --- |
| `wireframe` | The edges of the triangles, white in sight and dark behind a surface. | `screenEffects` or `transmission`, and `outlines` |
| `normals` | The direction that each surface faces in the world, with the normal map in it: `x` in red, `y` in green and `z` in blue, from 0 for -1 to 1 for 1. | `screenEffects` or `transmission` |
| `uvs` | A checker of eight cells along the texture coordinates of the base color, with the first coordinate in red and the second in green. | `screenEffects` or `transmission` |
| `overdraw` | How many surfaces cover each pixel, those behind others included: dark blue for one, then teal and yellow, and red for eight or more. | `screenEffects` or `transmission`, and `outlines` |
| `lightComplexity` | How many lights each pixel works through, from dark blue for none to red for sixteen or more. | `screenEffects` or `transmission` |
| `cascades` | The cascade of the shadows of the sun that each pixel reads: red for the first, then orange, green and cyan. | `screenEffects` or `transmission` |
| `mipLevels` | The mip level that each pixel reads of the base color texture: red for the largest, then orange, green, cyan, blue, violet and white. | `screenEffects` or `transmission` |
| `lods` | The level of detail of each mesh, in the same colors, red for the finest. | `screenEffects` or `transmission`, and `outlines` |
| `baseColor` | The base color without any light. | `screenEffects` or `transmission` |
| `roughness` | The roughness, from black for 0 to white for 1. | `screenEffects` or `transmission` |
| `metallic` | The metallic share, from black for 0 to white for 1. | `screenEffects` or `transmission` |
| `occlusion` | The occlusion of the material, from black for a hidden point to white for an open one. | `screenEffects` or `transmission` |
| `velocity` | How far each pixel moved since the last frame: the hue tells the direction, red to the right, and the brightness the length, up to 16 pixels. | `screenEffects` |
| `depth` | The distance, from white at the near plane to black at the far plane. | `screenEffects` or `transmission` |

An app without the list `graphics3d.features` in its `haylen.json` carries every feature. An app that leaves one out gets an error that names the key to add when it picks a view that needs it. A device that samples no depth image shows no debug view, and picking one there raises an error that says so.

Read the views with these rules in mind:

- Dark diagonal stripes mean that the surface has no such value, such as the mip level of a surface without a texture or the cascade of a scene whose sun casts no shadows. They are never a real value, which no view shows as stripes.
- The values `uvs`, `mipLevels`, `metallic` and `occlusion` come from the standard material. A surface shader of the app shows stripes there, so write the value to `s.base_color` for a moment and pick `baseColor` to see it. Stripes also cover a surface that a displacement map moves and one that projects its textures.
- A surface shader of the app joins a debug view only through its own variants: the variant `gbuffer` for every view, the one without light for `baseColor`, and `outline` for `wireframe`, `overdraw` and `lods`. A source without `@variants` lines has all of them, and one that declares its own adds a line such as `@variants surface3d (outline) [normal] [uv]`. The log names once each shader that a view leaves out, with the variant to add.
- Blended surfaces show in `baseColor`, `overdraw`, `wireframe` and `lods`. The other views show the surface behind them. Sprites, texts and the panels of a GUI are blended surfaces unless their alpha is cut, so they follow this rule too.
- The [debug drawings](rendering.md#debug-drawings) still draw over a debug view: those of the engine, such as the shapes of the physics and the frusta of the cameras, and those of the app.
- `overdraw` counts each pass of a material and leaves the contours out. Decals belong to the light of the surfaces, so no debug view shows them.
- The background is black, whatever the camera clears to.
- A debug view shows its value as it is, without exposure, tone mapping, effects or antialiasing. Captures, picks and the skies that a world reads ignore debug views.
- `wireframe`, `overdraw` and `lods` draw the surfaces once more, one by one and without culling on the GPU. The counters of `graphics3d.stats` therefore differ while such a view is on, so measure without it.

The wireframe reads the triangles of each mesh back from the GPU the first time it shows it. The view waits for them, so it never shows a part of its lines alone. For a wireframe as a look of the app, use the [wireframe of a material](materials.md#wireframes).

## What a device draws with less

Some devices lack what a feature needs, and some features have a limit. A view then draws the closest thing that works, and the engine says it once in the log. The list `degraded` of [`graphics3d.stats`](../lua-api/graphics3d.md#graphics3dstats) tells it for the last frame, so an app sees on each device what differs. An empty list means that the views drew everything as the app asked.

```lua
local graphics3d = require('haylen.graphics3d')

for _, entry in ipairs(graphics3d.stats().degraded) do
    print(string.format('%s %s: %d. %s', entry.kind, entry.name or '', entry.count, entry.reason))
end
```

In C++, `Renderer3D::getDegradations` returns the same entries.

The list tells what the last frame drew. An app that wants to know before it draws asks [`graphics3d.capabilities()`](../lua-api/graphics3d.md#graphics3dcapabilities), which answers for every feature that depends on the device, every effect and every antialiasing. The features take the kinds of the table below, and the `reason` is the same sentence in both places.

```lua
local graphics3d = require('haylen.graphics3d')

local shadows = graphics3d.capabilities().features.shadows
if shadows.state == 'unsupported' then
    self:drawBlobShadows()
end
```

In C++, `Renderer3D::getCapabilities` returns a `graphics3d::Capabilities3D`. The kinds `shadowsCut`, `fogVolumesCut`, `shadowTiles`, `screenShadowsCut`, `debugDepth`, `debugDrawings`, `streamedLevels`, `reflectionProbeTiles` and `lightProbeGridTiles` depend on what the app draws and not on the device alone, so only the list has them.

| Kind | What draws with less | What `count` counts |
| --- | --- | --- |
| `effect` | An effect of the screen that runs another way or not at all, by its `name`. | Views |
| `postEffect` | An effect of the lens that runs another way or not at all, by its `name`. | Views |
| `antialiasing` | An antialiasing that runs another way or not at all, by its `name`. | Views |
| `colorFormat` | The light of the views, which stays in 8 bits. | Views |
| `environment` | The environments, which the views draw without. | Views |
| `samples` | The samples of each pixel, fewer than the camera or the quality asks for. | Views |
| `sampleResolve` | The samples, which mix by their plain average, so very bright edges may show steps. | Views |
| `transparency` | Weighted transparency, whose surfaces draw sorted instead. | Surfaces |
| `transmission` | Transmissive surfaces, which show no light behind them. | Surfaces |
| `transmissionBlur` | Rough transmissive surfaces, which show the light behind them sharp. | Surfaces |
| `stencil` | Materials with a stencil, which draw as if they had none, and the [caps](materials.md#caps) of clip planes, which do not draw. | Surfaces |
| `splats` | Clouds of splats, whose colors stop at white. | Clouds |
| `outlines` | The outlines of instances, which do not draw. | Instances |
| `autoExposure` | The automatic exposure, which keeps the exposure of the camera. | Views |
| `shadows` | The shadow maps, which the device cannot draw. | Lights |
| `shadowsCut` | The lights past those that the shadow atlas holds, which light without shadows. | Lights |
| `shadowAtlas` | The shadow maps, which take fewer texels on a side than they ask for. | Lights |
| `shadowTiles` | The shadow maps of spot and point lights that shrink because many lights share the atlas. | Shadow maps |
| `shadowEdges` | The edges of shadows, which show the texels of their maps. | Lights |
| `shadowFilter` | The filters `'pcss'`, `'vsm'` and `'evsm'`, which draw as `'pcf'`. | Lights |
| `shadowTransmittance` | The shadows of blended and transmissive surfaces, whole or absent. | Surfaces |
| `screenShadows` | The shadow volumes and planar shadows, which the device cannot draw. | Lights |
| `screenShadowsCut` | The lights past the three that a view gives contact shadows, shadow volumes or planar shadows. | Lights |
| `caustics` | Caustics, which only tint the shadow. | Casters |
| `anchors` | The occlusion of anchors, which always show. | Anchors |
| `sceneDepth` | The [depth of a view](particles.md#the-depth-of-the-view) that the GPU simulates with, whose particles pass through what the view shows. | Views |
| `debugDepth` | The lines of the debug drawings, which draw over every surface. | Views |
| `debugDrawings` | The debug drawings past the limit of a frame, which are left out. | Views |
| `streamedLevels` | Streamed textures and meshes that show smaller levels because the [budget](../lua-api/graphics.md#graphicsstreaming) is full. | Textures and meshes |
| `reflectionProbes` | The [reflection probes](reflection-probes.md), which give their surfaces no light. | Probes |
| `reflectionProbeTiles` | The reflection probes that show their captures at a smaller resolution because the probes in sight ask for more room than their pages have. | Probes |
| `variableRateShading` | The [variable rate shading](rendering.md#variable-rate-shading), which shades every pixel instead. | Views |
| `lightProbeGrids` | The [grids of light probes](light-probes.md), whose surfaces take the ambient light of the world. | Grids |
| `lightProbeGridRays` | The rays of the [live grids of light probes](light-probes.md#grids-that-follow-their-world), which capture the world by their interval instead while something in it changes. | Grids |
| `lightProbeGridTiles` | The grids of light probes that give no light because the pages have no room for them. | Grids |
| `volumetricFog` | The [volumetric fog](fog.md#shafts-shadows-and-lamps-in-the-fog), which glows around the sun without the shadows and the lamps in it. | Views |
| `fogVolumes` | The [volumes of fog](fog.md#volumes-of-fog), which glow around the sun without the shadows and the lamps in them. | Volumes |
| `fogVolumesCut` | The volumes of fog past the limit of a view, which do not show. | Volumes |
| `pathTracing` | The [path tracing](path-tracing.md) of cameras, whose views draw their surfaces instead. | Views |
| `volumetricClouds` | The [clouds with a body](environment.md#clouds-with-a-body), which show the flat form of their layer. | Views |

The lights, decals, reflection probes, grids of light probes and volumes of fog past their limits and the draws that wait for their pipelines are numbers of their own, `lightsCut`, `decalsCut`, `reflectionProbesCut`, `lightProbeGridsCut`, `fogVolumesCut` and `waitingDraws`.

## Models for slow devices

The GPU of a modest phone or of an older TV carries low-poly models alone. This is a limit of the device, and no option of the engine takes its place. So a game that has to run there makes its models light from the start, and a light model can look as finished as any other.

A model costs more than its vertices. A triangle that covers one pixel or less still runs the surface shader for that pixel, and it shares the pixel with its neighbors, so the GPU shades the same pixel several times, and more often with several `samples` for each pixel. The shadows draw every caster again for each cascade.

These budgets are a start for a game that runs at 60 frames a second on such a device. They count the triangles of a model at its full size on the screen:

| What | Triangles |
| --- | --- |
| A tuft of grass | 10 to 30 |
| A tree, a rock, a barrel or a lamp post | 50 to 300 |
| A house | 300 to 800 |
| A character | 1,500 to 2,500 |
| A vehicle with its wheels | 2,500 to 4,000 |
| A whole view with its shadows | Up to 200,000 |

What makes a low-poly model look good is not its count:

- **The silhouette.** Spend the triangles on the outline, which the eye reads first, and leave flat areas flat.
- **Normals in place of vertices.** Smooth normals over a few faces round a shape, and a normal map holds the small detail of a flat one. A bevel of one row of faces with bent normals reads as a soft edge.
- **Curves by their size.** A wheel that covers a tenth of the screen looks round with 12 segments, and one far away with 6.
- **Color and light.** Vertex colors with soft gradients, a darker tone where parts meet, and a sun with one clear shadow give more depth than vertices do.

The guide of the [art styles](art-styles.md) shows how to design such models, from the face of a character to the roof of a house.

Read `triangles` of [`graphics3d.stats`](../lua-api/graphics3d.md#graphics3dstats) for what a view draws, and use the debug view `overdraw` to see where small triangles pile up. The [levels of detail](#draw-distances-and-levels-of-detail) lower the count further with the distance, and they help a light model too, but they never make a heavy one light from close by.

A large blended surface, such as water, costs several times more over 4 samples than over one on some GPUs that draw in tiles, as [blended draws over several samples](../graphics/rhi.md#blended-draws-over-several-samples) shows. Lighting the water of a game once in an image of its own and covering the samples from it would take its view on the first Apple TV 4K from 109 milliseconds to between 51 and 70 by an estimate from its parts, while one sample took 40 and `fxaa` 1.5 more, so the engine has no such step and one sample is the answer there.

## Which tool fits which problem

| What the frame has too much of | What helps |
| --- | --- |
| Copies of one mesh, such as trees, stones or crates | One [batch](surfaces.md#batches), which draws every copy in one call, or instances that share a mesh and a material. |
| Many different small meshes | A [pool of meshes](../lua-api/graphics3d.md#meshpool3d), whose meshes share their buffers, so their draws need no change between them. |
| Triangles far from the camera | [Levels of detail and draw distances](#draw-distances-and-levels-of-detail), [groups](#groups-of-levels) for the many parts of one place, and baked [impostors](surfaces.md#impostors) for whole trees and buildings, which a model that the app made [bakes while it runs](surfaces.md#impostors-baked-while-the-app-runs). |
| Surfaces that others hide, such as the rooms of a building | [Occluders](#occluders), and the [culling on the GPU](#culling-on-the-gpu) for large batches. |
| Moving instances | [Bulk moves](#moving-many-instances) from a float buffer, or the [crowds](surfaces.md#crowds) whose clips play in the vertex stage. |
| Lights that cast shadows | A smaller `shadows.mapSize` of the [quality](rendering.md#quality), a shorter `shadowDistance`, fewer `shadowCascades`, casters that hold still, whose tiles the [atlas](lighting.md#how-a-view-draws-shadows) keeps, `castsShadows = false` on small things and `receivesShadows = false` on what no shadow reaches. |
| Pixels | A lower [resolution scale](rendering.md#resolution-scale), which the [adaptive quality](rendering.md#adaptive-quality) picks by the time of the GPU, the [variable rate shading](rendering.md#variable-rate-shading) for costly surfaces, a lighter [antialiasing](rendering.md#antialiasing), fewer [effects of the screen](post-processing.md#effects-of-the-screen) and the cheap [models](materials.md#models-of-a-material) `lambert` and `blinnPhong`. |
| Volumetric fog | A lower `fog.resolution` and fewer `fog.slices` of the [quality](rendering.md#quality), since its [grid](fog.md#how-the-grid-works) keeps its cells at every resolution scale. |
| Blended surfaces over each other | The alpha mode `mask` or `hashed`, which hide what lies behind them. |
| The time of the first draws | The [features](rendering.md#features-of-3d) that the app lists, which leave out the variants that it never draws, the [pipelines that compile in the background](#pipelines-that-compile-in-the-background), and a [world that is ready before it shows](#a-world-that-is-ready-before-it-shows). |

The [quality](rendering.md#quality) of the renderer holds what a whole app spends on shadows, lights, reflection probes and volumetric fog and what its cameras start from. An app that offers a choice to the person changes it while it runs, together with the effects of its cameras:

```lua
local graphics3d = require('haylen.graphics3d')

local Quality = {}

Quality.effects = {
    low = {},
    medium = {'ambientOcclusion'},
    high = {'ambientOcclusion', 'contactShadows', 'screenReflections'},
}

-- Changes the quality of the renderer and gives a camera what the new cameras of that quality start with.
function Quality.apply(camera, name)
    graphics3d.setQualityAsync(name)
    local preset = graphics3d.qualityPreset(name)
    camera.resolutionScale = preset.resolutionScale
    camera.antialiasing = preset.antialiasing ~= '' and preset.antialiasing or nil
    camera.effects = Quality.effects[name]
end

Quality.apply(graphics3d.newCamera(), 'medium')
```

The [adaptive quality](rendering.md#adaptive-quality) lowers that choice by itself in the moments that cost too much and on a device that gets hot. It is on from the start, and a measure of what a scene costs turns it off first, so the numbers compare the same work.

Measure at full size for another reason too: a GPU with room to spare lowers its clock. This is one view of the fast picture of Haylen Lanterns on an Apple TV 4K of 2017, whose A10X draws it at several shares of its size with the adaptive quality off:

| Share of the size on each side | Time of the GPU |
| --- | --- |
| 1 | 21.7 ms |
| 0.9 | 18.8 ms |
| 0.8 | 16.4 ms |
| 0.7 | 14.3 ms |
| 0.6 | 13.9 ms |
| 0.5 | 13.8 ms |

From 0.7 down the pixels halve and the time stays, since the clock falls with the work. So a time below the one between two frames does not tell how much room is left. The adaptive quality therefore follows the pace of the frames. In tests on that device it held Haylen Lanterns near 0.85 and a heavier city of Haylen Bolts between 0.6 and 0.7, both at about 60 frames in a second. These numbers show how it works and promise nothing for another scene or device.

## What a frame costs

The views of a frame skip what their cameras cannot see, sort their draws and choose their lights on the job system, in parallel, with no Lua involved. A frame that draws what the frame before it drew allocates nothing: the views keep their images, their G-buffers, their lists of draws and lights and their buffers, the effects keep their images for each view, and the pipelines live with the programs once a view made them. The thin G-buffer draws the opaque and masked surfaces once more, outlines add a pass of their instances and two passes over the part of the view that they reach, and ambient occlusion adds three passes at a quarter of the pixels of the view and one at all of them, while the lit surfaces of a view without effects read no occlusion image at all, through programs of their own. Only the frame thread records the passes and the draws.

The cost of a frame falls on three places, in [the order of the passes](rendering.md#the-order-of-the-passes). The worker threads take the occluders, the culling, the levels of detail and the sort of the draws, whose cost grows with the instances of the world. The frame thread takes the passes, whose cost grows with the draws that are left. The GPU takes the copies of large batches, then the shadows, whose cost grows with the casters and the tiles of the lights, and then the effects, the surfaces and the post chain, whose cost grows with the pixels of the view.

## What a view skips

A view draws only the instances that its camera can see. It skips the instances whose `visible` is `false` and those whose `layers` share no bit with the `layers` of the camera. Then it skips every instance whose sphere lies outside the frustum of the camera, the space between its near and far planes inside its edges. The [statistics](../tools/developer-tools.md#statistics) count the instances that a frame drew and those that the cameras could not see.

The [clip planes](materials.md#cutting-surfaces-with-planes) of the camera, of a [clip group](materials.md#clip-groups) and of a material skip work the same way. An instance whose sphere lies wholly on the cut side draws nothing, and one that lies wholly on the kept side draws through the same program as a surface without planes, with nothing more to upload. Only an instance that a plane crosses draws through a program that tests every pixel against the planes and leaves the cut ones out. The GPUs of phones cannot tell the depth of such a surface before its program ran, so it loses the early test that skips hidden pixels, as every masked surface does. A large mesh that a plane always crosses, such as a building in one piece, therefore costs less when it is split into parts, since only the parts at the cut pay. A [cap](materials.md#caps) adds two or three draws for each plane that crosses the instance or its batch.

## What reaches the GPU

The renderer keeps the data of every instance of a world on the GPU: its world matrix, the matrix that turns its normals and its tint, in a block of a uniform buffer of the world. The first frame that draws a world sends every instance. Later frames send only the instances that the world lists as changed, so a frame where ten instances moved sends ten blocks, and a frame where nothing moved sends nothing. A world that grows past its buffer takes a buffer twice as large, and a world that no longer exists gives its buffer back.

Each draw binds the block of its instance, the block of the lights of its view, the buffers of its mesh and, when its material changes, the block of the material. The blocks of the view and the material go again after each change of pipeline. The lights of a view lie in a uniform buffer of the view, which takes them again only in a frame where the camera or a light changed, so a frame that moves a light sends one block of lights, as a frame that moves the camera does.

## Draw distances and levels of detail

An instance draws only between its `minDistance` and its `maxDistance`, measured from the camera to the center of its `bounds`, so grass and small props stop drawing far away and a world draws only what a person can see. The defaults, `0` and `math.huge`, draw it at every distance. The counter `distanceCulled3D` of the statistics counts the instances past their draw distances in the last frame.

A mesh with levels of detail, which `lods` of `graphics3d.newMesh` or `meshTools.generateLods` gives it, draws with a simpler level when it covers a small share of the narrower side of the view, the height of a wide view and the width of a tall one, so a phone held upright picks the same levels as one held sideways. The renderer measures that share for each instance in each view, multiplies it by the `lodBias` of the instance and picks the level whose `screenSize` holds it, so a bias above 1 keeps the finer levels longer for a hero object and a bias below 1 moves a crowd to the coarser levels sooner. A level changes only once the share passes its screen size by a margin of 10 percent, so an instance that stands at the edge of a level never flickers between two. The levels that a build [adds to the models of an app](models.md#levels-of-detail-that-a-build-adds) know their error, and they change by the pixels that the view renders instead. A level gives way to the next one when both of these hold:

- Its triangles cover fewer pixels each than `levels.trianglePixels` of the [quality](rendering.md#quality), 8 at the start. The renderer counts with a mesh that covers half of its bounding circle and shows half of its triangles. So a mesh of 8,000 triangles gives way at about 285 pixels across, and each level after it, with half the triangles, at 1.41 times less.
- The error of the next level is smaller than a pixel.

A view at half the resolution scale therefore changes to the coarser levels sooner, and a capture at a large size keeps the finer ones. A long thin model covers little of its circle, so its triangles are smaller than the renderer counts, and a `lodBias` below 1 moves it to its coarser levels sooner.

The property `lodLevel` reads the level that the instance drew with last, and the counter `lodDraws3D` counts the instances drawn at a coarser level. A shadow casts with the level that the views drew its instance with last, so the shadow matches the surface.

```lua
local tree = world:add({mesh = treeMesh, materials = {bark, leaves}, maxDistance = 120})
local statue = world:add({mesh = statueMesh, materials = {stone}, lodBias = 2})
print(statue.lodLevel) -- 0 while it is large on the screen
```

### How a level changes

A level never pops in. When an instance changes its level, the view draws both levels for a quarter of a second. The new level draws a growing share of its pixels, and the old level draws exactly the other pixels, so the surface stays whole and the change is hard to see. The `lodFadeDuration` of the camera sets the seconds, and `0` changes every level at once.

```lua
camera.lodFadeDuration = 0.4 -- A slow camera hides the change better with more time.
```

- Opaque, masked and hashed surfaces fade. Blended surfaces, contours and wireframes show the new level from the first step.
- A level changes at once in the first frame of a view, after `camera:cut()`, for an instance that comes into sight or teleports, and in captures.
- Shadows cast with the new level from the first step.
- The fade draws through the programs of the feature `alphaMask`. An app that lists its [features of 3D](rendering.md#features-of-3d) without `alphaMask` changes its levels at once, which hardly shows for the levels of a build, whose errors hide in a pixel, and so does a material whose own shader has no `mask` variants.
- The first change between two levels waits for its programs. The instance keeps its old level until they are ready, so no surface is ever missing. `graphics3d.prepareAsync` compiles these programs ahead with the others.

The two levels draw together during the change, so many instances that change at the same time cost more for that moment. A shorter duration lowers the cost.

### Groups of levels

A level of detail of a mesh saves triangles, but a far town of ten thousand small meshes still costs ten thousand instances. A group shows many instances up close and a few in their place from far away, such as every wall, door and tree of a block, and one joined mesh of the whole block. The app adds the group with `world:addLodGroup` and names it in the `lodGroup` of each member, with the level that the member shows at in `lodGroupLevel`. Level `0` is the closest one.

```lua
local graphics3d = require('haylen.graphics3d')

-- Joins the parts of a block into one mesh, which draws at once because every part takes slot 1, and shows it once the block covers less than 30 percent of the view.
local block = world:addLodGroup({screenSizes = {0.3}})
local joined = {}
for index, part in ipairs(parts) do
    joined[index] = {mesh = part, transform = places[index], slots = {1}}
    world:add({mesh = partMeshes[index], materials = {stone}, transform = places[index], lodGroup = block})
end

local light = graphics3d.meshTools.simplify(graphics3d.meshTools.merge(joined), {ratio = 0.1})
world:add({mesh = graphics3d.newMesh(light), materials = {stone}, lodGroup = block, lodGroupLevel = 1})
print(block.lodLevel) -- 0 while the block is large on the screen
```

- The list `screenSizes` holds the share of the view under which each level after the first shows, the largest first, as the levels of a mesh do. The `lodBias` of the group, the margin of 10 percent and the `lodFadeDuration` of the camera work as for an instance, and the whole group fades at once.
- The share comes from the sphere around the whole group, so every member changes together. The engine measures that sphere from the members of the first level that has any, and follows them as they move. The property `bounds` gives the group a sphere of its own.
- A group can be a member of another group, up to 8 of them one inside another. A house shows its rooms or its shell, a block shows its houses or one joined mesh, and a district shows its blocks or a single one. A group draws only while the group around it shows its level.
- A level without members draws nothing, so `screenSizes = {0.3, 0.02}` with members on levels `0` and `1` alone hides the block once it covers less than 2 percent of the view.
- Shadows cast with the members that the views drew last. Rays meet the members of the finest level that the group may show, so a click hits the same thing at any distance.
- A group without `screenSizes` has one level, so it puts all its members, such as the many meshes of a simple model, at one level of the group around it.
- An instance keeps its own levels of detail, its draw distances and its `visible` inside a group.

The members of the levels that do not show cost one test each in a view. They reach no list of draws and no pass, so a group saves the draws, the triangles and most of the time on the CPU.

On nodes, the `lodGroup3d` component makes a group of every mesh at its node and below it, and the `lodGroupLevel` of each `mesh3d` component names its level:

```lua
local block = tree:add({name = 'block'})
block:addComponent('lodGroup3d', {screenSizes = {0.3}})
local house = assets.load('models/house.glb'):instantiate(block)
local far = assets.load('models/house-far.glb'):instantiate(block)
far:addComponent('lodGroup3d', {lodGroupLevel = 1}) -- The whole model shows at level 1 of the block.
```

#### A place that loads while it shows

A world too large for the memory loads the parts of a place as the camera comes near. The joined mesh shows until every part is there. The `minLodLevel` of the group holds it at that level, and once the parts joined, `0` lets the group fade to them:

```lua
local block = world:addLodGroup({screenSizes = {0.3}, minLodLevel = 1})
world:add({mesh = blockMesh, materials = {stone}, lodGroup = block, lodGroupLevel = 1})

-- Later, once the meshes of the parts loaded.
for index, mesh in ipairs(partMeshes) do
    world:add({mesh = mesh, materials = {stone}, transform = places[index], lodGroup = block})
end
block.minLodLevel = 0
```

The fade starts once the programs of every part are ready, so no part is ever missing. Before the parts leave the memory, `block.minLodLevel = 1` brings the joined mesh back, and `block.lodLevel` reads `1` once it shows. The parts leave after `lodFadeDuration`, when the fade is over. While a group holds a level, rays meet the members of that level.

The [cells of a world](world-cells.md) do all of this for the nodes of a place: they load it around the viewers, hold its far view until it stands and let it go behind them.

### Levels of a batch

The copies of a [batch](surfaces.md#batches) each stand at a distance of their own, so a forest in one batch shows its near trees in full and its far trees in their simplest level. A mesh with `lods` is all it takes, with no work for each tree in Lua.

```lua
local forest = world:add({mesh = treeMesh, materials = {bark, leaves}})
world:setBatch(forest, trees)
camera.lodFadeDuration = 0.4
```

The renderer cuts the copies into blocks of 16 neighbors and picks a level for each block, so a batch of 16384 trees takes 1024 choices and not 16384. A larger batch takes larger blocks, of 32 copies up to 32768 and of 64 up to 65536, the most that a batch holds, so a batch never holds more than about 1024 blocks. A block takes its level from its largest copy and from the point where it comes closest to the camera, so no copy looks simpler than it would alone. Its level fades like that of an instance, and the blocks that fade share a few steps of the fade, so a camera that flies over the forest costs a few draws for each level and never one for each block. The shadows cast every block at the level that the views drew it at last, and both eyes of a headset show the same levels.

Some details follow from the blocks:

- The numbers of the copies stay those of the app. The tints, the custom data, the attributes, the answers of picks and rays and the motion of the last frame all follow the number that the app gave a copy.
- The property `lodLevel` of the instance reads the finest level among its blocks.
- Copies that move keep their blocks while those stay compact. Copies that scatter in every frame soon take new blocks only once in 64 frames, and until then their wider blocks show more detail than they need. A crowd that crosses the whole map suits instances or smaller batches.
- The copies of a blended surface, of a skinned or morphed mesh and of a batch that a compute program writes all draw at one level, since they have no blocks.

## Occluders

An occluder is a shape that hides what lies behind it, such as a wall, a floor between two stories, a house or a large rock, so a camera skips the instances it cannot see through it. The app adds it with `world:addOccluder`, as a rectangle or as a mesh, and draws the wall or the rock itself with instances of its own, so an occluder never reaches the GPU. A rectangle has a `size` in meters on the plane of `x` and `y` of its `transform` and hides from both of its sides. The option `layers` limits an occluder to the cameras whose layers share a bit with its own.

```lua
local m = require('haylen.math')

local wall = world:add({mesh = wallMesh, materials = {brick}, transform = m.compose({0, 2, -10})})
local hider = world:addOccluder({transform = m.compose({0, 2, -10}), size = m.vec2(20, 4)})
print(world.occluderCount) -- 1
```

The mesh of an occluder comes from the mesh that draws, through `graphics3d.newOccluderMesh`. It keeps only a few triangles of the shape and pulls the surface of a solid a little inward, so the occluder always lies inside what it stands for and never hides more than it. Many occluders share one mesh, such as the houses of one kind in a town.

```lua
local rock = graphics3d.primitives.icosphere({radius = 3, subdivisions = 4})
local rockMesh = graphics3d.newMesh(rock)
local rockShape = graphics3d.newOccluderMesh(rock, {triangles = 100})
for _, place in ipairs(places) do
    world:add({mesh = rockMesh, materials = {stone}, transform = place})
    world:addOccluder({mesh = rockShape, transform = place})
end
```

In every frame each camera draws the occluders that cover the most of its sight, at most 128 of them with 32,768 triangles, into a small image of depth on the CPU, spread over the worker threads. It then skips an instance only when the whole sphere around it lies behind that image. A cell of the image counts only where one occluder covers all of it, so nothing that shows past an edge or through a gap is ever lost, while an instance that shows less than a cell of the image, 1 part in 256 of the longer side of the view, may still draw. The image reads nothing from the GPU and nothing from the frame before, so it is right in the first frame, after the camera jumps and on every device. The counter `occlusionCulled3D` of the statistics counts the instances that occluders hid in the last frame.

These rules give the most out of occluders:

- A rectangle hides no more than it covers, so a wall with a door is two or three occluders around the door.
- Two occluders side by side leave a thin line open where they meet, so the parts of one long wall hide best as one rectangle or one mesh.
- A thin or holed shape, such as a fence or a tree, hides nothing and is no occluder.
- A solid hides only from outside, so a camera inside it sees everything. The mesh of a room whose sides face into it hides what lies outside of the room.
- An instance with an outline and the instances of a pass over every surface show through walls, so occluders never skip them.
- The views of a group camera and the two eyes of a stereo camera share their draws, so an instance leaves them only when it is hidden from every one of them.

A camera whose `occlusionCulling` is `false` asks no occluder, which saves the test in a view where little hides, such as a map seen from above.

## Culling on the GPU

The CPU tests a batch as one sphere, since going through a hundred thousand copies in every frame costs more than it saves. A device with compute programs and indirect draws tests the copies themselves: a draw of 512 copies or more hands its copies to a compute program, which keeps those that show and writes their count into an indirect draw. So the vertices of a meadow run only for the grass in front of the camera, with one draw call for the whole batch and no work of the CPU for a copy.

Each copy of a large batch goes through these tests:

1. The frustum of the camera, or of the group camera, by the sphere of the mesh around the copy.
2. The sides of each cascade of the sun, for the copies that cast shadows into it.
3. The occluders of the view, for opaque and masked surfaces with the default depth test. The view first draws the depth of its largest opaque surfaces, at most 64 of them, such as the walls and the ground, and builds a pyramid of the farthest depth of every part of the view, which tells in a few reads whether anything of a copy shows.

A run of many instances of one mesh and one material takes the third test too, while the CPU tests its frustum. The surfaces that hide copies need no setup, unlike the [occluders](#occluders) of the world, which work on every device and skip whole instances and whole batches before the GPU hears of them. The depth is that of the frame itself, never of the frame before, so a copy that shows is never lost, also in the first frame after the camera jumps.

```lua
local debug = require('haylen.debug')

world:setBatch(grass, copies)
print(debug.stats().rendering.testedCopies3D) -- The copies that the GPU tested in the last frame.

grass.culled = false -- Draws every copy, for a surface whose hook moves the vertices far away.
camera.occlusionCulling = false -- Keeps the tests of the frustum and leaves out those of occluders.
```

The sphere of a copy comes from the bounds of the mesh. A surface shader that moves the vertices out of them, such as grass that leans in a strong wind, takes a mesh whose [bounds](../lua-api/graphics3d.md#meshsetboundsbox) hold the whole motion, or a copy may leave at the edge of the view while a part of it still shows.

These draws keep every copy: skinned and morphed meshes, [shells](surfaces.md#shells), [contours](materials.md#contours), blended surfaces, whose copies draw in their order, the shadows of spot and point lights, and the two eyes that draw in one pass. A batch whose copies draw by their [blocks](#levels-of-a-batch) still leaves out the blocks that a view, a pair of eyes or a light does not reach. On the [portable tier](post-processing.md#tiers), such as WebGL2, a batch of 512 copies or more draws by its blocks too, also without levels of detail, with at most 16 draws for each level. Every other batch draws all its copies there, with the same image, as the [table of indirect draws](../graphics/rhi.md#indirect-draws) lists for each graphics API.

## Moving many instances

An app that moves many instances each frame, such as a crowd or a field of debris, keeps them in a list of `world:newInstanceList` and moves them in one call with `world:setTransforms`, which reads 16 floats for each instance from a `FloatBuffer`, its world matrix by columns. The engine reads the list in place, so one call crosses from Lua into the engine once and walks no Lua table, instead of once for each instance. Nothing moves when an instance or a matrix is refused, so a mistake never leaves half of a crowd moved.

```lua
local collections = require('haylen.collections')

local rocks = world:newInstanceList()
local buffer = collections.newFloatBuffer(16 * 64)
for index = 1, 64 do
    rocks:add(world:add({mesh = mesh, materials = {red}}))
    local base = (index - 1) * 16
    buffer[base + 1], buffer[base + 6], buffer[base + 11], buffer[base + 16] = 1, 1, 1, 1
    buffer[base + 13] = index
end
world:setTransforms(rocks, buffer)
```

Bodies of [3D physics](physics.md) and [3D nodes](nodes.md) hand over their transforms as 7 floats each, the position and the rotation, which `world:writeTransforms` reads as they are. Each instance keeps its scale, the one of the last matrix it took, so a crate mesh made at one size and scaled up stays scaled, and the option `scale` places the bodies of a world built at another scale than meters, moving and sizing every instance by the same factor. So one call reads every body into a buffer, one call places every instance from it, and no Lua runs for each body. The bodies at rest hold their transforms, so they cost the GPU nothing. A scene of nodes hands over nothing at all through the [mesh component](render-worlds.md#meshes-of-nodes), as the `STR-008` test of the test project shows with thousands of toys in a bin.

```lua
local collections = require('haylen.collections')
local nodes = require('haylen.nodes')
local physics3d = require('haylen.physics3d')

local nodesWorld = nodes.newWorld()
local physics = physics3d.world(nodesWorld, {interpolate = true})
local crates, meshes = physics:newBodyList(), world:newInstanceList()
for index = 1, 64 do
    crates:add(physics:addBody({shape = physics3d.newBox({1, 1, 1}), position = {index, 2, 0}}))
    meshes:add(world:add({mesh = mesh, materials = {red}}))
end
local places = collections.newFloatBuffer(7 * 64)

function Scene:update()
    physics:readTransforms(crates, places, 1, {interpolated = true})
    world:writeTransforms(meshes, places)
end
```

## What a world keeps

A world keeps its instances and its lights in contiguous arrays, one entry for each instance at the same place in every array, so the renderer walks them without chasing pointers. A removal moves the last instance or light into the place it leaves, so the arrays stay packed. Each instance also keeps the sphere around it in the world, which the renderer reads to skip what a camera cannot see.

The renderer keeps the data of every instance on the GPU between frames. A world lists the places whose transform or tint changed since the renderer last took them, each place once, so a frame where nothing moved sends nothing to the GPU, and a frame where ten instances moved sends ten. A transform or a tint that an instance already holds is no change, and so is a teleport to the place it holds, so an app that hands over every transform in every frame still sends only the instances that moved.

## Pipelines that compile in the background

A graphics API makes a pipeline for every combination of a surface shader, its variant and the state of its draw, such as the faces it draws, its blending and the samples of the view. The pipelines of the surfaces of the views, of their depth, of their shadows, of their outlines and of their transparency, and those of the passes that cover the screen, such as an effect, an antialiasing or a tone mapping, [compile in the background](../graphics/rhi.md#objects) on Metal, WebGPU, Vulkan, Direct3D 12 and the OpenGL drivers that can. So the first frame of a scene starts every pipeline that its views need at once, and no frame waits for a compiler. A draw whose pipeline still compiles is skipped, and a view that skipped one shows nothing on its destination, keeps no light, exposure or depth from that frame and starts the history of its effects and its antialiasing over, so no view shows a scene with a surface or an effect missing. The passes of a view that waits still start their pipelines, so all of them compile side by side. Each view waits for its own draws and for the shadows that it reads, so a view that opens, such as a small map, never blanks the views beside it. A tile of the shadows whose casters waited draws again in the next frame, and a capture draws its step again. The 3D plugin marks such a frame incomplete and asks for the next one, so the splash screen stays until every pipeline is ready, and `isCompilingPipelines` of `graphics3d::Renderer3D` tells whether the last frame waited, from its end until the next frame draws. The statistics count the skipped draws as `waitingDraws3D`. The programs that bake the light of a sky compile in the background too: a view whose sky changes goes on with the sky and the light that it had, and a view that has none yet waits as it does for its surfaces. The [compute programs](../graphics/shaders.md#compute-programs-that-compile-in-the-background) of a view compile in the background too. Until they are ready, the CPU lists the lights of the clusters and the view draws every copy of its batches instead of the visible ones, so the picture is the same. The bent instances that cast shadows and the clouds of splats have no such other way, so their draws wait and count as skipped. The device keeps the pipelines that it compiled [for the next start of the app](../graphics/rhi.md#pipelines-that-outlive-the-run), so on most devices only the first start waits for the compiler.

```cpp
// In the update of a scene, the views of the frame before still waited for their pipelines.
const graphics3d::Renderer3D& renderer = engine.getService<graphics3d::Renderer3D>();
if (renderer.isCompilingPipelines()) {
    core::Log::info("The 3D views wait for {} draws whose pipelines compile.", renderer.getStats().waitingDraws);
}
```

### What comes to a view on the screen

A view that shows a picture never goes blank for a pipeline. What comes to it waits, and the view goes on with what it had:

- An object that joins the world, or becomes visible, with a material whose programs nothing drew before stays out of every pass until they compiled, its shadow and its depth too. It then comes in whole. An object whose programs are known, such as an enemy with a copy of a material, shows in the same frame. So does an object that [`graphics3d.prepareAsync`](../lua-api/graphics3d.md#graphics3dprepareasyncworld-camera-options) prepared, as [the next section](#a-world-that-is-ready-before-it-shows) shows.
- An object that shows and takes a mesh or a material with other programs, such as a wall that gets a surface shader, or whose material changes into one, such as a character that turns blended to fade out, goes on with the mesh and the material that it had, in every pass and in its shadow, until the programs of the new ones compiled. It then changes in one frame. The mesh, the bounds and the rays that the app reads are those of the new mesh at once. A mesh or a material that needs no new program, such as another color or a mesh with the same attributes, changes in the same frame, and so does one that `prepareAsync` prepared. A mesh whose data the app updates after it took it from the object cannot go on, so that object changes at once.
- A camera that names another effect, antialiasing, upscaling, count of samples, format or tone mapping keeps those that the view shows, and takes all the new ones in one frame once their programs compiled. The rest of the camera, such as its place and its exposure, moves on at once. Programs that were ready once come back at once.
- The first shadows of a view change the programs of every surface, so the view draws without them until those programs compiled.
- The first fog, decal, probe, area light, cookie or light profile of a view needs [larger programs](rendering.md#two-programs-for-the-effects-of-the-world), so the view draws without those effects until the programs compiled, and then shows them all in one frame. A light that gets a cookie or a profile, or a sun whose clouds start to cast a shadow, shines on without it meanwhile, and only an area light waits. An object that such an effect reaches later goes on without it until its own program compiled.

The renderer compiles what comes in a small hidden view that draws one instance for each new program, so its cost follows the programs and never the count of the instances. The frames stay complete meanwhile, and an app that [redraws on change](../core/architecture.md#redraw-on-change) gets the frames that it needs until everything is in. The function `isAwaitingPipelines` of `graphics3d::RenderWorld3D` and the property `awaitingPipelines` of the instance in Lua tell whether an instance still waits, to come in or for its next mesh and material, while the visibility, the mesh and the materials of the instance keep the answers of the app. A capture of a world waits until nothing in it does, so it shows the new ones. A device that has each pipeline ready as it is made holds nothing back.

```cpp
// An enemy joins a level on the screen. The level draws on, and the enemy shows once its programs are ready.
const graphics3d::MeshInstance3D enemy = world->add({.mesh = body, .materials = {armor}, .transform = place});
if (world->isAwaitingPipelines(enemy)) {
    core::Log::info("The enemy waits for its pipelines.");
}
```

Three changes still compile inside the frame that shows them: a material of a [pass](rendering.md#passes) that changes into one with other programs, a material that closes the cuts of a [clip group](materials.md#cutting-surfaces-with-planes) and changes the same way, and an object that turns from a mesh into a cloud of splats or back. Prepare them ahead with [`graphics3d.prepareAsync`](../lua-api/graphics3d.md#graphics3dprepareasyncworld-camera-options).

A material that has to change at a certain moment, such as the first frame of a fade, needs its programs before that moment. Prepare a hidden object that wears it ahead with [`graphics3d.prepareAsync`](../lua-api/graphics3d.md#graphics3dprepareasyncworld-camera-options).

## A world that is ready before it shows

A loading screen hides the time that a level takes to load, yet the pipelines of its surfaces compile only once a view draws them, so the first view of the level waits after the loading screen left. An enemy that joins the level later with a material that nothing drew before shows some frames late for the same reason. The function [`graphics3d.prepareAsync`](../lua-api/graphics3d.md#graphics3dprepareasyncworld-camera-options) compiles those pipelines ahead, behind the loading screen, and resolves once they are ready.

```lua
local graphics3d = require('haylen.graphics3d')
local scene = require('haylen.scene')

-- The load hook of a scene may wait, while the loading view of the scene shows.
function Level:load()
    self:buildLevel()
    graphics3d.prepareAsync(graphics3d.renderWorld(scene.world(self)), self.camera, {owner = self}):await()
end
```

The renderer draws the world for a few frames into a small image that nobody sees, through a camera with the settings of yours. It draws one instance for each mix of a mesh, its materials, its layers, its shadows, its stencil and what cuts it, at every level of detail, so the work follows the assets of the level and never the count of its instances. Hidden instances and instances out of sight take part too, so add the enemies that come later to the world, hidden, before you call it. Each one then shows in the same frame in which you make it visible. An enemy can also prepare in a world of its own. It shows at once in the level when both worlds draw the same way, so give that world the lights of the level and prepare it with the camera of the level. An instance that shows none of its [copies](surfaces.md#batches) takes no part until it shows one.

Four things decide what compiles:

- The camera. Its samples, effects, antialiasing and tone mapping choose the programs, so prepare with the camera that the game draws with, and once for each camera with other settings.
- The lights. The casters compile for the kinds of shadow maps of the lights that the camera sees, so point the camera at a place that the lights of the level reach.
- The effects of the world. Its decals, probes and area lights and its lights with a cookie or a profile count wherever they stand, and the fog is the one that the camera sees, so add the effects that the level will show before you prepare it.
- The materials of the world as it is. A material of another kind that arrives later compiles once it draws.

The views of the app, such as the loading screen, draw on meanwhile. In C++, `Renderer3D::prepareWorld` does the same and calls a function once the world is ready.

```cpp
renderer.prepareWorld(world, camera, [](const core::Result<void>& prepared) {
    core::Log::info("{}", prepared.isOk() ? "The level is ready." : prepared.getFailure().message);
}, getLifetime());
```
