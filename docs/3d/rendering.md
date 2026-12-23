# 🎬 3D rendering

This guide explains how the 3D renderer draws a [render world](render-worlds.md) through a [camera](cameras.md): views and their place among the canvases of 2D, what a view skips, the lights it takes, the shadows it draws, the order of its draws, how surfaces reflect light, light and color, depth, what reaches the GPU and what a frame costs. The [`haylen.graphics3d` reference](../lua-api/graphics3d.md#views) lists the function and its options.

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

The shaders of 3D compile into many variants, one for each mix of what a surface reads, such as its textures, its vertex colors, its mask, its shadows and the light of the screen. An app declares the features of 3D it draws with in `graphics3d.features` of `haylen.json`, and it carries only the variants that those features need. An app without the key carries every variant, and an empty list leaves 3D out of the app, as the 2D samples and the templates declare.

```json
{
    "graphics3d": {
        "features": ["shadows", "materialTextures", "alphaMask"]
    }
}
```

| Feature | What it keeps |
| --- | --- |
| `alphaMask` | Surfaces that draw only where their alpha reaches the cutoff, and hashed alpha. |
| `contours` | The [contours](#contours) of materials, with the normals that meshes and models with hard edges keep for them. |
| `displayModels` | The [models](#models-of-a-material) `matcap`, `normal`, `depth` and `distance` and the [environment mapping](#environment-mapping) of unlit surfaces, whose normal textures and maps need `materialTextures` and `materialExtensions` too. |
| `logarithmicDepth` | Cameras that spread their depth by the logarithm of the distance. |
| `materialDisplacement` | The [displacement maps](#relief-details-and-baked-light) of materials, which move the vertices of a surface in every pass, with `materialExtensions` and, for lit materials, `materialTextures`. |
| `materialExtensions` | The [models](#models-of-a-material) `toon`, `hair` and `shadowOnly` and the layers of lit materials, the specular layer, the clear coat, the sheen, the thin film, the anisotropy, the diffuse transmission, the scatter of the transmission and the flakes, with their map textures and the tangents and second texture coordinates of their meshes, and the projections and stochastic tiling of textures, on meshes with texture coordinates and without them. |
| `materialTextures` | The metallic and roughness, normal, occlusion and emissive textures of lit materials, with the tangents of their meshes. |
| `morphTargets` | Meshes whose morph targets move their vertices on the GPU by the weights of their instances. |
| `outlines` | The [outlines](#outlines) of mesh instances and the [masks of effects](#masks-of-effects), which read the thin G-buffer, so an app that draws them declares `screenEffects` too. |
| `screenEffects` | The thin G-buffer, the motion of each pixel and the effects that read them: ambient occlusion, contact shadows, reflections and global illumination of the screen, and the occlusion of [anchors](anchors.md). |
| `shadows` | The shadows of lights, with the [shadows of transparent surfaces](#shadows-of-transparent-surfaces), and with `screenEffects` the [stencil volumes](#shadow-volumes) and [planar shadows](#planar-shadows). |
| `simpleModels` | The cheap [models](#models-of-a-material) `lambert` and `blinnPhong`, whose textures and maps need `materialTextures` and `materialExtensions` too. |
| `skinning` | Meshes whose joints bend their vertices on the GPU by the palettes of their instances. |
| `softShadows` | The `pcss`, `vsm` and `evsm` shadow filters of lights, with the `shadows` feature. |
| `stereoViews` | The views of the two eyes of an [XR session](../xr/rendering.md) drawn in passes of two views, on a device that draws several views at once: the world, the background of each eye with its depth, the logarithmic depth, the G-buffer that the effects of the screen, the soft surfaces, the outlines, the masks of the effects, the antialiasing and the effects of the lens read, the effects of the screen, the volumes and planar shadows of the lights, the soft surfaces, the weighted transparency, the transmissive surfaces with the copy of the light behind them, the light that blended surfaces add, the outlines, the masks of the effects, the depth test of debug drawings, the antialiasing, the effects of the lens, the display and the output, the automatic exposure, which both eyes share, and the resolution scale. Without it each eye draws in passes of its own. |
| `transmission` | Surfaces that let the light behind them through, with the depth of the thin G-buffer that they read, and the [caustics](#caustics) of their shadows. |
| `transparentViews` | The light that the blended surfaces of a view whose camera clears only its depth add to what lies behind the view, as [views over 2D](#views-and-2d-canvases) describe. |
| `vertexColors` | The colors of the vertices of meshes, and the [text of the world](billboards.md#text-in-the-world), whose letters carry their colors in their vertices. |
| `weightedTransparency` | Weighted blended transparency. |

Unlit and lit surfaces with their base color texture and their normals belong to every app that draws in 3D. The trail surface of [`haylen.particles3d`](../lua-api/particles3d.md) reads the tangents and the colors of its strip in every variant, so an app that draws trails declares `materialTextures` and `vertexColors`. A draw that needs a feature the list leaves out fails at its first draw with the sentence that names the feature to add, in Debug and Release alike, and never draws another variant. The function [`graphics3d.features`](../lua-api/graphics3d.md#graphics3dfeatures) returns the list. The command `haylen project inspect` shows the variants that an app keeps and their bytes, and `haylen app build` says once how many bytes an app that declares nothing would save.

The [surface shaders](surfaces.md) and [raw shaders](raw-shaders.md) of an app follow the same list: the tooling [compiles them](../graphics/shaders.md#compiling) without the variants of the features that the list leaves out, so a source that declares every variant of its library compiles only what the app draws with. An app with an empty list draws nothing in 3D, so the tooling compiles none of its surface and raw shaders, removes their packages from the import cache of the app and says so in a note, and the app carries none of them.

The shader packages of 3D are files of the package of the app, in the folder `haylen-shaders`, which the content tool writes from the full packages of the SDK for every build. The engine reads the header and the index of each package by range on the I/O pool once the app uses 3D, and never the whole file: when a script first requires `haylen.graphics3d`, or at the first view, group, capture or anchor of the renderer, so an app that never draws 3D reads none. Until the packages are read, views and captures draw nothing and the frame is incomplete, so the splash screen stays. The code of a program is read by range and decodes on the queue of preparations the first time a view draws with it, so no frame reads or decodes a package. A folder or a zip file that the desktop player, the headless player or the engine tests run from a path, and that holds no `haylen-shaders` of its own, plays with the full packages that the SDK keeps next to the players, while a built app always carries its own folder.

## The camera of the app

Every camera that [`graphics3d.newCamera`](../lua-api/graphics3d.md#graphics3dnewcameraoptions) makes starts from the camera of the `graphics3d` section of `haylen.json`, and its options then change it. The key `quality` picks a start for the whole app: `low` draws three quarters of the pixels of each view without [antialiasing](#antialiasing), for modest devices, `medium` smooths the edges of each frame with `fxaa`, and `high` gathers samples over the frames with `temporal`. The keys `antialiasing`, `samples`, `toneMapping` and `resolutionScale` then set one setting each, where `antialiasing` takes `null` for none. The 3D graphics plugin reads the section before any Lua runs and refuses an unknown key or a wrong value with a sentence that names the key.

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

A C++ app reads the same camera from `Graphics3DPlugin::getSettings().camera` and copies it into the cameras it makes.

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
- Depth. A target with a `depthFormat` that is not memoryless keeps the depth of the views that draw into it: each view writes the depth of its opaque and masked surfaces there after its light, through the projection of its camera, the first view of the frame into the target clears it, and the nearest surface of the views that cover a pixel keeps its depth. With `depthTexture`, a material reads it as `target.depthTexture` through a texture of the sample type `depth`, such as fog that thickens with the distance or a soft edge where water meets the shore.
- Samples. A target of several samples draws the image of each view into its samples, which resolve into its texture, so the edges of what the target shows stay smooth when a sprite scales it, and a depth that the target keeps resolves by its `depthResolve`.
- High dynamic range. A view whose camera writes `linear` colors with the tone mapping `'none'` keeps its light above 1 in a target of floats, such as `rgba16Float`, so a material that reads the target takes the light as it is, such as the bright sky that a reflection shows on wet ground.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local graphics3d = require('haylen.graphics3d')

local portrait = graphics.newRenderTarget(256, 256, {
    colors = {'rgba16Float'},
    filter = 'linear',
    depthFormat = 'depth32Float',
    depthTexture = true,
    samples = 4,
})
local studio = graphics3d.newCamera({outputColorSpace = 'linear', post = {toneMapping = 'none'}})
local frame = graphics3d.newMaterial({model = 'unlit', baseColorTexture = portrait.texture})

function scene:render()
    graphics.beginCapture(portrait)
    graphics3d.render(world, studio)
    graphics.endCapture()
    graphics3d.render(world, camera)
    graphics2d.beginScreen({order = 1})
    graphics2d.draw(portrait.texture, 16, 16, {pivotX = 0, pivotY = 0, scaleX = 0.5, scaleY = 0.5})
end
```

A view draws into an image of its own, and the capture takes it into the target once every view of the target drew, so a material that reads the target of its own view, such as a mirror that sees itself, shows what the target held in the frame before, and no pass samples the image it draws into. A material takes only the colors of a target, so a depth texture as the texture of a material raises `The base color texture of a material must hold colors, not the depth of a render target.`, and so does every other texture with its own name.

## Scene transitions of 3D

The 3D graphics plugin offers the scene manager three transitions that read the depth of the scenes: `depthBlend`, `depthWipe` and `depthDissolve`, which the [reference of `haylen.scene`](../lua-api/scene.md#effects-of-3d) lists. A change through one of them makes its outgoing and incoming images with a depth texture in the format of 3D views, so every 3D view that draws a scene into an image writes the depth of its opaque and masked surfaces there, as a view into any render target with depth does. The renderer keeps, for each image, the projection of the last view of the frame that drew into it and the nearest and the farthest distances of the bounds of the surfaces that its views drew. The transition turns the depth of each pixel into its distance along the camera through that projection and places it between those two distances, so the share runs from 0 at the nearest surface to 1 at the farthest one in every scene, whatever its size. A pixel where no surface drew, such as the sky, and an image that no 3D view filled, such as a scene of 2D, lie at 1 and come in last.

```lua
local scene = require('haylen.scene')

scene.replace(nextLevel, {effect = 'depthBlend', duration = 1.5, ease = 'cubicInOut'})
```

In C++, `graphics3d::SceneTransition3D` is the effect, which `core::TransitionEffect::getDepthFormat` lets ask the scene manager for images with depth, and `Renderer3D::drawTransition` draws a frame of it over the destination that is open, so a plugin that keeps its own images draws the same transitions between them.

## Pipelines that compile in the background

A graphics API makes a pipeline for every combination of a surface shader, its variant and the state of its draw, such as the faces it draws, its blending and the samples of the view. The pipelines of the surfaces of the views, of their depth, of their shadows, of their outlines and of their transparency [compile in the background](../graphics/rhi.md#objects) on Metal, WebGPU, Vulkan, Direct3D 12 and the OpenGL drivers that can. So the first frame of a scene starts every pipeline that its views need at once, and no frame waits for a compiler. A draw whose pipeline still compiles is skipped, and a view of a frame that skipped one shows nothing on its destination, keeps no light, exposure or depth from that frame and starts the history of its effects and its antialiasing over, so no frame shows a scene with a surface missing. A tile of the shadows whose casters waited draws again in the next frame, and a capture draws its step again. The 3D plugin marks such a frame incomplete and asks for the next one, so the splash screen stays until every pipeline is ready, and `isCompilingPipelines` of `graphics3d::Renderer3D` tells whether the last frame waited, from its end until the next frame draws. The statistics count the skipped draws as `waitingDraws3D`.

```cpp
// In the update of a scene, the views of the frame before still waited for their pipelines.
const graphics3d::Renderer3D& renderer = engine.getService<graphics3d::Renderer3D>();
if (renderer.isCompilingPipelines()) {
    core::Log::info("The 3D views wait for {} draws whose pipelines compile.", renderer.getStats().waitingDraws);
}
```

## What a view skips

A view draws only the instances that its camera can see. It skips the instances whose `visible` is `false` and those whose `layers` share no bit with the `layers` of the camera. Then it skips every instance whose sphere lies outside the frustum of the camera, the space between its near and far planes inside its edges. The [statistics](../tools/developer-tools.md#statistics) count the instances that a frame drew and those that the cameras could not see.

## Lights

A view lights its surfaces with the lights of its world that can reach what it sees, at most the light budget, the key `lights` of the `graphics3d` section of `haylen.json`, from 1 to 2048 and 1024 by default, which [`graphics3d.maxViewLights`](../lua-api/graphics3d.md#graphics3dmaxviewlights) returns. It skips the lights whose `visible` is `false`, and the point, spot and rectangle lights whose range, a sphere around their position, lies outside the frustum of its camera, since they cannot light anything it shows. When more lights remain than a view takes, it keeps the directional, ambient and hemisphere lights first, then the point, spot and rectangle lights that shine strongest at the camera, by their intensity, times the area of a rectangle, over the square of their distance from it, and cuts the rest. The [statistics](../tools/developer-tools.md#statistics) count the lights that the views of a frame took as `lights3D` and those they cut as `lightsCut3D`, so a scene that loses lights shows it.

A surface does not loop over every light of its view. The view splits what its camera sees into clusters, 16 tiles across its image by 9 down by 24 slices of depth that grow with the distance from the camera, and lists in each cluster the point, spot and rectangle lights whose spheres of light reach it. On the [modern tier](#tiers) of a device with compute, the job system finds the box of clusters that the sphere of each light reaches with the rest of the work of the view, and three dispatches of the compute programs of the shader package `clusters3d` list the lights of each cluster on the GPU before the passes of the frame: one counts the lights of each cluster, one places the list of each cluster after the one before it, and one writes each list. So only the boxes of the lights travel to the GPU, and the frame thread never walks the clusters. A device without compute lists them on the job system instead, and both list the same lights of each cluster in the same order. A surface then reads the directional, ambient and hemisphere lights and only the lights of its own cluster, so a hundred small lamps over a street cost each pixel the few lamps near it. The clusters reach as far as the farthest light reaches along the camera, and a surface beyond them takes no point or spot light. Each light takes 64 bytes, and each cluster lists its lights in 16 bits each. On the [modern tier](#tiers) the lights and the lists lie in [storage buffers](../graphics/rhi.md#storage-buffers), and on the portable tier, WebGL2 and OpenGL ES 3.0 among them, in one data image of floats that the surfaces read texel by texel, the table of [rectangle lights](render-worlds.md) in its first 8 rows, the samples of the [light profiles](render-worlds.md#light-profiles) of the world in the next 2 rows, the lights in the next 8 rows and the lists under them, two words of 32 bits to a texel as four halves of 16 bits. The table lies in a storage buffer of its own on the modern tier, and the samples of the profiles lie before the lights in their storage buffer, written only in a frame where the profiles of the world changed. So the lights, their lists and the table take one texture unit of a surface on the portable tier and none on the modern tier, which leaves the units for the shadows and the maps of materials. The [transmittance map](#shadows-of-transparent-surfaces) and the moments of the variance filters lie in two layers of one image over the shadow atlas, so they take one unit together. The largest lit surface, a transmissive one with every texture of its material, shadows with both soft filters, the light of the screen and the reflection cube of an [environment](lighting.md), reads 15 textures on the portable tier, and 16 with the texture array of the [layers of its material](#layers-of-materials), within the 16 texture units that WebGL2 promises. A view whose 2048 lights each reach every cluster still lists them in 3463 rows of 1024 words in a storage buffer and in 1750 rows of the data image, within the 2048 rows that every device holds. A view writes its lights and its lists only in a frame where its camera or its lights changed, and only the lights it took, so a still view sends them only once.

The GPU test `GpuRenderer3DTest.LightsEveryPixelWithTheLampsOfAGridThroughItsClusters` lights a floor with 256 lamps on the points of a grid of 10 by 10 by 10 and checks that every pixel takes the light of every lamp that reaches it, on every graphics API, and `GpuRenderer3DTest.ListsTheLightsOfClustersOnTheGpuAsTheCpuDoes` checks that the compute programs list the words of the CPU to the bit on every graphics API with compute. The row `lights-1000 turning` of the render benchmark lists the clusters again in every frame, and the rows of the light clusters of the `algorithm` benchmark show the work that compute takes off the CPU. The row `lights-1000` of the [render benchmark](../tools/benchmarks.md) draws 768 boxes under 1000 lamps that the view takes all of. On Mesa lavapipe, the Vulkan rasterizer of the CPU, on a shared Linux machine of 16 cores, a frame of that row took from 143 to 224 ms of GPU time with all 1000 lamps, while the same boxes under the sun alone took from 50 to 93 ms, as the load of the machine changed between the runs.

## Shadows

A view draws the shadows of its lights that cast them into tiles of one shadow atlas, a depth image of 4096 by 2048 texels, half of that on a device whose images are smaller. Each tile holds the depth of the casters as a light sees them, and a lit surface compares its own depth with it to know whether the light reaches it.

- The first directional light of a view that casts shadows takes its cascades in the left half of the atlas, each a tile of 1024 by 1024 texels. The cascades split the view from its near plane to the shadow distance of the light, the near ones short and the far ones long, so the shadows close to the camera keep their detail. Each cascade covers its part of the view only where what the view holds lies: inside the square of the sphere around that part, whose size stays the same as the camera turns, each side of the cascade shrinks to the rectangle where the part of the view meets the boxes of the instances that the camera sees, in whole steps of the fourth root of 2, and the rectangle moves by whole texels, so the edges of the shadows hold still while the camera moves. A cascade over a town under a low sun, whose part of the view reaches far above the roofs, then spends its texels on the town, so the long shadows of a low sun keep their detail. The depth of a cascade still reaches back to every caster between the light and its part of the view, wherever it stands. The last tenth of each cascade blends into the next one, and the last tenth of the shadow distance fades to full light.
- Each spot light that casts shadows takes a square tile in the right half of the atlas through a perspective as wide as its cone, and each point light takes six of them, the faces of a cube around it, each a perspective of a right angle. The side of a tile follows how much of the screen the light covers: the diameter in pixels of the sphere that its light reaches, as the view sees it, rounded up to a power of 2 from 64 texels up to 1024 for a spot light and 512 for a face of a point light, half of each on a device whose images are smaller. A light whose sphere holds the camera takes the largest tile. A tile keeps its side until the light covers 15 percent more than it or less than half of it, so a light that moves a little never resizes its tile. While the tiles cover more than the right half, the largest of them halves, so the lights that the views see largest give up texels first. A view shadows up to 128 tiles, such as 100 spot lights, or 21 point lights and 2 spot lights.

Other lights that ask for shadows, such as a second directional light or a light past the last free tile, light the view without them. A surface first reads nine depths of the tile around its point to find the casters in front of it. A point without a caster in reach takes all the light at once. Otherwise the mean distance of those casters from the point and the size of the source of the light give the penumbra by similar triangles, so a shadow is sharp where its caster meets the surface and softens away from it, as a real light casts it. At the contact the surface takes one comparison of depths of the GPU, the blend of the comparisons of four texels, an edge about one texel wide. As the penumbra widens, that comparison blends into nine of them weighted into a tent five texels wide around the point, so the edge fades over its texels as a soft penumbra and never shows their steps. A light whose source has no size casts the sharp edge at any distance. The atlas takes a depth format whose comparisons the device blends, which every graphics API of the engine has. Before it looks, each point moves toward the light by the `shadowBias` of the light, in texels, and each lookup compares the depth that the plane of the surface has at its own place in the tile, from the slope of that plane as the light sees it, so a surface at any angle to the light never shadows itself inside the tent. The lookups also move along the normal of the surface by half a texel times the `shadowNormalBias`, which grows with the sine of the angle between the surface and the light, for a curved surface that leaves its plane inside the tent, while the depth they compare stays where the point is. So a shadow keeps the length that its caster gives it, even under a sun a few degrees above the horizon, and a surface that faces the light keeps its shadows right at the objects that cast them. A spot or point light measures its texels at the distance of each point, so its tiles take the same filter and biases in their own texels.

The atlas keeps the tile of each spot and point light from frame to frame and draws it again only when what it shows changes: a caster in it that moves, appears, leaves, changes its mesh or its material or stops casting, a light that moves, turns, changes its cone, its range, its filter or its blur, or a tile that takes another side or another place. A change that the tile does not show, such as the color or the intensity of the light, draws nothing, and no timer ever draws a tile again. Every view of a world shares the tiles of its lights, at the side that the view that sees the light largest asks for. So a hundred spot lights over a still scene cost their tiles once, and a frame then draws only the tiles of the lights whose casters move. The cascades of the sun follow the camera, so they draw in every frame.

The frame thread draws the tiles that changed in one pass before the first view, clearing each tile before its casters draw, and the cascades of each view in one pass right before the view, so every view reuses one atlas. The views choose their tiles and their casters on the job system with the rest of their work, and the [statistics](../tools/developer-tools.md#statistics) count the tiles that a frame drew as `shadowTiles3D` and the tiles that the atlas kept without a draw as `shadowTilesCached3D`. A device that samples no depth image draws its views without shadows and says so once in the log.

### Shadow filters

Each light picks the filter of its shadows in `shadowFilter`, and each filter is a variant of the programs of the views, so a view pays only for the filters of the lights it takes. The soft filters need the `softShadows` feature of `graphics3d.features`.

| Filter | What it draws | What it costs |
| --- | --- | --- |
| `pcf` | The percentage-closer filter above: an edge about a texel wide where the caster meets the surface, which widens with the size of the source of the light to the tent of nine blended comparisons, a few texels of its tile, away from the caster. | A search of nine depths for each point, then one comparison at a contact or the nine of the tent, and none where no caster is in reach. The default. |
| `pcss` | Percentage-closer soft shadows: an edge that starts sharp where the caster meets the surface, as with `pcf`, and keeps softening past the tent as the surface gets farther from the caster, as wide as a light of a large size casts it. | A search of 16 lookups for the casters around the point, then 16 comparisons over the penumbra, turned by a noise of the pixel so the steps of the disk blur away. |
| `vsm` | Variance shadow maps: the tile keeps the mean and the mean square of the depths, blurred by `shadowBlur` texels, and a surface takes the light that the bound of Chebyshev gives for its depth, an even soft edge of any width. | One blended lookup for each point, and two passes of blur for each tile that draws. |
| `evsm` | Exponential variance shadow maps: the moments of depths warped by an exponential up and down, which let less light leak where casters stand over each other than `vsm` does. | As `vsm`, with four moments in place of two. |

The size of the source of the light sets the penumbra of `pcf` and `pcss`: `sourceRadius` in meters for spot and point lights, 0.05 by default, and `sourceAngle` in radians for a directional light, 0.0093 by default, the size of the sun in the sky. A size of 0 casts hard shadows. The variance filters keep their moments in an image of half floats that lies over the atlas at half its size, which they draw into and blend between texels. The `vsm` filter keeps each of its two moments in two half floats, the half float nearest to it and what that half float misses, since its variance is the small difference of two close moments, which one half float would lose over the depth of a cascade. The `evsm` filter warps its depths into moments far apart, which half floats hold as they are. A device that draws into no image of half floats that it also filters draws the lights of those filters with `pcf` and says so once in the log.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local nodes = require('haylen.nodes')

local nodesWorld = nodes.newWorld()
local world = graphics3d.renderWorld(nodesWorld)
world:addLight({type = 'spot', intensity = 40, range = 8, position = m.vec3(0, 3.5, 0), castsShadows = true, shadowFilter = 'pcss', sourceRadius = 0.1})
world:addLight({type = 'directional', direction = m.vec3(-1, -2, -0.5), castsShadows = true, shadowFilter = 'vsm', shadowBlur = 3})
```

### Shadows of transparent surfaces

Glass, water, a window of colored glass and smoke let some of the light through, so their shadows are lighter than the shadow of a wall and take their color. The atlas has a transmittance map next to it, an image of half floats at half its size with the same tiles, which holds for every texel the share of each color of the light that the transparent casters in front of it let through and the depth of the nearest of them. A blended surface lets through the share of the light that its alpha leaves uncovered, and a lit surface with `transmission` above 0 lets through its transmission tinted by its base color, less what its metallic share and its reflection at a head-on view keep back, and dimmed by its `attenuationColor` over its `thickness` when its refraction is not `'thin'`. So a red glass casts a red shadow, a clear glass a pale one, smoke a soft gray one and a window of half alpha half a shadow. The casters of a tile multiply what they let through, so two panes of glass let through less than one, and their order does not matter.

Opaque, masked and hashed surfaces still cast their depth into the atlas, which no light passes, and a transparent surface casts nothing there, so a lit surface takes the light that the atlas gives it and then the share of the transmittance map, but only where the surface lies behind the transparent casters, so the glass never tints itself or what stands in front of it. Each tile of a light draws the map only when transparent casters stand in it, and a tile without them reads nothing more. The shadows of opaque casters keep the filter of their light, and the map gives the edges of transparent casters a blend of four of its texels. A material with `overlay` casts nothing. A device that draws into no image of half floats that it also blends casts the shadows of transmissive surfaces as opaque ones and those of blended surfaces not at all, and says so once in the log.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local nodes = require('haylen.nodes')

local nodesWorld = nodes.newWorld()
local world = graphics3d.renderWorld(nodesWorld)
world:addLight({type = 'directional', direction = m.vec3(-1, -2, -0.5), castsShadows = true})
local redGlass = graphics3d.newMaterial({baseColor = {r = 1, g = 0.2, b = 0.2, a = 1}, transmission = 1, roughness = 0.05})
local smoke = graphics3d.newMaterial({model = 'unlit', baseColor = {r = 0.5, g = 0.5, b = 0.5, a = 0.4}, alphaMode = 'blend'})
```

### Caustics

A glass ball, a lens or a bottle of water bends the light that crosses it, so the light gathers into bright lines and spots on the table behind it. These bright patterns are caustics. A material with `caustics` set to `true` focuses the light that it lets through this way, on the modern tier of the [tiers](#tiers). When its transparent casters draw the transmittance map, each pixel bends the ray of the light into the volume by the `ior` of the material at the normal of the surface, carries the narrow beam that the pixel takes to the depth that the atlas keeps behind it, and compares the size of that beam with the size of the straight one. Where the bent rays meet, the beam narrows and the share of light in the map rises above 1, so the shadow of the glass turns brighter than the light around it. Where the rays part, the share falls. A beam focuses at most 8 times, because the rays of a light of real size never meet at one point.

Only a volume bends the light, so a material with the refraction `'thin'` or a `thickness` of 0 focuses nothing, and the normals of the mesh shape the caustics, so a smooth sphere gathers the light into one spot and a faceted one into a pattern of facets. The caustics read the depth behind the glass from the tile of the light: the depths of the atlas, or for the lights whose shadow filter keeps moments, `'vsm'` and `'evsm'`, the first moment of the tile before its blur, which is the mean depth of what lies behind each pixel. The portable tier tints the shadows without focusing them and says so once in the log. The caustics draw through caster variants of their own, which the feature `transmission` of `graphics3d.features` keeps, so a material without `caustics` pays nothing for them.

```lua
local graphics3d = require('haylen.graphics3d')

local lens = graphics3d.newMaterial({transmission = 1, ior = 1.5, roughness = 0, refraction = 'sphere', thickness = 0.2, caustics = true})
local ball = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 0.2, widthSegments = 48, heightSegments = 24}))
```

### Shadow intensity

A shadow of a real light is rarely black, since the sky and the walls around it light what it hides. The `shadowIntensity` of a light says how much of its light its shadows hold back, from 1, the default, which holds back all the light that a caster blocks, to 0, which casts no shadow at all. A value between them lets that share of the light through, so the sun of an overcast day casts soft gray shadows at 0.6 while the fill light of a stage keeps its shadows at 0.3 and never doubles the shadow of the key light. The intensity weighs the shadows of the shadow map, the transmittance map, the stencil volumes, the planar shadows and the contact shadows of the light alike, and a change of it draws no tile of the atlas again.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local nodes = require('haylen.nodes')

local world = graphics3d.renderWorld(nodes.newWorld())
world:addLight({type = 'directional', direction = m.vec3(-1, -2, -0.5), castsShadows = true, shadowIntensity = 0.6})
local fill = world:addLight({type = 'spot', intensity = 20, position = m.vec3(3, 4, 2), direction = m.vec3(-1, -1, -0.5), range = 12, castsShadows = true})
fill.shadowIntensity = 0.3
```

### Shadow casting

Each surface casts the shadows of the lights through the faces that its material names in `shadowFaces`. The default `'auto'` takes the faces that the surface draws, the front faces alone or both faces of a material that is `doubleSided`. The value `'back'` casts from the back faces alone, so a mesh closed on every side casts from the side that faces away from the light, and its lit side never shadows itself however small the biases are. The value `'both'` casts from both faces of a surface that draws only one, such as a roof whose underside the sun sees from below, and `'front'` casts from the front faces of a surface that draws both, such as a leaf that should cast the thin shadow of one side.

An instance with `shadowOnly` draws in no view and casts its shadows as any instance does, while its `castsShadows` is `true`. A character seen from its own eyes keeps the shadow of its body without its body in the way of the camera, and a simple shape stands in for the shadow of a detailed one that casts none. A ray of `world:raycast` reaches a shadow only instance only when it asks for hidden instances.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local nodes = require('haylen.nodes')

local world = graphics3d.renderWorld(nodes.newWorld())
local roof = graphics3d.newMaterial({baseColor = {r = 0.6, g = 0.3, b = 0.2, a = 1}, shadowFaces = 'both'})
local body = world:add({mesh = graphics3d.newMesh(graphics3d.primitives.capsule({radius = 0.3, height = 1.8})), materials = {graphics3d.newMaterial()}, shadowOnly = true})
```

### Shadow volumes

The `shadowMethod` of a directional, spot or point light picks how it casts its shadows. The default `'map'` draws them through the shadow atlas, soft by the filters above, and two other methods draw hard shadows without the atlas. They take no tile of it and suit a scene that wants sharp shadows at any distance, such as the shadows of a stylized game or of a strong lamp in a dark room.

A light whose method is `'volume'` casts stencil volumes, which give shadows exact to the pixel on every surface, at any distance and with no bias. Only the meshes made with the option `shadowVolume` cast them, since a volume needs a mesh closed on every side, whose every edge joins two triangles that face out. A mesh keeps its shadow volume when it is made: a copy of each triangle with its normal and a thin quad along each edge. Each frame the view draws the volume of each instance that casts shadows, whose faces that look away from the light move away from it, as far as the range of a spot or point light or the `shadowDistance` of a directional light, so the volume holds the space that the mesh hides from the light. The view counts in a stencil image the faces of the volumes that lie behind the surface of each pixel, its back faces up and its front faces down, so a pixel whose count is not 0 lies inside a volume, wherever the camera stands, inside a volume too. That stencil image holds the depth of the G-buffer of the view, which a view with such a light draws. A dynamic, skinned or morphed mesh keeps no shadow volume, since its vertices move after it is made, and its instances cast no volume.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local nodes = require('haylen.nodes')

local world = graphics3d.renderWorld(nodes.newWorld())
local crate = graphics3d.newMesh(graphics3d.primitives.box(), {shadowVolume = true})
world:add({mesh = crate, materials = {graphics3d.newMaterial()}, transform = m.compose({0, 0.5, 0})})
world:addLight({type = 'point', intensity = 80, position = m.vec3(1, 3, 1), range = 12, castsShadows = true, shadowMethod = 'volume'})
```

### Planar shadows

A light whose method is `'planar'` flattens every caster onto its `shadowPlane` along the lines from the light and marks the pixels that the flattened casters cover. Only the pixels whose surface lies on that plane take the shadow, so planar shadows fall on a floor or a table and on nothing else, which makes them the cheapest shadows of all, with no mesh to prepare: a skinned or morphed caster casts the shadow of its pose. The front side of the plane faces the light, and a caster that stands under the plane casts nothing that a person would expect, so the plane lies under the casters, such as the ground under a character.

Volumes and planar shadows hold back the direct light of their light through a channel of the occlusion image of the view, which they share with the [contact shadows](#contact-shadows). So a view gives them to its first three lights that take such a channel, and a light that also asks for contact shadows keeps both in its one channel. They need the features `shadows` and `screenEffects` of `graphics3d.features`, and a device that draws no depth image with a stencil casts none of them and says so once in the log. The shadows of transparent surfaces and the filters of the atlas belong to shadow maps alone.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local nodes = require('haylen.nodes')

local world = graphics3d.renderWorld(nodes.newWorld())
world:addLight({type = 'directional', direction = m.vec3(-0.5, -2, -0.3), castsShadows = true, shadowMethod = 'planar', shadowPlane = m.plane3d(m.up(), 0)})
```

## The order of the draws

A view draws each submesh of each instance with the material of its slot, in five queues:

| Queue | What draws | Order |
| --- | --- | --- |
| Opaque | `alphaMode = 'opaque'` | By pipeline, material and mesh, then from front to back. |
| Masked | `alphaMode = 'mask'` or `'hashed'` | The same as the opaque queue. |
| Sky | The background image of a camera that clears to `'image'`, or the background of the environment of one that clears to `'environment'` | One draw at the farthest depth. |
| Blended | `alphaMode = 'blend'` | From back to front, by instance. |
| Overlay | `overlay = true`, whatever the alpha mode | From back to front, over everything. |

Opaque and masked surfaces sort by their pipeline first, so a view changes its pipeline as seldom as it can, and then near surfaces draw first, so the depth test skips the work of what they hide. The sky queue draws only where no surface lies, since it tests the farthest depth, so a background costs only the pixels it shows. Blended surfaces draw next, from the farthest to the nearest, since each one mixes with what lies behind it. They sort by the distance of their instance alone, so every submesh of an instance draws together in the order of its submeshes, and instances at the same distance keep one order for as long as they live, whatever other instances come and go, so overlapping glass never flickers from one frame to the next. A blended surface writes no depth by default, so it never hides a blended surface behind it, as the section on [transparency](#transparency) explains.

Opaque and masked instances that share a submesh, a mesh and a material draw together in one instanced draw, with no change to the app. The sort leaves them next to each other, and the view gathers their records into a stream of its own in the order of the sort, so the draw keeps their order from front to back. A meadow of twenty thousand toys of three meshes and three materials therefore costs a few draws instead of one for each toy, and the shadows gather their casters the same way. The view sends its stream to the GPU again only in a frame whose draws or instances changed. On the [modern tier](#tiers) the records of the instances, 132 bytes each, lie in a storage buffer of the world that takes only the records that changed, and the stream of a view holds only the index of each record, 4 bytes, so a frame whose draws change sends 4 bytes for each instance of a run instead of its record, as the row of the 4000 moving toys of the [render benchmark](../tools/benchmarks.md) measures. On the portable tier the stream holds the records themselves, which the vertex stage reads as attributes that step once for each instance. Blended instances keep one draw each, since each one mixes with what lies behind it in the order of their distance, and the instance of a [batch](surfaces.md#batches) keeps the one draw of its copies. The [statistics](../tools/developer-tools.md#statistics) count the draw calls of each frame as `drawCalls`.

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

The pipeline of a submesh follows its mesh and its material: whether the view draws shadows, whether the mesh has normals, tangents, texture coordinates and colors of its vertices, how its vertices lie in its buffers, the size of its indices, and whether the material is lit and has a base color texture, other textures, a mask and two sides. A lit material with any texture past its base color draws with a program that reads all four of them, and takes a white texture, which changes nothing, for each one it lacks, so a set of models with different textures still shares one pipeline. The textures of a material reach a mesh without texture coordinates only along its [projection](#textures-along-the-world), and a material that reads them along the texture coordinates draws such a mesh with its colors and values alone. A material with `doubleSided` draws the back faces too, and every other surface draws only the faces whose corners run counter-clockwise as the camera sees them.

### Render state

A material sets how its surfaces meet the image and the depth of a view, as a shader of a material would in a pipeline of its own. Its `blend` lays a blended surface over what lies behind it in one of the common ways, or by a `blendEquation` of its own, its `depthTest` picks which depth lets a point draw, its `depthBias` and `depthBiasSlope` move it toward the camera so it wins over the surface it lies on, its `colorWrite` picks the channels it writes, and its `renderOrder` draws it before or after the other surfaces of its queue. A surface that draws with a render state of its own takes pipelines of its own, which compile in the background as every other pipeline does, and a blended surface whose render state is not the default draws sorted from back to front, never through weighted transparency. The test and the bias of the depth also hold in the depth prepass and the G-buffer, so the depth they write is the depth that the color pass tests, while the shadows keep their own biases.

```lua
local graphics3d = require('haylen.graphics3d')

local glow = graphics3d.newMaterial({model = 'unlit', baseColor = {1, 0.6, 0.2, 0.5}, alphaMode = 'blend', blend = 'additive', dither = true})
local road = graphics3d.newMaterial({baseColor = {0.2, 0.2, 0.22, 1}, depthBias = 2, depthBiasSlope = 1, renderOrder = 1})
local hidden = graphics3d.newMaterial({colorWrite = {red = false, green = false, blue = false, alpha = false}, renderOrder = -1})
local gem = graphics3d.newMaterial({baseColor = {0.3, 0.8, 0.9, 1}, flatShading = true, tags = {'outlined'}})
```

## Transparency

A surface shows what lies behind it in one of three ways, which its `alphaMode` picks. A masked surface cuts its alpha against `alphaCutoff`, as leaves and fences do. A hashed surface draws each point where its alpha passes a threshold of noise, so the share of its points that draws follows its alpha. A blended surface mixes its color with what lies behind it by its alpha, as glass and smoke do. Masked and hashed surfaces write their depth and draw in any order, so they cost no more than opaque ones, cast shadows and reach the effects of the screen. Blended surfaces sort from back to front, draw after the sky and cast the lighter [shadows of transparent surfaces](#shadows-of-transparent-surfaces).

| Mode | Edges | Order | Best for |
| --- | --- | --- | --- |
| `'mask'` | Hard, smoothed by the samples of the view. | Any. | Leaves, fences, grass and cut cloth. |
| `'hashed'` | A grain of noise, which temporal antialiasing averages. | Any. | Hair, fur, fading leaves and objects that fade in or out among others. |
| `'blend'` | Smooth. | From back to front. | Glass, water, smoke and windows. |

### Alpha to coverage

A view with several samples in each pixel turns the alpha of a masked surface into the share of the samples of each pixel that it covers, which is alpha to coverage. The alpha is sharpened to a step one pixel wide at the cutoff, so the inside of the surface stays solid and only the pixels on its cut edge take a share. Each sample it covers takes its color and its depth, so the cut edge mixes with what lies behind it in any order, as the edges of triangles do. The [smooth edges](#smooth-edges) section explains the samples.

### Hashed alpha

A hashed surface draws a point where its alpha reaches the noise there, so a surface of alpha 0.3 covers about 3 points of every 10, each fully, with its depth. In a view without temporal antialiasing, the noise stays on the surface, in grains about one pixel wide at every distance, so the pattern holds still on a still surface and moves with a moving one. In a view whose antialiasing gathers frames, such as `'temporal'`, the noise spreads evenly over the pixels of the screen and turns every frame over a cycle of 64 frames, in which every pixel meets each of 64 evenly spaced thresholds once. So every few pixels hold about the share of the alpha in every frame, and the 64 frames average into the alpha in every pixel, which a still view keeps once it gathered them. A hashed caster casts against the noise of the texels of the shadows instead, which spreads its thresholds evenly over every few texels, so the filter of the shadows gathers them into a shade of the share of the alpha. The noise turns every frame in a view whose antialiasing gathers frames, so the shadow of a still view gathers into a clean shade.

```lua
local hair = graphics3d.newMaterial({baseColor = {r = 0.3, g = 0.2, b = 0.1, a = 0.6}, alphaMode = 'hashed', doubleSided = true})
camera.antialiasing = 'temporal'
```

### Distance fade

A material fades its standard surface with the distance from the camera between `fadeStart` and `fadeEnd`, in meters. The surface is whole at the start and gone at the end, and its alpha falls evenly between them. A start below the end fades the surface as it goes away, as grass and small rocks far from the camera do before they stop drawing. A start past the end fades it as it comes near, as a wall or a branch between the camera and a character does. The fade lowers the alpha, so a material that fades takes the alpha mode `'hashed'`, which keeps its depth and its shadows and dithers the share of its points, or `'blend'`. A surface shader of a material of its own reads the distance from its camera itself, so only the standard surface takes the fade.

```lua
local grass = graphics3d.newMaterial({baseColor = {r = 0.35, g = 0.6, b = 0.2, a = 1}, alphaMode = 'hashed', fadeStart = 40, fadeEnd = 55})
local wall = graphics3d.newMaterial({alphaMode = 'hashed', fadeStart = 3, fadeEnd = 1})
```

### Depth of transparent surfaces

The `depthWrite` of a material says whether its surface writes its depth, which hides what draws after it behind it:

| Policy | What it does |
| --- | --- |
| `'auto'` | Every surface writes its depth but a blended one. This is the default. |
| `'always'` | The surface writes its depth, also when it blends, so blended surfaces behind it that draw later do not show through. |
| `'never'` | The surface writes no depth, also when it is opaque, so whatever draws after it covers it, as a backdrop does. |
| `'prepass'` | A blended surface draws its depth first and then its color only where that depth is its own, so only its nearest layer shows, as a solid object that fades out does. Other surfaces write their depth as with `'always'`. |

An object made of overlapping parts, such as a character, looks wrong when it fades as a plain blended surface, since its far parts show through its near ones. With `'prepass'`, it fades as one solid shape.

```lua
local ghost = graphics3d.newMaterial({baseColor = {r = 1, g = 1, b = 1, a = 0.4}, alphaMode = 'blend', depthWrite = 'prepass'})
```

### Weighted transparency

Sorting draws each blended surface over the ones behind it, which is exact for surfaces that lie one behind the other, but a single order cannot be right for surfaces that cross or interleave, such as the leaves of a bush of glass, a cloud of panes or a mesh whose triangles lie in front of each other in turns. A camera with `transparency = 'weighted'` draws those surfaces in any order instead, by weighted blended order-independent transparency. Each surface adds its light and its alpha, both weighed by its alpha and by its distance, into an image of half floats, and multiplies an image of the share of what lies behind that still shows by 1 minus its alpha. A last pass lays the weighted average of their light over the view, by the share they cover. Near surfaces weigh more than far ones, 1 over the sum of the square of the distance over 5 meters and the sixth power of the distance over 200 meters, so where several surfaces cover a pixel the near ones show most. The result needs no order and never pops as the camera moves, but it mixes surfaces of very different distances less sharply than sorting does, so a red pane right in front of a blue one shows some of the blue in its color.

```lua
local camera = graphics3d.newCamera({position = m.vec3(0, 2, 6), transparency = 'weighted'})
```

A blended surface that writes its depth, with `depthWrite` of `'always'` or `'prepass'`, keeps its place in the order and draws sorted before the weighted surfaces, and overlays draw after them. Weighted transparency costs two passes over the blended surfaces and one over the view, with two images of the size of the view. A device that draws or blends no images of half floats with the samples of the view draws the blended surfaces sorted, and the log says once why.

### Transmission and refraction

Glass, water, ice and gems let the light behind them through, bent and tinted, by the transmission of glTF. A lit material with `transmission` above 0 lets that share of the light behind it pass, in place of the light it scatters, tinted by its base color, so a clear glass has a transmission of 1 and a white or tinted base color, and keeps its reflections and highlights on top. Its `ior`, the index of refraction, 1.5 by default for glass, 1.33 for water and 2.4 for diamond, bends the light and also sets how much the surface reflects at a head-on view, 4 percent at 1.5, as it does for every lit material. Its roughness blurs what shows through it, as frosted glass does.

The `refraction` of the material says the shape of the volume that the light crosses, and its `thickness` in meters, which grows with the scale of its instance, says how deep that volume is:

| Refraction | Shape | What shows through |
| --- | --- | --- |
| `'thin'` | A wall with no depth, the default. | What lies behind, straight through, as a window, a bubble or a leaf shows it. The thickness does not matter. |
| `'sphere'` | A round body as wide as the thickness, touching the surface at each point. | What lies behind, turned over and shrunk like through a lens, as a glass ball, a drop or a marble shows it. The thickness is the width of the object. |
| `'planar'` | A flat slab as deep as the thickness. | What lies behind, shifted to the side but not turned, as a thick pane, a block of ice or the surface of water shows it. The thickness is the depth of the slab. |

A thickness of 0 makes every refraction thin, as the thin-walled surfaces of glTF are. Inside a sphere or a slab the light takes the `attenuationColor` after `attenuationDistance` meters, so thick parts of a tinted glass look darker than thin ones, while a thin wall keeps the color of the light.

```lua
local glass = graphics3d.newMaterial({transmission = 1, ior = 1.5, roughness = 0.05})
local marble = graphics3d.newMaterial({transmission = 1, ior = 1.5, roughness = 0, refraction = 'sphere', thickness = 0.03})
local ice = graphics3d.newMaterial({baseColor = {r = 0.85, g = 0.95, b = 1, a = 1}, transmission = 1, ior = 1.31, roughness = 0.3, refraction = 'planar', thickness = 0.4, attenuationColor = {r = 0.6, g = 0.85, b = 1, a = 1}, attenuationDistance = 0.5})
```

A view with transmissive surfaces ends its pass after the opaque and masked surfaces and the sky, copies its light into an image with its smaller mip levels, and draws the transmissive surfaces over that copy, from back to front, before the blended ones. So a transmissive surface shows every opaque surface and the sky behind it, but not other transmissive or blended surfaces, which draw after the copy. The view also draws the thin G-buffer, whose depth tells each transmissive pixel how far the scene behind it lies: the light that leaves the volume meets the scene there, and once more where that first guess landed, which places the image behind a sphere or a slab where the rays through it land. Where the light comes from outside the view, or from behind the camera, the surface shows the light of the sky of the ambient and hemisphere lights of the view, which fades in near the edges of the view. Where the volume shrinks what lies behind, as at the rim of a ball, the copy blurs as much as the image shrinks, so it never sparkles. A transmissive surface draws in the blended queue whatever its alpha mode, writes its depth unless its `depthWrite` or a blended alpha mode says otherwise, casts the [shadow of a transparent surface](#shadows-of-transparent-surfaces), lighter and tinted by what it lets through, and stays out of the G-buffer of the effects of the screen, so the effects see what lies behind it. Its alpha mode is `'opaque'` or `'blend'`, since light passes through all of it, and an unlit material transmits nothing.

Transmissive surfaces draw with programs of their own, which read the copy, the depth of the G-buffer, the shadows and the light of the screen of the view and every texture of their material, with stand-ins of one texel for what a view lacks, so these programs stay few and only the draws of transmissive surfaces pay for what they read. A device that samples no depth image it draws into, which the shadows and the depth that these programs read need, draws transmissive surfaces without the light behind them, and the log says once why.

### Two-sided transparency

A blended material with `doubleSided` draws its back faces first and then its front faces, so the far side of a closed shape, such as a glass ball or a bottle, lies under its near side in every frame, whatever the order of its triangles. A blended surface whose depth draws first draws its color once, since only its nearest layer shows.

## How surfaces reflect light

A lit surface reflects each light of its view by the metallic and roughness model of glTF. The light that reaches a point of the surface is the intensity of the light times the cosine of the angle between the light and the normal of the surface, so a surface that faces a light takes all of it and a surface turned away takes none. The surface sends that light to the eye in two parts:

- The diffuse part scatters the base color into every direction alike. A metal has none, since a metal scatters nothing.
- The specular part reflects the light like a blurred mirror. Its strength follows the angle at which the eye sees the surface, which makes every surface shine more at grazing angles, and its spread follows the roughness, from a sharp small highlight to a wide soft one. A dielectric reflects about 4 percent of white, and a metal reflects its base color.

An ambient or hemisphere light comes from every side, as a sky of its colors around the surface whose radiance gives a surface that faces it the illuminance of the light. A surface scatters it into its diffuse part and reflects it in its specular part, so a metal under an ambient light reflects the color of that sky instead of going black, and a smooth floor under a hemisphere light mirrors its sky color while a wall mirrors the blend of sky and ground at its horizon. The reflection takes the share of the sky that the reflection of GGX sends to the eye from a table of its integral over the hemisphere that the engine embeds, by the roughness and the angle of the view, so a rough plastic reflects a few percent of the sky when it faces the eye and more at grazing angles. The [environment](lighting.md) of a world or a camera adds its sky to these lights: its spherical harmonics to the diffuse part and the mip level of its reflection cube that matches the roughness to the specular part, through the same share. The diffuse part takes the light of the sky that the reflection leaves, so a surface never sends more light to the eye than reaches it. A surface takes no other light, so a side that no light reaches stays dark unless an ambient or hemisphere light fills it, and a shadow holds back only the light that casts it.

The textures of a lit material change the surface from point to point before the lights reach it: the metallic and roughness texture scales those two shares, the normal texture tilts the normal, and the occlusion texture darkens the light of the ambient and hemisphere lights, which come from every side, its reflection by the narrower share that a smooth surface mirrors the sky from, while the direct light of the other lights keeps its strength. The emission of the material adds to the light the surface sends to the eye.

Each texture of a material reads the texture coordinates of the mesh through its transform, `baseColorTransform`, `metallicRoughnessTransform`, `normalTransform`, `occlusionTransform` and `emissiveTransform`, which names the set of texture coordinates it reads and the offset, rotation and scale of the texture transform of glTF, so one image repeats across a floor or a decal reads the second texture coordinates of a mesh. A normal texture that the transform turns or mirrors turns its normals back with it, so its bumps keep their direction. A texture that reads the second texture coordinates reads `uv1` of the mesh, and a mesh without `uv1` fails at its first draw.

```lua
local tiles = graphics3d.newMaterial({
    baseColorTexture = tilesTexture,
    baseColorTransform = {scale = m.vec2(8, 8), rotation = math.pi / 4},
    occlusionTexture = bakedShadows,
    occlusionTransform = {texCoord = 1},
})
```

The reflection of GGX follows one bounce of the light between the microfacets of a surface, the tiny faces whose tilt the roughness gives, while a real rough surface bounces the light between them several times before it leaves. A rough metal would lose up to a third of its light that way and look darker than it is. So every lit surface gives its reflection back the light that one bounce loses, by the share that a white surface loses at its roughness and the angle of the view, tinted by its reflectance, and a rough gold or a rough chrome keeps its brightness at every roughness.

The occlusion of a point holds back the reflection of the sky only where a smooth surface mirrors the sky from the blocked directions, so a crack darkens the reflection of a rough surface as much as its diffuse light and the reflection of a mirror less. A normal texture can tilt the normal of a point so far that the reflection points under the surface of the mesh, where no light of the sky comes from, so the reflection fades as it dips under the horizon of the mesh, and the edge of a deep groove of a normal texture never glows with the sky.

The layers of a material add the extensions of materials of glTF over that model, as the [layers of materials](#layers-of-materials) explain.

A highlight narrower than a pixel would sparkle as a surface moves, along the creases of a normal texture or on the curve of a small shiny object. So each pixel widens the roughness of its surface by how much the normal turns across it, and a sharp highlight spreads over the pixel instead of flickering in and out of it.

The normals of a mesh tell each point which way it faces, and the renderer turns them by the matrix of the instance, so a mesh scaled more on one axis keeps the right normals. A lit mesh without normals takes the normal of each face, so its faces look flat, as the sides of a crystal do. The back face of a surface drawn from both sides faces the other way.

### Models of a material

The `model` of a material picks how light reaches its surface. The model `'lit'`, the default, is the full one of the sections above, and the others answer other needs with the same options, so a material changes its model alone:

| Model | What it shows |
| --- | --- |
| `'lit'` | The metallic and roughness model of glTF with its layers and the reflection of the sky. |
| `'lambert'` | A matte surface: the base color under every light, its shadows and the light of the sky from every side, without a highlight. |
| `'blinnPhong'` | The matte surface with one highlight for each light, as sharp as `roughness` is low and tinted by the base color as far as `metallic` goes. The metallic and roughness texture then works as a map of the highlight, its strength in the blue channel and its spread in the green one. |
| `'toon'` | The light in flat shades, in `toonBands` bands or in the shades of `toonRampMap`, with one hard highlight. |
| `'hair'` | Two highlights across the strands of the mesh, a white one and one in the color of the hair, over a diffuse light that wraps past the edge of the light. |
| `'shadowOnly'` | Nothing but the shadows that fall on the surface. |
| `'unlit'` | The color as it is. |
| `'matcap'` | The picture of a lit ball, `matcapTexture`, times the base color, where the ball faces the camera as the surface does. |
| `'normal'` | The normal in the world as a color, from 0 for -1 to 1 for 1 along each axis. |
| `'depth'` | The distance along the camera, white up to `rangeStart` meters and black from `rangeEnd` on. |
| `'distance'` | The distance from the camera itself in the same shades. |

The models `'lambert'` and `'blinnPhong'` cost a fraction of the lit one, for modest phones, crowds and things far from the camera. They leave out the layers, the transmission and the reflection of the sky, and a metal keeps its base color as a matte one, so it never turns black without a sky. The models `'toon'` and `'hair'` take the maps and layers of the lit one and draw through the same variants, which the feature `materialExtensions` keeps, as does `'shadowOnly'`.

```lua
local graphics3d = require('haylen.graphics3d')

local far = graphics3d.newMaterial({model = 'lambert', baseColorTexture = rockColor})
local plastic = graphics3d.newMaterial({model = 'blinnPhong', baseColor = {0.1, 0.4, 0.8, 1}, roughness = 0.3})
local hero = graphics3d.newMaterial({model = 'toon', baseColor = {0.95, 0.5, 0.2, 1}, toonBands = 3, toonSoftness = 0.05})
local mane = graphics3d.newMaterial({model = 'hair', baseColor = {0.35, 0.18, 0.08, 1}, roughness = 0.4, hairShift = 0.1})
local clay = graphics3d.newMaterial({model = 'matcap', matcapTexture = clayBall})
local fog = graphics3d.newMaterial({model = 'depth', rangeStart = 2, rangeEnd = 40, toneMapped = false})
```

The bands of a toon go from dark, next to the side turned away from the light, to its full light, and 1 band lights the whole side that faces it. The edges between them soften over `toonSoftness` of a band, 0 for a hard cut. The layer of `toonRampMap` in the map texture replaces the bands with a row of shades in sRGB, from the side turned away from a light at its left to the side that faces it at its right, so shadows turn blue or skin stays warm:

```lua
local shades = graphics3d.newMapTexture({graphics.newImage('textures/skin-ramp.png')})
local skin = graphics3d.newMaterial({model = 'toon', mapTexture = shades, toonRampMap = {layer = 1}})
```

The strands of hair run along the tangents of the mesh, the direction in which the first texture coordinate grows, and `anisotropyRotation` turns them, so a mesh of hair needs texture coordinates. The option `hairShift` moves the two highlights apart along the normal.

A surface of the model `'shadowOnly'` is an invisible floor: whatever lies behind it shows through, darkened where a shadow falls, as under a chair that an [XR session](../xr/rendering.md) places in a real room or a character over a painted background. It takes the alpha mode `'blend'`, its base color is the color of the shadow and the alpha of that color its strength, and the light that reaches the point past the shadow, such as that of the sky, lightens it. It casts no shadow of its own.

```lua
local floor = graphics3d.newMaterial({model = 'shadowOnly', alphaMode = 'blend', baseColor = {0, 0, 0, 0.6}})
```

The models `'normal'`, `'depth'`, `'distance'` and `'matcap'` show a value in place of the lights, so they look the same in a world without any. A view maps them through its exposure and its tone mapping like any color, unless the material sets `toneMapped` to `false`, which shows their exact values. The feature `displayModels` of `graphics3d.features` keeps them and the environment mapping of unlit surfaces, and `simpleModels` keeps `'lambert'` and `'blinnPhong'`. All of these read the maps, the projection and the stochastic tiling of a material only on a mesh with normals and texture coordinates, and another mesh fails at its first draw with the sentence that says what it lacks.

A material with a [shader](surfaces.md) of its own shades in that shader, whose field `shading` picks the same models, so it takes only the models `'lit'` and `'unlit'`.

### Contours

A drawn character needs its lines. The option `contourWidth` of a material puts a line of ink around its surface and along every edge of it that stands before another part, so an arm keeps its line where it crosses the body and a nose keeps its line before a cheek:

```lua
local hero = graphics3d.newMaterial({model = 'toon', baseColor = {0.95, 0.5, 0.2, 1}, contourWidth = 0.015, contourColor = {0.14, 0.1, 0.2, 1}})
local badge = graphics3d.newMaterial({model = 'unlit', baseColor = {1, 0.8, 0.2, 1}, contourWidth = 2, contourUnit = 'points'})
```

The renderer draws the mesh once more in the color of the line, only its back faces, moved out along the normals of the mesh by the width. The surface hides the line everywhere but past its own edges, and the depth of the view hides it behind whatever stands in front, as it hides any surface. The line takes the skin, the morph targets and the mirrored copies of its mesh, no light changes its color and it casts no shadow. It costs one more draw for each run of copies of a mesh and no image of its own, so it suits modest phones too.

The width counts meters by default, the unit of the world. Such a line belongs to the character: it grows with the scale of the instance and thins as the character walks away, so a far face stays a face instead of filling with ink. A width from 0.5 to 2 centimeters reads well on a character of the size of a person. The unit `'points'` of the screen keeps one width at every distance, which suits a map, a diagram or a small prop that must stay readable.

The line needs a normal at each vertex. Where a mesh has hard edges, its faces keep a normal each, and faces that moved out apart would leave gaps in the line. So a static mesh joins the normals of the vertices that share a place when it is made, keeps them for its contours alone and shades with its own normals as before. Nobody has to weld or smooth a model for it. Models and [`newMeshAsync`](../lua-api/graphics3d.md#graphics3dnewmeshasyncoptions) join them away from the frame, and the option `contour = false` of a mesh spares them. An app that draws no contour leaves `contours` out of its [features of 3D](#features-of-3d), and then no mesh and no model makes them. A dynamic mesh keeps none, and its line follows the normals that its updates bring, so give it normals that its vertices share.

The alpha of the vertex colors thins the line of an opaque surface, from the full width at 1 to none at 0, so an artist paints where the ink swells and where it fades. A masked or a hashed surface cuts its line where the alpha of its base color texture cuts the surface. Only the standard surface with the alpha mode `'opaque'`, `'mask'` or `'hashed'` takes a contour, without transmission, overlay or displacement map, and another material raises the sentence that says so. The [outline](#outlines) of an instance is a different tool: a mark of constant width around the whole silhouette of one instance, such as a selection.

### Environment mapping

An unlit surface and the models `'lambert'` and `'blinnPhong'` reflect no sky by themselves. The option `environmentMapping` lays the sky of the view, or that of the `reflectionEnvironment` of the material, on their color: `'reflection'` along the mirrored view, as on chrome or a polished floor, and `'refraction'` along the view bent by `ior`, as through a glass ball. The option `environmentBlend` multiplies the color with that sky by `'multiply'`, mixes the two by `'mix'` or adds the sky by `'add'`, each as far as `environmentStrength` goes, and `roughness` blurs the sky. A view without an environment leaves the color as it is.

```lua
local chrome = graphics3d.newMaterial({model = 'unlit', baseColor = {0.9, 0.9, 0.95, 1}, roughness = 0, environmentMapping = 'reflection'})
local varnish = graphics3d.newMaterial({model = 'lambert', baseColor = {0.5, 0.1, 0.1, 1}, roughness = 0.1, environmentMapping = 'reflection', environmentBlend = 'add', environmentStrength = 0.2})
local marble = graphics3d.newMaterial({model = 'unlit', ior = 1.5, roughness = 0, environmentMapping = 'refraction'})
```

### Layers of materials

A lit material takes layers over the metallic and roughness model, the extensions of materials of glTF that real surfaces need, each with the properties of [`Material3D`](../lua-api/graphics3d.md#material3d) of its name:

| Layer | Properties | What it shows |
| --- | --- | --- |
| Specular | `specular`, `specularColor` | The strength and the tint of the reflection of a dielectric, such as the colored sheen of fabric dyes or a dull rubber that reflects less than 4 percent. |
| Clear coat | `clearcoat`, `clearcoatRoughness`, `clearcoatNormalScale` | A clear varnish with a reflection of its own over the surface, which dims what lies under it where it reflects most, as car paint, lacquered wood and a coated carbon fiber show. |
| Sheen | `sheenColor`, `sheenRoughness` | The glow of the fibers of cloth at grazing angles, as velvet, satin and dust show. |
| Thin film | `iridescence`, `iridescenceIor`, `iridescenceThicknessMinimum`, `iridescenceThicknessMaximum` | The colors that a film of a few hundred nanometers shows as the angle changes, as a soap bubble, an oil slick or anodized titanium shows. |
| Anisotropy | `anisotropy`, `anisotropyRotation` | A highlight stretched along the tangents of the mesh, as brushed metal, hair and a vinyl record show. |
| Diffuse transmission | `diffuseTransmission`, `diffuseTransmissionColor` | The light that reaches the back of a thin surface passing through as a diffuse glow, as a leaf, paper or a lampshade shows. |
| Transmission scatter | `transmissionScatter`, `transmissionScatterColor`, `transmissionScatterAnisotropy` | A share of the transmission that scatters into diffuse light of its color instead of passing straight, sent back toward the light, through the surface or half each way by its anisotropy, so frosted glass blurs what lies behind it into a glow and a thin sheet of wax or paper glows where a lamp shines behind it. A volume lights its scatter as a thin wall does. |
| Flakes | `flakes`, `flakeDensity`, `flakeTilt`, `flakeRoughness`, `flakeColor` | Flecks of metal in the base, each tilted on its own, which sparkle one by one near the eye and blend into a metal of their share far away, as metallic paint shows. |
| Subsurface | `subsurface`, `subsurfaceColor`, `subsurfaceRadius`, `subsurfaceRadiusScale`, `subsurfaceAnisotropy` | The light that enters a surface, wanders under it and leaves elsewhere, which softens the edge between light and shadow by the curve of the surface and lets the light of a lamp behind a thin part show through, as skin, wax, marble, jade, milk and leaves show. |
| Retroreflection | `retroreflection` | The reflection of the base sent back toward the light it comes from, so a lamp beside the eye lights the surface brightly, as road signs, safety vests and the eyes of a cat show, while the clear coat, the sheen and the light that passes through reflect as before. |
| Dispersion | `dispersion` | The spread of the index of refraction of a transmissive volume over the colors, so the view behind the edges of a gem or a prism splits into a rainbow. |

The maps of the material lie in one texture array of the material, its `mapTexture`, one layer each, so a material with every map binds one texture and the lit surface stays within the 16 textures that WebGL2 gives a fragment stage. [`graphics3d.newMapTexture`](../lua-api/graphics3d.md#graphics3dnewmaptextureimages) makes that array from images of any sizes, which it stretches to the largest one. Each map is a table that names its layer, the fields of a texture transform and its wraps, and scales its value by the channel that glTF names: the red of `clearcoatMap`, the green of `clearcoatRoughnessMap`, the colors of `clearcoatNormalMap`, the colors of `sheenColorMap` and the alpha of `sheenRoughnessMap`, the alpha of `specularMap` and the colors of `specularColorMap`, the red of `iridescenceMap` and the green of `iridescenceThicknessMap`, which picks the thickness from the minimum to the maximum, the red and green of the direction of `anisotropyMap` with the strength in its blue, the alpha of `diffuseTransmissionMap` with the colors of `diffuseTransmissionColorMap`, the red of `subsurfaceMap` with the colors of `subsurfaceColorMap`, the red of `transmissionMap`, which scales `transmission`, the green of `thicknessMap`, which scales `thickness`, the alpha of `transmissionScatterMap` with the colors of `transmissionScatterColorMap`, and the maps of [relief, details and baked light](#relief-details-and-baked-light). A map reads the texture coordinates as a texture of the material does.

```lua
local graphics3d = require('haylen.graphics3d')

local paint = graphics3d.newMaterial({baseColor = {r = 0.55, g = 0.04, b = 0.06, a = 1}, metallic = 0.2, roughness = 0.45, clearcoat = 1, clearcoatRoughness = 0.03, flakes = 0.35, flakeColor = {r = 1, g = 0.75, b = 0.7, a = 1}})
local velvet = graphics3d.newMaterial({baseColor = {r = 0.2, g = 0.02, b = 0.1, a = 1}, roughness = 0.9, sheenColor = {r = 1, g = 0.5, b = 0.8, a = 1}, sheenRoughness = 0.4})
local bubble = graphics3d.newMaterial({transmission = 1, roughness = 0, iridescence = 1, iridescenceThicknessMinimum = 250, iridescenceThicknessMaximum = 650})
local brushed = graphics3d.newMaterial({metallic = 1, roughness = 0.35, anisotropy = 0.8})
local gem = graphics3d.newMaterial({transmission = 1, ior = 2.4, roughness = 0, refraction = 'sphere', thickness = 0.02, dispersion = 0.5})
local skin = graphics3d.newMaterial({baseColor = {r = 0.85, g = 0.62, b = 0.52, a = 1}, roughness = 0.5, subsurface = 1, subsurfaceColor = {r = 1, g = 0.7, b = 0.6, a = 1}, subsurfaceRadius = 0.004, thickness = 0.01})
```

The subsurface takes its share of the diffuse part of the surface, and the light under it takes the base color times `subsurfaceColor`. Three effects come from it. The light wraps past the edge between light and shadow by as much as the radius spans of the curve of the surface, so a nose or a finger shows a soft red edge while a flat wall shows plain diffuse light. The radius of each color is `subsurfaceRadius` in meters times its channel of `subsurfaceRadiusScale`, which is linear and starts at red 1, green 0.5 and blue 0.25, so red light wanders farthest, as it does under skin. The light of a lamp behind the surface passes through it toward the eye and fades over the radius of each color across the distance it crosses, and `subsurfaceAnisotropy`, from -1 to 1 without either end, turns it toward the eye for light that goes on, as a leaf does in the sun, or away for light that turns back. That distance is the `thickness` of the material, scaled by the instance, or the distance through the casters in front of the point that the shadows of a light that casts them measure, whichever is larger, so an ear glows red in front of a lamp while the light of a lamp behind a head stops in the head. The light of a lamp without shadows behind a surface crosses only the thickness of its material, and the light of a rectangle light scatters under the surface without wrapping past the edge or passing through.

The layers draw through variants of their own, which only the materials that hold a layer, a map texture, flakes, subsurface scattering, a projection or stochastic tiling pay for and which the feature `materialExtensions` of `graphics3d.features` keeps, so an app without layered materials carries none of them. Those variants also draw the shadows, the depth, the outlines and the unlit surfaces of such a material, so an alpha map, a projection or a relief cuts its shadows and its depth where it cuts its color. A displacement map draws through variants of its own beside them, which the feature `materialDisplacement` keeps. The dispersion takes no variant of its own and reads in the variants of transmission. The [surface shaders guide](surfaces.md) shows how a surface shader gives the same layers.

### Textures along the world

A texture that repeats along the texture coordinates of a mesh stretches where those coordinates stretch, as on the steep side of a terrain or a rock, and shows its grid where it repeats over a large floor. Two options of a material read its five textures, the base color, the metallic and roughness, the normal, the occlusion and the emissive texture, another way:

- The `projection` `'world'` projects each texture on the three planes that face the axes of the world, `projectionScale` times in each meter, and blends the three by how squarely the surface faces each plane, so a cliff, a cave and a wall show texels of one size without texture coordinates that fit them. The blend narrows as `projectionSharpness` grows from 1. The projection `'object'` does the same along the axes of the mesh, so the texture moves and turns with the instance, as on a crate that falls. The default `'uv'` reads the texture coordinates of the mesh.
- The option `stochasticTiling` reads each texture three times, shifted at random over a grid of triangles about one repeat wide, and blends the three toward the nearest corner, so a texture that repeats a hundred times over a field shows no grid. Every read takes the mip level of the plain coordinates, so the shifts never blur or sharpen the texture.

Both work together, and the transform of each texture turns, scales and offsets the coordinates of each plane as it turns texture coordinates. A normal texture tilts the normal of each plane in the frame of that plane on the surface, so the bumps of every plane keep their direction. A projection draws on any mesh, so a mesh without texture coordinates, such as a terrain or a rock that a tool generates, takes its textures along the world or along itself, and a lit material on such a mesh reads all five textures, with a white one for each it lacks, so its programs stay few. Stochastic tiling without a projection reads the texture coordinates, so on a mesh without them it fails at its first draw with a sentence that says so, as the maps and the flakes of a material do, which always read the texture coordinates. A projection reads three times and stochastic tiling three times again, nine reads for both, so they cost more than the plain coordinates on a modest GPU and belong on the surfaces that show the difference.

```lua
local rock = graphics3d.newMaterial({
    baseColorTexture = rockColor,
    normalTexture = rockNormal,
    projection = 'world',
    projectionScale = 0.5,
    projectionSharpness = 6,
    stochasticTiling = true,
})
```

### Relief, details and baked light

Seven maps of the map texture of a material change its surface, each with the properties that scale it. Only `displacementMap` moves the geometry, and the others change what the surface shows without more of it:

| Map | Property | What it does |
| --- | --- | --- |
| `alphaMap` | None | Scales the alpha of the surface by its red, so the alpha of a leaf or a fence cuts its shape apart from the colors of the base color texture. |
| `heightMap` | `heightScale` | Raises the surface by its red, white the highest, down to `heightScale` in units of the texture coordinates where the map is black, through parallax occlusion: each pixel steps along the view under the surface until it meets the height of the map, and every texture and map that reads the same texture coordinates shows that point, so the bricks of a wall and the stones of a path stand out and hide one another at grazing angles while the shape, the depth and the shadows stay those of the mesh. Grazing views take more steps, up to 32. |
| `bumpMap` | `bumpScale` | Tilts the normals along the slope of its red, white the highest, whose full range spans `bumpScale` meters, 0.01 by default, so a gray image gives scratches, pores and embossed letters without tangents. A negative scale turns the bumps into dents. |
| `displacementMap` | `displacementScale`, `displacementBias` | Moves each vertex along its normal by its red times `displacementScale` plus `displacementBias`, both in meters, so the outline, the depth, the shadows and the motion of the surface show the relief, as [displaced surfaces](#displaced-surfaces) explains. |
| `detailColorMap` | None | Brightens or darkens the base color by its colors around a middle gray of 0.5 in sRGB, which leaves the base as it is, usually repeated many times through its transform, as the fibers of cloth and the grain of wood show close up. |
| `detailNormalMap` | `detailNormalScale` | Lays its normals, with their tilt scaled, over the normals of the surface, so the pores of skin follow the shape that the normal texture gives the face. |
| `lightMap` | `lightMapRange` | Holds the light that reaches the surface from every side, baked ahead as RGBM: its color times its alpha times `lightMapRange`, in linear light, which takes the place of the light of the ambient and hemisphere lights, darkened by the occlusion as that light is. The reflection of the sky and the direct light of the other lights stay as they are. A light map usually reads the second texture coordinates of the mesh, which a baked scene gives every surface. |

```lua
local wall = graphics3d.newMaterial({
    baseColorTexture = bricks,
    mapTexture = graphics3d.newMapTexture({brickHeights, plasterGrain, bakedLight}),
    heightMap = {layer = 1},
    heightScale = 0.04,
    detailNormalMap = {layer = 2, scale = m.vec2(12, 12)},
    lightMap = {layer = 3, texCoord = 1},
})
```

A mesh can also move its vertices by a height image ahead of time with [`data:displace`](../lua-api/graphics3d.md#datadisplaceimage-options), which changes its shape, its silhouette and its shadows, as the [meshes guide](meshes.md#displacement) explains.

### Displaced surfaces

A `displacementMap` moves the vertices of the mesh on the GPU each time they draw, so one mesh takes the relief of any material and a tween of `displacementScale` raises it while the app runs:

```lua
local rock = graphics3d.newMaterial({
    baseColorTexture = stone,
    mapTexture = graphics3d.newMapTexture({stoneHeights}),
    displacementMap = {layer = 1},
    displacementScale = 0.15,
    displacementBias = -0.075,
    bumpMap = {layer = 1},
    bumpScale = 0.15,
})
```

- The relief is as fine as the mesh, since the map moves vertices and adds none, so a wall of two triangles stays flat. Give the mesh enough vertices, such as a plane with many segments, and the normals that the map moves them along.
- The heights are in meters of the mesh and grow with the scale of the instance. A bias of minus half the scale moves the surface in and out by the same distance.
- The light keeps the normals of the mesh. Name the same layer in `bumpMap` with the same scale, or give the surface a normal texture, so the light follows the relief.
- The vertices leave the bounds of the mesh by up to the scale and the bias, and the renderer leaves out what lies outside a view by those bounds. Widen them with [`mesh:setBounds`](../lua-api/graphics3d.md#meshsetboundsbox) where the relief is large beside the mesh.
- Two faces that meet at a hard edge hold a vertex each with a normal of its own, so a displacement pulls them apart. Displace meshes with smooth normals, or keep the map black along such edges with a bias of 0.

### Normals in the space of the mesh

A normal texture usually holds its normals in tangent space, relative to the surface. A texture baked in object space holds them along the axes of the mesh instead, which needs no tangents and shows no seam where the texture coordinates split. Set `normalSpace` to `'object'` for such a texture. It turns with the instance, the skin and the scale of the mesh, fits only the mesh it was baked from, ignores `normalScale` and takes no projection.

### Materials in the type registry

The 3D graphics plugin registers `Material3D` in the [type registry](../core/types.md) of the engine as it starts, with the options that a person tunes: the numbers, colors, enums and switches of the surface, its emission, its alpha, its projection, its transmission and its layers. Each property carries the default of a new material, its group, such as `Surface`, `Transmission` or `Clear coat`, a hint, the range of a share from 0 to 1 and its unit, such as `meters` for a thickness or `candela per square meter` for the emissive strength. A write goes through the checks of the material, so a tool never sets a value that the material refuses, and tweens animate its numbers and colors by name. The textures, the map texture with its maps, the transforms of the textures and the shader are what the material holds, which the API sets. A script reads the same description with [`types.describe('Material3D')`](../lua-api/types.md#typesdescribename), and C++ changes one option with `getOption` and `setOption`:

```cpp
#include "haylen/3d/graphics/Material3D.hpp"

using haylen::graphics3d::Material3D;

Material3D paint = Material3D::create();
paint.setOption<&Material3D::Options::clearcoat>(1.0F);
const float roughness = paint.getOption<&Material3D::Options::roughness>();
```

### Material files

A `.material3d` file describes a material outside the code, as a JSON object whose keys are the options of [`graphics3d.newMaterial`](../lua-api/graphics3d.md#graphics3dnewmaterialoptions) with the same names and values. Colors are texts such as `"#FF8000"`, vectors are lists of numbers, and the transforms of the textures, the maps, `blendEquation` and `colorWrite` are objects with the fields they take in Lua. A texture is the path of an image in the package, or an object with its `path` and the options of a [texture load](../lua-api/assets.md#asset-types), such as `filter`. The metallic and roughness, normal and occlusion textures hold values instead of colors, so they load with the color space `linear` unless the object names another. The `mapTexture` is a list of the paths of its images, one for each layer in order, and the layer of a map counts them from 1. The `shader` is the path of a surface or raw shader, and the file then takes `values`, the uniforms of the shader by name with a number, a list of numbers or a color text, and `textures`, the textures of the shader by name. Only the reflection environment stays out of a file, since a script makes the environment it gives a material.

```json
{
    "baseColor": "#C08040",
    "roughness": 0.6,
    "baseColorTexture": "textures/crate.png",
    "normalTexture": {"path": "textures/crate-normal.png", "filter": "linear"},
    "baseColorTransform": {"scale": [2, 2]},
    "shader": "shaders/rust.shader",
    "values": {"rust_amount": 0.4, "rust_color": "#7A3B1C"},
    "textures": {"rust_noise": "textures/noise.png"}
}
```

The asset `material3d` reads the file on a worker, loads its textures, images and shader as assets of their own and makes the material on the frame thread, so every load of the file shares one material. A mistake names the file and the key, such as `The key "blend" of "materials/crate.material3d" needs "normal", "additive", "subtractive", "multiply", "premultiplied" or "custom", not "glow".`, and an option or a value that no material takes names the file before the reason. In development, a saved file changes the material in place, so every surface that draws it shows the new file from the next frame, and a file that does not read keeps the material as it was while the terminal of `haylen app run` shows why.

```lua
local assets = require('haylen.assets')

local crate = assets.load('materials/crate.material3d')
world:add({mesh = box, materials = {crate}})
crate.roughness = 0.8
```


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

## Automatic exposure

A camera with an `autoExposure` adapts its exposure to its scene, the way an eye adapts as it walks from the sun into a cellar. Every frame, the view measures the average light of its image in stops, the base 2 logarithm of the luminance of each pixel averaged over the view, and moves its exposure toward the one that takes that average to middle gray, a linear light of 0.18, plus the `compensation` of the camera in stops. It moves at most `speedUp` stops each second toward a brighter image and `speedDown` stops each second toward a darker one, in the real time of the frame, so a paused game still adapts, and it stays within `minStops` and `maxStops` of the `exposure` of the camera, or of its physical exposure. The first frame of a view takes its exposure at once.

The exposure of the camera still sets the light that the view draws in, which the image holds in half floats, up to 65504. A scene lit in physical units, such as a sun of 100000 lux, takes a physical camera or an `exposure` that brings its light into that range, and the automatic exposure adapts around it. The view measures its light and moves its exposure on the GPU, in four small passes after it draws, so nothing waits for the GPU. A device that draws 3D views without half floats, as the [view images](#light-and-color) say, keeps the exposure of the camera and says so once in the log. An app that redraws only on change keeps drawing while a view adapts.

```lua
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({autoExposure = {minStops = -3, maxStops = 5, compensation = 0.5}})
```

## Tone mapping

Light has no top, while a screen shows colors from black to white. The tone mapping of a camera is the curve that takes the light of its view, after the exposure, to the colors of the screen, as the last step of the view before its image covers the destination. Without a curve, every light above 1 clips to the same flat color, so a surface lit far above white loses its shading and ends in a hard edge where its light falls below 1 near its terminator. A curve rolls bright light off toward white, so the shading of such a surface fades across it.

The `toneMapping` of the [`post`](../lua-api/graphics3d.md#the-post-chain) of a camera picks the curve:

- `'agx'`, the default, keeps the hues of dim and middle light and rolls bright light smoothly toward white, so a bright colored light turns paler rather than more saturated, as film and the eye see it. Its `agxLook` grades it further: `'base'` as it is, `'punchy'` with more contrast and saturation, and `'golden'` with warm highlights and calmer colors.
- `'aces'` gives more contrast and warmer, more saturated highlights, the look of many films and games.
- `'reinhard'` compresses each channel of the light so that the `whitePoint` of the post chain, 4 by default, reaches white, a soft and even curve that rolls bright colors toward white. It clips the light above the white point, so the white point is the brightest light that the view keeps.
- `'cineon'` follows the curve of a film print, with deep shadows and soft highlights.
- `'neutral'` keeps every base color under a light of 1 as it is and compresses only the light above, for products and catalogs whose colors must match their samples.
- `'none'` keeps exact colors, for an unlit view whose colors and background must match the colors of the app around it. It clips the light at 1, unless the view writes `linear` colors, which keep the light above 1 for a render target of floats.

The clear color of a view lies behind its surfaces in the same light, so the curve takes it too, and a camera whose background must match the color of the app around it takes `'none'`. A surface whose colors must show as they are written inside a toned view, such as a label, a screen or a marker of an interface in the world, takes a material without tone mapping, as [Surfaces without tone mapping](#surfaces-without-tone-mapping) explains. The UI and the canvases of 2D keep their exact colors over and under the views, unless a canvas of 2D asks for a curve of its own with its [`toneMapping`](../2d/graphics.md#high-dynamic-range), which takes the same curves from the shader library of graphics.

### Surfaces without tone mapping

A material whose `toneMapped` is `false` keeps its light out of the exposure, the grading and the curve of its view. Its surfaces draw after every other surface of the view, in the order of their queues, into a layer of their own in the pass `haylen-untoned3d-pass`, and the output of the view lays that layer over the toned image by its alpha, in the colors of the output. An unlit base color of `#E8402A` thus shows as `#E8402A` whatever the camera does to the rest of the view, as the labels, screens and markers of an interface in the world need.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')

-- A sign whose red stays the red of the brand under any exposure and curve.
local sign = graphics3d.newMaterial({model = 'unlit', baseColor = m.color('#E8402A'), toneMapped = false})
```

Such a surface still tests and writes the depth of the view, so the surfaces in front of it hide it and it hides the surfaces behind it. It takes no effect of the screen, no effect of the post chain, such as bloom or depth of field, and no jitter of the antialiasing, so its edges hold still while the antialiasing gathers frames and it stays out of the reactive mask of an upscaler, and the output filters its layer where the view scales its resolution. A lit surface without tone mapping takes the light of its world without the exposure, so it suits the lights of a scene in the units of the screen, and a material without tone mapping lets no light through, so a transmission above 0 raises `A material without tone mapping draws after the light of its view, so no light passes through it. Turn on its tone mapping, or set its transmission to 0.`. A view that draws such surfaces draws each eye of a pair of eyes in a pass of its own.

### Displays of high dynamic range

A display of high dynamic range shows light brighter than the white of standard content, such as the sun, a lamp or a glowing sign, up to its headroom, the brightest light it shows as a multiple of that white, which [`haylen.display`](../lua-api/display.md) tells. An app asks for a window of extended range with `window.dynamicRange` of `haylen.json`, and where the GPU device makes swapchains of extended range, as the [RHI guide](../graphics/rhi.md#extended-range) lists, each curve takes the light of a view on the screen up to the headroom of the display of the window instead of up to white. Every curve keeps the darks and middle gray where standard range puts them and gives the room up to the headroom to the bright light, so a scene looks the same on both kinds of display and only its highlights shine brighter. `'agx'` keeps the shape of its curve over the range of the display, so its middle gray moves by a few hundredths at most. `'aces'` and `'cineon'` scale the light so middle gray reaches the same color. `'reinhard'` takes the white point to the headroom. `'neutral'` keeps the light below 0.76 and compresses the light above it toward the headroom. `'none'` clips the light at the headroom. Views of render targets and captures keep the standard range, since a texture holds colors up to white. The grading after the curve keeps the colors above white, and a color table grades the colors up to white and keeps how far a color lies above it.

```json
{
    "window": {
        "dynamicRange": "extended"
    }
}
```

### Tone mappings of an app

Every curve above is a tone mapping that the renderer adds under its name, and an app or a plugin adds its own the same way with [`graphics3d.addToneMapping`](../lua-api/graphics3d.md#graphics3daddtonemappingname-shader-options). A tone mapping is a shader source under `content/shaders/` that includes `haylen/3d/output3d.glsl` of the shader library and defines one function, `vec3 haylen_tone_map(vec3 light)`, between its two blocks. The function takes light without channels below 0, after the exposure and the grading, in the primaries of the output color space of the camera, and returns linear colors of the output from 0 to the peak of the display, the first number of `display`, which is 1 on standard range and the headroom of the display for a view on the screen of a window of extended range, so a curve that returns colors up to 1 shows standard range on every display. The output does everything else: it fits the light into the gamut of the output, clamps what the curve returns to the peak, encodes it with the curve of sRGB and runs the grading after the curve. The four numbers of `toneSettings` of the post chain of the camera reach the function as `tone_settings`, and the library also offers the curves of the engine and `haylen_to_output` and `haylen_from_output`, which move light between the primaries of sRGB and those of the output for a curve that works in primaries of its own.

```glsl
// The file `content/shaders/soft-tone.glsl`.
@include haylen/3d/output3d.glsl

@fs soft_fs
@include_block haylen_output3d_fragment

vec3 haylen_tone_map(vec3 light) {
    return 1.0 - exp(-light * tone_settings.x);
}

@include_block haylen_output3d_main
@end

@program soft haylen_output3d_vs soft_fs
```

The tooling compiles such a source into the thirty-two programs of a tone mapping, sixteen of them for the layers of a pair of eyes that an app without `stereoViews` leaves out, as the [shader guide](../graphics/shaders.md#compiling) explains, and the app adds it before a camera names it:

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')

graphics3d.addToneMapping('soft', assets.shader('shaders/soft-tone.shader'))
local camera = graphics3d.newCamera({post = {toneMapping = 'soft', toneSettings = m.vec4(1.5, 0, 0, 0)}})
```

A C++ plugin adds a shader the same way through `Renderer3D::addToneMapping`, so a tone mapping of a plugin reaches every view as a curve of the engine does.

## Output color space

The `outputColorSpace` of a camera names the colors that its view writes into its destination. `'srgb'`, the default, writes the colors of sRGB, which the window of an app shows. `'displayP3'` writes the colors of Display P3, with its wider red and green and the same curve, for a render target that a screen of Display P3 shows or that the app saves as an image of that space, so the colors of textures of Display P3 that sRGB cannot show keep their saturation there. `'linear'` writes linear colors without the curve, for a render target of floats that later passes read as light, and with the tone mapping `'none'` it keeps the light above 1, so the target holds the high dynamic range of the view. Each color of the view comes into the gamut of the output with its hue kept before the curve, toward the gray of the same luminance, so a color that the output cannot show loses only the saturation that it lacks.

A view on the screen keeps `'srgb'`, since the window and the 2D canvases over it hold the colors of sRGB. On a window of Display P3, which `window.colorSpace` of `haylen.json` asks for and the [RHI guide](../graphics/rhi.md#display-p3) describes, the renderer fits the light of such a view into the wider gamut of Display P3 instead and writes it as extended sRGB, whose channels go below 0 and above 1 for the colors outside sRGB, and the window shows those colors.

```lua
local graphics = require('haylen.graphics')
local graphics3d = require('haylen.graphics3d')

local poster = graphics.newRenderTarget(2048, 2048)
local camera = graphics3d.newCamera({outputColorSpace = 'displayP3'})
```

## Color grading

The `grading` of the post chain of a camera changes the colors of its view around its curve, and its defaults change nothing, so a camera without a grading keeps its colors exactly. Before the curve, it works on the light of the view:

- `temperature`, in kelvin from 1667 to 25000, is the white balance of a camera: it gives the light of that color temperature the color of light of 6504 kelvin, close to the white of sRGB. A scene under warm lamps of 3200 kelvin takes `temperature = 3200` to look neutral, and a lower temperature than the light of the scene makes the view warmer.
- `tint`, from -1 to 1, moves the balance from green to magenta.
- `hue` turns every color around the gray axis, in radians.
- `saturation` scales how far each color lies from the gray of its luminance, 0 for gray and above 1 for stronger colors.
- `contrast` scales how many stops each light lies from middle gray, so a value above 1 deepens the darks and lifts the lights.

After the curve, it works on the colors of the screen, which a person sees:

- `brightness` scales the colors.
- `lift` raises the darks, `gamma` bends the middle tones and `gain` scales the lights, each a `Vec3` for red, green and blue, as the wheels of a grading tool do.
- `lut` is a color table, the last step, which takes every color of the screen to the color that a grading tool chose for it and blends between its steps. The asset type `colorLut` reads it from a `.cube` file of Adobe or DaVinci Resolve, a `.3dl` file of Autodesk or a strip of tiles in an image, as the [assets reference](../lua-api/assets.md) describes, and `lutStrength`, from 0 to 1, mixes it with the colors before it. A grading tool makes such a table from a capture of the view with a neutral table, so the look of a film or a game transfers to the app at once.

```lua
local assets = require('haylen.assets')
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({post = {toneMapping = 'agx', agxLook = 'punchy'}})
camera.post = {agxLook = 'punchy', grading = {temperature = 5200, saturation = 1.1, contrast = 1.05, lift = m.vec3(0.02, 0.01, 0.03)}}
local film = graphics3d.newCamera({post = {grading = {lut = assets.load('looks/film.cube'), lutStrength = 0.8}}})
local soft = graphics3d.newCamera({post = {toneMapping = 'reinhard', whitePoint = 6}})
```

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 2, 6), exposure = 0.8})
camera.post = {toneMapping = 'aces'}
local swatches = graphics3d.newCamera({post = {toneMapping = 'none'}})
```

## Smooth edges

A view draws several samples in each pixel, 4 by default, and every triangle covers the samples of a pixel that lie inside it, so a pixel on the edge of a surface takes its share of the surface and its share of what lies behind. Once the pass of the view ends, a pass of the renderer resolves the samples of each pixel into one in linear light, so the edges of surfaces, against the background and between faces, show no steps. It weighs each sample by `1 / (1 + luma)`, the luminance of its light, which gives the same result as averaging the samples tone mapped by `x / (1 + luma)` and mapping the average back. So a sample far brighter than white, such as a highlight or a lamp right on a surface, does not turn every pixel it touches white, as a plain average would, and the edges of bright surfaces stay as smooth as the others. The program of a surface runs once for each pixel, not for each sample, so the samples cost memory and the coverage of edges, not lighting. The samples of the color stay in an image of their own for the resolve, while the depth of a view that clears lives in the memory of the tiles of a tile GPU, as in most phones, for its pass alone.

WebGL2 and OpenGL ES 3.0 read no samples one by one, as `multisampledTextures` of [`graphics.capabilities()`](../lua-api/graphics.md#graphicscapabilities) tells, so there the GPU resolves the samples by their plain average as the pass of the view ends, keeping them in the memory of its tiles where the camera clears, and the log says once that the edges of very bright surfaces may show steps. A camera that clears nothing keeps its samples for the next frame on every device.

The cut edges of masked surfaces, such as the outline of a leaf or of a fence in its texture, smooth the same way. With several samples, a masked surface turns its alpha into the share of the samples of each pixel that it covers through [alpha to coverage](#alpha-to-coverage), so the inside of the surface stays solid and only the pixels on its cut take a share of what lies behind. With one sample, a masked surface draws only where its alpha reaches the cutoff, with hard edges.

The `samples` of a camera choose 1, 2, 4 or 8 samples, and a camera that names none takes the count the renderer picks for the device, 4 wherever the device draws 4 samples of the formats of the views, as every graphics API of the engine does. A camera that asks for a count the device does not draw raises an error that says which count it does.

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

Temporal antialiasing offsets the samples along the points of the sequence of Halton in bases 2 and 3, a different share of a pixel in each of 8 frames. The view draws a G-buffer with the motion of each pixel since the frame before, without the offsets, and the history follows that motion to where each surface lay, reads it through a cubic filter that keeps it sharp, and clips it to the spread of the light around the pixel, so a surface that moves or uncovers another takes its new light at once and leaves no trail. It works on light compressed by its brightest channel, so a bright highlight weighs no more than a dim pixel on an edge. Blended surfaces draw no motion, so they move with the surfaces behind them and can smear a little. The history starts over in the first frame, after the view changes its size, after `camera:cut()`, which an app calls when it cuts to another shot, and for an instance that `world:teleport` moves without motion. A camera with temporal antialiasing that names no `samples` draws one sample in each pixel, since the history gathers far more.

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

A view holds still while it draws the same camera, instances, lights, meshes, materials and pixels of the textures it reads, and a change of any of them starts the gathering over. Setting a light, the options of a material or a value of its shader to what it already holds is no change, so an app that sets them in every frame, such as a lamp that follows an object that stands still, keeps its view still. The [camera controls](cameras.md#camera-controls) land their cameras exactly where they ease to, so a view that a control moves holds still once nothing moves the control. A view that reads a render target, whose pixels the GPU may draw in any frame, never holds still. While a view holds still and its effects keep their results, as [history and motion](#history-and-motion) describes, temporal antialiasing gathers the plain average of the frames without clipping its history, and once it gathered 64 frames, eight times every offset of the jitter, the view keeps that image while it holds still and draws without jitter, so a still view shows a still image and the effects of the lens, which read its depth, hold still with it. An app that redraws on change keeps drawing until then. The counter `settledViews3D` of the rendering statistics of [`debug.stats()`](../lua-api/debug.md#debugstats) counts the views of the last frame that settled: they hold still, and their effects and their antialiasing gathered every frame they need, so the next frames draw the same image while nothing changes. A view whose camera has an `autoExposure` counts once it gathered, while its exposure may still move toward the one that its scene takes, which the view measures on the GPU without waiting for it. A tool that compares the frames of a still view waits until it counts every view of `views3D`. The counter `stillViews3D` counts the views that held still since the frame before, so a view that never settles while it counts there still gathers, and a view that never counts there moves in every frame, such as one whose app turns an object. The jitter of a view and the noise of its effects follow the count of the frames that the view drew, from its first frame, so a view draws the same sequence of frames whatever the engine drew before it, and two runs of the same scene give the same images. An app or a plugin adds a method of its own with [`graphics3d.addAntialiasing`](../lua-api/graphics3d.md#graphics3daddantialiasingname-antialiasing-options), or in C++ with `Renderer3D::addAntialiasing` and a class that implements `Antialiasing3D`, the interface that the built-in methods implement, which can ask the view for the motion of its surfaces and a jitter of its own. In a view that clears only its depth and keeps the light that adds to what lies behind it, the frame hands the method that light in `additive`, with `additiveOutput` for its result, and the method smooths it as it smooths the light and returns it next to the light, as the built-in methods do. A method that jitters and stops settling while the view holds still shows the image it kept, and the view draws without jitter until something changes.

### The frame data of upscalers

An upscaler or a frame generation of a maker of GPUs reads more of a view than its light. A method of `Antialiasing3D` asks for it through its needs, and the frame of its `render` names every image as an id of `haylen.gpu.NativeInterop`:

- The motion of each pixel and the depth of the G-buffer, with `motion`, and a jitter of its own in every frame, with `jitter`.
- The exposure: the light already carries the exposure of the camera, which the frame gives in `exposure`, and a view whose camera adapts its exposure names in `autoExposure` the image of one texel that holds in stops the automatic exposure that its output applied in the frame before, the exposure that the method tone maps its history with, since the view measures the exposure of the frame only after the method smoothed its light.
- The reactive mask, with `reactive`: once the surfaces of the view drew, the view draws the alpha of every blended surface whose material keeps `reactive` on into an image of one byte, tested against the depth of its opaque surfaces, so each pixel holds how much smoke, sparks, glass and particles cover it, and the upscaler trusts the history of those pixels less. A blended surface that moves with what lies behind it, such as a decal, turns `reactive` off in its material.
- The colors of the view without the GUI, with `color`: once the output of the view drew, the view lands its colors into an image of its own of the size of its area, encoded for the display, as it lands them on the screen before any canvas or GUI draws over it, and keeps the image until it draws again, so a presenter that generates frames reads it with the image of the screen, as [presenters](../graphics/rendering.md#presenters) describe.

```cpp
class Upscaler final : public haylen::graphics3d::Antialiasing3D {
  public:
    Support getSupport(haylen::graphics3d::Tier3D, const haylen::gpu::Device::Capabilities&) const override {
        return {};
    }

    Needs getNeeds(haylen::graphics3d::Tier3D, const haylen::gpu::Device::Capabilities&) const override {
        return {.motion = true, .jitter = true, .reactive = true, .color = true};
    }

    haylen::math::Vec2 getJitter(std::uint64_t frame) const override {
        return middleware.jitter(frame);
    }

    // The light, the depth, the motion, the reactive mask and the exposure of the view go to the middleware, which writes the output.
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

The `resolutionScale` of a camera sets how many pixels its view draws against the pixels of its area, from 0.25 to 4. Above 1 the view draws more pixels than its area and averages them down before its output, which is supersampling: every edge, thin line and shimmering detail smooths as if each pixel held the square of the scale in samples, at the cost of drawing that many more pixels. It fits captures, stills and small screens. Below 1 the view draws fewer pixels and stretches them over its area, which saves time on a slow device at the cost of a softer image. Each pixel of the area averages the pixels of the view that it spans, through one lookup between them for each pixel it spans along each side, so a scale of 2 averages exactly two by two pixels.

```lua
-- A still drawn with four times the pixels and averaged down.
camera.resolutionScale = 2

-- A view that draws three quarters of its pixels on a slow device.
camera.resolutionScale = 0.75
```

The samples, the antialiasing and the effects of the view work in the pixels it draws, so a size that an effect measures in pixels, such as the `occlusionRadius` of lens flares, covers less of the view above 1. A view whose scale takes it past the largest image of the device is refused when it draws.


## Captures

A capture draws a world through a camera into an image of its own, such as a poster, a still for a store page or a picture larger than the screen. Since a device holds images only up to a size, often 4096, 8192 or 16384 pixels on a side, the capture draws the image in tiles over the next frames and joins them. Each tile draws its part through the projection of that part of the whole view, and draws a guard band of 384 pixels around it too, so the effects that read the pixels around each pixel find what lies there. Only the part inside the band reaches the image, so the tiles meet without a seam:

- A view of the whole image, at most 1024 pixels on a side, draws first. The automatic exposure measures it once, and every tile takes that exposure.
- Every tile plans the shadows of the sun from the whole view and takes the lights that reach the whole view, so all of them draw the same shadows and cut the same lights.
- The noise of the effects and the jitter of temporal antialiasing follow the place of each pixel in the whole image and the frames of each tile, and each tile draws frames until its effects and its antialiasing keep their images, at most 128.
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

## Effects of the lens

An effect of the lens runs on the light of a view after its antialiasing, before its tone mapping, such as the glow of bright light, the blur of a lens out of focus or the blur of motion. The `effects` of the [`post`](../lua-api/graphics3d.md#the-post-chain) of a camera name the effects that its views run, in order, each on the light that the one before left, so a depth of field before the bloom blurs the glow with the rest of the image. The automatic exposure of a view measures its light before them, so a glow never darkens the view. An effect of the scene, such as the light shafts, which is light that the air of the scene scatters, runs on the light of the view before its antialiasing instead, so the antialiasing gathers its edges over the jitter of the frames as it gathers the edges of the surfaces, and the automatic exposure measures it. The view runs the effects of the scene that its camera names first, in their order, and then those of the lens. Two more stages run after the tone mapping, on colors of the display: the [post materials](#post-materials) of an app run there, such as scanlines or the palette of an old screen. The built-in effects are `'bloom'`, `'lensFlares'`, `'lightShafts'`, `'depthOfField'`, `'motionBlur'`, `'radialBlur'` and `'lens'`, and every one takes options of its own through its constructor, as the [reference](../lua-api/graphics3d.md#bloom3d) lists.

### Settings of each camera

One effect serves every camera that names it, and each camera may give it settings of its own in its `post`, under the name of the effect, so a close view and a map view share one bloom with a glow of their own. The settings are the options of the class of the effect, such as those of `graphics3d.newBloom` for `'bloom'`, and the effect draws the views of that camera with them in place of its own options, while a camera that gives none leaves the effect with its own. The effect checks the settings when the camera takes them, so a wrong value fails at once with the name of the effect.

```lua
local graphics3d = require('haylen.graphics3d')

local close = graphics3d.newCamera({post = {effects = {'bloom', 'lens'}, bloom = {intensity = 0.12, threshold = 1}, lens = {vignette = 0.4}}})
local map = graphics3d.newCamera({post = {effects = {'bloom'}, bloom = {intensity = 0.02}}})
```

### Bloom

Bloom is the glow that bright light spreads around itself as it scatters in a lens and in the eye, so a lamp, the sun on water or an emissive surface far above white glows past its edges. The renderer shrinks the light of the view through a chain of images, each half the size of the one before, and spreads each back over the one before, so the glow reaches far with few lookups. The first step reads thirteen points that overlap and weighs each group of points by the inverse of its brightness, so a single very bright pixel does not shimmer as it moves. By default bloom has no threshold, so every light glows by the same small share, as a real lens does, and only light far above white glows visibly. A `threshold` keeps the light under it from glowing, with a soft `knee`, for a look where only the brightest parts glow. A `dirt` image adds the specks of a dirty lens where the glow passes.

```lua
local graphics3d = require('haylen.graphics3d')

camera.post = {effects = {'bloom'}}

-- A stronger glow of the light above white only.
local neon = graphics3d.newBloom({intensity = 0.15, threshold = 1, knee = 0.3})
graphics3d.addPostEffect('neon', neon, {owner = self})
camera.post = {effects = {'neon'}}
```

An emissive material glows once its `emissiveStrength` takes it far above white after the exposure, so a sign of strength 20 under an exposure of 1 glows while a lamp shade of strength 2 barely does. Bloom needs images of half floats that the device draws into, blends and filters, and a view on a device without them shows its light without the glow, which the log says once.

### Lens flares

A lens flare is the glow, the rings and the spots that a bright light scatters inside a lens of several glasses. They lie along the line from the light through the middle of the view and move as the light moves. Each light that asks for a flare with `lensFlare` shows one when the camera names `lensFlares`. Each element of a flare lies on that line by its `distance`, 0 at the light, 1 at the middle of the view and 2 at the mirror of the light, and has a `size` as a share of the height of the view, a `color` and an optional `image`, or a soft disc without one. The flare takes the color of the light and is as bright as the light that reaches the camera: the illuminance of a directional light, and the intensity of a point or spot light over the square of its distance, inside the cone of a spot light. A pass of one texel for each light reads the depth of the view at 25 points around the light, within the `occlusionRadius` in pixels, and the flare fades by the share of them where a surface lies in front of the light, so a light fades out as a surface slides in front of it.

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')

local sun = world:addLight({type = 'directional', intensity = 3, direction = m.vec3(-1, -0.4, -1), lensFlare = true})
camera.post = {effects = {'bloom', 'lensFlares'}}

-- A flare of three elements whose ghosts take an image of the app.
local ghosts = graphics3d.newLensFlares({intensity = 0.5, elements = {
    {distance = 0, size = 0.15, color = m.color(1, 0.9, 0.7, 1)},
    {distance = 0.8, size = 0.05, image = assets.texture('images/ring.png')},
    {distance = 1.6, size = 0.1, color = m.color(0.4, 0.6, 1, 1)},
}})
graphics3d.addPostEffect('ghosts', ghosts, {owner = self})
```

The flares of a view take three passes: the pass that measures what the view sees of each light, the pass of the elements and the pass that adds them to the light of the view. They draw into an image of half floats that the device draws into and blends, and a view on a device without it shows its light without them, which the log says once.

### Light shafts

Light shafts are the rays that a bright light casts through a dusty or hazy air past the edges of what hides it, such as the sun through the gaps of a colonnade or the leaves of a forest. Each light that asks for shafts with `lightShafts` casts them when the camera names `lightShafts`. The open sky around the light glows, from the place of the light out to a `radius` as a share of the height of the view: for a directional light where no surface drew, and for a point or spot light where the surfaces lie past the light. Each pixel gathers that glow along the line toward the light, so the gaps between surfaces in front of the glow cast rays that fan out from the light. The glow that a pixel gathers weighs less the nearer to the light it lies, down to about a twentieth at a share of the way, its `length`, so a shorter length ends the shafts closer to the light. The weight fades smoothly instead of stopping at that share, so the edge of a surface near the light never ends the shafts in a hard band. The shafts take the color of the light and are as bright as the light that reaches the camera, as the lens flares are, times their `intensity`. They draw at half the size of the view, and the glow spreads toward the light in three passes of eight lookups. Each lookup lies nearer to the light than the one before by the same share of the distance that is left, and each step of a pass spans the eight lookups of the pass before, so each pixel gathers the glow at 512 places with 24 lookups that follow each other without gaps, near the light and far from it. Each light that casts shafts costs four passes of half the size of the view, and the shafts of every light join the view in one more pass. The shafts are an effect of the scene, so they join the light of the view before its antialiasing, which gathers the edges of their glow with the jitter of its frames, and the shafts of a still view keep their place.

```lua
local graphics3d = require('haylen.graphics3d')

local sun = world:addLight({type = 'directional', intensity = 3, direction = m.vec3(0.2, -0.15, 1), lightShafts = true})
camera.post = {effects = {'lightShafts'}}

-- Long shafts from a wide glow around the light.
local golden = graphics3d.newLightShafts({intensity = 1.5, radius = 0.4, length = 1})
graphics3d.addPostEffect('goldenShafts', golden, {owner = self})
camera.post = {effects = {'goldenShafts'}}
```

The shafts draw into images of half floats that the device draws into, blends and filters, and a view on a device without them shows its light without them, which the log says once.

### Depth of field

A depth of field keeps sharp what lies at the distance of focus and blurs what lies in front of it and behind it, as a lens with a wide aperture does, so a portrait draws the eye to the subject. Its `mode` picks what decides the blur of each pixel:

- `'distance'` keeps sharp a band of `focusRange` meters on each side of `focusDistance`, and the blur grows to `maxBlur` over `nearTransition` meters in front of the band and `farTransition` meters behind it, which is easy to tune for a game.
- `'physical'` measures the blur from the lens, the aperture and the sensor of the [physical camera](cameras.md#physical-cameras) of the view focused at `focusDistance`, so a wide aperture blurs more and a long lens blurs more, as a real camera does.
- `'tiltShift'` keeps sharp a band across the image and blurs above and below it, whatever the depth, which makes a city or a board look like a small model.

The effect reads the depth of the view to find the blur of each pixel, gathers the light at half the size of the view and mixes it back over the light, so its cost follows the size of the view and never the amount of blur. A bright point out of focus spreads into a disc of light, or into the shape of an aperture of `blades` blades, as the bokeh of a real lens does. A sharp surface in front keeps its edge against a blurred background, and a blurred surface in front spreads over what lies behind it, so the edges of near objects never show a halo. To keep a subject in focus, set `focusDistance` to its distance from the camera in each frame.

```lua
local graphics3d = require('haylen.graphics3d')
local scene = require('haylen.scene')

local portrait = graphics3d.newDepthOfField({mode = 'physical', blades = 6})
graphics3d.addPostEffect('portrait', portrait, {owner = self})
camera.physical = {focalLength = 85, aperture = 1.8}
camera.post = {effects = {'portrait', 'bloom'}}

scene.push({
    update = function(self, dt)
        portrait.focusDistance = (subject.worldPosition - camera.position):length()
    end,
})
```

### Motion blur

Motion blur spreads each pixel along the motion of what it shows since the frame before, as a camera whose shutter stays open while things move does, so fast motion reads as smooth instead of as a row of sharp copies. It reads the motion of each pixel from the G-buffer, which the renderer measures from the matrices of the camera and of each instance in both frames, so each object blurs by its own speed, a car blurs while the road under it stays sharp, and a turn of the camera blurs the whole view. The `intensity` is the share of a frame that the shutter stays open, and `maxLength` bounds how far a pixel blurs, so a very fast motion never smears a pixel across the view. A cut of the camera with `camera:cut()` drops the motion of the camera in the frame after it, so a jump of the camera to another shot never blurs the whole view.

```lua
local graphics3d = require('haylen.graphics3d')

camera.post = {effects = {'motionBlur', 'bloom'}}
```

### Radial blur

A radial blur blurs the image around a point without reading the depth or the motion. The mode `'zoom'` blurs toward the `center`, as a camera that rushes forward does, for a boost of speed or a jump into hyperspace, and `'spin'` blurs around it, for a spin or a dizzy hit. Its cost is one pass of `samples` lookups for each pixel, and a `strength` of 0 skips the pass, so an app keeps the effect named and raises the strength only while it wants the blur.

```lua
local graphics3d = require('haylen.graphics3d')

local spin = graphics3d.newRadialBlur({mode = 'spin', strength = 0})
graphics3d.addPostEffect('spin', spin, {owner = self})
camera.post = {effects = {'spin'}}

local function hit()
    spin.strength = 0.3
end
```

### Lens

The lens adds the marks that a real lens and film leave on the image, in one pass: `distortion` bends the image like a wide or a long lens, `chromaticAberration` splits the colors toward the corners, `sharpen` sharpens the edges that the antialiasing softened, a `vignette` darkens the corners with its `vignetteSmoothness` and `vignetteRoundness`, and `grain` adds the grain of film of `grainSize` pixels. The built-in `'lens'` changes nothing, so an app makes its own with `graphics3d.newLens`. The grain changes in every frame, so while it shows, the renderer keeps an app that redraws on change drawing.

```lua
local graphics3d = require('haylen.graphics3d')

local film = graphics3d.newLens({distortion = 0.1, chromaticAberration = 0.005, vignette = 0.5, vignetteRoundness = 1, grain = 0.1})
graphics3d.addPostEffect('film', film, {owner = self})
camera.post = {effects = {'bloom', 'film'}}
```

### Post materials

A post material is a shader of the app that a view runs on its image at a stage of its post chain, such as a vignette of its own, scanlines, a dither or the palette of an old screen. Its stage, `'display'` by default, says what the image holds. At the stage of the display, the image holds the linear colors of the display after the tone mapping and the grading, from 0 to 1. At the stage of the output, it holds the colors encoded for the destination, such as with the curve of sRGB, so a palette compares the colors that people see. A material may also run at the stage of the scene, on light before the antialiasing, or of the lens, on light after it, as the built-in effects do. The view runs the effects of each stage in the order that its camera names them, so a camera with scanlines and a palette always draws the palette after the scanlines when the palette runs at the stage of the output.

The views of the display and the output draw on an image of half floats of the size of the area of the view, and the view copies the result into its destination, so a material sees whole pixels of the screen at any resolution scale. A view of a stereo display or a turned display gets the same copy that a view without post materials gets.

A source includes `haylen/3d/post3d.glsl`, pastes `haylen_post3d_fragment` into its fragment stage, defines `vec4 haylen_post(HaylenPost p)`, which returns the color of a pixel, pastes `haylen_post3d_main` after it and declares its one program with the vertex stage `haylen_post3d_vs`. Its own uniform blocks start at binding 2 and its own textures at binding 5, since bindings 1 to 4 hold the images of the view, as the [shader library](../graphics/shaders.md#the-shader-library) lists. The tooling [compiles it](../graphics/shaders.md#compiling) like any other shader of the app. The library gives the program its variant `stereo`, which draws both eyes of an [XR session](../xr/rendering.md) at once in a pass of two views over images of two layers, and `HaylenPost` hands each pixel the numbers of its own eye, so the same `haylen_post` serves one eye and two.

```glsl
@include haylen/3d/post3d.glsl

@fs scanlines_fs
@include_block haylen_post3d_fragment

layout(binding=2) uniform scanlines_params {
    float strength;
};

vec4 haylen_post(HaylenPost p) {
    float row = mod(floor(p.pixel.y), 2.0);
    return vec4(p.color.rgb * (1.0 - strength * row), p.color.a);
}

@include_block haylen_post3d_main
@end

@program scanlines haylen_post3d_vs scanlines_fs
```

The app makes the material with [`graphics3d.newPostMaterial`](../lua-api/graphics3d.md#graphics3dnewpostmaterialshader-options), offers it to cameras with `graphics3d.addPostEffect` and sets its uniforms and textures by name, through `set` or as fields of the material, which tweens animate. A camera gives it values of its own in its `post` under the name of the material, which start from the values of the material, so each camera tunes one material.

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')

local scanlines = graphics3d.newPostMaterial(assets.shader('shaders/scanlines.shader'), {stage = 'display', strength = 0.2})
graphics3d.addPostEffect('scanlines', scanlines, {owner = self})
camera.post = {effects = {'scanlines'}, scanlines = {strength = 0.3}}
```

A uniform block named `scene_<collection>` or `view_<collection>` reads the [parameters that materials share](surfaces.md#parameters-that-materials-share) instead of values of the material, such as the rain of the scene that wets the lens and the grass alike.

In C++, a `graphics3d::PostMaterial3D` takes the shader, the stage and the passes in its options, and `Renderer3D::addPostEffect` offers it to the views under a name, with an owner that ends it. The sample `samples/cpp/retro-screen` adds one from a plugin of the app in C++, so its scene draws through a pass of its own.

### The G-buffer in post materials

A post material reads the surfaces of the view, such as for an outline, a fog that thickens with the distance or a rim of light on the edges that face away. After `haylen_post3d_fragment`, its fragment stage pastes the blocks of what it reads: `haylen_post3d_depth` for the depth, `haylen_post3d_normals` for the normals and the roughness, and `haylen_post3d_motion` for how far each pixel moved since the frame before. The view draws its G-buffer for every material that declares one of them, with the depth that its other effects share, so a material asks for nothing in code. Every function takes a place from 0 to 1 on the image, such as `p.uv`, so a material reads the same pixel of the G-buffer whatever the size of its pass or of the area of the view.

| Block | Function | Returns |
| --- | --- | --- |
| `haylen_post3d_depth` | `haylen_post_surface(place)` | Whether a surface drew there, where the sky shows otherwise. |
| `haylen_post3d_depth` | `haylen_post_distance(place)` | The distance in meters along the camera to the surface. |
| `haylen_post3d_depth` | `haylen_post_position(place)` | The point of the surface in the space of the camera. |
| `haylen_post3d_depth` | `haylen_post_read_depth(place)` | The value of the depth image. |
| `haylen_post3d_motion` | `haylen_post_read_motion(place)` | How far the surface moved on the image since the frame before, as a share of the image. |
| `haylen_post3d_normals` | `haylen_post_normal(place)` | The normal of the surface in the world. |
| `haylen_post3d_normals` | `haylen_post_roughness(place)` | The roughness of the surface. |

This fog of the display mixes a color into the surfaces by their distance:

```glsl
@include haylen/3d/post3d.glsl

@fs fog_fs
@include_block haylen_post3d_fragment
@include_block haylen_post3d_depth

layout(binding=2) uniform fog_params {
    vec4 color;
    float density;
};

vec4 haylen_post(HaylenPost p) {
    float distance = haylen_post_surface(p.uv) ? haylen_post_distance(p.uv) : 1000.0;
    float amount = 1.0 - exp(-density * distance);
    return vec4(mix(p.color.rgb, color.rgb * p.color.a, amount), p.color.a);
}

@include_block haylen_post3d_main
@end

@program fog haylen_post3d_vs fog_fs
```

A device that samples no depth image of 3D views runs no material that reads the G-buffer, and one that draws no image of motion runs no material that reads the motion, which `material:support()` tells with the reason.

### Passes of post materials

A post material may run in several passes, such as a glow that keeps the bright light on an image of a quarter of the size, blurs it there and adds it to the view. The source declares a feature for each kind of pass with `@feature` and the variants of its program with `@variants`, and the code of each pass follows its define. The variants of the library reach only a program that declares none of its own, so a source that declares them names its program in `@variants` and lists `[stereo]` with its own features, and a material without the variant `stereo` of a pass raises an error once a view of two eyes draws it. The `passes` of the material list the features of the variant that each pass draws and the number that divides the size of the view into the size of its image. Each pass reads the image of the pass before it with `haylen_post_read`, the first one the image of the view, and every pass reads the image of the view with `haylen_post_read_light`. The last pass draws the result at the size of the view, so its scale is 1.

```glsl
@include haylen/3d/post3d.glsl

@feature bright GLOW_BRIGHT
@feature blur GLOW_BLUR
@variants glow [bright] [blur] [stereo]

@fs glow_fs
@include_block haylen_post3d_fragment

layout(binding=2) uniform glow_params {
    float threshold;
    float strength;
};

vec4 haylen_post(HaylenPost p) {
#if defined(GLOW_BRIGHT)
    return vec4(max(p.color.rgb - vec3(threshold), vec3(0.0)), 0.0);
#elif defined(GLOW_BLUR)
    vec2 step = 1.0 / p.size;
    vec3 sum = vec3(0.0);
    for (int x = -2; x <= 2; x++) {
        for (int y = -2; y <= 2; y++) {
            sum += haylen_post_read(p.uv + vec2(x, y) * step).rgb;
        }
    }
    return vec4(sum / 25.0, 0.0);
#else
    vec4 view = haylen_post_read_light(p.uv);
    return vec4(view.rgb + p.color.rgb * strength, view.a);
#endif
}

@include_block haylen_post3d_main
@end

@program glow haylen_post3d_vs glow_fs
```

```lua
local glow = graphics3d.newPostMaterial(assets.shader('shaders/glow.shader'), {
    stage = 'lens',
    passes = {{features = {'bright'}, scale = 4}, {features = {'blur'}, scale = 4}, {}},
    threshold = 1,
    strength = 0.6,
})
graphics3d.addPostEffect('glow', glow, {owner = self})
camera.post = {effects = {'glow'}}
tween.to(glow, 2, {strength = 1.2}, {owner = self, repeatCount = -1, loopMode = 'yoyo'})
```

The same material in C++ names its passes in its options:

```cpp
#include <array>
#include <memory>
#include <utility>

#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/PostMaterial3D.hpp"

using haylen::graphics3d::PostMaterial3D;

PostMaterial3D::Options options{.shader = shader, .stage = PostMaterial3D::Stage::Lens, .passes = {{.features = {"bright"}, .scale = 4}, {.features = {"blur"}, .scale = 4}, {}}};
auto glow = std::make_shared<PostMaterial3D>(engine.getGraphics(), std::move(options));
const std::array<float, 1> strength{0.6F};
glow->set("strength", strength);
engine.getService<haylen::graphics3d::Renderer3D>().addPostEffect("glow", glow, getLifetime());
```

### Masks of effects

An effect may change only some pixels of a view, such as a glow on the lamps alone or a palette on everything but the player. The camera gives it a `mask` next to its settings in its `post`: the `layers` and the `stencil` of the instances it covers, or every other pixel with `invert`. Each instance carries a `stencil` from 0 to 255 next to its `layers`, so a mask picks instances by both without moving them to other layers, which the cameras read to see them. A pixel belongs to a mask when its nearest opaque or masked surface is an instance of the mask, so a wall in front of a lamp keeps the glow off.

The view draws each different mask of its effects once in a frame, after its G-buffer: it draws the instances of the mask through the pass of outlines of the surface contract, at the samples of the view, and compares them with the depth of the G-buffer to keep only those in sight, so the edges of the mask keep the antialiasing of the view and a surface shader that moves its vertices or discards pixels shapes the mask as it shapes the surface. A mask for an effect of the scene follows the jitter of the frame, as the light of the scene does, so the antialiasing gathers its edges. After a masked effect, the view mixes the result of the effect with what the effect read by the mask, in an image of its own, so an effect needs to know nothing of masks, and the effects of plugins take one the same way. Since a mask draws through the pass of outlines and reads the G-buffer, an app that lists `graphics3d.features` lists `outlines` and `screenEffects` for its masks, and a device that samples no depth image runs no masked effect and says so in the log once.

```lua
local lamp = world:add({mesh = lampMesh, materials = {glass}, layers = 2, stencil = 1})
graphics3d.addPostEffect('glow', graphics3d.newBloom({intensity = 0.4}), {owner = self})
camera.post = {effects = {'glow', 'palette'}, glow = {mask = {layers = 2, stencil = 1}}, palette = {mask = {layers = 4, invert = true}}}
```

### Less motion

While the person asks the system for less motion, which [`accessibility.settings().reducedMotion`](../lua-api/accessibility.md#what-follows-the-settings) reads, the motion blur and the radial blur leave the light as it is and the grain of the lens holds still, so a view never blurs or flickers for someone who gets sick from motion. The depth of field, the bloom and the other effects of the lens keep their look, since they hold still on a still image.

### Effects of the lens of plugins

An app or a plugin adds an effect of its own with [`graphics3d.addPostEffect`](../lua-api/graphics3d.md#graphics3daddposteffectname-effect-options), or in C++ with `Renderer3D::addPostEffect` and a class that implements `PostEffect3D`, the interface that every built-in effect of the lens implements. An effect tells with `getStage` whether it runs as an effect of the scene, before the antialiasing, of the lens, of the display or of the output, where it reads the colors of the display or the encoded colors of the destination on an image of half floats of the size of the area of the view, as the [post materials](#post-materials) do, and the matrices of the view that it reads place points on its light with the jitter of the frame before the antialiasing and without it after. An effect asks the view for the depth, the normals or the motion of its G-buffer, and reads the light of the view, the camera with every setting of the view, the name it took, the settings that the camera gives it, empty when it gives none, and the lights of the world. It writes its result into the output image that the view hands it, or an image of its own, and returns the image that holds it. In a view that clears only its depth and keeps the light that adds to what lies behind it, as [views over 2D](#views-and-2d-canvases) describe, the frame also hands the effect that light in `additive`, with `additiveOutput` for its result, at every stage, as the colors of the display or the encoded colors of the added light at the stages of the display and the output. An effect that moves or blurs the light does the same to it, an effect that adds light adds the same light to it and asks for `added` in its needs, so a view without blended surfaces keeps that light for it, and the effect returns the image of that light next to its light, as the antialiasing methods of apps and the post materials do. Its settings are a `PostSettings3D`, a value of the options type of the effect that `PostSettings3D::of` makes, such as `Bloom3D::Options` for a bloom, so a plugin declares a type of its own as the built-in effects do: the effect checks a value with `checkSettings`, which refuses settings of another type or values its options refuse, and draws with `frame.settings` where they are not empty. A plugin lets Lua give its effect settings with `lua::PostEffects3D::add<Effect, Options, read, push>(L)` in the install of its Lua module, the functions that turn its options from and into a Lua table, which every built-in effect adds the same way, and `graphics3d.addPostEffect` then takes the Lua objects of its class. An effect whose settings depend on the effect itself, such as a post material, whose settings are values of its shader, adds a reader that takes the effect too, `read(L, index, effect)`, through the same `add`. The frame also tells whether the person asked for less motion, which an effect that blurs or animates the image follows, and an effect that changes in every frame, such as grain, answers that it is settling, so an app that redraws on change keeps drawing.

## Effects of the screen

An effect of the screen is a step that a view runs on what it sees before its surfaces light themselves, such as ambient occlusion, contact shadows, reflections or the light that surfaces bounce onto each other. A camera names its effects in `effects`, in the order they run. A view whose camera names effects first draws its opaque and masked surfaces once more, one sample each, into a thin G-buffer: a depth image and an image of their normals, folded onto an octahedron in two channels, with their roughness. Blended surfaces stay out of it. A view whose camera names no effect draws no G-buffer and costs nothing more.

Each effect reads the G-buffer and writes the light of the screen of the view, which every lit surface of the view then reads at its pixel:

- The occlusion image keeps in its red channel the share of the light of the sky, the ambient and hemisphere lights, that reaches each pixel, and in its green, blue and alpha channels the share of the direct light of each of the first three lights of the view that ask for `contactShadows`.
- The image of reflections keeps the light that the surfaces mirror, which replaces their reflection of the sky by the share that the effect found.
- The image of indirect light keeps the light that other surfaces bounce onto each pixel, which the surfaces add to their diffuse light, taking the light of the sky only for the share that found nothing.

The lit surfaces of a view whose effects write the light of its screen read all three images at their pixel, through programs of their own, while a view without such effects keeps the programs that read none. An image that no effect of the view writes is an image of one black texel in its place, so a view with ambient occlusion alone pays two more reads of one texel that stays in the cache for each lit pixel, and no image of the size of the view.

### History and motion

Effects that measure each pixel with a few samples spread their samples differently in every frame and gather them over the frames. For them the G-buffer also keeps the motion of each pixel since the frame before, from the matrices of the camera and of each instance in both frames, and the view keeps the depth image of the frame before and the light it drew then. The light of the frame before is what reflections and indirect light take where their rays meet a surface, since this frame has not lit its surfaces yet.

The denoiser `Denoiser3D`, which the effects of the engine and of plugins share, takes the noise out of what an effect measured. Its temporal step blends each pixel with its history, which follows the motion to where the surface lay in the frame before. The history holds only where the depth of the frame before shows the same surface there, and it is clipped to the spread of the values around the pixel, so a surface that moves leaves no trail and a surface that changes takes its new values at once. Its spatial step blurs the result over steps of 1, 2, 4 and 8 pixels across surfaces of one depth and one facing only. A history that starts, in the first frame of a view, after a cut and in each tile of a capture, gathers the plain average of its frames until that average weighs as much as the share of the history, so its first frame leaves nothing that must fade. The noise of every effect of the engine turns over a cycle of `ViewEffect3D::kNoiseFrames` frames, 64. While a view holds still, with the same camera, instances, surfaces and lights, the history gathers the plain average of its frames without a test of the depth or a clip, since nothing but the noise changed, and once it gathered the 64 frames of the cycle, which hold every pattern of the noise once, the denoiser keeps that result while the view holds still, so the effect may skip measuring its frames with `Denoiser3D::keeps`. A still view therefore converges into an image that stays, and the renderer keeps an app that redraws on change drawing until then. An effect whose settings change calls `Denoiser3D::restart`, so the history gathers the frames of the new settings alone.

### Tiers

The 3D renderer runs on the modern tier on devices whose vertex and fragment stages read [storage buffers](../graphics/rhi.md#storage-buffers), as Metal, Direct3D, Vulkan, OpenGL 4.3, WebGPU and OpenGL ES 3.1 on a driver that gives both stages at least 4 do, and on the portable tier on WebGL2, OpenGL ES 3.0 and the other drivers of OpenGL ES 3.1. `graphics3d.tier()` tells which. An effect may run another way on the portable tier or on a device that lacks a format it needs, which it reports with `support()` as `fallback` with a reason, or not run at all, as `unsupported`. The log says once for each effect when it does not run as itself, and a view leaves an effect that cannot run out without an error, so a camera names the same effects on every device.

| Effect | Modern tier | Portable tier |
| --- | --- | --- |
| `ambientOcclusion` | Horizons, with their history. | Points of the hemisphere. |
| `contactShadows` | Rays with their history. | Rays with their history, and rays whose steps keep their places where the device draws no half floats. |
| `screenReflections` | Rays with their history. | Rays with their history, and `unsupported` where the device draws no half floats. |
| `screenGlobalIllumination` | Rays with their history. | `fallback`: the surfaces take the light of the sky alone. |

### Ambient occlusion

Ambient occlusion darkens the light of the sky in creases, corners and the gaps between objects, where the surfaces around a point hide much of the sky above it. It measures at half the size of the view, counting only surfaces within the `radius` in meters, so a wall far behind an object never darkens it. A sample that lands outside the view hides nothing, so the edges of the view darken no more than its middle. A pass at the size of the view then blurs the result over 16 pixels of half the size, each weighted by how near it lies and by how near its depth lies to the depth of the pixel, so the darkening of one surface never bleeds onto the surface behind it. The `intensity` scales the darkening.

The `method` picks how it measures. `horizons` searches along two slices of the hemisphere of each pixel for the highest surface on each side within the radius, and gives the share of the sky between the horizons, weighted by the cosine, that the surface sees. Each step along a slice finds the surface where the ray of its exact place meets the plane of the surface under it, so its point lies in the plane of the slice and a flat surface raises no horizon above itself and keeps all of its light. The slices turn every frame, and the history gathers them. `hemisphere` places 12 points through the hemisphere above each surface, turned by an angle of its own for each pixel, counts those that lie behind what the view sees, and takes the `bias`, a share of the radius, which keeps flat surfaces from darkening themselves. Without a method, the effect measures by the horizons on the modern tier and by the hemisphere on the portable tier.

```lua
local m = require('haylen.math')
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({position = m.vec3(0, 2, 6), effects = {'ambientOcclusion'}})
local wide = graphics3d.newAmbientOcclusion({radius = 2, intensity = 0.8})
graphics3d.addEffect('wideOcclusion', wide)
local overview = graphics3d.newCamera({position = m.vec3(0, 30, 30), effects = {'wideOcclusion'}})
```

### Contact shadows

Contact shadows are the short shadows where a surface meets another, such as the feet of a character on the ground, which the texels of a shadow map are too coarse for. From each pixel, the effect marches a short ray of `length` meters toward each light of the view that asks for `contactShadows`, at most three, through the depth that the view sees. A surface that the view sees in front of a step, within `thickness` meters behind it, holds back the light of that light at the pixel, fading toward the end of the ray. The lights may cast shadow maps too, and the contact shadows add the shadows that the maps miss.

```lua
local sun = world:addLight({type = 'directional', intensity = 3, direction = m.vec3(-1, -1, -0.5), castsShadows = true, contactShadows = true})
camera.effects = {'ambientOcclusion', 'contactShadows'}
```

### Reflections of the screen

The reflections of the screen show what the view sees in the surfaces that mirror it, such as a polished floor. At half the size of the view, the effect marches a ray from each surface smoother than `maxRoughness` along its reflection, spread by its roughness, through the depth that the view sees, up to `distance` meters, in 32 steps of one size on the screen that stop at the edge of the view, so a far object and a near one take as many steps. Its denoiser narrows its blur with the roughness of each surface, so a mirror keeps a sharp reflection and a rough floor a soft one. Where the ray meets a surface that faces it, it takes the light that the view drew there in the frame before. The reflection fades near the edges of the view, toward the end of the ray and toward the most rough, and where a ray finds nothing, the surface keeps reflecting the sky of its ambient and hemisphere lights, so the reflections never end at a hard line.

### Global illumination of the screen

The global illumination of the screen is the light that the surfaces a view sees bounce onto one another, such as the red of a wall on the floor beside it. At half the size of the view, the effect marches a ray from each surface into a direction spread over its hemisphere by the cosine, up to `distance` meters, and takes the light of the frame before where the ray meets a surface that faces it. The surfaces add what the rays found to their diffuse light and keep the light of the sky for the share of the rays that found nothing. It runs on the modern tier, and on the portable tier the surfaces take the light of the sky alone.

```lua
camera.effects = {'ambientOcclusion', 'screenReflections', 'screenGlobalIllumination'}
local mirror = graphics3d.newScreenReflections({distance = 30, maxRoughness = 0.4})
graphics3d.addEffect('longReflections', mirror)
print(graphics3d.tier(), graphics3d.newScreenGlobalIllumination():support().state)
```

### Effects of plugins

The renderer offers the effects by name. It offers the built-in ones as `ambientOcclusion`, `contactShadows`, `screenReflections` and `screenGlobalIllumination`, and an app or a plugin adds more with `addEffect`, the same way, so an effect of a plugin reads the same G-buffer and writes the same images as the built-in ones. An effect added with an owner leaves with it, and a camera that names an effect that nobody added raises `No effect of 3D views has the name "<name>". Add the effect with "addEffect" before a camera names it.` A camera with an `obliquePlane` cannot take effects, since the oblique plane bends the depth that the effects read distances from. A device that samples no depth image of the format of the views takes no effects either, which the error of the camera says.

A plugin writes an effect in C++ as a `graphics3d::ViewEffect3D`. It tells how it runs on the tier and the capabilities of the device, what it reads of a view, the motion and the light of the frame before, and the images it writes. Its `render` receives the G-buffer, the matrices of the view in this frame and the one before, the numbers that place its pixels, the images of the light of the screen and the lights with contact shadows, draws its passes through the frame composer and returns `true` while its images still change in a view that holds still. Its programs read the G-buffer with the functions of `haylen/3d/view3d.glsl` of the [shader library](../graphics/shaders.md), which unfold the normals and turn a pixel and its depth into a point in the space of the camera on every graphics API, with reversed or logarithmic depth, and a `Denoiser3D` of its own gathers its samples.

```cpp
#include "haylen/3d/graphics/Denoiser3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"

class Haze final : public haylen::graphics3d::ViewEffect3D {
  public:
    explicit Haze(haylen::graphics::Device& device) : denoiser(device, kLightFormat, {}) {}

    Support getSupport(haylen::graphics3d::Tier3D, const haylen::gpu::Device::Capabilities&) const override {
        return {};
    }
    Needs getNeeds(haylen::graphics3d::Tier3D, const haylen::gpu::Device::Capabilities&) const override {
        return {.motion = true};
    }
    Outputs getOutputs(haylen::graphics3d::Tier3D, const haylen::gpu::Device::Capabilities&) const override {
        return {.indirect = true};
    }
    bool render(const Surfaces& surfaces) override {
        // Draw passes that read surfaces.depth and surfaces.normals through surfaces.composer with noise that turns by surfaces.frame % kNoiseFrames, denoise them and write surfaces.indirect, and skip the passes while denoiser.keeps(surfaces).
        return denoiser.isSettling(surfaces);
    }

  private:
    haylen::graphics3d::Denoiser3D denoiser;
};

void HazePlugin::start(haylen::core::Engine& engine) {
    haylen::graphics3d::Renderer3D& renderer = engine.getService<haylen::graphics3d::Renderer3D>();
    connection = renderer.addEffect("haze", std::make_shared<Haze>(engine.getGraphics()));
}
```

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

Each splat draws as a quad that its vertex stage turns toward the camera. The stage reads the splat from three images of the cloud, projects the covariance of its gaussian onto the screen, adds a low-pass of 0.3 pixels so a splat never gets thinner than a pixel, and stretches the quad along the axes of the ellipse to three standard deviations, where the fragment stage discards what lies outside. The color comes from the spherical harmonics of the splat up to degree 4, seen from the direction of the camera, plus one half, as `KHR_gaussian_splatting` defines it. The images keep a splat in 40 bytes, with its center in floats and its turn, size and first color in half floats, and each number of its higher harmonics in one byte, so a splat of degree 3 takes 88 bytes of the memory of the GPU instead of the 236 bytes of its floats, and one of degree 4 takes 112 bytes instead of 344.

The splats blend in the color space of the cloud, as the extension asks, because the tool that made the cloud fitted its colors and opacities to that blending. The clouds of a view draw into a layer of their own, tested against the depth of the surfaces in front of them, and the layer then covers the light of the view as one surface, which decodes a cloud whose `colorSpace` is `'srgb'` to linear light. Clouds of one color space that no other blended surface parts share one layer, so overlapping rooms of one capture cost one pass. The tint of the instance multiplies the colors of the cloud, the tone mapping and the effects of the view treat the cloud as light like everything else, the clouds take part in the reactive mask of the antialiasing, and a mask of an effect of the post chain covers a cloud by its opacity.

The splats draw from the farthest to the nearest, so each view orders each cloud that it draws whenever the camera or the cloud moves, and two views of one cloud, such as a split screen, each draw it in their own order. A device with compute programs sorts on the GPU, with a radix sort over 16 bits of the logarithm of the distance from the camera, which leaves out the splats outside the view and writes how many the draw takes, so the CPU does no work for a splat. Every other device sorts by the same keys on the workers of the task pool and sends the order to the GPU, which takes a few milliseconds of the workers for a million splats. An orthographic camera orders the splats by their depth along its direction, and a camera and a cloud that hold still sort nothing. A cloud holds at most 16,777,216 splats, or as many as the images of the device hold, and a device that samples no images of floats or of half floats fails to make a cloud with a sentence that says so.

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

An outline is a line of a constant width around the silhouette of a mesh instance as a view sees it, such as the mark of a selected object, the item a player can pick up or a unit under the cursor. The property `outline` of an instance turns it on: `true` for a white line of 2 points, or a table of its `color`, its `width` in points of the screen, at most 32, and its `hiddenOpacity`, the share of its alpha where the instance lies behind other surfaces, `0.35` by default, so a selected unit behind a wall still shows faintly. The outline keeps its width at every distance and every density of the screen, and it fades over one pixel at its outer side.

```lua
local graphics3d = require('haylen.graphics3d')

local crate = world:add({mesh = crateMesh, materials = {wood}, outline = true})
crate.outline = {color = {r = 1, g = 0.8, b = 0.2, a = 1}, width = 3, hiddenOpacity = 0}
crate.outline = nil
```

A view draws its outlines in three steps. First the outlined instances draw a mask through the variant `outline` of the [surface contract](surfaces.md#variants), with the samples of the view and without the jitter of its antialiasing, so the line holds still and meets the smoothed edge of the instance. Each pixel of the mask holds the share that the instances cover, the share of it in sight, which the depth of the thin G-buffer decides with a tolerance of one percent of the distance, and the style of the outline. Then a search finds along each row of the mask the nearest covered pixel in sight and the nearest one hidden, within the widest outline of the view, and the edge finds along each column the nearest of those and draws the line over the destination of the view after its tone mapping, in the color of the nearest instance. The search and the edge cover only the part of the view that the outlined instances reach. An instance of the overlay queue keeps its outline in sight wherever it lies.

A view draws at most 16 different outlines in a frame, and a frame that asks for more fails with a sentence that says so, while every instance with the same color, width and hidden opacity shares one. A view whose world has no outline draws none of these passes and keeps none of their images. Outlines need the features `outlines` and `screenEffects` in [`graphics3d.features`](#features-of-3d), and a device that samples no depth image of a view draws no outline and warns once.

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

## Debug drawings

A debug drawing shows what a system knows over the views of 3D while it is on, such as the navigation mesh and the paths of `navigation3d`, the bodies and contacts of `physics3d` or the targets that an app tracks. Each drawing has a name and drawers, and the renderer calls every drawer of a drawing that is on once for each view of the frame with the `DebugDraw3D` of that view. A drawer draws lines, boxes, spheres, circles, capsules, cylinders and arrows in meters, and each line keeps its thickness in points of the screen at every distance, so a far box reads as clearly as a near one. It also draws labels of text at points of the world, such as the name of a unit or the state of a door. The drawings of 3D join the drawings of the debug plugin, so the key of the drawings, the console and [`debug.setDrawing`](../lua-api/debug.md#drawings) turn the drawings of 2D and 3D on together, by name. The function [`graphics3d.addDebugDrawer`](../lua-api/graphics3d.md#graphics3dadddebugdrawername-fn-options) adds a drawer in Lua, and `Renderer3D::addDebugDrawer` adds one in C++.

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

The lines draw unlit in one draw for each view, after the outlines and over the image of the view, through the camera without the jitter of its antialiasing, so they hold still. A line that tests its depth hides behind the surfaces in front of it, which needs the depth of the surfaces, so a line tests its depth only where the app keeps `screenEffects` or `transmission` in `graphics3d.features` and the device samples depth images, and otherwise draws over every surface, which the log says once. A line with `depthTest = false` always draws over every surface, as a marker that must stay in sight does. The renderer projects the point of each label of a view on the screen through its camera and hands the label to the debug plugin, which draws it centered above that point in the dark panel and the font of its windows, over every canvas and every surface. A label behind the camera or outside its view shows nothing, and a view into a render target shows no labels. Captures draw no debug drawing. A frame that draws as many lines as the frame before it allocates nothing.

## Depth

Each view has a depth image of its own, with the samples of its color. A view clears its depth and draws its opaque and masked surfaces with the depth test, so near surfaces hide far ones whatever order they were added in.

Depth follows the device, as the [coordinates guide](coordinates.md) explains. Where clip space runs from 0 to 1, a view draws reversed depth in a buffer of floats: the near plane at 1, the far plane at 0 and the test that keeps the greater depth. This keeps far surfaces apart. On a device whose clip space runs from -1 to 1, such as OpenGL without clip control, depth runs from the near plane to the far plane with the test that keeps the smaller depth, and a device without depth in floats draws into 24 bits of depth. A camera with logarithmic depth draws its surfaces through programs that write a depth that grows with the logarithm of the distance, as the [cameras guide](cameras.md#depth) explains.

## Occlusion of anchors

A view measures how much of each [anchor](anchors.md) of its camera that asks for occlusion it sees. The first view of the camera in a frame where an anchor, the camera or the world changed draws its thin G-buffer, and after its surfaces one small pass draws one texel for each anchor into an image of its own. Each texel compares the depth of the G-buffer around the point of the anchor with the depth of the point and keeps the share of the patch that lies in front of the surfaces, with a tolerance of one percent of the distance, so a label on a wall stays seen. A part of the patch outside the view or behind the camera is not seen. The image comes back from the GPU a frame or more later, and the fade of the anchors covers that wait. A frame where nothing changed draws no pass and reads nothing back, so it allocates nothing. A device that samples no depth image of a view measures nothing, warns once and keeps every anchor seen.

## What reaches the GPU

The renderer keeps the data of every instance of a world on the GPU: its world matrix, the matrix that turns its normals and its tint, in a block of a uniform buffer of the world. The first frame that draws a world sends every instance. Later frames send only the instances that the world lists as changed, so a frame where ten instances moved sends ten blocks, and a frame where nothing moved sends nothing. A world that grows past its buffer takes a buffer twice as large, and a world that no longer exists gives its buffer back.

Each draw binds the block of its instance, the block of the lights of its view, the buffers of its mesh and, when its material changes, the block of the material. The blocks of the view and the material go again after each change of pipeline. The lights of a view lie in a uniform buffer of the view, which takes them again only in a frame where the camera or a light changed, so a frame that moves a light sends one block of lights, as a frame that moves the camera does.

## What a frame costs

The views of a frame skip what their cameras cannot see, sort their draws and choose their lights on the job system, in parallel, with no Lua involved. A frame that draws what the frame before it drew allocates nothing: the views keep their images, their G-buffers, their lists of draws and lights and their buffers, the effects keep their images for each view, and the pipelines live with the programs once a view made them. The thin G-buffer draws the opaque and masked surfaces once more, outlines add a pass of their instances and two passes over the part of the view that they reach, and ambient occlusion adds a pass at a quarter of the pixels of the view and one at all of them, while the lit surfaces of a view without effects read no occlusion image at all, through programs of their own. Only the frame thread records the passes and the draws.

## The frame in a GPU capture

A [GPU capture](../tools/developer-tools.md#gpu-captures) shows the passes of each view in the debug group `haylen-view3d`, with a group for each step of the view inside it:

| Group | What its passes do |
| --- | --- |
| `haylen-culling3d` | Test the copies of large batches and runs, and draw the depth of the occluders with its pyramid, on a device that [culls on the GPU](render-worlds.md#culling-on-the-gpu). |
| `haylen-shadows3d` | Draw the shadow tiles and the moments of the lights that cast shadows. |
| `haylen-gbuffer3d` | Draw the thin G-buffer, the occlusion of anchors, the masks of outlines and the masks of the effects of the lens. |
| `haylen-effects3d` | Run the effects of the screen, each in a group of its name, such as `ambientOcclusion`. |
| `haylen-surfaces3d` | Light the surfaces of the view, then weigh and reveal its blended surfaces, and draw its surfaces without tone mapping. |
| `haylen-post3d` | Run the effects of the lens, each in a group of its name, such as `bloom`, then the antialiasing, the history, the exposure, the resolution scale and the display. |

The bake of environments draws in the group `haylen-environments3d` before the first view, and the image of each view reaches the screen in the group `haylen-screen` of the frame. The groups follow the steps that draw in the frame, so a view without effects has no `haylen-effects3d`:

```lua
local async = require('async')
local debug = require('haylen.debug')

-- The debugger of the capture tool shows each view of the captured frame by its steps.
async.spawn(function()
    local capture, message = debug.captureGpuAsync({frames = 1}):await()
    print(capture and capture.path or message)
end)
```

## Plugins of any language

Plugins of every language that calls C reach the renderer through seven services of the plugin contract, which the 3D graphics plugin provides. `haylen.graphics3d.Materials3D` makes materials under an owner from the bytes of a surface shader or a raw shader, or with the standard surface and its base color, metal, roughness, light and alpha, and sets the uniforms of their shaders by name. `haylen.graphics3d.Parameters3D` sets the [parameters of the scene](surfaces.md#parameters-that-materials-share), which every material shares. `haylen.graphics3d.Passes3D` adds [passes](#passes) that draw with those materials, `haylen.graphics3d.PostEffects3D` adds [post materials](#post-materials) from the bytes of a shader with their stage and passes and sets their uniforms by name, and `haylen.graphics3d.ToneMappings3D` adds [tone mappings](#tone-mappings-of-an-app) from the bytes of a shader. `haylen.graphics3d.Antialiasings3D` adds antialiasing methods of plugins, such as the upscaler of a maker of GPUs, whose `render` receives the images of the light, the output, the depth, the motion, the automatic exposure, the reactive mask and the colors of a view as ids of `haylen.gpu.NativeInterop` with the jitter, the exposure, the matrices of the camera and the history of the view, as [the frame data of upscalers](#the-frame-data-of-upscalers) describes, records its work through the native scopes of that service and returns the image that holds the smooth light. `haylen.graphics3d.CameraControls3D` adds kinds of [camera control](cameras.md#controls-of-plugins), which apps make by their names. Each of the others takes a name, which a camera names in its chain, its tone mapping or its antialiasing as it names a built-in one, and an owner, whose end takes it out of the renderer. A shader that the renderer cannot run fails the call with the sentence that says why.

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

## From C++

`graphics3d::Graphics3DPlugin` runs `graphics3d::Renderer3D`, a `graphics::FrameSource` of the frame composer, as the [rendering guide](../graphics/rendering.md) of both dimensions explains, and provides it as the source-only service `haylen.graphics3d.Renderer3D`, which a plugin finds with `engine.getService<graphics3d::Renderer3D>()`.

```cpp
#include "haylen/core/Engine.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"

void MyScene::render(haylen::core::Engine& engine) {
    haylen::graphics3d::Renderer3D& renderer = engine.getService<haylen::graphics3d::Renderer3D>();
    renderer.render(world, camera, {.order = 0});
}
```

The function `Renderer3D::render` takes the world as a `std::shared_ptr`, which the view keeps until the frame ends. The function `Renderer3D::addEffect` adds an effect of the screen under a name with an optional `core::Lifetime` of its owner and returns its `core::Connection`, whose blocking keeps the views from running the effect. The function `Renderer3D::getStats` returns the views, passes, draw calls, effects run, instances, culled instances, instances past their draw distances, instances drawn at a coarser level of detail, lights taken and cut, shadow tiles drawn and kept, pipeline changes and uploaded bytes of the last frame, and `Renderer3D::getLightBudget` returns the most lights of one view, which the key `lights` of the `graphics3d` section of `haylen.json` sets. The function `Renderer3D::capture` draws a capture with `Renderer3D::CaptureOptions` and hands a `Renderer3D::Capture` or the sentence of its failure to its callback on the frame thread, which a `core::Lifetime` of its owner guards.

```cpp
renderer.capture(world, camera, {.width = 7680, .height = 4320}, [](std::optional<haylen::graphics3d::Renderer3D::Capture> capture, const std::string& error) {
    if (!capture) {
        haylen::core::Log::error(error);
        return;
    }

    haylen::core::Log::info(std::format("The capture took {} tiles.", capture->tiles));
}, lifetimes.getLifetime());
```
