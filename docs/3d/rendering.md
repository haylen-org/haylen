# 🎬 3D rendering

This guide explains how the 3D renderer draws a [render world](render-worlds.md) through a [camera](cameras.md): views and their place among the canvases of 2D, the features that an app carries, the order of its draws, light and color, smooth edges and antialiasing, captures, gaussian splats, outlines, passes, debug drawings and depth. The [lighting guide](lighting.md) covers the lights that a view takes and the shadows it draws, the [materials guide](materials.md) how surfaces reflect light, the [post-processing guide](post-processing.md) what happens to the image after its surfaces, and the [performance guide](performance.md) what a frame costs. The [`haylen.graphics3d` reference](../lua-api/graphics3d.md#views) lists the function and its options.

## Views

A view is one camera looking at one world in one frame. The function `graphics3d.render(world, camera)` adds a view to the frame. Call it in the `render` hook of a scene, the same place where 2D canvases begin.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')
local scene = require('haylen.scene')

local world, mesh, camera

scene.push({
    enter = function(self)
        world = graphics3d.renderWorld(scene.world(self))
        mesh = graphics3d.newMesh({positions = {m.vec3(-1, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0)}})
        world:add({mesh = mesh, materials = {graphics3d.newMaterial()}})
        world:addLight({intensity = 3, direction = m.vec3(0, -1, -1)})
        camera = graphics3d.newCamera({position = m.vec3(0, 0.5, 3)})
    end,
    render = function()
        graphics3d.render(world, camera)
    end,
})
```

A view covers the `viewport` of its camera, a part of its destination from 0 to 1 on each axis, and draws nothing outside the `scissor` of the camera. Its destination is the visible area of the screen, or the render target of the capture that `graphics.beginCapture` opened, so a capture turns a view into a texture, such as the picture of a security camera or a portrait of a character.

The view draws the world as it is when the frame ends. A change to the world after `graphics3d.render` in the same frame therefore shows in that frame too.

## Features of 3D

The shaders of 3D compile into many variants, one for each mix of what a surface reads, such as its textures, its vertex colors, its mask, its shadows and the light of the screen. An app declares the features of 3D it draws with in `graphics3d.features` of `haylen.json`, and it carries only the variants that those features need. An app without the key carries every variant, and an empty list carries none, as an app does that simulates in 3D and draws in 2D. An app of 2D needs no key: it leaves the [plugins of 3D](../core/plugins.md#optional-built-in-plugins) out, and their shaders with them.

```json
{
    "graphics3d": {
        "features": ["shadows", "materialTextures", "alphaMask"]
    }
}
```

| Feature | What it keeps |
| --- | --- |
| `alphaMask` | Surfaces that draw only where their alpha reaches the cutoff, hashed alpha, the cut of [clip planes](materials.md#cutting-surfaces-with-planes), and the [fade between levels of detail](performance.md#how-a-level-changes). |
| `contours` | The [contours](materials.md#contours) of materials, with the normals that meshes and models with hard edges keep for them. |
| `displayModels` | The [models](materials.md#models-of-a-material) `matcap`, `normal`, `depth` and `distance` and the [environment mapping](materials.md#environment-mapping) of unlit surfaces, whose normal textures and maps need `materialTextures` and `materialExtensions` too. |
| `lampShadows` | The [shadow maps](lighting.md#how-a-view-draws-shadows) of point and spot lights, with the `shadows` feature, which alone keeps those of the directional light. |
| `logarithmicDepth` | Cameras that spread their depth by the logarithm of the distance. |
| `materialDisplacement` | The [displacement maps](materials.md#relief-details-and-baked-light) of materials, which move the vertices of a surface in every pass, with `materialExtensions` and, for lit materials, `materialTextures`. |
| `materialExtensions` | The [models](materials.md#models-of-a-material) `toon`, `hair` and `shadowOnly` and the layers of lit materials, the specular layer, the clear coat, the sheen, the thin film, the anisotropy, the diffuse transmission, the scatter of the transmission and the flakes, with their map textures and the tangents and second texture coordinates of their meshes, and the projections and stochastic tiling of textures, on meshes with texture coordinates and without them. |
| `materialTextures` | The metallic and roughness, normal, occlusion and emissive textures of lit materials, with the tangents of their meshes, and the [lines of the world](lines-and-points.md), which also need `vertexColors`. A [material graph](material-graphs.md) with a normal map needs it on a mesh with tangents. |
| `morphTargets` | Meshes whose morph targets move their vertices on the GPU by the weights of their instances, and the [motion of the vertices](meshes.md#motion-of-the-vertices) of dynamic meshes and of [cloths](particles.md#cloth). |
| `outlines` | The [outlines](#outlines) of mesh instances and the [masks of effects](post-processing.md#masks-of-effects), which read the thin G-buffer, so an app that draws them declares `screenEffects` too, and the [picks through the GPU](render-worlds.md#picking-through-the-gpu), which do not. |
| `pathTracing` | The [path tracing](path-tracing.md) of cameras and the [lightmaps](lightmaps.md#baking-while-the-app-runs) that an app bakes while it runs. |
| `readyMaterials` | The surfaces `effects`, `energy` and `retro` of the engine, which most of the [ready materials](materials.md#ready-materials) and the [look of an old console](surfaces.md#the-surfaces-of-an-old-console) draw with. The presets of the standard surface, the foliage and the water work without it. |
| `screenEffects` | The thin G-buffer, the motion of each pixel and what reads them: ambient occlusion, contact shadows, reflections and global illumination of the screen, the [global illumination of the voxels](post-processing.md#global-illumination-of-the-voxels), the [antialiasing](#antialiasing) `'temporal'`, which the preset `high` picks, the depth of field, the motion blur, the lens flares, the light shafts, the edge lines and the pixelation of the [post chain](post-processing.md), the [shading rates](#variable-rate-shading), [volumes](volumes.md), surfaces with a `softDistance`, the occlusion of [anchors](anchors.md), the [depth of the view](particles.md#the-depth-of-the-view) that particles collide with, the [clouds with a body](environment.md#clouds-with-a-body), and the [impostors baked while the app runs](surfaces.md#impostors-baked-while-the-app-runs). |
| `shadows` | The shadows of lights, with the [shadows of transparent surfaces](lighting.md#shadows-of-transparent-surfaces), and with `screenEffects` the [stencil volumes](lighting.md#shadow-volumes) and [planar shadows](lighting.md#planar-shadows). |
| `simpleModels` | The cheap [models](materials.md#models-of-a-material) `lambert` and `blinnPhong`, whose textures and maps need `materialTextures` and `materialExtensions` too. |
| `skinning` | Meshes whose joints bend their vertices on the GPU by the palettes of their instances. |
| `softShadows` | The `pcss`, `vsm` and `evsm` shadow filters of lights, with the `shadows` feature. |
| `stereoViews` | The views of the two eyes of an [XR session](../xr/rendering.md) drawn in passes of two views, on a device that draws several views at once: the world, the background of each eye with its depth, the logarithmic depth, the G-buffer that the effects of the screen, the soft surfaces, the outlines, the masks of the effects, the antialiasing and the effects of the lens read, the effects of the screen, the volumes and planar shadows of the lights, the soft surfaces, the weighted transparency, the transmissive surfaces with the copy of the light behind them, the light that blended surfaces add, the outlines, the masks of the effects, the depth test of debug drawings, the antialiasing, the effects of the lens, the display and the output, the automatic exposure, which both eyes share, and the resolution scale. Without it each eye draws in passes of its own. |
| `transmission` | Surfaces that let the light behind them through, with the depth of the thin G-buffer that they read, and the [caustics](lighting.md#caustics) of their shadows. |
| `transparentViews` | The light that the blended surfaces of a view whose camera clears only its depth add to what lies behind the view, as [views over 2D](#views-and-2d-canvases) describe. |
| `vertexColors` | The colors of the vertices of meshes, and the [text of the world](billboards.md#text-in-the-world), whose letters carry their colors in their vertices, and the [lines and points of the world](lines-and-points.md) and [large point clouds](point-clouds.md), which do too. |
| `weightedTransparency` | Weighted blended transparency. |
| `wireframes` | The [wireframes](materials.md#wireframes) of materials, and the barycentric coordinates of meshes that they and the [shaders of apps](surfaces.md#edges-of-the-triangles) read. |
| `worldEffects` | The effects of the world that reach a surface: the [fog](fog.md) of a view with its volumes and the [air over far surfaces](environment.md#the-air-over-far-surfaces), the [decals](decals.md), the [reflection probes](reflection-probes.md), the [light probes](light-probes.md), rectangle and disk lights, the [profiles](lighting.md#light-profiles) and the [cookies](lighting.md#light-cookies) of lights, and the shadows of clouds and the caustics of water that the sun casts. |

Unlit and lit surfaces with their base color texture and their normals belong to every app that draws in 3D. The trail surface of [`haylen.particles3d`](../lua-api/particles3d.md) reads the tangents and the colors of its strip in every variant, so an app that draws trails declares `materialTextures` and `vertexColors`. A draw that needs a feature the list leaves out fails at its first draw with the sentence that names the feature to add, in Debug and Release alike, and never draws another variant. The function [`graphics3d.features`](../lua-api/graphics3d.md#graphics3dfeatures) returns the list. The command `haylen project inspect` shows the variants that an app keeps and their bytes, and `haylen app build` says once how many bytes an app that declares nothing would save. An app without shaders of its own that another app launches or embeds draws with the features that [both apps keep](../platform/embedded-apps.md#the-shaders-of-3d).

### Two programs for the effects of the world

Most surfaces show no fog, no decal and no probe, and the code of these effects is more than half of the program of a lit surface, which a modest phone pays for in every pixel. So most surfaces have two programs, and the renderer picks one for each draw:

- The smaller program draws a surface that none of the effects of `worldEffects` reaches. It reads the lights, the shadows, the sky and the light of the screen, and holds nothing of those effects. Only a view where a point or spot light casts a shadow, whose app keeps the feature `lampShadows`, draws through one that reads the shadows of those lights too.
- The larger program, the variant of `worldeffects`, draws a surface in a view with fog, with a volume of fog or with air, and a lit surface whose bounds a decal, a probe, a rectangle or disk light, or a light with a profile or a cookie reaches.

The instances that an effect reaches draw apart from those that it does not, so a decal on one wall leaves the rest of the level on the smaller program. The effects without a place, such as the fog and the cookie of a directional light, take every surface that they color to the larger one, and so do more than 32 decals, probes and such lights in one view, since testing every instance against them would cost more than it saves. Both programs give the same image where no effect reaches a surface.

A game that runs never waits for the larger program. The first effect of a view shows once its programs compiled, and the view goes on without it until then, with every other light still shining, as [what comes to a view on the screen](performance.md#what-comes-to-a-view-on-the-screen) describes. Preparing a world that holds the effects with [`graphics3d.prepareAsync`](../lua-api/graphics3d.md#graphics3dprepareasyncworld-camera-options) compiles them ahead.

Two kinds of surfaces keep one program, which always holds the effects. The [transmissive surfaces](materials.md#transmission-and-refraction) pay most of their cost for the light behind them, so a smaller program would save them little, and the light that a surface [adds over 2D](#views-and-2d-canvases) draws in few views.

The second program adds variants to the passes that draw color, and none to the G-buffer, the shadows, the outlines and the revealage. The shader of the standard materials holds 62404 variants with every feature, of which 17472 come with `worldEffects` and 13312 with `lampShadows`, and an app that lists `shadows` and `materialTextures` carries 17 of them, or 31 with `worldEffects`. An app that shows none of these effects leaves the feature out of its list.

### The shaders of an app

The [surface shaders](surfaces.md) and [raw shaders](raw-shaders.md) of an app follow the same list: the tooling [compiles them](../graphics/shaders.md#compiling) without the variants of the features that the list leaves out, so a source that declares every variant of its library compiles only what the app draws with. A [material graph](material-graphs.md#the-features-of-a-graph) follows it too and may keep fewer features with a list of its own. An app with an empty list draws nothing in 3D, so the tooling compiles none of its surface and raw shaders, removes their packages from the import cache of the app and says so in a note, and the app carries none of them.

The shader packages of 3D are files of the package of the app, in the folder `haylen-shaders`, which the content tool writes from the full packages of the SDK for every build. The engine reads the header and the index of each package by range on the I/O pool once the app uses 3D, and never the whole file: when a script first requires `haylen.graphics3d`, or at the first view, group, capture or anchor of the renderer, so an app that never draws 3D reads none. Until the packages are read, views and captures draw nothing and the frame is incomplete, so the splash screen stays. The code of a program is read by range and decodes on the queue of preparations the first time a view draws with it, so no frame reads or decodes a package. A folder or a zip file that the desktop player, the headless player or the engine tests run from a path, and that holds no `haylen-shaders` of its own, plays with the full packages that the SDK keeps next to the players, while a built app always carries its own folder. A page that plays such a package, such as a web editor, downloads them from next to the runtime script, and the views of 3D draw nothing until they arrived, as [the shaders of 3D of a page](../tools/build.md#the-shaders-of-3d-of-a-page) describes.

## The camera of the app

Every camera that [`graphics3d.newCamera`](../lua-api/graphics3d.md#graphics3dnewcameraoptions) makes starts from the camera of the `graphics3d` section of `haylen.json`, and its options then change it. The key `quality` picks a start for the whole app, as [Quality](#quality) explains. The keys `antialiasing`, `samples`, `toneMapping`, `resolutionScale`, `upscaling` and `sharpness` then set one setting each, where `antialiasing` takes `null` for none. The 3D graphics plugin reads the section before any Lua runs and refuses an unknown key or a wrong value with a sentence that names the key.

```json
{
    "graphics3d": {
        "features": ["shadows", "materialTextures"],
        "quality": "medium",
        "toneMapping": "aces"
    }
}
```

```lua
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({fieldOfView = 1})
print(camera.antialiasing, camera.post.toneMapping)
```

A C++ app takes the same camera from `Graphics3DPlugin::makeCamera`.

## Quality

The quality says how much the renderer spends on light and shadow, and what new cameras start from. An app takes a preset, sets the values one by one, or starts from a preset and changes some of its values.

| Value | `low` | `medium` | `high` | What it does |
| --- | --- | --- | --- | --- |
| `shadows.mapSize` | `512` | `1024` | `1024` | The texels on a side of a [shadow map](lighting.md#how-a-view-draws-shadows), 256, 512, 1024 or 2048: each cascade of a directional light, and the most that a spot light takes. A face of a point light takes at most half of them. |
| `shadows.cascades` | `2` | `3` | `4` | The cascades of the shadows of a directional light, from 1 to 4. |
| `shadows.distance` | `50` | `50` | `50` | The distance from the camera in meters where the shadows of a directional light end. |
| `shadows.filter` | `'pcf'` | `'pcf'` | `'pcf'` | The [filter](lighting.md#shadow-filters) of the edges of the shadows, `'pcf'`, `'pcss'`, `'vsm'` or `'evsm'`. |
| `lights` | the light budget | the light budget | the light budget | The most [lights that one view takes](lighting.md#the-lights-that-a-view-takes), those without a position first and then those that shine strongest at the camera, from 1 to the key `lights` of the section, which makes room for them once and never grows while the app runs. |
| `reflectionProbes.facesPerFrame` | `1` | `1` | `1` | The faces of the capture of a [reflection probe](reflection-probes.md) that one frame draws, from 1 to 6. |
| `lightProbes.raysPerFrame` | `8192` | `16384` | `32768` | The rays that all the [grids of light probes that follow their world](light-probes.md#grids-that-follow-their-world) trace together in a frame, from 1024 to 1048576. |
| `voxels.resolution` | `64` | `64` | `96` | The voxels along the width of each level of the [volume of voxels](post-processing.md#global-illumination-of-the-voxels) around a camera, a multiple of 16 from 32 to 128. |
| `voxels.blocksPerFrame` | `8` | `16` | `32` | The most blocks of that volume whose surfaces change in a frame, from 1 to 64. |
| `fog.resolution` | `1/32` | `1/24` | `1/16` | The cells in each pixel of the area of a view along both of its sides in the grid of the [volumetric fog](fog.md#shafts-shadows-and-lamps-in-the-fog), from 1/32 to 1/8, whatever the resolution scale. The value `1/16` gives each cell 16 by 16 pixels. `haylen.json` takes the decimal number, such as `0.0625`. |
| `fog.slices` | `32` | `48` | `64` | The slices of the distance that the volumetric fog reaches, from 32 to 128. |
| `clouds.volumes` | `false` | `true` | `true` | Whether the [clouds with a body](environment.md#clouds-with-a-body) stand in the world, or show the flat form of their layer. |
| `clouds.resolution` | `0.5` | `0.25` | `0.5` | The size of the image of those clouds against the view on each side, 1, 0.5 or 0.25. |
| `clouds.steps` | `64` | `32` | `64` | The most steps along the ray of a pixel of that image, from 8 to 256. |
| `clouds.lightSteps` | `6` | `3` | `6` | The steps from each of them toward the sun and the moon, from 1 to 16. |
| `levels.trianglePixels` | `8` | `8` | `8` | The pixels that a triangle of a model covers on average before the model gives way to its next [level of detail](performance.md#draw-distances-and-levels-of-detail), from 1 to 256. A higher value draws fewer triangles. |
| `antialiasing` | none | `'fxaa'` | `'temporal'` | The [antialiasing](#antialiasing) of a new camera, where an empty name, or `null` in `haylen.json`, means none. |
| `samples` | `1` | `1` | `null` | The samples of each pixel of every camera that names none, 1, 2, 4 or 8, or `null` for the count that suits the device. |
| `resolutionScale` | `0.75` | `1` | `1` | The [resolution scale](#resolution-scale) of a new camera. |
| `adaptive` | kept | kept | kept | Whether the renderer lowers the quality while the GPU is too slow for it, which is on from the start, as [Adaptive quality](#adaptive-quality) explains. A preset leaves it as it is. |

An app without the key `quality` starts with the values that suit its device:

| Device | Start |
| --- | --- |
| Phones, tablets, televisions and headsets of the [modern tier](post-processing.md#tiers), such as a page of WebGPU on a phone | `medium` |
| Phones, tablets and televisions of the portable tier, such as those of OpenGL ES 3.0 and a page of WebGL2 on a phone | `low` |
| Desktops, and pages on them | The values of `high` without its antialiasing |

The capability `mobileGpu` of [`graphics.capabilities()`](../lua-api/graphics.md#graphicscapabilities) tells the first two kinds apart from the third. An app on iOS, iPadOS, tvOS, visionOS or Android always counts as mobile, whatever its GPU and its graphics API, so an Apple Vision Pro, an Apple TV and an iPad with an M chip start at `medium` too, and an app that wants more there raises it. A browser does not tell what GPU it runs on, so a page counts as mobile when a finger is its main input, as on a phone or a tablet. That tells the kind of device and not how fast it is, so a fast phone starts there too. One line picks `high` on every device:

```json
{"graphics3d": {"quality": "high"}}
```

So a camera on a phone, a tablet or a television starts with one sample, and on the modern tier with `fxaa`, since the GPU of such a device can pay several times over for a surface that blends over 4 samples, as the [measurements on an Apple TV](../graphics/rhi.md#blended-draws-over-several-samples) show. A camera that sets its `samples` keeps them, and an app that wants 4 on such a device, such as for a picture that the person picks, names the number.

A mobile device whose GPU nothing measures, as the capability `gpuTiming` tells, starts its views smaller besides, such as WebGL2 on a phone. A dense screen has three pixels for each point on both sides, nine times the pixels of a plain one, and a slow GPU would choke on them in the first seconds. So such a device starts at 1.5 pixels for each point, half the size on each side of a screen of three, and grows its views step by step while the frames come in time, as [the adaptive quality](#adaptive-quality) describes. A fast phone reaches the whole size within about 15 seconds. Only the size grows back, while the shadows and the other values of `low` stay until the app picks others. An app that names a preset or a `resolutionScale` starts with that size on every device, and one that turns `adaptive` off draws the whole size from the first frame.

An object without a `preset` starts from the values of the device and changes the ones that it names. A light or a reflection probe that sets a value itself, such as `shadowMapSize`, `shadowCascades`, `shadowDistance` or `shadowFilter` of a [light](lighting.md#lights-that-cast-shadows) or `facesPerFrame` of a probe, always keeps it, so the quality decides only what the scene leaves open.

The key `quality` of the `graphics3d` section of `haylen.json` gives the quality that the app starts with. A text names a preset, and an object names the `preset` that it starts from and the values that it changes:

```json
{
    "graphics3d": {
        "quality": {"preset": "medium", "shadows": {"distance": 35}, "lights": 128}
    }
}
```

The function [`graphics3d.setQualityAsync`](../lua-api/graphics3d.md#graphics3dsetqualityasyncquality-options) changes the quality while the app runs, such as from a menu of settings. It takes the same text or table, where a table without a `preset` changes the quality of the moment. Its promise resolves once the views draw with the new quality:

```lua
local graphics3d = require('haylen.graphics3d')

function Settings:pickQuality(name)
    graphics3d.setQualityAsync(name, {owner = self}):await()
    self.label.text = string.format('Shadows of %d cascades', graphics3d.quality().shadows.cascades)
end
```

- A change takes effect in the next frame. A change of `shadows.filter` needs other programs, so the views draw on with the old quality while they compile in the background, and no surface leaves the screen.
- A change of `shadows.mapSize` makes another shadow atlas, and the frame that takes it draws every shadow map again, so no shadow is missing in between. That one frame holds the memory of both atlases and takes longer than the others, so change the size from a menu or between levels rather than in the middle of the action.
- A call before the last one took effect takes its place, and the promise of the last one rejects with the code `cancelled`. The end of the owner of a change that waits leaves the quality as it is.
- The antialiasing and the resolution scale reach only the cameras that the app makes later. A camera that exists keeps its values, which the app sets on the camera itself.
- The `samples` reach every camera that names none, also one that exists. Its view draws on with the old count until the programs of the new one compiled.
- A filter that needs the feature `softShadows` fails with the feature to add when `graphics3d.features` leaves it out, at the start for `haylen.json` and at the call for `graphics3d.setQualityAsync`.

In C++, `Renderer3D::setQuality` takes a `Quality3D`, a callback that hears whether the change took effect and the `core::Lifetime` of its owner:

```cpp
haylen::graphics3d::Quality3D quality = haylen::graphics3d::Quality3D::getPreset(haylen::graphics3d::Quality3D::Preset::Medium);
quality.shadows.distance = 35.0F;
renderer.setQuality(quality, [](bool applied) { haylen::core::Log::info("{}", applied ? "The quality changed." : "Another change took its place."); }, lifetimes.getLifetime());
```

## Views and 2D canvases

Views and 2D canvases share the screen. The engine orders the views of the 3D renderer and the canvases of the 2D renderer together, by their `order`, lowest first, and those with the same order in the order they began. A HUD over a 3D scene is a screen canvas with a higher order, and a 2D background is a canvas with a lower order under a view that clears only its depth.

```lua
local m = require('haylen.math')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local scene = require('haylen.scene')

local world, mesh, camera

scene.push({
    enter = function(self)
        world = graphics3d.renderWorld(scene.world(self))
        mesh = graphics3d.newMesh({positions = {m.vec3(-1, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 1, 0)}})
        world:add({mesh = mesh, materials = {graphics3d.newMaterial()}})
        world:addLight({intensity = 3, direction = m.vec3(0, -1, -1)})
        camera = graphics3d.newCamera({position = m.vec3(0, 0.5, 3), clear = 'depth'})
    end,
    render = function()
        graphics2d.beginScreen({order = -1})
        graphics2d.drawRect({x = 0, y = 0, width = 4000, height = 4000}, {r = 0.3, g = 0.5, b = 0.8, a = 1})
        graphics3d.render(world, camera)
        graphics2d.beginScreen({order = 1})
        graphics2d.drawText(nil, 'Lap 2 of 3', 16, 16)
    end,
})
```

The `clear` of the camera says how a view meets what lies under it. A view that clears to its `clearColor` covers its area, a view that clears only its depth draws its surfaces over what lies under it, and a view that clears nothing starts from what the view in the same place drew in the frame before.

A view that clears only its depth lays its light over the 2D under it as two parts. Its surfaces cover the share of each pixel that their alpha gives, so an opaque surface hides the 2D and a pane of glass at half alpha shows it through. Light that adds to what lies behind, such as an additive particle, a glowing trail, or the glow of bloom, lens flares and light shafts around a bright surface, adds to the 2D where the surfaces leave it uncovered, so a spark over a background canvas brightens it instead of vanishing. The output takes both parts through the exposure, the grading and the tone mapping of the camera. To do this, such a view keeps the light that adds in a second image. Its blended surfaces draw it in a pass of their own after the opaque and masked ones, and its effects that add light add the same light to it. A view that clears its color, or that clears only its depth and has neither blended surfaces nor such an effect, draws without that image or pass. The blended surfaces of these views draw with variants of their shaders that write the second image, which the feature `transparentViews` keeps, so an app that draws them declares it in `graphics3d.features`.

## Views into render targets

A view into a render target draws while a capture of [`graphics.beginCapture`](../lua-api/graphics.md#graphicsbegincapturetarget-options) is open, and the target takes every attachment that the [render target guide](../graphics/rendering.md#render-targets) describes:

- Colors. The view covers its viewport of the first color of the target, which a material of 3D or a sprite of 2D then shows through `target.texture`, such as a screen in a room, a mirror or a portrait.
- Depth. A target with a `depthFormat` that is not memoryless keeps the depth of the views that draw into it: each view writes the depth of its opaque and masked surfaces there after its light, through the projection of its camera, the first view of the frame into the target clears it, and the nearest surface of the views that cover a pixel keeps its depth. A surface whose shader declares no variant with the feature [`caster`](surfaces.md#variants), such as a sky, leaves no depth there. With `depthTexture`, a material reads it as `target.depthTexture` through a texture of the sample type `depth`, such as fog that thickens with the distance or a soft edge where water meets the shore.
- Samples. A target of several samples draws the image of each view into its samples, which resolve into its texture, so the edges of what the target shows stay smooth when a sprite scales it, and a depth that the target keeps resolves by its `depthResolve`.
- High dynamic range. A view whose camera writes `linear` colors with the tone mapping `'none'` keeps its light above 1 in a target of floats, such as `rgba16Float`, so a material that reads the target takes the light as it is, such as the bright sky that a reflection shows on wet ground.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')

local portrait = graphics.newRenderTarget(256, 256, {
    colorFormats = {'rgba16Float'},
    filter = 'linear',
    depthFormat = 'depth32Float',
    depthTexture = true,
    sampleCount = 4,
})
local studio = graphics3d.newCamera({outputColorSpace = 'linear', post = {toneMapping = 'none'}})
local frame = graphics3d.newMaterial({model = 'unlit', baseColorTexture = portrait.texture})

function Scene:render()
    graphics.beginCapture(portrait)
    graphics3d.render(world, studio)
    graphics.endCapture()
    graphics3d.render(world, camera)
    graphics2d.beginScreen({order = 1})
    graphics2d.draw(portrait.texture, 16, 16, {pivotX = 0, pivotY = 0, scaleX = 0.5, scaleY = 0.5})
end
```

A view draws into an image of its own, and the capture takes it into the target once every view of the target drew, so a material that reads the target of its own view, such as a mirror that sees itself, shows what the target held in the frame before, and no pass samples the image it draws into. A material takes only the colors of a target, so a depth texture as the texture of a material raises `The base color texture of a material must hold colors, not the depth of a render target.`, and so does every other texture with its own name.

## A scene of 3D from its load to its end

A [scene](../lua-api/scene.md) of the app owns a world, `scene.world(self)`, from the start of its load until it unloads. That world holds the 3D nodes of the scene, their physics and the render world that its views draw. So a scene of 3D builds everything in its `load` hook and lets go only of the models that it preloaded:

- The function `context:preloadAsync` reads the models and textures of a group in the background, and their progress reaches the loading view.
- The method `world:instantiateAsync` places the nodes of the level over frames, so the loading view never stutters.
- While another scene covers it, the world pauses and draws nothing, and it goes on once the scene is on top again.
- When the scene unloads, or when its load is given up halfway, its nodes, its bodies, its lights and its render world end with it. A preload group keeps its models in memory until `assets.unloadGroup`, so the `unload` hook, which also runs after a load that is given up, calls it for the models that the next scene does not need.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local scene = require('haylen.scene')

assets.defineGroup('village', {'levels/village.prefab', 'models/windmill.glb', 'models/house.glb'})

local loading = {
    render = function(self, progress)
        graphics2d.beginScreen()
        graphics2d.drawRect({560, 700, 800 * progress.value, 24}, '#FFF2C14E')
        graphics2d.drawText(nil, progress.message, 560, 740, {size = 28})
    end,
}

local village = {
    load = function(self, context)
        context:progress(0, 'Reading the models')
        context:preloadAsync('village'):await()

        context:progress(0.5, 'Placing the houses')
        local world = scene.world(self)
        self.view = graphics3d.renderWorld(world)
        self.view:addLight({type = 'directional', direction = m.vec3(-1, -2, -1), castsShadows = true})
        self.camera = graphics3d.newCamera({position = m.vec3(0, 3, 12)})
        self.root = world:instantiateAsync(assets.load('levels/village.prefab'), {owner = self}):await()
    end,
    render = function(self)
        graphics3d.render(self.view, self.camera)
    end,
    unload = function()
        assets.unloadGroup('village')
    end,
}

scene.push(village, {effect = 'crossFade', duration = 0.6, loading = loading, loadingDelay = 0.2})
```

The test `SCN-008` of the test project shows a village that loads this way, stops under a scene that covers it and ends with its scene.

## Scene transitions of 3D

The 3D graphics plugin offers the scene manager three transitions that read the depth of the scenes: `depthBlend`, `depthWipe` and `depthDissolve`, which the [reference of `haylen.scene`](../lua-api/scene.md#effects-of-3d) lists. A change through one of them makes its outgoing and incoming images with a depth texture in the format of 3D views, so every 3D view that draws a scene into an image writes the depth of its opaque and masked surfaces there, as a view into any render target with depth does. The renderer keeps, for each image, the projection of the last view of the frame that drew into it and the nearest and the farthest distances of the bounds of the surfaces that its views drew. The transition turns the depth of each pixel into its distance along the camera through that projection and places it between those two distances, so the share runs from 0 at the nearest surface to 1 at the farthest one in every scene, whatever its size. A pixel where no surface drew, such as the sky, and an image that no 3D view filled, such as a scene of 2D, lie at 1 and come in last.

```lua
local scene = require('haylen.scene')

scene.replace(nextLevel, {effect = 'depthBlend', duration = 1.5, ease = 'cubicInOut'})
```

In C++, `graphics3d::SceneTransition3D` is the effect, which `core::TransitionEffect::getDepthFormat` lets ask the scene manager for images with depth, and `Renderer3D::drawTransition` draws a frame of it over the destination that is open, so a plugin that keeps its own images draws the same transitions between them.

## The order of the draws

A view draws each submesh of each instance with the material of its slot, in five queues:

| Queue | What draws | Order |
| --- | --- | --- |
| Opaque | `alphaMode = 'opaque'` | By pipeline, material and mesh, then from front to back. |
| Masked | `alphaMode = 'mask'` or `'hashed'` | The same as the opaque queue. |
| Sky | The background image of a camera that clears to `'image'`, or the background of the environment of one that clears to `'environment'`, and then the [fog](fog.md) of the view in front of it | One draw at the farthest depth for each. |
| Blended | `alphaMode = 'blend'` | From back to front, by instance. |
| Overlay | `overlay = true`, whatever the alpha mode | From back to front, over everything. |

A surface of the opaque queue that a [clip plane](materials.md#cutting-surfaces-with-planes) crosses draws in the masked queue, since it hides nothing behind the part that the plane cuts.

Opaque and masked surfaces sort by their pipeline first, so a view changes its pipeline as seldom as it can, and then near surfaces draw first, so the depth test skips the work of what they hide. The sky queue draws only where no surface lies, since it tests the farthest depth, so a background costs only the pixels it shows. Blended surfaces draw next, from the farthest to the nearest, since each one mixes with what lies behind it. They sort by the distance of their instance alone, from the center of its bounds or from the `sortPoint` that the instance names, so every submesh of an instance draws together in the order of its submeshes, and instances at the same distance draw in the order they joined the world, whatever other instances come and go, so overlapping glass never flickers from one frame to the next. Two instances that belong together, such as a glass and the liquid in it, keep that order from every side once their `sortPoint` lies at one place of the world. A blended surface writes no depth by default, so it never hides a blended surface behind it, as the section on [transparency](materials.md#transparency) explains. Under clouds [with a body](environment.md#clouds-with-a-body) the blended instances behind the clouds draw first, then the clouds, and then the ones before them.

Opaque and masked instances that share a submesh, a mesh and a material draw together in one instanced draw, with no change to the app. The sort leaves them next to each other, and the view gathers their records into a stream of its own in the order of the sort, so the draw keeps their order from front to back. A meadow of twenty thousand toys of three meshes and three materials therefore costs a few draws instead of one for each toy, and the shadows gather their casters the same way. The view sends its stream to the GPU again only in a frame whose draws or instances changed. On the [modern tier](post-processing.md#tiers) the records of the instances, 144 bytes each, lie in a storage buffer of the world that takes only the records that changed, and the stream of a view holds only the index of each record, 4 bytes, so a frame whose draws change sends 4 bytes for each instance of a run instead of its record, as the row of the 4000 moving toys of the [render benchmark](../tools/benchmarks.md) measures. On the portable tier the stream holds the records themselves, which the vertex stage reads as attributes that step once for each instance. Blended instances keep one draw each, since each one mixes with what lies behind it in the order of their distance, and the instance of a [batch](surfaces.md#batches) keeps the one draw of its copies. The [statistics](../tools/developer-tools.md#statistics) count the draw calls of each frame as `drawCalls`.

A material with `overlay` draws in the overlay queue, after every other surface, over whatever lies in front of it, such as the handles of an editor, a marker over a target behind a wall or the outline of a selection. It still draws as its alpha mode says, writes no depth, casts no shadow and stays out of the G-buffer of the effects of the screen. Overlays sort from back to front among themselves, so the nearest one shows.

```lua
local marker = graphics3d.newMaterial({model = 'unlit', baseColor = {r = 1, g = 0.8, b = 0.1, a = 1}, overlay = true})
```

### Depth prepass

A camera with `depthPrepass` draws the depth of its opaque surfaces before it lights them, and then lights each pixel only for the surface in front, which draws without writing depth again. This pays on a GPU that lights every surface it draws, as desktop GPUs do, in a scene where many lit surfaces cover each other, such as a dense city or a forest of trunks. It costs a second draw of every opaque surface, and the GPUs of phones and of Apple already skip the hidden surfaces by themselves, so it stays off by default. Masked surfaces stay out of the prepass, since their cut edges come from their alpha.

```lua
camera.depthPrepass = true
```

A device whose driver loses the depth that a draw without color writes from its fragment stage, which the capability `colorlessFragmentDepth` of the [render hardware interface](../graphics/rhi.md#capabilities) tells, draws the views with logarithmic depth without their prepass, with the same image, and the log says so once. A device whose draws break their comparisons when they also sample a depth image through a sampler that does not compare, which the capability `depthReadsBesideComparisons` tells, draws the views without shadows, as a device that samples no depth image does, and the log says so once.

The pipeline of a submesh follows its mesh and its material: whether the view draws shadows, whether the mesh has normals, tangents, texture coordinates and colors of its vertices, how its vertices lie in its buffers, the size of its indices, and whether the material is lit and has a base color texture, other textures, a mask and two sides. A lit material with any texture past its base color draws with a program that reads all four of them, and takes a white texture, which changes nothing, for each one it lacks, so a set of models with different textures still shares one pipeline. The textures of a material reach a mesh without texture coordinates only along its [projection](materials.md#textures-along-the-world), and a material that reads them along the texture coordinates draws such a mesh with its colors and values alone. A material with `doubleSided` draws the back faces too, and every other surface draws only the faces whose corners run counter-clockwise as the camera sees them.

### Render state

A material sets how its surfaces meet the image and the depth of a view, as a shader of a material would in a pipeline of its own. Its `blend` lays a blended surface over what lies behind it in one of the common ways, or by a `blendEquation` of its own, its `depthTest` picks which depth lets a point draw, its `depthBias` and `depthBiasSlope` move it toward the camera so it wins over the surface it lies on, its `colorWrite` picks the channels it writes, its `stencil` marks pixels and tests their marks, as [the stencil](#stencil) explains, and its `renderOrder` draws it before or after the other surfaces of its queue. A surface that draws with a render state of its own takes pipelines of its own, which compile in the background as every other pipeline does, and a blended surface whose render state is not the default draws sorted from back to front, never through weighted transparency. The test and the bias of the depth also hold in the depth prepass and the G-buffer, so the depth they write is the depth that the color pass tests, while the shadows keep their own biases.

```lua
local graphics3d = require('haylen.graphics3d')

local glow = graphics3d.newMaterial({model = 'unlit', baseColor = {1, 0.6, 0.2, 0.5}, alphaMode = 'blend', blend = 'additive', dither = true})
local road = graphics3d.newMaterial({baseColor = {0.2, 0.2, 0.22, 1}, depthBias = 2, depthBiasSlope = 1, renderOrder = 1})
local hidden = graphics3d.newMaterial({colorWrite = {red = false, green = false, blue = false, alpha = false}, renderOrder = -1})
local gem = graphics3d.newMaterial({baseColor = {0.3, 0.8, 0.9, 1}, flatShading = true, tags = {'outlined'}})
```

### Stencil

The stencil is a whole number from 0 to 255 that every pixel of a view keeps beside its depth. It is 0 as the view begins. One surface marks the pixels it covers with a number, and another surface draws only where that number passes a comparison. That is how a surface shows through a window, a lens opens a hole in a wall, or the outline of a hero shows behind a house.

The `stencil` of a material holds both sides. The field `compare` compares the `reference` of the material with the stencil of the pixel, with the reference on the left, and `'always'`, the default, passes everywhere. The fields `fail`, `depthFail` and `pass` say what becomes of the stencil where the comparison fails, where the depth hides the surface and where the surface draws: `'keep'`, the default, leaves it, `'replace'` writes the reference, and others count up or down or turn the bits over. The masks `readMask` and `writeMask` pick the bits that take part, so eight kinds of marks fit in one number. The table `backFaces` gives the back faces of a `doubleSided` surface a test of their own.

```lua
local graphics3d = require('haylen.graphics3d')

-- The glass of a lens marks its pixels with 1, and draws neither color nor depth.
local nothing = {red = false, green = false, blue = false, alpha = false}
local mark = graphics3d.newMaterial({renderOrder = -1, depthWrite = 'never', colorWrite = nothing, stencil = {pass = 'replace', reference = 1}})

-- The paper keeps out of the marked pixels, so what lies behind it shows through the lens.
local paper = graphics3d.newMaterial({baseColor = '#FF9B6FE0', stencil = {compare = 'notEqual', reference = 1}})
```

The `renderOrder` makes the marks come first. Opaque surfaces draw before blended ones, and in each queue the lower order draws first.

**A silhouette through walls.** The hero marks the pixels it shows in. A second instance of its mesh draws one flat color, only where something nearer hides it and only outside the marks, so no part of the hero shows through another part of it.

```lua
local hero = graphics3d.newMaterial({baseColorTexture = skin, stencil = {pass = 'replace', reference = 1}})
local ghost = graphics3d.newMaterial({model = 'unlit', baseColor = '#FF59E6FF', depthTest = 'farther', depthWrite = 'never', renderOrder = 1, stencil = {compare = 'notEqual', reference = 1}})
local body = world:add({mesh = heroMesh, materials = {hero}, transform = place})
local shape = world:add({mesh = heroMesh, materials = {ghost}, transform = place, castsShadows = false})
```

**An outline.** The object marks its pixels, and a slightly larger copy of it draws one flat color with the comparison `'notEqual'`, so only its rim shows. The [contour of a material](materials.md#contours) draws a line of even width with less work, so take the stencil where the outline needs a shape of its own.

**A portal.** The opening of the portal marks its pixels, everything of the other room compares with `'equal'`, and everything of the first room draws as it is. Give the opening the lowest order, the other room the next one and the first room the last. Between the two rooms, draw the opening once more with every channel of `colorWrite` off and `depthTest` set to `'always'`. It writes the depth of the opening over the other room, so nothing of the first room behind the opening draws over it.

The renderer keeps these rules:

- A view holds a stencil from the first frame that one of its surfaces has a `stencil` or a [cap](materials.md#caps) to draw, and its depth then takes a format with one. A view without such a surface pays nothing. A camera whose `clear` keeps the image of the frame before starts that image over in the frame that brings the first stencil.
- A surface with a stencil stays out of the depth prepass, hides no other surface from occlusion culling and is never hidden by it, since its pixels depend on what drew before it. The prepass still writes the depth of the other opaque surfaces first, so leave `depthPrepass` off in a view where a mark has to come before them.
- A blended surface with a stencil draws sorted from back to front, never through weighted transparency.
- A contour tests the stencil as the front faces of its material do and writes nothing to it.
- Surfaces whose stencils differ only in the `reference` share their pipelines.
- The [caps](materials.md#caps) of clip planes count in the same stencil before any surface draws and leave it at 0.
- The shadows, the outlines of instances and the masks of post effects read no stencil of materials, so a wall with a hole still casts its whole shadow. The shadow volumes of a light keep a stencil of their own.
- The `stencil` of an instance is something else: the number that the [masks of the post chain](post-processing.md#masks-of-effects) compare.
- A device that draws no depth with a stencil that a view can use draws these surfaces as if they had none, and the log says so once.

The test `M3D-006` of the [test project](../../samples/tests/README.md) opens a wrapped present with a lens.

## Light and color

Every color of an app is in sRGB, the colors that a person picks. A view turns them into linear light, the light the GPU mixes correctly, and draws into an image of its own in that light. The base color of a material, the tint of an instance, the colors of a light and the base color and emissive textures whose `colorSpace` is `srgb` go through that step, and the colors of the vertices of a mesh are linear already, as glTF gives them. A texture of an image of Display P3 reaches the view with the colors that sRGB cannot show as light with a channel below 0, as the [color guide](../graphics/color.md#the-color-space-of-a-texture) explains. A view of half floats keeps that light, and its output brings each such color into sRGB toward the gray of the same luminance, so it keeps its hue and loses only the saturation that the screen cannot show. Packed floats and 8 bits hold nothing below 0, so in those views each surface makes the same fit before it writes its light. Then the view multiplies its light by the exposure of its camera, and its image covers its area of the destination through the tone mapping of the camera, turned back into sRGB. A blended surface therefore mixes in linear light, which keeps the mix from turning dark.

## Color formats

The image of a view holds its light in the `colorFormat` of its camera. Half floats, `rgba16Float`, keep light far above white with its alpha until the output. Packed floats, `rg11B10Float`, keep the same range in half the memory and bandwidth, with a little less precision and no alpha, so the view covers what lies under it. A camera without a format takes half floats where the device draws, blends and filters them, which [`graphics3d.colorFormat`](../lua-api/graphics3d.md#graphics3dcolorformat) tells.

A device without them, such as an old phone with OpenGL ES 3.0, draws its views into 8 bits of sRGB, `rgba8Srgb`, and an app may pick that format for a view too. Bytes hold nothing above 1, so each surface writes its light `x` compressed as `x / (1 + x)` on each channel, and the output expands it back before the grading and the curve. Light up to 256 times white survives, and an opaque surface takes the same colors as in floats, within 3 levels of 255 through every curve, with every look, grading and the automatic exposure. The clear color is compressed the same way. The log says once when the device leaves the views no other format.

The cost is in what mixes light. A translucent surface blends with what lies behind it, and the samples of a pixel average at its edges, in the compressed values instead of in light, which darkens bright light behind them. A translucent black surface with an alpha of 0.5 over light `x` leaves `x / (2 + x)` instead of `x / 2`: a third less over white, and less still over brighter light, such as `0.67` instead of `2` over light 4 times white. This compression of the light is the usual way to keep light above white in 8 bits, and over light no brighter than the surface the difference stays small.

```lua
local graphics3d = require('haylen.graphics3d')

local minimap = graphics3d.newCamera({colorFormat = 'rg11B10Float'})
local cheap = graphics3d.newCamera({colorFormat = 'rgba8Srgb', post = {toneMapping = 'aces'}})
```

## Output color space

The `outputColorSpace` of a camera names the colors that its view writes into its destination. `'srgb'`, the default, writes the colors of sRGB, which the window of an app shows. `'displayP3'` writes the colors of Display P3, with its wider red and green and the same curve, for a render target that a screen of Display P3 shows or that the app saves as an image of that space, so the colors of textures of Display P3 that sRGB cannot show keep their saturation there. `'linear'` writes linear colors without the curve, for a render target of floats that later passes read as light, and with the tone mapping `'none'` it keeps the light above 1, so the target holds the high dynamic range of the view. Each color of the view comes into the gamut of the output with its hue kept before the curve, toward the gray of the same luminance, so a color that the output cannot show loses only the saturation that it lacks.

A view on the screen keeps `'srgb'`, since the window and the 2D canvases over it hold the colors of sRGB. On a window of Display P3, which `window.colorSpace` of `haylen.json` asks for and the [RHI guide](../graphics/rhi.md#display-p3) describes, the renderer fits the light of such a view into the wider gamut of Display P3 instead and writes it as extended sRGB, whose channels go below 0 and above 1 for the colors outside sRGB, and the window shows those colors.

```lua
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')

local poster = graphics.newRenderTarget(2048, 2048)
local camera = graphics3d.newCamera({outputColorSpace = 'displayP3'})
```

## Smooth edges

A view can draw several samples in each pixel, 4 by default on a desktop, and every triangle covers the samples of a pixel that lie inside it, so a pixel on the edge of a surface takes its share of the surface and its share of what lies behind. Once the pass of the view ends, a pass of the renderer resolves the samples of each pixel into one in linear light, so the edges of surfaces, against the background and between faces, show no steps. It weighs each sample by `1 / (1 + luma)`, the luminance of its light, which gives the same result as averaging the samples tone mapped by `x / (1 + luma)` and mapping the average back. So a sample far brighter than white, such as a highlight or a lamp right on a surface, does not turn every pixel it touches white, as a plain average would, and the edges of bright surfaces stay as smooth as the others. The program of a surface runs once for each pixel, not for each sample, so the samples cost memory and the coverage of edges, not lighting. The samples of the color stay in an image of their own for the resolve, while the depth of a view that clears lives in the memory of the tiles of a tile GPU, as in most phones, for its pass alone.

WebGL2 and OpenGL ES 3.0 read no samples one by one, as `multisampledTextures` of [`graphics.capabilities()`](../lua-api/graphics.md#graphicscapabilities) tells, so there the GPU resolves the samples by their plain average as the pass of the view ends, keeping them in the memory of its tiles where the camera clears, and the log says once that the edges of very bright surfaces may show steps. A camera that clears nothing keeps its samples for the next frame on every device.

The cut edges of masked surfaces, such as the outline of a leaf or of a fence in its texture, smooth the same way. With several samples, a masked surface turns its alpha into the share of the samples of each pixel that it covers through [alpha to coverage](materials.md#alpha-to-coverage), so the inside of the surface stays solid and only the pixels on its cut take a share of what lies behind. With one sample, a masked surface draws only where its alpha reaches the cutoff, with hard edges.

The `samples` of a camera choose 1, 2, 4 or 8 samples, and a camera that names none takes those of the [quality](#quality) of the moment. The quality of a desktop leaves the count to the device, which then draws 4 wherever it can, and 1 under an antialiasing that gathers samples over frames. A count past the most that the device draws takes the most, and the log says so once.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 2, 6)})
camera.samples = 8
local minimap = graphics3d.newCamera({position = m.vec3(0, 40, 0), samples = 1})
```

The lit program also widens the roughness of a surface by how much its normal turns across each pixel, from the curve of a mesh or the creases of a normal texture, so a highlight narrower than a pixel spreads over it instead of sparkling as the surface or the camera moves. This specular antialiasing runs on every surface and costs no setting.

## Antialiasing

Samples smooth the edges of triangles, but not what one surface draws inside a pixel, such as a thin wire, the stripes of a far fence or the shimmer of a detailed texture, and they cost memory for every sample. The `antialiasing` of a camera names a method that smooths the edges of the view after its samples resolve, before its exposure, the history of its effects and its output read its light:

| Name | How it works | Fits |
| --- | --- | --- |
| `temporal` | Offsets the samples of the view by a different share of a pixel in every frame and gathers them in a history that follows the motion of the surfaces. | Most 3D apps, with one sample in each pixel. It smooths edges, thin lines and shimmering detail as if each pixel held many samples. |
| `fxaa` | Finds the edges that one frame shows by the contrast of their brightness and reads the light across each edge. | Devices with little time to spare, views that hold still, and views that must not depend on the frames before. It softens the image a little and keeps the edges of details thinner than a pixel. |
| `smaa` | Finds the stairs that the edges of one frame show, follows each edge to its ends and blends each pixel across the edge by how much of it the line through the stair covers. | Views that need sharp images without a history, such as stills, captures, user interfaces in 3D and views of text and lines. It keeps the image sharp away from edges and keeps the sharp corners of shapes, but like `fxaa` it cannot rebuild details thinner than a pixel. |

Temporal antialiasing offsets the samples along the points of the sequence of Halton in bases 2 and 3, a different share of a pixel in each of 8 frames. The view draws a G-buffer with the motion of each pixel since the frame before, without the offsets, and the history follows that motion to where each surface lay, reads it through a cubic filter that keeps it sharp, and clips it to the spread of the light around the pixel, so a surface that moves or uncovers another takes its new light at once and leaves no trail. The sky moves with the turn of the camera and with its own rotation, so stars and the details of a panorama stay sharp while the view turns, and the pavement of a [panorama on the ground](environment.md#a-panorama-on-the-ground) follows the way of the camera too. It works on light compressed by its brightest channel, so a bright highlight weighs no more than a dim pixel on an edge. Blended surfaces draw no motion, so they move with the surfaces behind them and can smear a little. The history starts over in the first frame, after the view changes its size without [upscaling](#upscaling), after `camera:cut()`, which an app calls when it cuts to another shot, and for an instance that `world:teleport` moves without motion. A camera with temporal antialiasing that names no `samples` draws one sample in each pixel, since the history gathers far more.

```lua
local camera = graphics3d.newCamera({position = m.vec3(0, 2, 6), samples = 1, antialiasing = 'temporal'})

-- A cut to another shot.
camera.position = m.vec3(10, 3, -4)
camera:cut()

-- A jump of the player that leaves no smear.
world:teleport(player, m.compose({0, 0, 40}))
```

Subpixel morphological antialiasing runs in three passes. The first marks the edges between each pixel and the pixels before it in its row and in its column, where the brightness changes past the `threshold`, and drops an edge whose change is more than `localContrast` times weaker than the strongest change around it, so a strong edge does not mark the faint stairs beside it. The second follows each edge both ways, up to `searchSteps` pixels, until it ends or another edge crosses it. The edges that cross its two ends tell a stair, which crosses its ends toward opposite sides, or a step that ends on one side, from a plain edge, which keeps its pixels as they are. The line through the stair then gives each pixel along it the share of the pixel that the other side covers. Where the edge that crosses an end goes on past the next pixel, the end is a sharp corner of a shape rather than one stair, and the blend there keeps the share `cornerRounding`. A line close to the diagonal draws runs of stairs one pixel long, with a stair of two pixels between the runs where it leans off the diagonal. The second pass follows such a run, up to `diagonalSteps` pixels each way, to the corners where it ends, and draws the line through the run from the corner where a stair of two pixels starts to the corner where the next one starts, so the line keeps the slope of the whole edge instead of bending at every stair. A stair of two pixels after which the boundary turns any other way than the run is the sharp corner of a shape instead, so the run ends there and does not round the corner off. The third pass mixes each pixel with its neighbors across the edges by those shares.

```lua
local graphics3d = require('haylen.graphics3d')

camera.antialiasing = 'smaa'

-- Edges of fainter contrast and square corners.
local sharp = graphics3d.newSmaa({threshold = 0.05, cornerRounding = 0})
graphics3d.addAntialiasing('sharp', sharp, {owner = self})
camera.antialiasing = 'sharp'
```

A view holds still while it draws the same camera, instances, lights, meshes, materials and pixels of the textures it reads, and a change of any of them starts the gathering over. Setting a light, the options of a material or a value of its shader to what it already holds is no change, so an app that sets them in every frame, such as a lamp that follows an object that stands still, keeps its view still. The [camera controls](cameras.md#camera-controls) land their cameras exactly where they ease to, so a view that a control moves holds still once nothing moves the control. A view that reads a render target starts over with every frame that draws into the target, so it never holds still while the target draws in every frame, and holds still again once the app stops drawing into it. While a view holds still and its effects keep their results, as [history and motion](post-processing.md#history-and-motion) describes, temporal antialiasing gathers the plain average of the frames without clipping its history, and once it gathered 64 frames, eight times every offset of the jitter, the view keeps that image while it holds still and draws without jitter, so a still view shows a still image and the effects of the lens, which read its depth, hold still with it. An app that redraws on change keeps drawing until then. The counter `settledViews3D` of the rendering statistics of [`debug.stats()`](../lua-api/debug.md#debugstats) counts the views of the last frame that settled: they hold still, and their effects and their antialiasing gathered every frame they need, so the next frames draw the same image while nothing changes. A view whose camera has an `autoExposure` counts once it gathered, while its exposure may still move toward the one that its scene takes, which the view measures on the GPU without waiting for it. A tool that compares the frames of a still view waits until it counts every view of `views3D`. The counter `stillViews3D` counts the views that held still since the frame before, so a view that never settles while it counts there still gathers, and a view that never counts there moves in every frame, such as one whose app turns an object. The jitter of a view and the noise of its effects follow the count of the frames that the view drew, from its first frame, so a view draws the same sequence of frames whatever the engine drew before it, and two runs of the same scene give the same images. An app or a plugin adds a method of its own as a [shader](#an-antialiasing-of-an-app), or in C++ with `Renderer3D::addAntialiasing` and a class that implements `Antialiasing3D`, the interface that the built-in methods implement, which can ask the view for the motion of its surfaces and a jitter of its own. In a view that clears only its depth and keeps the light that adds to what lies behind it, the frame hands the method that light in `additive`, with `additiveOutput` for its result, and the method smooths it as it smooths the light and returns it next to the light, as the built-in methods do. A method that jitters and stops settling while the view holds still shows the image it kept, and the view draws without jitter until something changes.

### An antialiasing of an app

An app writes an antialiasing of its own as an antialiasing material, a shader that draws the smooth light of each pixel. It is written like a [post material](post-processing.md#post-materials), with the same blocks for the light, the depth and the motion of the view, and includes `haylen/3d/antialiasing3d.glsl` instead, whose blocks give it two things more:

| Block | Function | What it tells |
| --- | --- | --- |
| `haylen_antialiasing3d_frame` | `haylen_antialiasing_jitter()` | Where the samples of this frame lie from the center of each pixel, as a share of the image. |
| `haylen_antialiasing3d_frame` | `haylen_antialiasing_previous_jitter()` | Where the samples of the frame before lay. |
| `haylen_antialiasing3d_frame` | `haylen_antialiasing_compressed()` | Whether the light is compressed as `x / (1 + x)`, as in a view of 8 bits. |
| `haylen_antialiasing3d_history` | `haylen_antialiasing_has_history()` | Whether the history holds the frame before, which it does not in the first frame and after a cut. |
| `haylen_antialiasing3d_history` | `haylen_antialiasing_read_history(place)` | The light that the material drew in the frame before at a place from 0 to 1. |
| `haylen_antialiasing3d_history` | `haylen_antialiasing_still_frames()` | The frames in a row that the history gathered while the view held still, 0 while it moves. |

The block of the history holds the functions of the frame too, so a stage pastes one of the two. The uniform blocks of the source start at binding 3 and its textures at binding 6. This material gathers four samples of each pixel over four frames. While the view moves, the share `feedback` of the light comes from where the surface lay in the history, and while it holds still, each frame takes an equal part:

```glsl
@include haylen/3d/antialiasing3d.glsl

@fs gather_fs
@include_block haylen_post3d_fragment
@include_block haylen_post3d_motion
@include_block haylen_antialiasing3d_history

layout(binding=3) uniform gather_params {
    float feedback;
};

vec4 haylen_post(HaylenPost p) {
    if (!haylen_antialiasing_has_history()) {
        return p.color;
    }
    float still = haylen_antialiasing_still_frames();
    float share = still > 0.0 ? still / (still + 1.0) : feedback;
    return mix(p.color, haylen_antialiasing_read_history(p.uv - haylen_post_read_motion(p.uv)), share);
}
@include_block haylen_post3d_main
@end

@program gather haylen_post3d_vs gather_fs
```

```lua
local gather = graphics3d.newAntialiasingMaterial(assets.shader('shaders/gather.shader'), {
    jitter = {m.vec2(-0.375, -0.125), m.vec2(0.125, -0.375), m.vec2(0.375, 0.125), m.vec2(-0.125, 0.375)},
    feedback = 0.9,
})
graphics3d.addAntialiasing('gather', gather, {owner = self})
camera.antialiasing = 'gather'
```

The engine keeps the history of each view, which starts over after a cut and a change of its size, and it stops drawing the material once a still view gathered whole turns of the `jitter` and of the noise of the effects. A shader without the block of the history smooths each frame alone and takes no `jitter`, since nothing would gather its samples. In C++ the class is `AntialiasingMaterial3D`.

### The frame data of upscalers

An upscaler or a frame generation of a maker of GPUs reads more of a view than its light. A method of `Antialiasing3D` asks for it through its needs, and the frame of its `render` names every image as an id of `haylen.gpu.NativeInterop`:

- The motion of each pixel and the depth of the G-buffer, with `motion`, and a jitter of its own in every frame, with `jitter`.
- The exposure: the light already carries the exposure of the camera, which the frame gives in `exposure`, and a view whose camera adapts its exposure names in `autoExposure` the image of one texel that holds in stops the automatic exposure that its output applied in the frame before, the exposure that the method tone maps its history with, since the view measures the exposure of the frame only after the method smoothed its light.
- A view smaller than its area, with `upscales`: where the `upscaling` of the camera is `'temporal'`, the method returns light of the size of the area, `outputSize`, instead of the size of the view, `size`. Its `getJitter` then hears in `enlargement` how many pixels of the area lie in a pixel of the view along a side. A camera with that upscaling refuses a method without `upscales`.
- The reactive mask, with `reactive`: once the surfaces of the view drew, the view draws the alpha of every blended surface whose material keeps `reactive` on into an image of one byte, tested against the depth of its opaque surfaces, so each pixel holds how much smoke, sparks, glass and particles cover it, and the upscaler trusts the history of those pixels less. A blended surface that moves with what lies behind it, such as a decal, turns `reactive` off in its material.
- The colors of the view without the GUI, with `color`: once the output of the view drew, the view lands its colors into an image of its own of the size of its area, encoded for the display, as it lands them on the screen before any canvas or GUI draws over it, and keeps the image until it draws again, so a presenter that generates frames reads it with the image of the screen, as [presenters](../graphics/rendering.md#presenters) describe.

```cpp
class Upscaler final : public haylen::graphics3d::Antialiasing3D {
  public:
    Support getSupport(haylen::graphics3d::Tier3D, const haylen::gpu::Device::Capabilities&) const override {
        return {};
    }

    Needs getNeeds(haylen::graphics3d::Tier3D, const haylen::gpu::Device::Capabilities&) const override {
        return {.motion = true, .jitter = true, .reactive = true, .color = true, .upscales = true};
    }

    haylen::math::Vec2 getJitter(std::uint64_t frame, float enlargement) const override {
        return middleware.jitter(frame, enlargement);
    }

    // The light, the depth, the motion, the reactive mask and the exposure of the view go to the middleware, which writes the output of "outputWidth" by "outputHeight" pixels.
    Result render(const Frame& frame) override {
        middleware.upscale(frame.light, frame.depth, frame.motion, frame.reactive, frame.autoExposure, frame.exposure, frame.output);
        middleware.keepColors(frame.view, frame.color);
        return {.light = frame.output};
    }

    std::vector<std::string> getTileChanges(int) const override {
        return {"The upscaler smooths each tile of a capture as a whole view."};
    }

  private:
    Middleware middleware;
};
```

## Resolution scale

The `resolutionScale` of a camera sets how many pixels its view draws against the pixels of its area, from 0.25 to 4. Above 1 the view draws more pixels than its area and averages them down before its output, which is supersampling: every edge, thin line and shimmering detail smooths as if each pixel held the square of the scale in samples, at the cost of drawing that many more pixels. It fits captures, stills and small screens. Below 1 the view draws fewer pixels and stretches them over its area, which saves time on a slow device at the cost of a softer image. Each pixel of the area averages the pixels of the view that it spans, through one lookup between them for each pixel it spans along each side, so a scale of 2 averages exactly two by two pixels. Below 1 the [upscaling](#upscaling) of the camera picks another look than the stretch.

```lua
-- A still drawn with four times the pixels and averaged down.
camera.resolutionScale = 2

-- A view that draws three quarters of its pixels on a slow device.
camera.resolutionScale = 0.75
```

The samples, the antialiasing and the effects of the view work in the pixels it draws, so a size that an effect measures in pixels, such as the `occlusionRadius` of lens flares, covers less of the view above 1. A view whose scale takes it past the largest image of the device is refused when it draws.

### Upscaling

The `upscaling` of a camera picks how a view that draws fewer pixels than its area comes to the size of its area. The canvases of 2D and the GUIs always draw at the size of the screen, so a smaller view never softens text or buttons.

| `upscaling` | What it shows | When to use it |
| --- | --- | --- |
| `'linear'` | Each pixel mixes the pixels of the view around it. The image is soft, and it costs the least. | Slow devices, and views where a soft image is fine. |
| `'sharp'` | A filter finds the edges of the view and rebuilds them without stairs, and a second pass brings the contrast of fine detail back. | A view that saves time without looking soft. |
| `'temporal'` | The [antialiasing](#antialiasing) of the camera gathers the samples of many frames into the pixels of the area, and a second pass brings the contrast of fine detail back. | Most 3D apps that draw below the size of the screen. It shows the most detail, and it needs `antialiasing = 'temporal'`. |
| `'nearest'` | Each pixel of the view shows as a square of one color. | The look of pixel art in 3D. |

The number `sharpness` tells how much contrast `'sharp'` and `'temporal'` bring back, from 0 for none to 1, and 0.5 is its default. The sharpening also runs at a scale of 1, so a scale that changes while the app runs keeps its look. The filter of `'sharp'` reads one frame, so it cannot show detail that the smaller view missed.

```lua
-- Three quarters of the pixels on each side, with crisp edges.
camera.resolutionScale = 0.75
camera.upscaling = 'sharp'
camera.sharpness = 0.6
```

The upscaling `'temporal'` shows detail that no single frame holds. Temporal antialiasing moves the samples of the view by a share of a pixel in every frame. Below the size of the area, each frame shows other points of the scene, and the history keeps them at the size of the area. Each pixel of the area takes the samples close to it: a sample at its middle counts in full, and one between two pixels counts little. A smaller view needs more frames to reach every pixel, so the samples run through 32 places at half the size and 64 at a third or below.

```lua
-- A quarter of the pixels, gathered to the size of the screen.
camera.resolutionScale = 0.5
camera.antialiasing = 'temporal'
camera.upscaling = 'temporal'
```

- The textures of the surfaces take the mip level of the larger image, so they stay as sharp as at the full size. A surface shader of an app does it with [`haylen_texture_scale()`](surfaces.md#the-surface-hook).
- The effects of the lens, such as bloom, motion blur and depth of field, run on the larger light, so they cost what they cost at the full size. The effects of the screen, such as ambient occlusion, run at the size of the view.
- The scale may change in any frame: the history goes on and nothing flashes, while the effects of the screen start their own histories over.
- A device that cannot run the antialiasing stretches the view as `'linear'` does.

### Pixel art in 3D

Pixel art needs a view of a fixed height, whatever the size of the window. The `renderHeight` of a camera sets that height in pixels in place of the `resolutionScale`, and the width takes the same scale.

```lua
-- Large pixels, 180 of them from the bottom of the view to its top.
camera.renderHeight = 180
camera.upscaling = 'nearest'
camera.samples = 1
```

Where the size of the area is not a whole number of times the size of the view, a pixel of the area that lies between two pixels of the view mixes the two, so all the squares keep one size and none looks wider than its neighbors. One sample in each pixel and no antialiasing keep the edges of the squares clean.

### Adaptive quality

A scene costs more in some moments than in others, such as an explosion that covers the screen, and a phone gets slower as it gets hot. The adaptive quality keeps the frame rate through both: it measures the time that the GPU takes for each frame, gives up a little of the [quality](#quality) while that time passes a budget and the frames come late, and takes it back once there is room. It is on from the start of every app, so a game that is too heavy for a modest phone, a TV box or a 4K screen stays smooth without any work of the app. A device with room to spare draws the whole quality, and frames that draw no view of 3D change nothing, however late they come. An app that wants the same image at any cost turns it off:

```json
{
    "graphics3d": {
        "quality": {"preset": "medium", "adaptive": false}
    }
}
```

The value `true` takes the defaults, `false` turns it off, and an object names the options that differ from the defaults. The function [`graphics3d.setQualityAsync`](../lua-api/graphics3d.md#graphics3dsetqualityasyncquality-options) takes the same while the app runs:

```lua
local graphics3d = require('haylen.graphics3d')

-- The GPU may take 14 milliseconds for a frame, and no view falls below 60 percent of its size on each side.
graphics3d.setQualityAsync({adaptive = {budget = 0.014, minScale = 0.6}})

-- The antialiasing gathers the smaller views at the size of the screen, so a change of their size hardly shows.
camera.antialiasing = 'temporal'
camera.upscaling = 'temporal'
```

| Option | Default | What it does |
| --- | --- | --- |
| `budget` | none | The seconds of the GPU that a frame may take. Without it the frames should fit in the time between two frames at the [`window.frameRate`](../lua-api/window.md#windowframerate) that the app asks for, or at 60 frames in a second for an app that asks for none, and never less than the refresh of the display leaves. In a session of [XR](../xr/xr.md) the time comes from the rate that its runtime tells. |
| `minScale` | `0.5` | The smallest scale of the views, from 0.25 to 1. |
| `resolution` | `true` | Whether the views may draw fewer pixels. |
| `clouds` | `true` | Whether the views may march through the [clouds with a body](environment.md#clouds-with-a-body) in fewer steps. |
| `shadows` | `true` | Whether the shadows may take fewer texels. |
| `probes` | `true` | Whether the reflection probes may draw fewer faces in a frame. |
| `thermal` | `true` | Whether a hot device keeps a smaller part of the budget, so it cools down before the system slows it. |
| `powerSaving` | `true` | Whether a device that saves power keeps a smaller part of the budget. |

The renderer takes its steps in this order, so a person sees the first ones least:

1. The views draw fewer pixels, down to four fifths of their size on each side.
2. The views march through the clouds with a body in half the steps.
3. The reflection probes draw one face in a frame.
4. The shadows of spot and point lights take half their texels on a side.
5. The shadows of directional lights take half their texels on a side.
6. The views draw fewer pixels again, down to `minScale`.

- A step comes once three frames in a row pass the budget, so one slow frame changes nothing. The size of the views falls straight to the one that fits, and the other steps come one at a time.
- Without a `budget` of the app the pace of the frames decides. A step comes once the time of the GPU, smoothed over about half a second, fills the time between two frames, and two frames come late against the pace that the app asks for. A GPU with room to spare lowers its clock to save power, and then every frame takes most of that time, whatever it draws. Such a frame still comes in time, so it costs no pixel. Frames that come late since the processor holds them back cost none either.
- A step goes back after 45 frames in a row that leave room for it, or, without a `budget` of the app, that come in time. When it did not fit after all, the picture returns to the step before, and the next try waits longer. Without a `budget` the size that failed rests for 900 frames, 15 seconds at 60 frames in a second, and twice as long after each further failure, up to 7200 frames, while the smaller sizes come back soon. A view of another world, a device that heats up or cools down, and a size that failed and then held as long start over. With a `budget` it waits 90 frames at first and 1440 at most. So the picture never swings between two steps.
- A step that would change nothing is passed over, such as the shadows of an app whose lights name their own `shadowMapSize`. A value that a light or a probe sets itself never changes, nor does the filter of the shadows.
- The grid of a [volumetric fog](fog.md#how-the-grid-works) keeps its cells at every size of the views, so the fog never jumps at a step and costs the same at all of them. The `fog.resolution` of the quality lowers that cost.
- The shadows shrink inside the shadow maps that exist, so no step makes new ones.
- The time is the one of the whole frame, with the 2D and the GUIs. When these alone pass the budget, the last step holds.
- The scale of the moment multiplies the `resolutionScale` of each camera, so that number stays the largest size of its views. The views on the screen follow it. A view of a render target, such as a mirror or a map, and the views of an XR session follow it when their camera sets `dynamicResolution = true`, and a camera with `false` keeps its size everywhere. A camera with a `renderHeight` keeps its size too.
- Every view of a frame draws by one step, both eyes of a headset included. A [capture](#captures), the cells of a [model atlas](model-atlases.md) and a [path traced](path-tracing.md) view always draw the whole quality.
- Each new size makes the images of the view again, so an effect of the screen starts its history over at a change. The antialiasing goes on when the camera upscales with `'temporal'`.

A `budget` counts the time that the GPU reports, whatever its clock. A GPU that lowers its clock takes longer for the same work, so a budget near the time between two frames can cost pixels that the GPU had room for. Name one only to keep the GPU below its limit on purpose, such as to save power or to leave time to other work, and choose it well under that time. An app that only wants smooth frames names none.

A device whose [thermal state](../lua-api/system.md#systemthermalstate) is `serious` keeps eight tenths of the budget and one that is `critical` six tenths, and a device that saves power keeps eight tenths. Without a `budget` of the app, the views shrink at once to that share of their pixels as the device tells its state, before a frame comes late, stay at or below that size while it is hot, and grow again once it cooled. Windows, Linux, browsers and older versions of Android do not tell how hot the device is, so there only the time of the GPU counts.

#### Without the time of the GPU

Some devices do not measure the time of the GPU, as the capability `gpuTiming` of [`graphics.capabilities()`](../lua-api/graphics.md#graphicscapabilities) tells, such as WebGL2 in the browsers of phones and the OpenGL ES of some phones, the Mali-G57 among them. There the pace of the frames decides, in a browser and in an app alike, with the reason `'pace'`:

- The renderer looks at the frames of about half a second at a time and leaves out the longest tenth of them, so a hitch or a page that comes back from the background changes nothing.
- Frames are late only against the pace that the app asks for. An app that caps itself with [`window.frameRate`](../lua-api/window.md#windowframerate), one that draws only what changed and a display of 30 refreshes in a second keep their whole picture.
- When the frames come late, the views draw fewer pixels. A display shows a frame only at its refreshes, so a GPU that is a little too slow already halves the pace. The views therefore shrink a little at a time, and far at once only for a pace that proves a GPU several times too slow.
- Frames that take a tenth of a second or longer all count alike, since the timer of the engine tells no longer frame. The views then go to their smallest size and stay there, because nothing could prove a better pace. A scene that slow needs less work in each pixel, such as fewer lights and simpler materials.
- Late frames do not tell whether the GPU or the processor is the slow one. While the frame thread works for most of the time, the views wait three seconds before they shrink. When even the smallest views bring no better pace, their pixels were not the cause, so the picture takes its whole size back and that pace counts as the one of the device. A browser that shows 30 frames in a second to save power is such a case.
- While the frames come in time, the views grow by one step about every second, as long as each step keeps them in time. A step that makes them late goes back at once and waits 15 seconds for the next try, and twice as long after each further failure, up to two minutes.

Such a device has no time to hold against a `budget`, so an app that names one gets the pace of its frame rate there too. The heat and the power saving shrink the views as on every other device.

The function [`graphics3d.qualityAdaptation`](../lua-api/graphics3d.md#graphics3dqualityadaptation) tells the step of the moment with its reason, and the log names each kind of step as it comes. In C++, the member `adaptive` of `Quality3D` holds the options, and `Renderer3D::getQualityAdaptation` tells the step:

```cpp
haylen::graphics3d::Quality3D quality = renderer.getQuality();
quality.adaptive = haylen::graphics3d::Quality3D::Adaptive{.budget = 0.014F, .minScale = 0.6F};
renderer.setQuality(quality);
```

### Variable rate shading

A lit surface costs most in its fragment stage, which works out the light of each pixel. In a flat wall or in what moves fast, neighbor pixels come out almost alike, and one shading could cover them. The variable rate shading does that: it cuts the view into small square tiles, and a tile where nobody sees the difference shades once for two or for four pixels. The edges of the surfaces and their depth keep every pixel, so shapes stay as sharp as before. It is off until the camera asks for it.

```lua
local graphics3d = require('haylen.graphics3d')

-- One shading covers two or four pixels where the light between neighbors changes by less than 5 percent.
camera.variableRateShading = true
camera.shadingRateContrast = 0.05

-- The answer of this device, with the reason where it is not supported.
local rates = graphics3d.capabilities().features.variableRateShading
print(rates.state, rates.reason)
```

In C++, `Camera3D::variableRateShading` and `Camera3D::shadingRateContrast` are the same two options, and `Renderer3D::getCapabilities` gives the same answer under `Degradation3D::Kind::VariableRateShading`.

- A compute program picks the rate of each tile in every frame, along each side of the tile on its own. It reads the light that the view drew in the frame before, follows the motion of the surfaces to where they were, and compares the light of neighbor pixels.
- The number `shadingRateContrast` is the share of the light that one shading may lose, from 0 to 1. A higher number saves more time and shows softer textures.
- A display blurs what moves along the direction that it moves in, so the faster a tile moves, the more contrast one shading may lose along that direction.
- Each tile shades every pixel once in 16 frames while the picture changes, so detail that one shading hid, such as a new decal, comes back.
- Only the opaque lit surfaces take the rates. The masked, hashed and blended ones, the sky, the surfaces that fade between levels of detail and a view with logarithmic depth shade every pixel.
- The first frame of a view and the frame after a [cut](../lua-api/graphics3d.md#cameracut) or a new size of the view shade every pixel, since they hold no light of the frame before. So do the [captures](#captures), a [debug view](performance.md#seeing-why-with-a-debug-view) and the two eyes that draw in one pass.
- The view keeps a G-buffer with the motion of its surfaces and the light of the frame before, as the [effects of the screen](post-processing.md#effects-of-the-screen) do. A view without such effects or `'temporal'` antialiasing pays for them, so the shading saves time where its surfaces are costly, such as with many lights and soft shadows. Compare the time of the GPU with and without it, in a [GPU capture](../tools/developer-tools.md#gpu-captures) or a [trace](../lua-api/debug.md), before you keep it on.

It runs on Direct3D 12 and on Vulkan, on the GPUs that hold the rates of the tiles in an image, which the number `shadingRateTile` of [`graphics.capabilities()`](../lua-api/graphics.md#graphicscapabilities) tells. On every other device the capability is `unsupported`, the view shades every pixel, and the log says so once. The rate maps of Metal give whole rows and columns of a view one rate, so they cannot follow contrast or motion. On Apple devices, on the web and on every device without the rates, the [adaptive quality](#adaptive-quality) and the upscaling [`'temporal'`](#upscaling) save the same kind of work.

## Captures

A capture draws a world through a camera into an image of its own, such as a poster, a still for a store page or a picture larger than the screen. Since a device holds images only up to a size, often 4096, 8192 or 16384 pixels on a side, the capture draws the image in tiles over the next frames and joins them. Each tile draws its part through the projection of that part of the whole view, and draws a guard band of 384 pixels around it too, so the effects that read the pixels around each pixel find what lies there. Only the part inside the band reaches the image, so the tiles meet without a seam:

- A view of the whole image, at most 1024 pixels on a side, draws first. The automatic exposure measures it once, and every tile takes that exposure.
- Every tile plans the shadows of the sun from the whole view and takes the lights that reach the whole view, so all of them draw the same shadows and cut the same lights.
- The noise of the effects and the jitter of temporal antialiasing follow the place of each pixel in the whole image and the frames of each tile, and each tile draws frames until its effects and its antialiasing keep their images, at most 128.
- A tile also draws on, within the same 128 frames, while the levels of [streamed](../graphics/rendering.md#streaming) textures and meshes or the chunks of a terrain that it needs are on their way, so a capture from a place that no view showed yet holds the detail of every tile. A plugin that still makes what belongs in the world asks for the same with [`holdLoading`](#scenes-of-plugins).
- The clouds and the shader of a sky stand at the moment in which the capture began, with the light that they give, though the world runs on, so the sky and the light on every surface pass from tile to tile without a step.
- The tiles start at multiples of 64 pixels, and the resolution scale of the camera rounds to a 64th, so the smaller images that effects such as bloom shrink a view into meet on whole pixels.
- An effect that reads farther than the band reads as far as the band in every tile. Ambient occlusion, contact shadows, the reflections and the global illumination of the screen and light shafts stop at 384 pixels, and bloom keeps the levels whose glow stays within them, 6 levels with a radius of 1.
- Lens flares lie along the line through the middle of the whole image, and each tile draws the part of each element that falls inside it. Since the depth around a light far from a tile lies outside it, a view of the whole image measures once what it sees of each light, and every tile fades the flares by that.

The answer of the capture lists every such change as a sentence, so an app can tell the person what a large capture draws differently from the screen. An effect of a plugin says what it changes through `getTileChanges`.

```lua
local async = require('async')
local graphics3d = require('haylen.graphics3d')

async.spawn(function()
    local shot = graphics3d.captureAsync(world, camera, {width = 16384, height = 9216}):await()
    print(shot.tiles .. ' tiles')
    for _, change in ipairs(shot.changes) do
        print(change)
    end
end)
```

### Panoramas

A panorama draws every direction around a camera into one image, such as a photo of virtual reality, a frame of a 360 degree video or the six faces of an environment map. The function `graphics3d.capturePanoramaAsync(world, camera, options)` draws it over the next frames through captures of views that each see a part of every direction, and joins their images on the task pool. Its `layout` is `'equirectangular'`, the default, an image twice as wide as it is high whose rows run from straight up to straight down and whose middle column looks where the camera looks, turning right toward its right edge, as the photos and videos of virtual reality take it, or `'cube'`, the six faces side by side in the order positive x, negative x, positive y, negative y, positive z and negative z of the axes of the camera, with the rows of each face from the top. Its `size` is the height of the image in pixels, 1024 by default.

One eye draws the six faces of a cube from the position of the camera. A camera with `stereo` draws a panorama for each eye, the left eye in the upper half and the right eye in the lower half, or the other way around with `swapEyes`, as the stereo photos and videos of virtual reality lay them out: each eye draws 24 slices around the horizon from its side of the middle of each slice, half the `eyeSeparation` away, so the depth holds all the way around, and both eyes share the faces straight up and down, into which the slices blend between 55 and 65 degrees above and below the horizon, where the depth fades out.

```lua
local async = require('async')
local graphics3d = require('haylen.graphics3d')

async.spawn(function()
    local photo = graphics3d.capturePanoramaAsync(world, camera, {size = 2048}):await()
    print(photo.image.width .. ' by ' .. photo.image.height)
    local eyes = graphics3d.newCamera({position = camera.position, stereo = {eyeSeparation = 0.064}})
    local video = graphics3d.capturePanoramaAsync(world, eyes, {size = 1920}):await()
    for _, change in ipairs(video.changes) do
        print(change)
    end
end)
```

Each view of a panorama draws 32 pixels past its part, so the effects that read around a pixel find what lies there, and the answer lists what the panorama draws differently from the screen, such as the automatic exposure of a camera, which the panorama leaves out so every direction shows the same light. A camera with an oblique plane or a background image raises a sentence, since a panorama looks in every direction.

### Vector images

A diagram, a manual or a printed page needs a picture that stays sharp at every size. The function `graphics3d.encodeSvgAsync(world, camera, options)` draws a view into an SVG image, made of shapes instead of pixels, and `graphics3d.writeSvgAsync(world, camera, path, options)` writes it into the storage of the app. Each triangle that the camera sees becomes a flat shape in the image, and the edges of the objects become lines.

```lua
local async = require('async')
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')

async.spawn(function()
    graphics3d.writeSvgAsync(world, camera, 'manual/step-3.svg', {
        width = 1200,
        height = 800,
        background = m.color('#FFFFFFFF'),
        edgeWidth = 1.5,
        edgeAngle = math.rad(25),
    }):await()
end)
```

The faces draw from the farthest to the nearest, and a face that passes through another one is cut where they meet, so what stands nearer always covers what stands farther. An edge has a line where two faces meet at `edgeAngle` or more, along the outline of an object and along the border of an open surface. An `edgeWidth` of `0` leaves the lines out.

A face takes the base color of its material, the tint of its instance, the colors of its vertices and the light that it gives off. It darkens as it turns away from a light behind the camera, above it and to its left, by the share that `shading` names, so the shape of an object reads on paper whatever lights the world holds. An unlit material keeps its color. A mesh shows with its first level of detail, in the pose of its skin and with its morph targets, and a skin that bends by dual quaternions bends by matrices. The [clip planes](materials.md#cutting-surfaces-with-planes) of the camera and of the materials cut the shapes too, so a manual shows the section of a machine, without the [caps](materials.md#caps) of the cut.

The image leaves out what flat shapes do not hold: textures, shadows, reflections, the effects of the camera, the sky, sprites, texts and clouds of splats. A material that blends shows with its alpha, and glass that lets light through shows as an opaque surface.

The meshes need their triangles in memory, so make them with the option `keepData` or load their models with it. A world with many triangles makes a large file, since each one that shows is a shape: a hundred thousand faces take many megabytes, so a drawing works best with simple meshes. One image holds up to 250,000 faces, counting the parts of the faces that others cut, and a view with more fails with a sentence that says so.

## Gaussian splats

A gaussian splat is a small soft ellipsoid of color, and a cloud of many of them draws a captured place or object as a photograph seen from any side, such as a room that a phone scanned or a statue that a capture rig photographed. A cloud is a `Splats3D`, which [`graphics3d.newSplats`](../lua-api/graphics3d.md#graphics3dnewsplatssplats-options) makes from the center, the rotation, the scale, the opacity and the spherical harmonics of each splat, which the asset type `splats3d` loads from a [file of splats](#files-of-splats), or which a [model](models.md#gaussian-splats-of-gltf) makes from the primitives of `KHR_gaussian_splatting` of a glTF file. The property `splats` of a mesh instance draws the cloud in its place, and [`graphics3d.setSplats`](../lua-api/graphics3d.md#graphics3dsetsplatscomponent-splats) gives it to the mesh component of a node.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local splats = graphics3d.newSplats({
    positions = {m.vec3(0, 1, 0), m.vec3(0.2, 1, 0)},
    rotations = {m.quat(0, 0, 0, 1), m.quat(0, 0, 0, 1)},
    scales = {m.vec3(0.05, 0.05, 0.05), m.vec3(0.05, 0.02, 0.05)},
    opacities = {1, 0.8},
    harmonics = {m.vec3(0.5, 0.2, 0.1), m.vec3(0.1, 0.4, 0.6)},
}, {label = 'Two splats'})
local cloud = world:add({mesh = splats.mesh, materials = {splats.material}})
cloud.splats = splats
```

Each splat draws as a quad that its vertex stage turns toward the camera. The stage reads the splat from three images of the cloud, projects the covariance of its gaussian onto the screen, adds a low-pass of 0.3 square pixels to it so a splat never gets thinner than a pixel, and stretches the quad along the axes of the ellipse to three standard deviations, where the fragment stage discards what lies outside. The color comes from the spherical harmonics of the splat up to degree 4, seen from the direction of the camera, plus one half, as `KHR_gaussian_splatting` defines it. The images keep a splat in 40 bytes, with its center in floats and its turn, size and first color in half floats, and each number of its higher harmonics in one byte, so a splat of degree 3 takes 88 bytes of the memory of the GPU instead of the 236 bytes of its floats, and one of degree 4 takes 112 bytes instead of 344.

The splats blend in the color space of the cloud, as the extension asks, because the tool that made the cloud fitted its colors and opacities to that blending. The clouds of a view draw into a layer of their own, tested against the depth of the surfaces in front of them, and the layer then covers the light of the view as one surface, which decodes a cloud whose `colorSpace` is `'srgb'` to linear light. Clouds of one color space that no other blended surface parts share one layer, so overlapping rooms of one capture cost one pass. The tint of the instance multiplies the colors of the cloud, the tone mapping and the effects of the view treat the cloud as light like everything else, the clouds take part in the reactive mask of the antialiasing, and a mask of an effect of the post chain covers a cloud by its opacity.

The splats draw from the farthest to the nearest, so each view orders each cloud that it draws whenever the camera or the cloud moves, and two views of one cloud, such as a split screen, each draw it in their own order. A device with compute programs sorts on the GPU, with the radix sort of the [algorithms over buffers](../graphics/shaders.md#algorithms-over-buffers) over 16 bits of the logarithm of the distance from the camera, which leaves out the splats outside the view and writes how many the draw takes, so the CPU does no work for a splat. Every other device sorts by the same keys on the workers of the task pool and sends the order to the GPU, which takes a few milliseconds of the workers for a million splats. An orthographic camera orders the splats by their depth along its direction, and a camera and a cloud that hold still sort nothing. A cloud holds at most 16,777,216 splats, or as many as the images of the device hold, and a device that samples no images of floats or of half floats fails to make a cloud with a sentence that says so.

### Files of splats

The tools that make clouds of splats write them as files of the compressed format SPZ, which take about a tenth of the bytes of the floats. A file with the extension `.spz` loads as the asset type `splats3d`, of any version of the format from 1 to 4. A worker thread unpacks the file and packs the images of the cloud, and the frame thread makes one image at a time, so a large capture arrives over a few frames and never holds one up.

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')

local statue = assets.load('scans/statue.spz')
graphics3d.setSplats(node:addComponent('mesh3d'), statue)
```

The files of SPZ keep their splats with `y` up and `z` toward the viewer, the axes of Haylen, so a statue stands upright as it loads. The option `axes = 'leftUpFront'` turns the splats halfway around `y`, into the axes that glTF gives the front of a model. The option `colorSpace = 'linear'` tells that the tool fitted the colors of the cloud in linear light, which the format does not record.

### Limits of clouds

A cloud draws no shadow and no outline, and its instance takes no batch, no copies and no materials, since its splats cover no surface. The splats write no depth, so the opaque surfaces of the view hide the splats behind them and the splats never hide each other by depth, and a blended surface draws before or after a whole cloud by its distance.

## Outlines

An outline is a line of a constant width around the silhouette of a mesh instance as a view sees it, such as the mark of a selected object, the item a player can pick up or a unit under the cursor. The property `outline` of an instance turns it on: `true` for a white line of 2 points, or a table of its `color`, its `width` in points of the screen, at most 32, and its `hiddenOpacity`, the share of its alpha where the instance lies behind other surfaces, `0.35` by default, so a selected unit behind a wall still shows faintly. That part takes a color of its own with `hiddenColor`, such as red for an enemy behind a wall. A `glow` lets the line fade out over up to 48 points past its width, and a `pulse` moves its light down and up again up to 3 times in a second, which holds still while the person asks the system for less motion. The outline keeps its width at every distance and every density of the screen, and it fades over one pixel at its outer side. An outline marks an instance for the person and gives no light, so the captures of reflection probes, of light probes and of a sky leave it out.

```lua
local graphics3d = require('haylen.graphics3d')

local crate = world:add({mesh = crateMesh, materials = {wood}, outline = true})
crate.outline = {color = {r = 1, g = 0.8, b = 0.2, a = 1}, width = 3, hiddenOpacity = 0}
crate.outline = {color = '#FF7FE0FF', hiddenColor = '#FFFF5A4A', hiddenOpacity = 1, glow = 10, pulse = 0.8}
crate.outline = nil
```

A model in a [node tree](nodes.md) takes its outline in one call for its root. The function [`graphics3d.setOutline`](../lua-api/graphics3d.md#graphics3dsetoutlinenode-outline) marks every mesh at a node and below it, and the outlines that touch on the screen join into one line around the whole model:

```lua
graphics3d.setOutline(ship, {color = '#FFFFC93C', width = 3})
```

A view draws its outlines in three steps. First the outlined instances draw a mask through the variant `outline` of the [surface contract](surfaces.md#variants), with the samples of the view and without the jitter of its antialiasing, so the line holds still and meets the smoothed edge of the instance. Each pixel of the mask holds the share that the instances cover, the share of it in sight, which the depth of the thin G-buffer decides with a tolerance of one percent of the distance, and the style of the outline. Then a search finds along each row of the mask the nearest covered pixel in sight and the nearest one hidden, within the widest outline of the view with its glow, and the edge finds along each column the nearest of those and draws the line over the destination of the view after its tone mapping, in the color of the nearest instance. The search and the edge cover only the part of the view that the outlined instances reach. An instance of the overlay queue keeps its outline in sight wherever it lies.

A view draws at most 16 different outlines in a frame, and a frame that asks for more fails with a sentence that says so, while every instance with the same values shares one. A view whose world has no outline draws none of these passes and keeps none of their images. Outlines need the features `outlines` and `screenEffects` in [`graphics3d.features`](#features-of-3d), and a device that samples no depth image of a view draws no outline and warns once.

## Passes

A pass draws the mesh instances of some layers once more with a material of its own, so a plugin or an app adds a look to many objects without touching them, such as a shell around everything of the layer `selected`, a glow over the units of a team or a silhouette that shows the player through walls. The function [`graphics3d.addPass`](../lua-api/graphics3d.md#graphics3daddpassname-pass-options) adds a pass to every view under a name, with its `material`, the `layers` of the instances it draws and its `point` of the frame. At the point `surfaces` the pass draws among the surfaces of the view, in the queue that the alpha mode of its material picks, so an opaque material hides what lies behind it and a blended one draws sorted with the other blended surfaces. At the point `overlay` the pass draws over every surface of the view without a test of depth, sorted from back to front, as the overlay queue does.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')

local kSelected = 8
local ghost = graphics3d.newMaterial({model = 'unlit', baseColor = m.color(0.3, 0.8, 1, 0.35), alphaMode = 'blend'})
local connection = graphics3d.addPass('throughWalls', {material = ghost, point = 'overlay', layers = kSelected}, {owner = self})
hero.layers = hero.layers | kSelected
```

Each submesh of an instance draws with the material of the pass in place of its own, with the mesh, the transform, the tint, the level of detail, the skin and the morphs of the instance. The draws of a pass cast no shadow and take no outline and no mask of the post chain, and the draws of a pass that share a mesh join in one draw as the draws of the instances do. A view takes the passes in the order of their names, and a blocked connection keeps every view from drawing its pass.

A pass that names `tags` draws only the submeshes whose material holds one of them, so one pass reaches the water of every model or the parts that a game marks as `outlined`, whatever layers their instances take.

```lua
local graphics3d = require('haylen.graphics3d')

local foam = graphics3d.newMaterial({model = 'unlit', baseColor = {1, 1, 1, 0.4}, alphaMode = 'blend', depthBias = 1})
local connection = graphics3d.addPass('foam', {material = foam, layers = 1, tags = {'water'}}, {owner = self})
```

## The order of the passes

Nothing of a view reaches the GPU while the app draws. The frame composer draws the whole frame once every hook ran, as the [frame composition](../graphics/rendering.md#frame-composition) describes, and 3D has this part in it:

1. **Prepare.** The renderer draws the [occluders](performance.md#occluders) of every view on the processor, picks the instances that show with their levels of detail and plans the lights and their shadows. Then it writes the lists of draws and makes the images that the views need.
2. **Views.** Each view draws after the passes of the [render graph](../graphics/rendering.md#the-render-graph), in the order the app asked for the views and the 2D canvases. What lights the views draws before the first one: the paths of a [lightmap that bakes while the app runs](lightmaps.md#baking-while-the-app-runs), and the environments, the [reflection probes](reflection-probes.md), the [volumes of voxels](post-processing.md#global-illumination-of-the-voxels) and the [grids of light probes](light-probes.md) that changed. After them, the cells of the [model atlases](model-atlases.md) that changed draw into their pages before the canvases that show them.
3. **Screen.** One pass puts the images of the views, the 2D canvases and the GUIs over each other by their `order`, and the outputs on other displays follow.
4. **Present.** The device presents the frame, and the XR plugin hands the images of the eyes to the runtime of the headset.

The passes of one view follow each other in the order of the groups of [a GPU capture](#the-frame-in-a-gpu-capture): the [culling on the GPU](performance.md#culling-on-the-gpu), the shadows, the volumetric fog, the G-buffer, the effects of the screen, the surfaces and the post chain. A step that a view does not need draws no pass. The [frame with 3D](../core/architecture.md#a-frame-with-3d) shows what runs before these passes, from the input to the hooks that draw.

This scene draws a map into a render target, the world on the screen and a frame over it. The passes of the map run first, since the app asks for it first, then those of the world, and the pass of the screen puts the world and the canvas together.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')

function Game:render()
    graphics.beginCapture(self.map)
    graphics3d.render(self.world, self.mapCamera)
    graphics.endCapture()

    graphics3d.render(self.world, self.camera)

    graphics2d.beginScreen()
    graphics2d.draw(self.map.texture, 1700, 220, {width = 360, height = 360})
end
```

## Debug drawings

A debug drawing shows what a system knows over the views of 3D while it is on, such as the navigation mesh and the paths of `navigation3d`, the bodies and contacts of `physics3d`, the [lights and shadows](lighting.md#seeing-lights-and-shadows) of `lights3d` and `shadows3d` or the targets that an app tracks. Each drawing has a name and drawers, and the renderer calls every drawer of a drawing that is on once for each view of the frame with the `DebugDraw3D` of that view. A drawer draws lines, boxes, spheres, circles, capsules, cylinders, cones, grids, axes and arrows in meters, and each line keeps its thickness in points of the screen at every distance, so a far box reads as clearly as a near one. It also draws labels of text at points of the world, such as the name of a unit or the state of a door. The drawings of 3D join the drawings of the debug plugin, so the key of the drawings, the console and [`debug.setDrawing`](../lua-api/debug.md#drawings) turn the drawings of 2D and 3D on together, by name. The function [`graphics3d.addDebugDrawer`](../lua-api/graphics3d.md#graphics3dadddebugdrawername-fn-options) adds a drawer in Lua, and `Renderer3D::addDebugDrawer` adds one in C++.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')

graphics3d.addDebugDrawer('sensors', function(draw)
    for _, sensor in ipairs(sensors) do
        draw:circle(sensor.position, m.vec3(0, 1, 0), sensor.range, m.color(0.2, 1, 0.4, 1))
        draw:line(sensor.position, sensor.target, m.color(1, 0.3, 0.2, 1), {thickness = 3, depthTest = false})
    end
end, {owner = self})
```

A plugin of any language adds a drawer through the service `haylen.debug.Drawings` of the plugin contract, which serves the canvases of 2D and the views of 3D alike. The drawer asks where it draws with `getDestination`, which answers `view` for a view of 3D. There every position is in meters, `setDepthTest` picks whether the surfaces hide the lines, a filled circle draws its edge, and circles and arcs face the camera. This drawer of a plugin in C++ outlines the goal of a level on the ground:

```cpp
class GoalDrawer final : public haylen::debug::DrawerProvider {
  public:
    void draw(haylen::debug::DebugDrawClient target) override {
        if (target.getDestination() != haylen::debug::DrawingDestination::View) {
            return;
        }

        const std::array<HaylenVec3, 4> corners{{{-1.0F, 0.0F, -1.0F}, {1.0F, 0.0F, -1.0F}, {1.0F, 0.0F, 1.0F}, {-1.0F, 0.0F, 1.0F}}};
        target.setDepthTest(false);
        target.drawOutline(corners, 2.0F * target.getUnitSize(), haylen::math::Color::white());
        target.drawText({0.0F, 0.0F, 0.0F}, "Goal", 14.0F, haylen::math::Color::white());
    }
};

// The plugin keeps the drawer, and the end of the owner removes it.
const HaylenHandle added = drawings.add("goals", drawer.getClient(), owner);
```

Code that knows what to show only at one moment, such as a ray that hit or a jump that failed, draws into [`graphics3d.debugDraw`](../lua-api/graphics3d.md#graphics3ddebugdraw), or `Renderer3D::getDebugDraw` in C++, from any update or callback and without a drawing to turn on. Its lines show in every view of the next frame, or for the seconds of the option `duration`.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')

local red = m.color(1, 0.3, 0.2, 1)
graphics3d.debugDraw:line(m.vec3(0, 1, 0), m.vec3(4, 1, 0), red, {duration = 3})
graphics3d.debugDraw:axes(m.compose({4, 1, 0}), 0.5, {duration = 3})
```

Besides lines and shapes, a debug drawing draws the objects of 3D: the reach of a light, what a camera sees, the bounds of an instance or of a node with everything below it, the bones of a pose with their names, the path of an animation, the normals and tangents of a mesh, and the boxes of an octree, a BVH or an AABB tree. In C++ the class `DebugShapes3D` draws them into any `DebugDraw3D`. The renderer brings the drawings `bounds3d`, `skeletons3d`, `cameras3d`, `paths3d` and `markers3d`, which draw the bounds of every mesh, the bones of every skinned mesh, the space of every camera component, the curve of every path and the place of every marker of the world of each view, besides those of the lights and shadows.

The lines draw unlit in one draw for each view, after the outlines and over the image of the view, through the camera without the jitter of its antialiasing, so they hold still. A line that tests its depth hides behind the surfaces in front of it, which needs the depth of the surfaces, so a line tests its depth only where the app keeps `screenEffects` or `transmission` in `graphics3d.features` and the device samples depth images, and otherwise draws over every surface, which the log says once. A line with `depthTest = false` always draws over every surface, as a marker that must stay in sight does. The renderer projects the point of each label of a view on the screen through its camera and hands the label to the debug plugin, which draws it centered above that point in the dark panel and the font of its windows, over every canvas and every surface. A label behind the camera or outside its view shows nothing, and a view into a render target shows no labels. Captures draw no debug drawing. A frame that draws as many lines as the frame before it allocates nothing.

## Depth

Each view has a depth image of its own, with the samples of its color. A view clears its depth and draws its opaque and masked surfaces with the depth test, so near surfaces hide far ones whatever order they were added in.

Depth follows the device, as the [coordinates guide](coordinates.md) explains. Where clip space runs from 0 to 1, a view draws reversed depth in a buffer of floats: the near plane at 1, the far plane at 0 and the test that keeps the greater depth. This keeps far surfaces apart. On a device whose clip space runs from -1 to 1, such as OpenGL without clip control, depth runs from the near plane to the far plane with the test that keeps the smaller depth, and a device without depth in floats draws into 24 bits of depth. A camera with logarithmic depth draws its surfaces through programs that write a depth that grows with the logarithm of the distance, as the [cameras guide](cameras.md#depth) explains.

## Occlusion of anchors

A view measures how much of each [anchor](anchors.md) of its camera that asks for occlusion it sees. The first view of the camera in a frame where an anchor, the camera or the world changed draws its thin G-buffer, and after its surfaces one small pass draws one texel for each anchor into an image of its own. Each texel compares the depth of the G-buffer around the point of the anchor with the depth of the point and keeps the share of the patch that lies in front of the surfaces, with a tolerance of one percent of the distance, so a label on a wall stays seen. A part of the patch outside the view or behind the camera is not seen. The image comes back from the GPU a frame or more later, and the fade of the anchors covers that wait. A frame where nothing changed draws no pass and reads nothing back, so it allocates nothing. A device that samples no depth image of a view measures nothing, warns once and keeps every anchor seen.

## The frame in a GPU capture

A [GPU capture](../tools/developer-tools.md#gpu-captures) shows the passes of each view in the debug group `haylen-view3d`, with a group for each step of the view inside it:

| Group | What its passes do |
| --- | --- |
| `haylen-culling3d` | Test the copies of large batches and runs, and draw the depth of the occluders with its pyramid, on a device that [culls on the GPU](performance.md#culling-on-the-gpu). |
| `haylen-shadows3d` | Draw the shadow tiles and the moments of the lights that cast shadows. |
| `haylen-fog3d` | Fill the grid of the [volumetric fog](fog.md#shafts-shadows-and-lamps-in-the-fog) of the view with its light, and gather it from the eye on. |
| `haylen-paths3d` | Follow the paths of a view that [traces them](path-tracing.md), and smooth its finished image. |
| `haylen-gbuffer3d` | Draw the thin G-buffer, the occlusion of anchors, the depth that the GPU simulates with, the masks of outlines and the masks of the effects of the lens. |
| `haylen-effects3d` | Run the effects of the screen, each in a group of its name, such as `ambientOcclusion`, and pick the [shading rates](#variable-rate-shading) of the tiles. The clouds [with a body](environment.md#clouds-with-a-body) march here in the group `haylen-cloudvolumes3d`. |
| `haylen-surfaces3d` | Light the surfaces of the view, then weigh and reveal its blended surfaces, and draw its surfaces without tone mapping. |
| `haylen-post3d` | Run the effects of the lens, each in a group of its name, such as `bloom`, then the antialiasing, the history, the exposure, the resolution scale and the display. |

The environments, the probes and the volumes of voxels draw in the group `haylen-environments3d` before the first view, a lightmap that bakes while the app runs follows its paths in the group `haylen-lightmap-bake3d`, the cells of a [model atlas](model-atlases.md) draw in the group `haylen-cells3d`, and the image of each view reaches the screen in the group `haylen-screen` of the frame. The groups follow the steps that draw in the frame, so a view without effects has no `haylen-effects3d`:

```lua
local async = require('async')
local debug = require('haylen.debug')

-- The debugger of the capture tool shows each view of the captured frame by its steps.
async.spawn(function()
    local capture, message = debug.captureGpuAsync({frames = 1}):await()
    print(capture and capture.path or message)
end)
```

## Parts of plugins

What lives in a render world besides its meshes, lights and decals is a part, a class that derives `graphics3d::RenderWorld3D::Part`, such as a sprite, a text or an emitter of particles. A part adds its mesh instances and lights to the world in `prepare`, before each frame draws, hears of the cameras in `see` and takes everything back in `leave`. A part whose surfaces show a view of their own, such as the water that mirrors the world, draws that view in `precede`, which hears each view with one eye right before it joins the frame. A C++ plugin adds parts of its own with `RenderWorld3D::addPart`, and the binding of its class calls `lua::RenderParts3D::add<T>`, so `world:add`, `world:remove` and the hits of rays take it in Lua as they take the parts of the engine.

## Plugins of any language

Plugins of every language that calls C reach the 3D graphics through services of the plugin contract, which the 3D graphics plugin provides. The services of [scenes of plugins](#scenes-of-plugins) draw meshes, models and lights of a plugin, and the ones below extend the renderer. `haylen.graphics3d.Materials3D` makes materials under an owner from the bytes of a surface shader or a raw shader, or with the standard surface and its base color, metal, roughness, light and alpha, and sets the uniforms of their shaders by name. `haylen.graphics3d.Parameters3D` sets the [parameters of the scene](surfaces.md#parameters-that-materials-share), which every material shares. `haylen.graphics3d.Passes3D` adds [passes](#passes) that draw with those materials, `haylen.graphics3d.ViewEffects3D` adds [effects of the screen](post-processing.md#effects-of-plugins-of-any-language), which draw on the [device of the app](../graphics/rhi.md#the-device-of-the-app), `haylen.graphics3d.PostEffects3D` adds [post materials](post-processing.md#post-materials) from the bytes of a shader with their stage and passes and sets their uniforms by name, and `haylen.graphics3d.ToneMappings3D` adds [tone mappings](post-processing.md#tone-mappings-of-an-app) from the bytes of a shader. `haylen.graphics3d.Antialiasings3D` adds antialiasing methods of plugins, such as the upscaler of a maker of GPUs, whose `render` receives the images of the light, the output, the depth, the motion, the automatic exposure, the reactive mask and the colors of a view as ids of `haylen.gpu.NativeInterop` with the jitter, the exposure, the matrices of the camera and the history of the view, as [the frame data of upscalers](#the-frame-data-of-upscalers) describes, records its work through the native scopes of that service and returns the image that holds the smooth light. `haylen.graphics3d.CameraControls3D` adds kinds of [camera control](cameras.md#controls-of-plugins), which apps make by their names. `haylen.graphics3d.BehaviorOperations3D` adds operations to the [behavior graphs](behaviors.md#plugins-of-any-language) of models. `haylen.graphics3d.PickSources3D` adds [sources of picks](gizmos.md#places-that-a-script-or-a-plugin-keeps), which place and move the instances of a plugin for the inspector. `haylen.graphics3d.GuiPanels3D` returns the surface of the [panel of a node](world-guis.md#on-nodes), where plugins mount GUIs. Each of those that add something takes a name, which a camera names in its effects, its chain, its tone mapping or its antialiasing as it names a built-in one, and an owner, whose end takes it out of the renderer. A shader that the renderer cannot run fails the call with the sentence that says why.

```cpp
#include "haylen/3d/graphics/PostEffects3DClient.hpp"

using haylen::graphics3d::PostEffects3DClient;

HaylenHandle addScanlines(const PostEffects3DClient& effects, std::span<const std::byte> package, HaylenOwner owner) {
    const HaylenHandle scanlines = effects.add("scanlines", {.shader = package, .stage = PostEffects3DClient::Stage::Display}, owner);
    const std::array<float, 1> strength{0.25F};
    effects.set(scanlines, "strength", strength);
    return scanlines;
}
```

### Scenes of plugins

A plugin builds a whole scene of 3D without a script. These services of the plugin contract make its parts, and `haylen.graphics.Textures` makes the textures of the materials:

| Service | What it does |
| --- | --- |
| `haylen.graphics3d.Meshes3D` | Makes meshes from the vertices and the indices of a plugin, changes those of dynamic meshes, and [joins meshes](#join-meshes-in-a-plugin) into one. |
| `haylen.graphics3d.Materials3D` | Makes materials and changes them while they draw. |
| `haylen.graphics3d.Models3D` | Makes models of meshes and materials or of the bytes of a glTF file, and places them in trees of nodes. |
| `haylen.graphics3d.RenderWorlds3D` | Makes render worlds, puts meshes, models and lights into them, and moves, changes and removes these. Holds the captures of a world while a plugin still fills it. |
| `haylen.graphics3d.Cameras3D` | Makes the cameras that views show a world through. |
| `haylen.graphics3d.Views3D` | Draws a render world with a camera into the screen or into a render target of `haylen.graphics.RenderTargets`, whose texture 2D, 3D and the UI show. |

This class of an engine part shows ships in a world of its own and moves all of them with one call:

```cpp
#include <array>
#include <span>

#include "haylen/3d/graphics/Cameras3DClient.hpp"
#include "haylen/3d/graphics/Meshes3DClient.hpp"
#include "haylen/3d/graphics/RenderWorlds3DClient.hpp"
#include "haylen/3d/graphics/Views3DClient.hpp"
#include "haylen/graphics/RenderTargetsClient.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/platform/DataViewsClient.hpp"

// A radar with ships of its own under its own light, which a plugin shows in a picture of 256 by 256 pixels.
class RadarView final {
  public:
    // The numbers of the place of one ship, its position and the quaternion of its rotation.
    using Place = std::array<float, 7>;

    RadarView(haylen::graphics3d::RenderWorlds3DClient value, haylen::platform::DataViewsClient memory, HaylenOwner holder) : worlds(value), views(memory), owner(holder) {
        world = worlds.create(owner, {});
        haylen::graphics3d::RenderWorlds3DClient::Light light = worlds.getDefaultLight();
        light.direction = {0.0F, -1.0F, -0.5F};
        worlds.addLight(world, light, owner);
        places = views.allocate(ships.size() * sizeof(Place));
    }

    // The mesh and the material come from "Meshes3D.create" and "Materials3D.create".
    void addShips(HaylenHandle mesh, HaylenHandle material) {
        haylen::graphics3d::RenderWorlds3DClient::Options options = worlds.getDefaults();
        options.materials = std::span(&material, 1);
        for (HaylenHandle& ship : ships) {
            ship = worlds.addMesh(world, mesh, haylen::math::Mat4::identity(), options, owner);
        }
    }

    // One call moves every ship, in every frame, without allocating.
    void move(std::span<const Place, 32> values) {
        views.write(places, 0, std::as_bytes(values));
        worlds.writeTransforms(ships, places);
    }

    // Runs as the plugin stops, since the view of the places has no owner.
    void stop() {
        views.release(places);
    }

    // Runs in a stage that draws, such as "haylen.stage.render", with a camera of "Cameras3D.create" and a target of "RenderTargets.create".
    void draw(const haylen::graphics3d::Views3DClient& renderer, HaylenHandle camera, HaylenHandle target) const {
        renderer.render(world, camera, {.target = target});
    }

  private:
    haylen::graphics3d::RenderWorlds3DClient worlds;
    haylen::platform::DataViewsClient views;
    HaylenOwner owner;
    HaylenHandle world = 0;
    varn_dataview* places = nullptr;
    std::array<HaylenHandle, 32> ships{};
};
```

These rules hold for all of them:

- **Owners.** Every object lives until it is released or removed, or until its owner ends. A call with a handle that ended fails with `stale` and a sentence. A model or a mesh that something still draws stays in memory until nothing does.
- **The world of a scene.** The method `getOfTree` answers the render world of a tree of 3D nodes, so the meshes of a plugin stand among the nodes of the app. An environment, a decal, a fog volume or a probe is a component of a node, which `haylen.nodes.Trees.addComponent` adds to that tree.
- **Options.** The methods `getDefaults` and `getDefaultLight` answer the values that the engine draws with, and a plugin changes the ones it cares about. A struct of zeros would hide an instance and turn a light off.
- **Moving.** The methods `writeTransforms`, with a position and a rotation for each instance, and `setTransforms`, with a matrix, move many instances in one call and allocate nothing. The engine checks every number before the first instance moves.
- **Loading.** A plugin that fills a world over several frames, such as with the tiles of a map that come from a server, calls `holdLoading` when it starts and `releaseLoading` with the handle of the hold once everything stands in the world. A [capture](#captures) that draws meanwhile waits for it, within the 128 frames of each of its tiles.
- **Scripts.** The method `getInstance` answers a mesh, a material, a model, a camera or a render world as the object that `haylen.graphics3d` knows, and `fromInstance` goes the other way. The object that a script hands over is valid only during the call, so a plugin that keeps it takes its handle there.
- **A lost device.** Meshes, materials and models come back with another GPU device by themselves. A mesh made with `discardContent` and the picture of a render target come back empty, as [textures of plugins](../graphics/rendering.md#textures-of-plugins-of-any-language) describe.

A plugin that loads a model format of its own hands its models out as the asset type `model3d`, as [objects of the engine from a plugin](../content/loading.md#objects-of-the-engine-from-a-plugin) describes.

#### Join meshes in a plugin

A house of 500 stones of different shapes costs up to 500 draws, although the stones share one material. The function `merge` of `haylen.graphics3d.Meshes3D` joins placed meshes into a new one on a worker thread and answers it in a callback. The `slots` of a part name the material slot that each of its slots takes in the new mesh, and the triangles that share a slot draw at once, as the [guide of meshes](meshes.md#join-many-pieces) explains. In the same call it welds the vertices that meet, simplifies the triangles and makes levels of detail, each only when the options ask for it. A field of 0 takes the default that the [reference](../reference/contract.md#haylengraphics3dmeshes3d) names. The parts need the option `keepData`, since the worker reads their vertices from memory. A part without `slots` takes slots of its own after those of the parts before it, and the levels of detail and the morph targets of the parts stay behind.

```cpp
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/Meshes3DClient.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/math/Mat4.hpp"

using Meshes = haylen::graphics3d::Meshes3DClient;

// Joins the stones of a wall into one mesh with two levels of detail, which draws at once since every stone takes slot 0.
void joinWall(const Meshes& meshes, std::span<const HaylenHandle> stones, std::span<const haylen::math::Mat4> places, HaylenOwner owner, std::function<void(HaylenHandle)> ready) {
    static constexpr std::array<std::uint32_t, 1> kStone{0};
    std::vector<HaylenGraphics3DMeshes3DMergePart> parts;
    for (std::size_t index = 0; index < stones.size(); ++index) {
        parts.push_back(Meshes::MergePart::toC({.mesh = stones[index], .transform = places[index], .slots = kStone}));
    }

    // clang-format off
    const HaylenCallback joined = haylen::core::ContractCallback::make<Meshes::Merged>([ready = std::move(ready)](const Meshes::Merged& wall) {
        if (wall.outcome == Meshes::Outcome::Failed) {
            throw std::runtime_error(std::string(wall.message));
        }

        ready(wall.mesh);
    });
    // clang-format on
    meshes.merge(parts, {.weld = true, .levels = 2, .label = "wall"}, owner, joined);
}
```

## From C++

`graphics3d::Graphics3DPlugin` runs `graphics3d::Renderer3D`, a `graphics::FrameSource` of the frame composer, as the [rendering guide](../graphics/rendering.md) of both dimensions explains, and provides it as the source-only service `haylen.graphics3d.Renderer3D`, which a plugin finds with `engine.getService<graphics3d::Renderer3D>()`.

<!-- example
extern std::shared_ptr<haylen::graphics3d::RenderWorld3D> world;
extern haylen::graphics3d::Camera3D camera;
struct MyScene {
    void render(haylen::core::Engine& engine);
};
-->
```cpp
#include "haylen/core/Engine.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"

void MyScene::render(haylen::core::Engine& engine) {
    haylen::graphics3d::Renderer3D& renderer = engine.getService<haylen::graphics3d::Renderer3D>();
    renderer.render(world, camera, {.order = 0});
}
```

The function `Renderer3D::render` takes the world as a `std::shared_ptr`, which the view keeps until the frame ends. The function `Renderer3D::addEffect` adds an effect of the screen under a name with an optional `core::Lifetime` of its owner and returns its `core::Connection`, whose blocking keeps the views from running the effect. The function `Renderer3D::getStats` returns the views, passes, draw calls, effects run, instances, culled instances, instances past their draw distances, instances drawn at a coarser level of detail, lights taken and cut, shadow tiles drawn and kept, pipeline changes and uploaded bytes of the last frame, and `Renderer3D::getLightBudget` returns the most lights of one view, which the key `lights` of the `graphics3d` section of `haylen.json` sets. The function `Renderer3D::capture` draws a capture with `Renderer3D::CaptureOptions` and hands a `core::Result` with a `Renderer3D::Capture` or its failure to its callback on the frame thread, which a `core::Lifetime` of its owner guards.

```cpp
renderer.capture(world, camera, {.width = 7680, .height = 4320}, [](const haylen::core::Result<haylen::graphics3d::Renderer3D::Capture>& capture) {
    if (!capture.isOk()) {
        haylen::core::Log::error("{}", capture.getFailure().message);
        return;
    }

    haylen::core::Log::info("The capture took {} tiles.", capture.getValue().tiles);
}, lifetimes.getLifetime());
```
