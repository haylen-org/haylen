# 🔦 3D path tracing

This guide explains path tracing, which draws a 3D view by following the light through its world: what it shows that the usual drawing does not, how to turn it on, how its image gets clean over many frames, how to save a finished image, what it leaves to the usual drawing and what it costs. The [`haylen.graphics3d` reference](../lua-api/graphics3d.md#camera3d) lists every option.

## What a path is

A view usually draws each surface on its own and works out its light from the lamps and the sky. Light that bounces from one surface to another has to come from an estimate, such as a [reflection probe](reflection-probes.md) or an [effect of the screen](post-processing.md#effects-of-the-screen).

Path tracing follows the light itself. From each pixel a ray goes into the world, meets a surface, takes the light that the lamps and the sky give it there, bounces off in a direction that the material picks and goes on to the next surface. That chain is a path. One path gives a rough guess of the pixel, and the average of many paths gives its light as the real world has it:

- Shadows are as soft as the lamp is large.
- A red wall colors the white floor beside it.
- A mirror shows what stands behind the camera, and a mirror in that mirror too.
- Glass bends what lies behind it, by its thickness and its index of refraction.

The guesses of the first paths differ, so the image starts with noise and gets clean while more paths join. It suits a still image: the photo mode of a game, a product in a store, a room in a planner, a thumbnail, or a picture to compare the usual drawing with. It does not suit a world that moves in every frame, since each change starts the image over.

## Tracing a view

Set `pathTracing` of a camera, and its view traces from the next frame on. An empty table takes every default:

```lua
local graphics3d = require('haylen.graphics3d')

local camera = graphics3d.newCamera({clear = 'environment'})
camera.pathTracing = {}

-- More paths for a dark room, and more bounces for a hall of mirrors.
camera.pathTracing = {samples = 2048, bounces = 16}

-- The view draws its surfaces again.
camera.pathTracing = nil
```

| Option | Default | What it changes |
| --- | --- | --- |
| `samples` | `512` | The paths that each pixel follows until the image is done, up to 65536. Four times the paths halve the noise. |
| `bounces` | `8` | The most surfaces that light bounces off on its way to the camera, up to 32. One bounce gives the light of the lamps and the sky alone. Glass that lets a path through takes no bounce. |
| `denoise` | `true` | Whether the finished image loses the noise that its samples left. |
| `frameTime` | `1 / 30` | The seconds that a frame may take while the image gathers its paths. |

In C++, the same options are a `graphics3d::PathTracing3D`:

```cpp
camera.pathTracing = haylen::graphics3d::PathTracing3D{.samples = 2048, .bounces = 16};
```

An app that lists its [features of 3D](rendering.md#features-of-3d) names `pathTracing` for it.

## How the image gathers

The app never waits for the image. Each frame follows as many paths as fit in `frameTime`, by the time that the GPU takes where the device tells it and by the time between two frames elsewhere. The first frames follow few paths, and the count grows while the frames stay short.

While the scene gets ready and before every pixel holds its first path, the view draws its surfaces as usual, so the picture never goes black. The image then takes their place and gets clean on the screen.

The method `camera:pathTracingProgress(world)` tells how far the image of the world is, for a progress bar or a button that waits:

```lua
function Scene:update(dt)
    local progress = self.camera:pathTracingProgress(self.world)
    if progress == nil then
        self.label = 'Not tracing'
    elseif progress.state == 'unsupported' then
        self.label = progress.reason
    else
        self.label = string.format('%d of %d paths', progress.samples, progress.total)
    end
end
```

| State | What it means |
| --- | --- |
| `preparing` | The programs compile, or the surfaces of the world are on their way into the memory of the GPU. |
| `tracing` | The image gathers its paths, or smooths its noise at the end. |
| `done` | The image holds every path and stays as it is, at almost no cost. |
| `unsupported` | The device or the camera cannot trace, for the `reason` that the answer holds, and the view draws its surfaces. |

The answer holds for the world and the camera as they are at that moment. So once the app gives the camera another world, moves an instance or changes a light, the state is `preparing` with no sample at once, before a frame draws the change, and an app that waits for `done` never takes the image of the world before.

In C++, `Renderer3D::findPathTracing(world, camera)` gives the same answer.

The image starts over when anything that it shows changes: the camera moves or turns, the view changes its size, or an instance, a mesh, a material, a texture, a light or the sky changes. So hold a camera still for the image to finish. A material that shows a video, or a render target that the app draws into in every frame, changes in every frame and keeps the image at its first paths for good, so show a still frame of it while the view traces. An [embedded app](../platform/embedded-apps.md) that a material shows counts as such a target while it runs. A render target that the app drew once changes nothing more, and the image finishes.

The smoothing at the end averages neighbor pixels only where their surfaces look alike, by their normals, their distances and their colors, so edges and textures stay sharp. A picture that must hold nothing but its paths, such as a reference to measure with, turns it off and takes more samples.

## Saving the finished image

A [capture](rendering.md#captures) of a camera that traces waits until every pixel holds all its paths, whatever its size, so what arrives is the finished image:

```lua
local async = require('async')
local graphics3d = require('haylen.graphics3d')
local storage = require('haylen.storage')

async.spawn(function()
    camera.pathTracing = {samples = 1024}
    local shot = graphics3d.captureAsync(world, camera, {width = 1920, height = 1080}):await()
    camera.pathTracing = nil
    storage.writeTextAsync('photos/room.png', shot.image:encodePngAsync():await()):await()
end)
```

The world has to hold still for that. Every change starts the image over, and a tile whose image started over 128 times draws at most 128 more frames and then gives the image that it has. So a capture of a world that never holds still, such as one with a walking character or a video, ends too, with few paths in each pixel and much noise. Pause what moves until the capture answers.

## What the paths see

Paths go through the world as it is, not through what the view drew, so a mirror shows what stands behind the camera:

- The triangles of every mesh instance and of every copy of a batch, at their finest level of detail and at any distance. The coarser levels and the instances that show only from a distance on leave the image.
- The base color, metal, roughness, normal and emissive textures of the materials, with the clear coat, the sheen, the thin film, the anisotropy, the specular layer, the diffuse transmission and glass with its thickness, its color and its dispersion.
- Every type of [light](lighting.md). The light of the sky and of a rectangle or a disk always stops at what stands in its way. A directional, point or spot light does so when it `castsShadows`, and its `sourceRadius` or `sourceAngle` softens the shadow in place of its shadow filter. Mirrors show rectangles and disks, while the camera sees no light itself.
- Which instances cast and receive shadows, and which show only their shadow.
- The [environment](environment.md) of the view. Its `ambientIntensity` and `reflectionIntensity` scale what it lights. The paths always take the sky itself, also where `ambient` names a color, a gradient or harmonics. Under the [sky of an atmosphere](environment.md#the-sky-of-an-atmosphere), the views of one world that trace paths share the sun and the moon as the air dims them for the first of those views.
- The layers of the camera and of the lights.

Everything that the view does with its light stays the same: the exposure, the tone mapping, the grading and the effects of the lens.

## What the usual drawing keeps

Some surfaces have no form that paths can meet. The view draws them as usual, over the image and hidden by what stands in front of them, but no path sees them, so they cast no shadow in the image and no mirror shows them:

- Materials with a [surface shader](surfaces.md), a [raw shader](raw-shaders.md) or a [material graph](material-graphs.md).
- The models `shadowOnly`, `normal`, `depth`, `distance` and `matcap`, and materials with an environment mapping, a blend besides `normal`, a stencil, [clip planes](materials.md#cutting-surfaces-with-planes), an overlay, lines alone, `toneMapped = false`, a `colorWrite` that leaves channels out or a `depthTest` besides `nearer` and `nearerOrEqual`.
- Instances that a [clip group](materials.md#clip-groups) with planes cuts.
- Skinned meshes, meshes with morph targets and [batches written by compute programs](surfaces.md#batches-written-by-compute-programs), which move on the GPU.
- Sprites, texts, lines, points, particles, splats, [volumes](volumes.md) and decals.

A blended surface or glass that the paths see writes no depth, so a surface of this list draws over the glass that stands in front of it.

The paths leave out these parts of a material or a light:

| Part | What the image shows instead |
| --- | --- |
| The models `toon` and `hair` | The lit model with the same colors. |
| Relief, bump, detail and displacement maps, and flakes | The surface without them. |
| Subsurface scattering | Plain diffuse light. |
| Stochastic tiling | The texture with its repeats. |
| The [distance fade](materials.md#distance-fade) of a material | The surface whole at any distance. |
| Baked light and occlusion textures | The light of the paths, which darkens corners by itself. |
| The `reflectionEnvironment` of a material, and reflection probes | What the paths meet. |
| The profile and the cookie of a light | Its light without them. |
| A light with a negative intensity | Nothing. |
| The [fog](fog.md) | The light of a clear world. The fog of the view then lies over the image, by the distance of the first surface of each pixel, and covers the materials with `fog = false` as well. Mirrors show the world without fog. |
| The filter `nearest` of a texture | The filter `linear`. |

## Cameras and devices

A view needs a device that runs compute programs with 8 storage buffers and reads storage buffers in its fragment stage. WebGL2 and OpenGL ES 3.0 have neither. The driver also needs to compile a program of that size, which the capability [`largeComputePrograms`](../graphics/rhi.md#driver-issues) tells. The [capabilities](performance.md#what-a-device-draws-with-less) tell before the first frame, under the kind `pathTracing`:

```lua
local paths = graphics3d.capabilities().features.pathTracing
if paths.state ~= 'supported' then
    print(paths.reason)
end
```

A device that lacks it draws the surfaces, and the log says so once. The views of the two eyes of a headset and a camera with an [oblique plane](cameras.md#oblique-planes) or [clip planes](cameras.md#clip-planes) trace no paths, and their progress says why. A world whose surfaces or a view whose image outgrow one storage buffer of the device answers `unsupported` with its reason too. A [debug view](performance.md#seeing-why-with-a-debug-view) shows the surfaces while it is on.

## What it costs

- **Memory.** Each pixel takes 32 bytes, and 32 more once the image smooths. A view of 1920 by 1080 takes about 130 MB with both. A camera with a lower [`resolutionScale`](rendering.md#resolution-scale) takes less.
- **Textures.** The textures of the traced materials share one texture array with one size, so many large textures shrink together, and the log tells their size once.
- **The start.** The first image waits while the meshes come back from the GPU and a search tree over their triangles builds on the task pool, which takes longer for millions of triangles. An instance that moves later builds only the small tree over the instances.
- **The rest of the frame.** The shadows and the surfaces under the image still draw. A traced view keeps its size and its shadows under the [adaptive quality](rendering.md#adaptive-quality), but the time of its paths counts in the frame, so the other views may shrink while it gathers.
