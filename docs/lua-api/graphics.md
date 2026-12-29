# 📖 `haylen.graphics`

The module `haylen.graphics` makes the resources that every kind of drawing shares: buffers, textures, render targets, images on the CPU, fonts, font families and vector images. It also runs the compute programs of shaders on the GPU, which write buffers and storage textures that draws read. It also names the graphics API and what the device can do: its capabilities, what it does with each pixel format and the range of depth. Drawing in 2D, and the materials that draw with shaders, live in [`haylen.graphics2d`](graphics2d.md). The [rendering guide](../graphics/rendering.md) explains how the engine draws, and the [text guide](../graphics/text.md) explains fonts.

```lua
local graphics = require('haylen.graphics')
```

## Functions

### Graphics device

#### graphics.apiName()

Returns the name of the graphics API that the GPU device draws through: `'metal'`, `'direct3D12'`, `'direct3D11'`, `'vulkan'`, `'openGl'`, `'openGlEs'`, `'webGl2'`, `'webGpu'`, `'port'` on the device of a port to another platform, or `'none'` on the headless platform, where nothing draws. It is the value of [`haylen.graphicsApi`](haylen.md#haylengraphicsapi). The [RHI guide](../graphics/rhi.md#choosing-the-graphics-api) lists the APIs of each platform.

```lua
local graphics = require('haylen.graphics')
local log = require('haylen.log')

log.info('Rendering with ' .. graphics.apiName())
if graphics.apiName() == 'webGl2' then
    log.info('The browser draws through WebGL 2, so programs compile when the first draw needs them.')
end
```

#### graphics.maxTextureSize()

Returns the largest width and height in pixels that a texture or render target can have on this device, which is never more than [`graphics.maxImageSize()`](#graphicsmaximagesize). A larger size raises `Texture dimensions exceed the device limit.`.

```lua
local graphics = require('haylen.graphics')

local size = math.min(4096, graphics.maxTextureSize())
local atlas = graphics.newRenderTarget(size, size)
print(atlas.width, graphics.maxTextureSize())
```

#### graphics.trim()

Gives back to the system the GPU memory that the device holds for later, such as the empty memory blocks and the upload memory that a burst of loads left behind, as the [RHI guide](../graphics/rhi.md#memory-held-for-later) describes. The engine already trims once no frame needed that memory for two seconds and when the system warns that its memory is low, so an app calls it only at a moment it knows about, such as after it left a level and released its art. It never waits for the GPU, and what the frames in flight still read goes as they finish.

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')

assets.releaseUnused()
graphics.trim()
```

#### graphics.maxImageSize()

Returns the longest side in pixels that an `Image` can have on every platform, 16384. It keeps every image within the memory of a device and within the 32-bit arithmetic of its pixels. The images that `graphics.newImage` and `graphics.decodeImage` make and the rasters of vector images never have a longer side.

```lua
local graphics = require('haylen.graphics')

local side = math.min(8192, graphics.maxImageSize())
local canvas = graphics.newImage(side, 64)
print(canvas.width)
```

#### graphics.capabilities()

Returns a table of what the GPU device of this app can do, as the [RHI guide](../graphics/rhi.md#capabilities) reports it for each graphics API. The values come from the GPU when the device starts, so they differ between machines.

| Field | Type | Meaning |
| --- | --- | --- |
| `maxTextureSize` | integer | The largest side in pixels of a flat texture or render target, the value of [`graphics.maxTextureSize()`](#graphicsmaxtexturesize). |
| `maxArrayLayers` | integer | The most layers of an array texture. |
| `maxVolumeSize` | integer | The largest side in pixels of a volume texture, along its width, its height and its slices, which the 3D renderer reads for volumes such as the grids of fog and light. |
| `maxCubeSize` | integer | The largest side in pixels of the square faces of a cube texture, such as the faces of an environment map. |
| `cubeArrays` | boolean | Whether textures of the kind `'cubeArray'` exist and shaders sample them. OpenGL ES before 3.2 and WebGL2 have none. |
| `imageViews` | boolean | Whether [`texture:view`](#textureviewoptions) makes views of textures. OpenGL ES without a texture view extension and WebGL2 have none. |
| `multisampledTextures` | boolean | Whether shaders read the samples of a render target of several samples one by one, as a resolve that weighs each sample by its brightness does. OpenGL ES before 3.1 and WebGL2 have none. |
| `depthLayers` | boolean | Whether a pass draws depth into a layer after the first of a depth texture of layers, such as the later cascades of shadow maps. It is `true` on every device but one driver of the [driver issues](../graphics/rhi.md#driver-issues). |
| `colorlessFragmentDepth` | boolean | Whether a draw that writes no color keeps the depth that its shader writes, which the depth prepass of a 3D view with logarithmic depth needs. It is `true` on every device but one driver of the [driver issues](../graphics/rhi.md#driver-issues). |
| `depthReadsBesideComparisons` | boolean | Whether a draw that samples a depth image through a sampler that does not compare keeps the comparisons of its other samplers, which the shadows of 3D need. It is `true` on every device but one driver of the [driver issues](../graphics/rhi.md#driver-issues), where 3D views draw without shadows. |
| `largeComputePrograms` | boolean | Whether the driver compiles compute programs as large as the one that traces the paths of 3D. It is `true` on every device but one driver of the [driver issues](../graphics/rhi.md#driver-issues), where 3D views trace no paths. |
| `depthRange` | string | The range of depth of clip space, as [`graphics.depthRange()`](#graphicsdepthrange) returns it. |
| `independentBlend` | boolean | Whether each color target of a draw takes a blend of its own. |
| `depthResolves` | list of strings | The ways a render target of several samples resolves its kept depth on this device, from `'sampleZero'`, `'min'` and `'max'`, or an empty list where the graphics API resolves no depth. |
| `memorylessAttachments` | boolean | Whether the samples and the depth of a memoryless render target take no memory, as on the tile GPUs of phones and Apple silicon Macs. |
| `mobileGpu` | boolean | Whether the GPU is the one of a phone, a tablet, a television or a headset, whose 3D views [start with a lower quality](../3d/rendering.md#quality). It is true in every app on iOS, iPadOS, tvOS, visionOS and Android, whatever the GPU and the graphics API. On a page it tells whether a finger is the main input, as on a phone or a tablet, since a browser does not name the kind of its GPU. |
| `gpuTiming` | boolean | Whether the device measures the time the GPU takes for a frame, which [`debug.stats()`](debug.md#debugstats) reports. |
| `passTiming` | boolean | Whether the device measures the time the GPU takes for each pass of a frame, which [`debug.frame()`](debug.md#debugframe) reports while [`debug.setPassTiming`](debug.md#debugsetpasstimingenabled) is on. |
| `occlusionQueries` | boolean | Whether the device tells if anything that it drew passed the depth test, which renderers ask through its [occlusion queries](../graphics/rhi.md#occlusion-queries). |
| `maxAnisotropy` | integer | The most samples of anisotropic filtering that the option `anisotropy` of a texture takes, 1 on a device without anisotropic filtering. |
| `maxLodBias` | number | The largest bias of the level of detail that the option `lodBias` takes in either direction, 0 on a device whose samplers take no bias, such as Metal, OpenGL ES, WebGL2 and WebGPU. |
| `borderColors` | boolean | Whether textures read a border color through the wrap `'border'`. WebGL2 and WebGPU have none. |
| `maxBufferSize` | integer | The most bytes of one buffer of any usage, which also bounds a texture that fills with a color. |
| `maxVertexStorageBuffers` | integer | The most [storage buffers](../graphics/rhi.md#storage-buffers) that a vertex shader reads, at most 8. OpenGL ES 3.0, WebGL2 and the drivers of OpenGL ES 3.1 that read fewer than 4 in a stage have none. |
| `maxFragmentStorageBuffers` | integer | The most storage buffers that a fragment shader reads, at most 8, with none on the same devices. |
| `maxStorageBufferSize` | integer | The most bytes of one storage buffer, 0 on a device without storage buffers. |
| `indirectBuffers` | boolean | Whether buffers take the usage `'indirect'`. OpenGL ES 3.0 and WebGL2 have none. |
| `multiDrawIndirect` | boolean | Whether one indirect draw of the engine runs its records as one command of the graphics API, which Direct3D 12, Vulkan with that feature and OpenGL 4.3 do. |
| `indirectDrawCount` | boolean | Whether the GPU writes how many records an indirect draw of the engine runs, which Direct3D 12, Vulkan 1.2 and OpenGL 4.6 offer. |
| `indirectFirstInstance` | boolean | Whether the records of an indirect draw of the engine start their instances at another one than 0, which Metal, Direct3D and OpenGL 4.3 do, as Vulkan, WebGPU and OpenGL ES do with a feature or an extension. |
| `nativeBundles` | boolean | Whether the parts of frames that the engine records once run as commands that the graphics API recorded, which WebGPU offers, while other devices make the recorded calls again. |
| `compute` | boolean | Whether the device runs [compute programs](#computeprogram). Metal, Direct3D, Vulkan, WebGPU, OpenGL 4.3 and OpenGL ES 3.1 have them, while OpenGL ES 3.0 and WebGL2 have none. |
| `maxComputeStorageBuffers` | integer | The most storage buffers that a compute program reads and writes, 0 without compute programs. |
| `maxStorageImages` | integer | The most storage textures that a compute program writes, 0 without compute programs. |
| `readableStorageImages` | boolean | Whether a compute program reads the storage textures of the format `'r32Float'` that it writes, which the Apple GPUs before the A11 do not. |
| `maxWorkgroupSize` | list of integers | The most invocations of a workgroup along each of the three axes. |
| `maxWorkgroupInvocations` | integer | The most invocations of a workgroup in all. |
| `maxWorkgroupCount` | integer | The most workgroups that a dispatch runs along each axis. |
| `subgroups` | boolean | Whether shaders whose stages declare `@requires subgroups` draw, with the [subgroup functions](../graphics/shaders.md#requirements) of their fragment stages. Vulkan devices with them, Metal on Apple GPUs from the A14 and on the Macs of the family Mac 2 and WebGPU with the feature have them, while Direct3D, OpenGL, OpenGL ES and WebGL2 have none. |
| `multiview` | boolean | Whether shaders whose vertex stages declare `@requires multiview` draw, in passes of two views at once. Vulkan, Metal on the Apple5 and Mac2 families, OpenGL and OpenGL ES with `GL_OVR_multiview2`, WebGL2 with `OVR_multiview2` and Direct3D 12 with shader model 6.1 and view instancing have it, while Direct3D 11 and WebGPU lack it. |
| `multiviewFaces` | boolean | Whether the fragment stage of a shader whose vertex stage declares `@requires multiview` reads `gl_FrontFacing`. Every device with `multiview` has it but Direct3D 12. |
| `shadingRateTile` | integer | The side in pixels of the square tiles whose shading rate the engine picks for the [variable rate shading](../3d/rendering.md#variable-rate-shading) of 3D, 0 on a device without it. Direct3D 12 with the second tier of variable rate shading and Vulkan with `VK_KHR_fragment_shading_rate` have it. |
| `maxUniformBlockSize` | integer | The most bytes of one uniform block of a shader. |
| `uniformBufferAlignment` | integer | The multiple of bytes, 256, at which the uniform blocks of shaders read a uniform buffer. |

```lua
local graphics = require('haylen.graphics')

local capabilities = graphics.capabilities()
local slices = math.min(64, capabilities.maxVolumeSize)
local face = math.min(1024, capabilities.maxCubeSize)
print('A volume of ' .. slices .. ' slices and cubes of ' .. face .. ' pixels fit this device.')
```

#### graphics.formatSupport(format)

Returns a table of what the GPU device does with a pixel format, so an app picks a format that the device has. The formats are the uncompressed color formats `'r8'`, `'rg8'`, `'rgba8'`, `'rgba8Srgb'`, `'bgra8'`, `'rgb10A2'`, `'rg11B10Float'`, `'r16Float'`, `'rg16Float'`, `'rgba16Float'`, `'r32Float'`, `'rg32Float'` and `'rgba32Float'`, the depth formats `'depth16'`, `'depth32Float'`, `'depth24Stencil8'` and `'depth32FloatStencil8'`, the BC formats `'bc1'`, `'bc1Srgb'`, `'bc2'`, `'bc2Srgb'`, `'bc3'`, `'bc3Srgb'`, `'bc4'`, `'bc4Snorm'`, `'bc5'`, `'bc5Snorm'`, `'bc6hUfloat'`, `'bc6hFloat'`, `'bc7'` and `'bc7Srgb'`, the ETC2 and EAC formats `'etc2Rgb8'`, `'etc2Rgb8Srgb'`, `'etc2Rgb8A1'`, `'etc2Rgb8A1Srgb'`, `'etc2Rgba8'`, `'etc2Rgba8Srgb'`, `'eacR11'`, `'eacR11Snorm'`, `'eacRg11'` and `'eacRg11Snorm'`, and the ASTC formats of every block size from `'astc4x4'` to `'astc12x12'`, which are `'astc4x4'`, `'astc5x4'`, `'astc5x5'`, `'astc6x5'`, `'astc6x6'`, `'astc8x5'`, `'astc8x6'`, `'astc8x8'`, `'astc10x5'`, `'astc10x6'`, `'astc10x8'`, `'astc10x10'`, `'astc12x10'` and `'astc12x12'`, each also with `Srgb` and with `Hdr` after its name, such as `'astc6x6Srgb'` and `'astc6x6Hdr'` of the HDR profile. Another name raises `bad argument #1 to 'formatSupport' (unknown value '<name>')`.

| Field | Type | Meaning |
| --- | --- | --- |
| `sample` | boolean | Whether textures of the format exist and draws sample them. A block compressed format that the device lacks is `false`, and the [texture guide](../graphics/rendering.md#compressed-textures) explains how an app ships the formats of each target. |
| `filter` | boolean | Whether draws sample the format with the `'linear'` filter. |
| `compareFilter` | boolean | Whether a depth format blends the comparisons of the four nearest texels when a sampler compares it with linear filters, as the soft edges of shadows need. |
| `render` | boolean | Whether render targets, or depth attachments for the depth formats, of the format exist. Block compressed formats never render. |
| `blend` | boolean | Whether draws blend into render targets of the format. |
| `storage` | boolean | Whether shaders write the format as a storage image. |
| `mipmaps` | boolean | Whether the GPU generates the mipmaps of a texture of the format from its first level, as the option `mipmaps` of a texture made from pixels or from one level asks. Depth and block compressed formats never do. |
| `blockCopies` | boolean | Whether the GPU writes textures of the block compressed format from blocks that a compute shader encoded. It is `false` for every other format, on devices without compute shaders and for the BC6H and BC7 formats on Direct3D 11. |
| `sampleCounts` | list of integers | The sample counts that render targets and depth attachments of the format take, from one sample up, such as `{1, 4}`, or an empty list for a format that the device does not draw into. A color format that takes more samples than one also resolves into a texture of one sample. |
| `sampledCounts` | list of integers | The sample counts above one of the render targets of the color format whose samples shaders read one by one, such as `{2, 4, 8}`, or an empty list where `multisampledTextures` is `false` and for the depth formats. |

```lua
local graphics = require('haylen.graphics')

local light = graphics.formatSupport('rgba16Float')
print('The most samples of a light buffer: ' .. light.sampleCounts[#light.sampleCounts])

local format = graphics.formatSupport('astc6x6').sample and 'astc6x6' or 'bc7'
print('The textures of this device use ' .. format .. '.')
```

#### graphics.depthRange()

Returns the range of depth in the clip space of this device, `'zeroToOne'` or `'negativeOneToOne'`, which the projections of [`haylen.math`](math.md) take as their `depthRange`, so a projection matches the device that draws, as the [coordinates guide](../3d/coordinates.md#depth) explains. Every device takes `'zeroToOne'`, except OpenGL, OpenGL ES and WebGL2 on a driver without clip control.

```lua
local graphics = require('haylen.graphics')
local m = require('haylen.math')

local projection = m.perspective({nearPlane = 0.1, depthRange = graphics.depthRange()})
print(projection:apply({0, 0, -0.1}).z)
```

#### graphics.setStreaming(options)

Sets how the [streamed textures and meshes](../graphics/rendering.md#streaming) share memory. An unknown key raises `Unknown option "<key>".`

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `budget` | integer | `268435456` | The most bytes that the levels of the streamed textures and meshes take, 256 MB by default, from 0 to 1099511627776. The smallest levels of every one always stay. |

```lua
local graphics = require('haylen.graphics')

graphics.setStreaming({budget = 384 * 1024 * 1024})
```

#### graphics.streaming()

Returns a table with what the streamed textures and meshes hold and need.

| Field | Type | Description |
| --- | --- | --- |
| `budget` | integer | The budget in bytes. |
| `bytes` | integer | The bytes of the levels that they hold, with the ones on their way and the ones that the GPU still reads. |
| `wantedBytes` | integer | The bytes that they would hold with every level that the last frames asked for. A value above the budget means that some draw softer or simpler. |
| `textures` | integer | The count of the streamed textures. |
| `meshes` | integer | The count of the streamed meshes. |
| `pageBytes` | integer | The bytes of the pages of points that [large point clouds](../3d/point-clouds.md#what-clouds-cost) hold on the GPU, which count in `bytes`. |
| `loading` | integer | The count of the loads of levels under way. |
| `reduced` | integer | The count of the textures and meshes of the last frame that get smaller levels than it asked for, since the budget holds no more. |

```lua
local graphics = require('haylen.graphics')

local streaming = graphics.streaming()
print(streaming.textures, streaming.meshes, streaming.loading, streaming.bytes / (1024 * 1024) .. ' MB')
```

#### graphics.renderGraph()

Returns the description of the [render graph](../graphics/rendering.md#the-render-graph) that compiled last, the passes of the frame that drew last with the images they draw. The drawing of the next frame builds the graph again, so an update reads it whole. Passes and images of the device count from 1.

| Field | Type | Description |
| --- | --- | --- |
| `passes` | table | Each pass in the order the renderers added it, with its `name`, whether it is a `step`, which is work that runs between the passes of the device, and the `devicePass` it runs in, which a step lacks and a pass whose images nothing reads lacks too, since the graph dropped it. |
| `images` | table | Each image, with its `name`, `width`, `height`, `format`, whether it is `imported` from outside the frame, whether it is `memoryless`, which keeps nothing past its pass, and the `deviceImage` it takes, which images whose lives do not overlap share. |
| `devicePasses` | integer | The passes of the device that the passes of the graph run in. |
| `deviceImages` | integer | The images of the device that the images of the graph take. |
| `imageBytes` | integer | The bytes of the images that the graph makes, as one image each would take. |
| `deviceImageBytes` | integer | The bytes of the images of the device that they take. |

```lua
local graphics = require('haylen.graphics')
local scene = require('haylen.scene')

scene.push({
    update = function(self, dt)
        local graph = graphics.renderGraph()
        for _, pass in ipairs(graph.passes) do
            print(pass.name, pass.devicePass or (pass.step and 'step' or 'dropped'))
        end
        print(graph.deviceImageBytes .. ' of ' .. graph.imageBytes .. ' bytes')
    end,
})
```

### Captures

A capture sends the entries of every renderer into a render target instead of the screen, such as the canvases of [`haylen.graphics2d`](graphics2d.md) with their lights and post-processing, ready to draw as a texture, blend or keep. Scene transitions use captures to render the scenes before and after a change into images of their own, as the [scene reference](scene.md#effects-that-show-both-scenes) explains. The [rendering guide](../graphics/rendering.md#frame-composition) explains when a capture renders.

#### graphics.beginCapture(target, options)

Starts a capture: the entries that begin until `graphics.endCapture`, such as the world and screen canvases of 2D, render into the render target `target` instead of the screen. The visible area covers the whole target, so give it the pixel size of the viewport to keep every pixel.

| Key | Type | Default | Description |
| --- | --- | --- | --- |
| `clear` | Color | transparent | The color that clears the target first. |
| `everyFrame` | boolean | `false` | Tells that the app draws the capture again in every frame, such as a live minimap. New text in it then draws the way it does on the screen, where a glyph may get its last sharpness a few frames later, as [new glyphs](../graphics/text.md#new-glyphs) explains. Any other capture may be kept, so its text waits for the exact glyphs, which costs the frame that draws many new ones more time. |

Other keys raise `Unknown option "<key>".`.

- Render target canvases begun during a capture still draw into their own targets.
- A capture can begin while another one is open, such as in a scene that a transition captures. The entries that begin until it ends go into its own target, and the entries after its end go back into the outer capture.
- A capture left open ends with the frame.

The target holds colors premultiplied by their alpha, so draw its texture with `blend = 'premultiplied'` wherever it is not fully opaque. The canvases of the capture cannot sample its texture, which raises `A draw cannot sample the render target that its canvas draws into.`. A target that is not valid raises `A capture needs a valid render target.`, and a target whose first color the device does not blend into raises `A capture draws into the first color of a render target, of the format "<format>", which the graphics API "<api>" of this device does not blend into. ...`.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local viewport = require('haylen.viewport')

local camera = graphics2d.newCamera()
local pixels = viewport.pixelRect()
local frame = graphics.newRenderTarget(math.floor(pixels.width), math.floor(pixels.height))

scene.push({
    render = function(self)
        graphics.beginCapture(frame, {clear = '#FF101820'})
        graphics2d.beginWorld(camera, {ambientLight = '#FF404060'})
        graphics2d.drawRect({-300, -200, 600, 400}, '#FF3A7D44')
        graphics2d.drawLight({x = 0, y = 0, radius = 300, color = '#FFFFD080'})
        graphics2d.beginScreen()
        graphics2d.drawText(nil, 'Captured', 60, 60, {size = 64})
        graphics.endCapture()

        -- The whole frame is one texture now, drawn here small and tilted.
        graphics2d.beginScreen()
        local area = graphics2d.canvasBounds()
        graphics2d.draw(frame.texture, area.x + area.width / 2, area.y + area.height / 2, {width = area.width / 2, height = area.height / 2, rotation = 0.1})
    end,
})
```

#### graphics.endCapture()

Ends the capture that `graphics.beginCapture` began, so the following entries reach the screen again. A call without an open capture raises `The "endCapture" call has no matching "beginCapture".`.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local mirror = graphics.newRenderTarget(480, 270)

scene.push({
    render = function(self)
        graphics.beginCapture(mirror)
        graphics2d.beginScreen()
        graphics2d.drawCircle(960, 540, 300, '#FFFF8040')
        graphics.endCapture()

        graphics2d.beginScreen()
        graphics2d.draw(mirror.texture, 0, 0, {pivotX = 0, pivotY = 0, flipHorizontal = true})
    end,
})
```

#### graphics.capturing()

Returns `true` while a capture is open.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local target = graphics.newRenderTarget(64, 64)

scene.push({
    render = function(self)
        graphics.beginCapture(target)
        print('Capturing: ' .. tostring(graphics.capturing()))
        graphics.endCapture()
    end,
})
```

## Texture

A `Texture` is a shared handle to an image on the GPU. Make one with `graphics.newTexture` or `graphics.whiteTexture`, or load one with `assets.texture(path, options)` from [`haylen.assets`](assets.md#assetstexturepath-options), which caches it: the same image loaded with the same options returns the same texture. Other textures come from `target.texture`, `atlas.texture` and `animation.texture`. Two texture values compare equal with `==` when they refer to the same GPU image.

A texture with the `'linear'` filter loaded from a file has the colors of its visible pixels bled into the transparent pixels around them while it decodes, as the [rendering guide](../graphics/rendering.md#textures-and-atlases) explains.

### graphics.newTexture(width, height, options)

Makes a `Texture` of `width` by `height` pixels from code. The table `options` is optional:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `kind` | string | `'flat'` | The kind of the texture: `'flat'`, `'array'` of layers, `'cube'` of six faces, `'cubeArray'` of cubes or `'volume'` of slices, which the [kinds of textures](#kinds-of-textures) explain. |
| `layers` | integer | 6 for `'cube'` and `'cubeArray'`, 1 otherwise | The layers of an array, or the faces of the cubes of a cube array, six for each cube. |
| `depth` | integer | 1 | The slices of a volume. |
| `fill` | Color | `'#FFFFFFFF'` | The color of every pixel when `pixels` is absent. |
| `pixels` | string or data view | none | Raw RGBA bytes, four per pixel, row by row from the top, in a string or in a view of [`dataview`](https://github.com/varn-org/varn/blob/main/docs/lua-api/dataview.md). Its length must be `width * height * 4`, or the call raises `The pixels of <width> by <height> are <bytes> bytes, four for each pixel, but <count> were given.`. A texture of another kind takes every layer or slice one after another, the first one first. |
| `dynamic` | boolean | `false` | Makes a texture whose pixels change in place with [`texture:update(pixels, options)`](#textureupdatepixels-options), such as a minimap that code draws. |
| `keepContent` | boolean | `true` | Whether the engine keeps a compressed copy of the pixels in memory, which brings the texture back after the GPU lost it. Turn it off to save the memory, and fill the texture again when [`graphicsRestored`](#events) names it. A dynamic texture keeps no copy. |
| `announcesLoss` | boolean | `true` | Whether [`graphicsRestored`](#events) names the texture once it came back empty. Turn it off for one that its owner fills again by itself, such as one of a plugin. |
| `filter` | string | the filter of the app | The sampling, `'linear'`, `'nearest'` or `'pixelArt'`, by default the one that `graphics.textureFilter` of [`haylen.json`](../reference/haylen-json.md#content-native-libraries-the-engine-and-plugins) names, or `'linear'`, and `'nearest'` in a format of floats of 32 bits, such as `'rgba32Float'`, and in any other one that the device [does not filter](#textures-that-the-device-does-not-filter), which the [rendering guide](../graphics/rendering.md#textures-and-atlases) compares. |
| `minFilter` | string | `filter` | The sampling of a texture drawn smaller than its size, `'nearest'` or `'linear'`, while `filter` samples it drawn larger. The name `'pixelArt'` means `'linear'` here and in `mipFilter`. |
| `mipFilter` | string | `minFilter` | How a texture with mipmaps reads between two of them, `'nearest'` for the closest one or `'linear'` for a blend of both. |
| `wrap` | string | `'clamp'` | The addressing of every axis, `'clamp'`, `'repeat'`, `'mirror'` or `'border'`, which reads `borderColor` outside the texture where [`graphics.capabilities()`](#graphicscapabilities) has `borderColors`. |
| `wrapU`, `wrapV`, `wrapW` | string | `wrap` | The addressing of one axis, across, down or through the slices, which replaces `wrap` on that axis. |
| `anisotropy` | integer | the `maxAnisotropy` of the device with the `'linear'` filter and mipmaps, and 1 otherwise | The most samples of anisotropic filtering, from 1 to the `maxAnisotropy` of the device, which a texture drawn much smaller along one side than the other takes along its longer side. More than one needs the `'linear'` filter, also for `minFilter` and `mipFilter`, and mipmaps. |
| `lodBias` | number | `0` | The bias that each lookup adds to its level of detail, within the `maxLodBias` of the device, where a negative bias reads sharper levels. A device whose `maxLodBias` is 0 takes no bias. |
| `minLod`, `maxLod` | number | `0`, `1000` | The levels of detail that lookups stay within, from 0 up, such as `maxLod = 2` for a texture that never reads its smallest levels. |
| `borderColor` | string | `'transparentBlack'` | The color that the wrap `'border'` reads, `'transparentBlack'`, `'opaqueBlack'` or `'opaqueWhite'`, the colors that every graphics API with border colors has. |
| `colorSpace` | string | `'srgb'` for the formats of images and of sRGB, `'linear'` for the other formats | What the values of the texture mean, as the [color guide](../graphics/color.md#the-color-space-of-a-texture) explains: `'srgb'` for colors of sRGB, `'displayP3'` for the colors of an image of Display P3, which the engine brings to sRGB as half floats as it uploads them, and `'linear'` for values as they are, such as normals. Only a texture made from an image takes `'displayP3'`, and a format of sRGB takes only `'srgb'`. |
| `mipmaps` | boolean | `true` with the `'linear'` value of `minFilter`, `false` for a dynamic texture and otherwise | Keeps smaller copies of the image down to one pixel, which a texture drawn smaller than its size samples, read between them as `mipFilter` says. A flat texture makes them on the CPU as it is made. A texture of another kind and a dynamic texture with `mipmaps = true` have the GPU generate them from the first level, the dynamic one after each update, in a format whose [`graphics.formatSupport`](#graphicsformatsupportformat) has `mipmaps`. |

With the options `format` and `levels`, the texture takes its pixels in a pixel format of the device, such as the blocks of a compressed format that the app ships for its target, as the [texture guide](../graphics/rendering.md#compressed-textures) explains. These two options take no `fill`, `pixels` or `dynamic`, which raise `Unknown option "<key>".`:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `format` | string | `'rgba8'` | A format of [`graphics.formatSupport`](#graphicsformatsupportformat) that the device samples, such as `'bc7'` or `'astc6x6'`. A format whose `filter` is `false` there takes only the filter `'nearest'`, as [below](#textures-that-the-device-does-not-filter). |
| `levels` | list of strings or data views | none | The bytes of each mip level, the largest level first, each holding the rows of blocks of every layer or slice of its level tightly packed, the first layer first. A level smaller than a block takes one whole block. With more than one level the texture keeps mipmaps, unless `mipmaps = false` keeps only the first level. With one level and `mipmaps = true`, the GPU generates the others in a format whose `formatSupport` has `mipmaps`. |

These options also take `kind`, `layers`, `depth`, `keepContent` and `announcesLoss`, and a texture of the kind `'volume'` takes no block compressed format.

A texture made in a format checks it before any byte reaches the GPU. A depth format raises `The format "<format>" belongs to depth attachments, so no texture is made in it.`. A format that the device does not sample raises `The graphics API "<api>" of this device samples no texture of the format "<format>". Make the texture in a format that the device samples, as its format support tells.`, and one that it samples only without filtering refuses a texture that blends its pixels, as [below](#textures-that-the-device-does-not-filter). Sides that hold no whole blocks raise `A texture of the format "<format>" has sides of whole blocks of <w> by <h> pixels, which <width> by <height> pixels are not.`. A missing list raises `A texture made in a format takes the bytes of each of its levels in the list "levels", the largest level first.`, a list of another count raises `A texture of <width> by <height> pixels brings from 1 to <count> levels, not <given>.`, a level of another size raises, with the levels counted from 0, `The mip level <n> of a texture of <width> by <height> pixels of the format "<format>" holds <bytes> bytes, and it needs <expected>.`, and `mipmaps = true` with one level of a format whose mipmaps the GPU does not generate raises `The graphics API "<api>" of this device generates no mipmaps of the format "<format>", so a texture of it brings each of its levels.`.

The sampling options check against the device before the texture is made. An `anisotropy` beyond the device raises `The texture option "anisotropy" takes from 1 to <most> samples on this device, not <anisotropy>.`, and more than one without the `'linear'` filter and mipmaps raises `Anisotropic filtering takes the filter "linear", also for "minFilter" and "mipFilter", and mipmaps.`. Levels of detail out of order raise `The levels of detail of a texture run from "minLod" up to "maxLod", from 0 on.`. A bias on a device without one raises `The graphics API "<api>" of this device takes no bias of the level of detail.`, and a bias beyond the device raises `The bias of the level of detail of a texture lies within <most> on this device, not <bias>.`. The wrap `'border'` on a device without border colors raises `The graphics API "<api>" of this device reads no border color, so its textures take no wrap "border".`. The color space `'displayP3'` for a dynamic texture, a render target or texture made in a format raises `Only a texture made from an image takes the color space "displayP3", which the engine brings to sRGB as it uploads the image, so a dynamic texture, a render target or texture data takes "srgb" or "linear".`, and `'linear'` for a format of sRGB raises `A texture in the format "<format>" holds colors of sRGB that the GPU decodes as it samples them, so it takes the color space "srgb", not "linear".`.

A size of 0 or less raises `Texture dimensions must be positive.`, and a size above [`graphics.maxTextureSize()`](#graphicsmaxtexturesize) raises `Texture dimensions exceed the device limit.`. A filled texture checks its size before it makes any pixel, and one whose layers or slices need more bytes than `maxBufferSize` of [`graphics.capabilities()`](#graphicscapabilities) raises `A texture of <width> by <height> pixels with <layers> layers or slices needs <bytes> bytes to fill with a color, more than the <most> bytes that the graphics API "<api>" of this device uploads at once.`. With `pixels`, the image of the pixels checks its size first: a negative size raises `Image dimensions cannot be negative.`, a side above 16384 raises `The image of <width> by <height> pixels is too large. An image has at most 16384 pixels on a side.`, and pixels of another length, an empty string among them, raise `The pixels of <width> by <height> are <bytes> bytes, four for each pixel, but <count> were given.`.

```lua
local graphics = require('haylen.graphics')

local red = graphics.newTexture(4, 4, {fill = '#FFFF0000'})
local checker = graphics.newTexture(2, 2, {
    pixels = string.char(255, 255, 255, 255, 0, 0, 0, 255, 0, 0, 0, 255, 255, 255, 255, 255),
    wrap = 'repeat',
})
print(red.width, checker.height)

if graphics.formatSupport('bc7').sample then
    local blocks = graphics.newTexture(4, 4, {format = 'bc7', levels = {string.rep('\0', 16)}, filter = 'linear'})
    print(blocks.format)
end
```

### Kinds of textures

A texture of the kind `'flat'` is an image that every draw shows. The other kinds hold several images that a [material](graphics2d.md#material2d) samples through a shader that declares a texture of that kind, as the [shader guide](../graphics/shaders.md) explains: an `'array'` holds layers of one size, such as the cascades of a shadow map or the frames of a flip book, a `'cube'` holds six square faces in the order +X, -X, +Y, -Y, +Z and -Z, such as an environment map, a `'cubeArray'` holds six faces for each of its cubes, such as the probes of a scene, and a `'volume'` holds slices, such as a grid of fog or a lookup of colors. A draw of `haylen.graphics2d` takes flat textures alone and raises `A texture of the kind "<kind>" is no image that a draw shows. Give it to a material whose shader samples a texture of that kind.` for another kind, and a material raises `The texture "<name>" of the shader "<shader>" takes a texture of the kind "<kind>", not one of "<other>".` for a texture of another kind than its shader declares.

The shape checks against the device before any pixel exists. A cube or a cube array of faces that are not square raises `A texture of the kind "<kind>" has square faces, which <w> by <h> pixels are not.`, a cube of other than 6 layers raises `A texture of the kind "cube" has 6 layers, one for each face, not <n>.`, and a cube array whose layers are no multiple of 6 or exceed `maxArrayLayers` raises `A texture of the kind "cubeArray" has 6 layers for each of its cubes, up to <most> on this device, not <n>.`. An array raises `A texture of the kind "array" has from 1 to <most> layers on this device, not <n>.` and a volume raises `A texture of the kind "volume" has from 1 to <most> slices on this device, not <n>.` beyond [`graphics.capabilities()`](#graphicscapabilities). A flat texture or a volume with layers raises `A texture of the kind "<kind>" has 1 layer, not <n>.`, and a depth on another kind than a volume raises `Only a texture of the kind "volume" has a depth, and one of the kind "<kind>" has none.`. A cube array on a device without them raises `The graphics API "<api>" of this device has no textures of the kind "cubeArray". Check "cubeArrays" of "graphics.capabilities()" before making one.`, and a shader that samples a cube array raises the same kind of sentence when it first draws there.

```lua
local graphics = require('haylen.graphics')

local sky = graphics.newTexture(64, 64, {kind = 'cube', fill = '#FF87CEEB', filter = 'linear'})
local cascades = graphics.newTexture(512, 512, {kind = 'array', layers = 4})
local fog = graphics.newTexture(32, 32, {kind = 'volume', depth = 32, filter = 'linear'})
print(sky.layers, sky.mipLevels, cascades.layers, fog.depth)

if graphics.capabilities().cubeArrays then
    local probes = graphics.newTexture(32, 32, {kind = 'cubeArray', layers = 6 * 8})
    print(probes.layers)
end
```

### graphics.newTexture(bytes, options)

Makes a `Texture` from `bytes`, a string or a data view with the contents of an image file: a PNG, JPEG, WebP, TGA, BMP, GIF, Radiance `.hdr` or KTX2 file, or a file of a format that a plugin of the app decodes. Use it for an image that a plugin returns from native code or a file the app downloaded. The texture has the size of the image. The table `options` takes `dynamic`, `keepContent`, `announcesLoss`, `filter`, `wrap` and `mipmaps` as above. The options `fill` and `pixels` raise `Unknown option "<key>".`, since the image gives the pixels. Bytes that are not an image raise `The image is damaged, or it is not a file of an image format that the engine or a plugin decodes, which are <extensions>.`, which lists the extensions of the formats that the decoders read. Raw RGBA pixels take the form with the width and the height, and images of the package load with `assets.texture`.

```lua
local async = require('async')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local bridge = require('haylen.bridge')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        async.spawn(function()
            -- The native part answers with the PNG of a photo as bytes.
            local photo = bridge.callAsync('device-camera.takePhoto', {width = 640, height = 480}):await()
            if photo then
                self.texture = graphics.newTexture(photo.png, {filter = 'linear'})
            end
        end)
    end,
    render = function(self)
        if self.texture then
            graphics2d.beginScreen()
            graphics2d.draw(self.texture, 20, 20, {pivotX = 0, pivotY = 0})
        end
    end,
})
```

### graphics.newTexture(image, options)

Makes a `Texture` from an [`Image`](#image), with the options `keepContent`, `announcesLoss`, `filter`, `wrap` and `mipmaps` of `graphics.newTexture`. Other keys raise `Unknown option "<key>".`. Unlike textures loaded from files, it takes the pixels as they are. So call `image:bleed()` first for a `'linear'` texture whose transparent edges should not darken.

```lua
local graphics = require('haylen.graphics')

local badge = graphics.newImage(64, 64, '#FF2E7D32')
badge:bleed()
local texture = graphics.newTexture(badge, {filter = 'linear', mipmaps = true})
print(texture.mipmaps)
```

### graphics.whiteTexture()

Returns the 1 by 1 white `Texture` of the engine, handy for tinted quads in sprites and batches.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')

local pixel = graphics2d.newSprite(graphics.whiteTexture(), {width = 8, height = 8, color = '#FF40FF80'})
```

### Textures that the device does not filter

A device may sample a format only without filtering, such as `'rgba32Float'` on many phones, which the field `filter` of [`graphics.formatSupport`](#graphicsformatsupportformat) tells. A texture or a storage texture in such a format takes the filter `'nearest'`, also for `minFilter` and `mipFilter`. One with a `'linear'` filter raises `The graphics API "<api>" of this device samples the format "<format>" only without filtering. Give the texture the filter "nearest", also for "minFilter" and "mipFilter", or make it in a format that the device filters, as its format support tells.`.

Such a texture holds values for shaders that read them without filtering, through a texture of the sample type `unfilterable_float`, which [`@sample_type`](../graphics/shaders.md) names in the shader, and for compute programs. Everything else that takes a texture filters it, such as the draws of 2D, the textures of a material and the sky of an environment, and refuses this one with `<Name> is filtered, and this device samples the format "<format>" only without filtering. Give it a texture in a format that the device filters, as its format support tells, such as "rgba16Float".`, where the name says what took the texture, such as `The base color texture of a material`.

### graphics.newStorageTexture(width, height, options)

Makes a storage `Texture`, which [compute programs](#computeprogram) write one mip level at a time and draws and dispatches sample like any texture. Its pixels hold no value until a dispatch writes them. It takes the options `filter`, `wrap`, `mipmaps` and the other sampling options of `graphics.newTexture`, the `kind`, `layers` and `depth` of a flat texture, an array or a volume, and these.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `format` | string | `'rgba8'` | The pixel format, one whose `storage` [`graphics.formatSupport(format)`](#graphicsformatsupportformat) holds, such as `'rgba8'`, `'rgba16Float'`, `'r32Float'` or `'rgba32Float'`. One whose `filter` is `false` there takes only the filter `'nearest'`, as [above](#textures-that-the-device-does-not-filter). |
| `mipmaps` | boolean | `false` | Whether the texture keeps every mip level down to one pixel, which dispatches write level by level. |
| `announcesLoss` | boolean | `true` | Whether [`graphicsRestored`](#events) names the texture once it came back empty. Turn it off for one that its owner fills again by itself, such as one of a plugin. |

A device without compute programs raises `The graphics API "<api>" of this device runs no compute programs, so it makes no storage textures. ...`, another kind raises `A storage texture is of the kind "flat", "array" or "volume", not "<kind>".`, a format that the device does not write raises `The graphics API "<api>" of this device writes no storage texture of the format "<format>". ...`, and one that it does not filter refuses a texture that blends its pixels, as [above](#textures-that-the-device-does-not-filter).

```lua
local graphics = require('haylen.graphics')

if graphics.capabilities().compute then
    local heights = graphics.newStorageTexture(256, 256, {format = 'rgba16Float', filter = 'linear'})
    local fog = graphics.newStorageTexture(32, 32, {kind = 'volume', depth = 32, format = 'rgba16Float', filter = 'linear'})
    print(heights.storage, fog.depth)
end
```

### graphics.compressTextureAsync(texture, options)

Compresses a texture on the GPU and returns a promise of a new `Texture` with its pixels in a block compressed format, which takes a quarter of the memory of `'rgba8'` or less. The [rendering guide](../graphics/rendering.md#compressing-textures-while-the-app-runs) explains when to use it and which formats it picks. It takes a flat texture, an array or a cube of colors or values, the texture of a render target too, with sides that are multiples of 4. The texture is read as the current frame leaves it, so it may change or go after the call. The table `options` is optional, and an unknown option raises `Unknown option "<key>".`:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `format` | string | the best one of the device for the texture | The format of the blocks, `'bc1'`, `'bc3'`, `'bc4'`, `'bc5'`, `'bc6hUfloat'`, `'bc7'`, `'etc2Rgb8'`, `'etc2Rgba8'`, `'eacR11'`, `'eacRg11'` or `'astc4x4'`. A texture whose format decodes sRGB, such as `'rgba8Srgb'`, takes the form of sRGB of it, such as `'bc7Srgb'`. |
| `alpha` | boolean | `true` | Whether the blocks keep the alpha. Turn it off for a texture without transparent pixels, whose colors then come out closer. |
| `target` | `Texture` | none | A texture that a compression made before, of the kind, size and layers of `texture`, which takes the new blocks in place of its own in one frame. The promise resolves with the same texture, which keeps its format and its sampling, so it goes with none of the options of a texture. |
| `filter`, `wrap` and the other options of a texture | | those of `texture` | The sampling of the new texture, as [`graphics.newTexture`](#graphicsnewtexturewidth-height-options) takes it. The option `mipmaps` set to `false` keeps the largest mip level alone, and every level of `texture` compresses otherwise. The new texture takes the `anisotropy` that `texture` asked for, and one that asked for none gets what suits its new filters. |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

The promise rejects with the code `unsupported` and the reason of [`graphics.compressionSupport`](#graphicscompressionsupporttexture-options) on a device that does not compress the texture this way. It rejects with `The graphics device was lost before the compression finished. Compress again once the app drew on the new one.` when the GPU goes away first. A texture and options that no device compresses raise the [errors](#errors) of the module.

```lua
local async = require('async')
local graphics = require('haylen.graphics')

local map = graphics.newRenderTarget(512, 512, {filter = 'linear'})
local small

async.spawn(function()
    small = graphics.compressTextureAsync(map.texture, {alpha = false}):await()
    print(small.format, small.width, small.filter)

    -- The map changed later, and everything that draws with "small" shows it.
    graphics.compressTextureAsync(map.texture, {target = small}):await()
end)
```

### graphics.compressionSupport(texture, options)

Tells whether this device compresses the texture with the options, which are those of [`graphics.compressTextureAsync`](#graphicscompresstextureasynctexture-options). It returns `{state = 'supported', format = 'bc7'}` with the format that the compressed texture takes, or `{state = 'unsupported', reason = '...'}` with a sentence that says what the device lacks, such as compute programs. An app keeps the texture as it is then.

```lua
local graphics = require('haylen.graphics')

local sketch = graphics.newTexture(256, 256, {filter = 'linear'})
local support = graphics.compressionSupport(sketch)
print(support.state, support.format or support.reason)
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `width` | integer | read | Width in pixels. |
| `height` | integer | read | Height in pixels. |
| `filter` | string | read | Sampling filter, `'nearest'`, `'linear'` or `'pixelArt'`. |
| `minFilter`, `mipFilter` | string | read | The filter of the texture drawn smaller than its size and the one between its mipmaps, `'nearest'`, `'linear'` or `'pixelArt'`, which reads like `'linear'`. |
| `wrapU`, `wrapV`, `wrapW` | string | read | The addressing of each axis, `'clamp'`, `'repeat'`, `'mirror'` or `'border'`. |
| `anisotropy` | integer | read | The most samples of anisotropic filtering of the texture. |
| `lodBias`, `minLod`, `maxLod` | number | read | The bias of the level of detail and the levels that lookups stay within. |
| `borderColor` | string | read | The color that the wrap `'border'` reads. |
| `mipmaps` | boolean | read | Whether the texture keeps smaller copies of its image. |
| `colorSpace` | string | read | What its values mean, `'srgb'` or `'linear'`, which is `'srgb'` for a texture of an image of Display P3, whose colors became sRGB as it uploaded. |
| `format` | string | read | The pixel format of the texture on the GPU, `'rgba8'` for the textures of images, `'rgba16Float'` for those of images of Display P3, and the format of a texture made from its levels. |
| `kind` | string | read | The [kind](#kinds-of-textures) of the texture, `'flat'`, `'array'`, `'cube'`, `'cubeArray'` or `'volume'`. |
| `layers` | integer | read | The layers of an array, the faces of a cube and of the cubes of a cube array, and 1 for the other kinds. |
| `depth` | integer | read | The slices of a volume, and 1 for the other kinds. |
| `mipLevels` | integer | read | The mip levels of the texture, 1 without mipmaps. |
| `streamed` | boolean | read | Whether the texture [streams its levels](../graphics/rendering.md#streaming-the-levels-of-a-texture), an asset loaded with the option `stream`. |
| `loadedLevel` | integer | read | The largest mip level that a streamed texture holds, `0` for the whole texture and for one that does not stream. |
| `storage` | boolean | read | Whether compute programs write the texture, a storage texture or a view of one. |
| `opaque` | boolean | read | Whether every pixel is known to be opaque, so nothing under the whole texture shows. The load of a file finds it out. It is `false` for a render target, for a texture that changes in place or that a script made from pixels, and for a file in a compressed format with alpha. |

```lua
local assets = require('haylen.assets')

local texture = assets.texture('sprites/knight/run.png', {filter = 'linear'})
print(texture.width, texture.height, texture.filter, texture.wrapU, texture.mipmaps, texture.anisotropy)
print(texture == assets.texture('sprites/knight/run.png', {filter = 'linear'}))
```

### texture:update(pixels, options)

Replaces the pixels of a texture made with `dynamic = true`. The value `pixels` holds every pixel of the texture as raw RGBA bytes, four per pixel, row by row from the top, and its length is `width * height * 4`. With a `region` it may hold the pixels of the region alone instead, `region.width * region.height * 4` bytes, and its length tells which one it is. It is a string, a [float buffer](collections.md#collectionsnewfloatbuffersize-value), whose floats are four bytes each, or a [data view](bridge.md#data-views), whose memory the upload reads in place, such as a frame that a plugin fills. Any other value raises `Bytes come as a string, a float buffer or a data view that was not released, not as a <type>.`. The texture keeps its size, and every draw of the frame shows the new pixels.

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `region` | rectangle | the whole texture | The part of the texture that changed since its last update, as `{x, y, width, height}` or a table with those fields, in whole pixels from the top left corner. Only the pixels of the region go to the GPU, so a sprite that a paint app adds to a big canvas sends only its own pixels. |
| `layer` | integer | `0` | The layer of an array, the face of a cube or a cube array, or the slice of a volume, from 0, whose pixels `pixels` holds. A layer that the texture lacks raises `The dynamic texture has <n> layers from 0, so it has no layer <layer>.`. |

A dynamic texture with `mipmaps = true` has the GPU generate its smaller levels from the new pixels before the frame draws. A texture that changes several times in one frame sends its changes once, before the frame draws: updates with every pixel send the smallest region of each layer that holds them all, taken from the last pixels, and updates with the pixels of a region alone send each region on its own. The value `graphics2d.stats().uploadedBytes` counts what they send. A texture that is not dynamic raises `Only a dynamic texture changes its pixels in place.`, and pixels of another length raise `The pixels do not match the size of the dynamic texture.`. A region outside the texture or without a pixel raises `The region of a texture update must lie inside the dynamic texture and hold at least one pixel.`, and a region of fractions of a pixel raises `The region of "texture:update" must hold whole pixels.`.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local minimap = graphics.newTexture(2, 2, {dynamic = true})
local black, white = string.char(0, 0, 0, 255), string.char(255, 255, 255, 255)

scene.push({
    update = function(self, dt)
        local on = math.floor(os.clock() * 2) % 2 == 0
        minimap:update(on and (white .. black .. black .. white) or (black .. white .. white .. black))
    end,
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.draw(minimap, 20, 20, {width = 64, height = 64})
    end,
})
```

A paint app keeps the pixels of its canvas and names the region of each stroke, so the GPU receives only the pixels that the stroke covered.

```lua
local graphics = require('haylen.graphics')

local size = 128
local white, black = string.char(255, 255, 255, 255), string.char(0, 0, 0, 255)
local rows = {}
for row = 1, size do
    rows[row] = string.rep(white, size)
end

local canvas = graphics.newTexture(size, size, {dynamic = true, fill = '#FFFFFF'})

local function paintRow(y, from, to)
    local row = rows[y + 1]
    rows[y + 1] = row:sub(1, from * 4) .. string.rep(black, to - from) .. row:sub(to * 4 + 1)
    canvas:update(table.concat(rows), {region = {from, y, to - from, 1}})
end

paintRow(64, 32, 96)
```

A texture that holds many small pictures, such as an atlas that fills while the app runs, sends the pixels of each picture alone, so nothing keeps a copy of the whole texture.

```lua
local graphics = require('haylen.graphics')

local atlas = graphics.newTexture(1024, 1024, {dynamic = true, fill = '#00000000'})
local red = string.rep(string.char(220, 60, 50, 255), 32 * 32)

atlas:update(red, {region = {64, 0, 32, 32}})
```

### texture:view(options)

Returns a `Texture` that shows a range of the mip levels and layers of the texture, which a material samples as a texture of the kind of the view, such as one face of a cube through an array, or the levels of a texture from a smaller one while a pass draws into a larger one. The view takes the sampling options of its texture, the size of its first mip level, and keeps its texture alive. When the texture takes another image, such as a file that changed in development or a video of another size, the view shows the part of its range that the new image holds. An image that holds nothing of the range is refused with the error `The view of the texture "<name>" from its mip level <level> shows nothing of the new image, which has <count> mip levels, counted from 0. Let go of the view first, or bring an image with more mip levels.`, and the texture keeps the image that it has. The table `options` is optional:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `kind` | string | the kind of the texture | The kind of the view: the kind of the texture, or `'array'` for faces of a cube or a cube array. |
| `mipLevel` | integer | `0` | The first mip level of the view. |
| `mipLevels` | integer | every level from `mipLevel` | The mip levels of the view. |
| `layer` | integer | `0` | The first layer of an array view, or the first face of a cube array view, a multiple of 6. |
| `layers` | integer | every layer from `layer`, 6 for a cube, 1 for a flat texture and a volume | The layers of the view. A cube view takes the 6 faces, a cube array view whole cubes, and a flat view and a volume view the whole texture. |

A device without views raises `The graphics API "<api>" of this device makes no views of textures. Check "imageViews" of "graphics.capabilities()" before making one.`. Another kind raises `A texture of the kind "<kind>" has no view of the kind "<view>".`, mip levels outside the texture raise `The mip levels of a view lie within the <n> mip levels of its texture, which <count> levels from the level <first> do not.`, layers outside it raise `The layers of a view lie within the <n> layers of its texture, which <count> layers from the layer <first> do not.`, a cube view of other faces raises `A view of the kind "cube" shows the 6 faces of its cube, from the layer 0.`, a cube array view of part of a cube raises `A view of the kind "cubeArray" shows whole cubes, 6 layers for each, from a layer that is a multiple of 6.`, a flat or volume view of a part raises `A view of the kind "<kind>" shows the whole texture, so its layer is 0 and it has 1 layer.`, and a view of a view raises `A view shows a range of a texture, not of another view.`.

```lua
local graphics = require('haylen.graphics')

local sky = graphics.newTexture(64, 64, {kind = 'cube', filter = 'linear'})
if graphics.capabilities().imageViews then
    local side = sky:view({kind = 'array', layer = 2, layers = 1})
    local small = sky:view({mipLevel = 2})
    print(side.kind, side.layers, small.width, small.mipLevels)
end
```

### texture:requestLevels(pixels)

Asks for the levels of a [streamed texture](../graphics/rendering.md#streaming-the-levels-of-a-texture) that a draw of the frame shows, by how many pixels of the screen its whole width covers, or for every level without `pixels`. The engine asks for the textures that it draws by itself, so an app calls it to bring levels ahead of time, such as those of the next room, in every frame until they arrived, or for a texture that it draws in a way of its own. The largest request of a frame counts, and a texture that does not stream takes nothing. A value of 0 or less raises `The pixels that a texture covers on the screen must be more than 0.`

```lua
local assets = require('haylen.assets')

local Doors = {}

function Doors.approach(poster)
    poster:requestLevels(1024)
    return poster.loadedLevel == 0
end

return Doors
```

### texture:readAsync(options)

Returns a promise of an `Image` of one layer of one mip level of the texture, with the size of that level and its top row first. It reads a texture of every kind and every color format, a compressed one too, as the current frame leaves it, so a texture that the frame draws or updates reads its new pixels. The [rendering guide](../graphics/rendering.md#reading-pixels-back) describes how the GPU copies it. Each channel clamps to a byte, a channel that the format lacks reads as zero, and alpha as one. The colors of the texture of a render target come out straight, as `graphics.readTargetAsync` gives them, and those of any other texture as the texture holds them. The table `options` is optional, and an unknown option raises `Unknown option "<key>".`:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `mipLevel` | integer | `0` | The mip level, counted from the largest. |
| `layer` | integer | `0` | The layer of an array, the face of a cube, the face of a cube of a cube array or the slice of a volume, counted from 0. |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

A level that the texture lacks raises `The texture has <n> mip levels, counted from 0, so a read of the level <level> finds none.`, a layer that the level lacks raises `The mip level <level> of the texture has <n> layers, counted from 0, so a read of the layer <layer> finds none.`, and the depth texture of a render target raises `A read takes the colors of a texture, and this one holds the depth of a render target.`. A call that its owner or its cancellation gives up rejects with the message `The call "texture:readAsync" was cancelled.`, while the copy of the GPU goes on without reaching the app.

```lua
local assets = require('haylen.assets')
local async = require('async')

async.spawn(function()
    local cover = assets.loadAsync('images/cover.ktx2', 'texture'):await()
    local small = cover:readAsync({mipLevel = cover.mipLevels - 1}):await()
    print(small.width, small.height, small:pixel(0, 0):toHex())
end)
```

### texture:readLightAsync(options)

Returns a promise of the light of one layer of one mip level of the texture, a table with its `width`, its `height` and its `light`, a [`FloatBuffer`](collections.md#floatbuffer) of four floats a pixel, red, green, blue and alpha, with the top row first. The floats keep each channel exactly as the format of the texture holds it, above 1, below 0 or infinite, such as the half floats of an environment, and a format of 8 bits a channel gives its bytes over 255. It takes the options of [`texture:readAsync`](#texturereadasyncoptions) and raises the same errors. A level whose light holds more floats than a float buffer takes raises `The light of a mip level of a texture of <width> by <height> pixels holds more floats than a float buffer takes. Read a smaller mip level of a texture.`. A call that its owner or its cancellation gives up rejects with the message `The call "texture:readLightAsync" was cancelled.`.

```lua
local async = require('async')
local graphics = require('haylen.graphics')

local heights = graphics.newRenderTarget(64, 64, {colorFormats = {'rgba16Float'}}).texture

async.spawn(function()
    local read = heights:readLightAsync():await()
    print(read.width, read.height, read.light[1])
end)
```

### texture:encodeAsync(format, options)

Returns a promise of a string with the bytes of an image file of the texture, in the format `'png'`, `'jpeg'`, `'exr'` or `'ktx2'`. It writes a texture of every kind and every color format, and the picture of a render target through its `texture`. The GPU copies the pixels without holding the frames up and the task pool encodes the file.

| Format | What the file holds |
| --- | --- |
| `'png'` | One layer of one mip level in 8 bits a channel, with straight colors. The values of the texture clamp from 0 to 1. |
| `'jpeg'` | One layer of one mip level in 8 bits a channel without its alpha, in a small file that loses some detail. The values of the texture clamp from 0 to 1. |
| `'exr'` | One layer of one mip level as linear light, which goes above 1 and below 0. The colors are multiplied by their alpha, as OpenEXR keeps them, in half floats, or in 32-bit floats for the formats `'r32Float'`, `'rg32Float'` and `'rgba32Float'`. |
| `'ktx2'` | The whole texture, every mip level of every layer, face and slice, with straight colors. A format that fits 8 bits a channel keeps them with its color space, and any other format becomes linear light in half floats or 32-bit floats. [`assets.load`](assets.md#assetsloadpath-type-options) reads such a file as a texture. |

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `mipLevel` | integer | `0` | The mip level of a `'png'`, a `'jpeg'` or an `'exr'` file, counted from the largest. |
| `layer` | integer | `0` | The layer, face or slice of a `'png'`, a `'jpeg'` or an `'exr'` file, counted from 0. |
| `compression` | integer | `3` | How hard Zstandard compresses a `'ktx2'` file, from 1, the fastest, to 19, the smallest file. No other format takes it. |
| `quality` | integer | `90` | The quality of a `'jpeg'` file, from 1, the smallest file, to 100, the best one. No other format takes it. |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

It raises the errors of [`texture:readAsync`](#texturereadasyncoptions). A `'ktx2'` file with a mip level or a layer raises `A KTX2 file holds every mip level and every layer of its texture, so it takes no mip level and no layer.`, and a compression out of its range raises `The compression of a KTX2 file goes from 1 to 19, and <n> is outside it.`. A quality out of its range raises `The quality of a JPEG file goes from 1 to 100, and <n> is outside it.`. An option of another format raises an error that names both, such as `The option "quality" belongs to a "jpeg" file, and a "png" file does not take it.`. A large `'ktx2'` file reads its layers over several frames, and a texture that takes another size meanwhile rejects the promise with `The texture took another size while its KTX2 file was written. Write it again.`. A call that its owner or its cancellation gives up rejects with the message `The call "texture:encodeAsync" was cancelled.`.

```lua
local async = require('async')
local graphics = require('haylen.graphics')

local canvas = graphics.newRenderTarget(256, 256)

async.spawn(function()
    local file = canvas.texture:encodeAsync('png'):await()
    print('The picture takes ' .. #file .. ' bytes.')
end)
```

### texture:writeAsync(path, options)

Writes an image file of the texture into the [user storage](storage.md) and returns a promise of `true` once the file is whole. The extension of the path names the format, `.png`, `.jpg`, `.jpeg`, `.exr` or `.ktx2`. The options are those of [`texture:encodeAsync`](#textureencodeasyncformat-options), and the option `format` names the format of a path with another extension.

It raises the same errors, and a path without one of these extensions and without `format` raises `The path "<path>" does not end with ".png", ".jpg", ".jpeg", ".exr" or ".ktx2". Name the format of the file with the option "format".`. A path that leaves the storage or a full disk rejects the promise, as [`storage.writeTextAsync`](storage.md#storagewritetextasyncpath-text-options) fails. A call that its owner or its cancellation gives up rejects with the message `The call "texture:writeAsync" was cancelled.`.

```lua
local async = require('async')
local graphics = require('haylen.graphics')

local light = graphics.newRenderTarget(256, 256, {colorFormats = {'rgba16Float'}})

async.spawn(function()
    light.texture:writeAsync('shots/light.exr'):await()
    light.texture:writeAsync('shots/light.ktx2', {compression = 9}):await()
    print('Both files are in the storage of the app.')
end)
```

## ExternalTexture

An `ExternalTexture`, named `haylen.ExternalTexture` in messages, shows the frames that something outside the app produces, such as the camera or the video decoder of a plugin, whose native part pushes them from any thread. The function [`handle:videoStream(name)`](platform.md#handlevideostreamname) returns the external texture of a video stream of a plugin. The engine keeps only the newest frame, and the graphics plugin uploads it into the texture at the start of a frame when it is new. So the texture changes at most once per frame, however fast the frames come. A frame of another size resizes the texture in place, so a sprite or a material that holds the texture keeps showing the current frame. The texture samples linearly. Two values of the same external texture are equal with `==`.

### Properties

| Property | Type | Meaning |
| --- | --- | --- |
| `texture` | `Texture` | The texture that shows the frames. Until the first frame arrives it holds transparent pixels of the size that the producer opened it with, or a single pixel. |
| `width`, `height` | integer | The size of the frame that the texture shows, or the size that the producer opened it with before the first frame. |
| `frameCount` | integer | How many frames the texture received. Frames that newer ones replaced before a frame of the app do not count. |
| `copiedFrameCount` | integer | How many of the received frames came as pixels, which the engine copied into the texture. The other frames came in buffers of the platform, which the GPU samples without a copy where the graphics API of the app imports them, as the [streams of plugins](../platform/plugins.md#streams) describe. |
| `timestamp` | number | The timestamp of the frame that the texture shows, in the seconds of the producer. |

The properties are read-only.

### external:on(event, listener, options)

Calls `listener(timestamp)` whenever the texture receives a frame, and returns a connection. The only event is `'frame'`, and any other name raises `The external texture has no event "<name>". Its only event is "frame".`. The table `options` may hold an `owner`, like the listeners of [`haylen.events`](events.md#owners). A listener without one belongs to the module that adds it at its top level.

```lua
local haylen = require('haylen')
local graphics2d = require('haylen.graphics2d')
local bridge = require('haylen.bridge')
local scene = require('haylen.scene')

local camera = bridge.plugin('camera-kit')

scene.push({
    enter = function(self)
        haylen.spawn(function()
            camera:callAsync('start', {facing = 'back'}):await()
            self.preview = camera:videoStream('preview')
            self.preview:on('frame', function(timestamp) self.lastFrame = timestamp end, {owner = self})
        end, {owner = self})
    end,
    render = function(self)
        if self.preview then
            graphics2d.beginScreen()
            graphics2d.draw(self.preview.texture, 40, 40, {width = 640, height = 640 * self.preview.height / math.max(self.preview.width, 1), pivotX = 0, pivotY = 0})
            print(self.preview.frameCount, self.preview.timestamp)
        end
    end,
})
```

## Buffer

A `Buffer` holds bytes on the GPU with the usages they serve, such as the vertices, the indices or the uniform blocks that a renderer of a plugin draws with, and an update that says how they change. The [RHI guide](../graphics/rhi.md#buffers) explains the usages and the updates. Two buffer values compare equal with `==` when they refer to the same buffer, and the GPU buffer goes once no value refers to it.

### graphics.newBuffer(size, options)

Makes a `Buffer` of `size` bytes, which starts with zeros, or, when the first argument is a string or a data view, one that starts with those bytes and takes their size.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `usage` | table | required | A list of what the buffer serves as: `'vertex'`, `'index'`, `'uniform'`, `'storage'`, `'indirect'`, `'copySource'` and `'copyDestination'`. `'storage'` needs `maxVertexStorageBuffers` and `maxFragmentStorageBuffers` of at least 4 or `compute`, and `'indirect'` needs `indirectBuffers` of [`graphics.capabilities()`](#graphicscapabilities). A storage buffer holds whole words of 4 bytes, at most `maxStorageBufferSize`, and is `'immutable'` or `'dynamic'`, while only a dynamic one takes the writes of compute programs. |
| `update` | string | `'immutable'` | How its contents change: `'immutable'` keeps the bytes it is made with, `'dynamic'` keeps what the last write or copy left, and `'stream'` holds in a frame only what that frame wrote. |
| `label` | string | `''` | The name of the buffer in GPU debuggers and captures. |
| `keepContent` | boolean | `true` | Whether the engine keeps a compressed copy of the bytes of an immutable buffer in memory, which brings it back after the GPU lost it. The bytes of a dynamic buffer are lost, and [`graphicsRestored`](#events) names it. |
| `announcesLoss` | boolean | `true` | Whether [`graphicsRestored`](#events) names the buffer once it came back empty. Turn it off for one that its owner fills again by itself, such as one of a plugin. |

A size of 0 or less raises `The size of "graphics.newBuffer" must be a positive number of bytes.`, a size above `maxBufferSize` of [`graphics.capabilities()`](#graphicscapabilities) raises `A buffer of <bytes> bytes is larger than the graphics API "<api>" of this device makes, at most <most> bytes.`, a buffer without a usage raises `A buffer needs at least one usage: ...`, and an unknown usage raises `The buffer usage "<name>" does not exist. ...`. A uniform buffer serves no other draw and raises `A uniform buffer serves no other draw. ...` with another one, an index buffer that holds vertices raises `An index buffer holds no vertices. ...`, an immutable buffer made with a size alone or with `'copyDestination'` raises `An immutable buffer keeps the data it is made with, so it needs data and takes no "copyDestination" usage.`, a stream buffer with a copy usage raises `A stream buffer holds new contents every frame, so it takes no "copySource" or "copyDestination" usage.`, a storage buffer on a device without them raises `The graphics API "<api>" has no storage buffers.`, one whose size is no whole number of words or too large raises `A storage buffer holds whole words of 4 bytes, ...`, and a stream storage buffer raises `A storage buffer keeps its contents across frames, so it is "immutable" or "dynamic", never "stream".`.

```lua
local graphics = require('haylen.graphics')

local points = graphics.newBuffer(1024, {usage = {'vertex', 'copySource'}, update = 'dynamic', label = 'points'})
local corners = graphics.newBuffer(string.pack('<ffffffff', 0, 0, 1, 0, 0, 1, 1, 1), {usage = {'vertex'}})
print(points.size, corners.size, corners.update)
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `size` | integer | read | The size in bytes. |
| `usage` | table | read | The list of its usages, in the order of the table of `usage` above. |
| `update` | string | read | `'immutable'`, `'dynamic'` or `'stream'`. |
| `label` | string | read | The name that it was made with. |

### buffer:write(offset, bytes)

Writes the bytes, a string or a data view, into the buffer at the byte `offset`, a multiple of 4, before the draws of the frame that read them. A dynamic buffer keeps them and takes whole words, a size that is a multiple of 4 too, and a stream buffer holds in a frame only what that frame wrote, each part once. An immutable buffer raises `An immutable buffer keeps the data it was made with. Make it dynamic or stream to write into it.`, and a range outside the buffer or not of whole words raises a sentence that names the range.

```lua
local graphics = require('haylen.graphics')

local points = graphics.newBuffer(64, {usage = {'vertex'}, update = 'dynamic'})
points:write(16, string.pack('<ff', 0.5, 0.25))
```

### buffer:copy(source, options)

Copies bytes of the buffer `source`, which has the usage `'copySource'`, into this buffer, which has the usage `'copyDestination'`, before the draws of the frame that read them. The table `options` takes `sourceOffset` and `offset`, 0 by default, and `size`, the size of `source` by default, all multiples of 4. A buffer copies nothing into itself, and a range outside either buffer raises a sentence that names the range.

```lua
local graphics = require('haylen.graphics')

local staged = graphics.newBuffer(string.rep('\0', 256), {usage = {'copySource'}})
local points = graphics.newBuffer(1024, {usage = {'vertex', 'copyDestination'}, update = 'dynamic'})
points:copy(staged, {offset = 512})
```

### buffer:readAsync(options)

Returns a promise of a string of the bytes of the buffer, as the frame that asks for them leaves the buffer. The GPU copies them after the frame is submitted, so the promise settles a frame or more later. The buffer needs the usage `'copySource'`. The headless platform of tests draws nothing and hands over zeros.

The table `options` is optional, and a call without one reads the whole buffer. A call that its owner or its cancellation gives up rejects with the message `The call "buffer:readAsync" was cancelled.`, while the copy of the GPU goes on without reaching the app.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `offset` | integer | `0` | The first byte to read, a multiple of 4. |
| `size` | integer | the rest of the buffer | How many bytes to read, a multiple of 4. |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local async = require('async')
local graphics = require('haylen.graphics')

local results = graphics.newBuffer(16, {usage = {'copySource'}, update = 'dynamic'})
results:write(0, string.pack('<i4', 42))
async.spawn(function()
    local bytes = results:readAsync({size = 4}):await()
    print(string.unpack('<i4', bytes))
end)
```

### graphics.sortBuffer(keys, options)

Sorts the 32-bit numbers of the `Buffer` `keys` in their buffer on the GPU, the lowest first, with a value that moves with each key. This function and the four below run compute programs of the engine in the frame, in the order of the calls and of [`graphics.dispatch`](#graphicsdispatchprogram-options), so a dispatch before them writes the numbers and a dispatch or a draw after them reads the result, and nothing travels to the CPU. The [shader guide](../graphics/shaders.md#algorithms-over-buffers) explains how to choose between the methods.

Every buffer has the usage `'storage'`, and one that a function writes has the update `'dynamic'`. A device that cannot run them, such as one that draws through WebGL2, raises an error with the code `unsupported` whose message says what it lacks.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `values` | `Buffer` | none | The numbers that move with the keys, such as the indices of what the keys belong to. |
| `count` | integer | every key | How many of the first keys to sort. |
| `method` | string | `'radix'` | `'radix'` keeps equal keys in their order. `'bitonic'` compares the keys and leaves equal ones in any order. `'counting'` sorts integers from 0 up to `keyCount`, such as the cells of a grid, and leaves equal ones in any order. |
| `type` | string | `'uint'` | What the bits of the keys hold: `'uint'`, `'int'` or `'float'`. |
| `descending` | boolean | `false` | Whether the highest key comes first. |
| `bits` | integer | `32` | The lowest bits of the keys that a radix sort of the type `'uint'` reads. Fewer bits take less time. |
| `keyCount` | integer | required by `'counting'` | How many different keys a counting sort takes. A higher key counts as the last one. |
| `starts` | `Buffer` | none | Takes the place where the keys of each number start after a counting sort, in `keyCount + 1` numbers, so the keys of the number `n` lie from `starts[n]` up to the place before `starts[n + 1]`. |

```lua
local graphics = require('haylen.graphics')

local distances = graphics.newBuffer(string.pack('<ffff', 4, 1, 3, 2), {usage = {'storage'}, update = 'dynamic'})
local order = graphics.newBuffer(string.pack('<I4I4I4I4', 0, 1, 2, 3), {usage = {'storage', 'copySource'}, update = 'dynamic'})
graphics.sortBuffer(distances, {values = order, type = 'float', descending = true})
```

### graphics.scanBuffer(numbers, options)

Writes for each number the sum of the numbers before it, which turns counts into places.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `target` | `Buffer` | `numbers` | Where the sums go. Without a target they take the place of the numbers. |
| `count` | integer | every number | How many of the first numbers to sum. |
| `type` | string | `'uint'` | `'uint'`, `'int'` or `'float'`. |
| `inclusive` | boolean | `false` | Whether each sum also holds its own number. |

```lua
graphics.scanBuffer(counts, {target = places})
```

### graphics.reduceBuffer(numbers, target, options)

Writes the sum, the lowest or the highest of the numbers into the `Buffer` `target`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `operation` | string | `'sum'` | `'sum'`, `'min'` or `'max'`. |
| `offset` | integer | `0` | The place of the result in the target, a multiple of 4 bytes. |
| `count` | integer | every number | How many of the first numbers to reduce. |
| `type` | string | `'uint'` | `'uint'`, `'int'` or `'float'`. |

```lua
graphics.reduceBuffer(heights, range, {type = 'float', operation = 'min'})
graphics.reduceBuffer(heights, range, {type = 'float', operation = 'max', offset = 4})
```

### graphics.compactBuffer(flags, target, options)

Writes the numbers whose flag is not 0 into the `Buffer` `target`, one after the other in their order, such as the objects that a culling pass keeps. The target has room for as many numbers as the flags.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `source` | `Buffer` | the indices of the flags | The numbers to keep, one for each flag. |
| `counter` | `Buffer` | none | Takes how many numbers the target holds, such as the instances of an indirect draw. |
| `counterOffset` | integer | `0` | The place of that count in `counter`, a multiple of 4 bytes. |
| `count` | integer | every flag | How many of the first flags to read. |

```lua
graphics.compactBuffer(visible, instances, {counter = arguments, counterOffset = 4})
```

### graphics.histogramBuffer(numbers, target, options)

Writes into each number of the `Buffer` `target` how many numbers fall into its bin of the range. The last bin also holds the numbers equal to `max`, and numbers beyond the range fall into none.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `min`, `max` | number | `0`, `1` | The range that the bins share in equal parts. |
| `bins` | integer | every number of `target` | How many bins the range has. |
| `count` | integer | every number | How many of the first numbers to count. |
| `type` | string | `'float'` | `'uint'`, `'int'` or `'float'`. |

```lua
graphics.histogramBuffer(luminances, bins, {min = -10, max = 4})
```

### graphics.bufferAlgorithmsReady()

Returns whether the programs of the five functions above compiled, so no call of them waits for the compiler. The first call starts the compiles in the background, and a function that runs before they ended compiles its programs on the spot. The [shader guide](../graphics/shaders.md#compute-programs-that-compile-in-the-background) explains the wait. A device that cannot run the functions raises the error with the code `unsupported`.

```lua
if graphics.bufferAlgorithmsReady() then
    graphics.sortBuffer(distances, {values = indices, type = 'float'})
end
```

## RenderTarget

A `RenderTarget` is an image on the GPU that canvases draw into, such as a minimap, a mirror or a captured frame. Draw into it with `graphics2d.beginTarget` or [`graphics.beginCapture`](#graphicsbegincapturetarget-options), and draw its picture with `target.texture`. A target holds up to four colors, a depth with or without stencil, and several samples for each pixel that resolve into its textures, which a scene of a renderer of 3D takes. Canvases draw into its first color, as the [rendering guide](../graphics/rendering.md#render-targets) explains. Two target values compare equal with `==` when they refer to the same target.

### graphics.newRenderTarget(width, height, options)

Makes a `RenderTarget` of `width` by `height` pixels. The table `options` takes the sampling of its textures and its attachments:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `filter` | string | the filter of the app | The filter of its textures, `'linear'`, `'nearest'` or `'pixelArt'`. |
| `wrap` | string | `'clamp'` | The wrap of its textures, `'clamp'`, `'repeat'`, `'mirror'` or `'border'`. |
| `minFilter`, `mipFilter`, `wrapU`, `wrapV`, `wrapW`, `anisotropy`, `lodBias`, `minLod`, `maxLod`, `borderColor`, `colorSpace` | | | The other sampling options of [`graphics.newTexture`](#graphicsnewtexturewidth-height-options), with the same defaults and errors. |
| `colorFormats` | list of strings | `{'rgba8'}` | The pixel format of each color, from one to four, each a format whose [`graphics.formatSupport`](#graphicsformatsupportformat) has `render` and `filter`, such as `'rgba16Float'` for colors brighter than white. |
| `depthFormat` | string | none | A depth format that adds a depth attachment: `'depth16'`, `'depth32Float'`, `'depth24Stencil8'` or `'depth32FloatStencil8'`. |
| `sampleCount` | integer | `1` | The samples of each pixel, one of the `sampleCounts` of every format of the target. With more than one, each pass draws into the samples and resolves them into the textures when it ends, so edges come out smooth. |
| `depthTexture` | boolean | `false` | Keeps the depth as `target.depthTexture`, which a material texture of the sample type `depth` reads. A target of several samples resolves it from a format without stencil. |
| `depthResolve` | string | `'sampleZero'` | How a target of several samples resolves its kept depth: `'sampleZero'`, the depth of the first sample, `'min'`, the nearest, or `'max'`, the farthest. It is one of the `depthResolves` of [`graphics.capabilities()`](#graphicscapabilities). |
| `mipmaps` | boolean | `false` | Keeps smaller copies of its color down to one pixel, which the GPU makes after each canvas and capture that draws into it, so a mesh or a sprite that shows it small samples it cleanly. |
| `memoryless` | boolean | `false` | Keeps the samples and a depth without a texture only inside each pass. On GPUs with `memorylessAttachments` they take no memory, since the GPU holds them in its tiles. Every canvas clears them, and a glass cannot draw into a memoryless target of several samples, since it reads what its canvas drew before it. |
| `announcesLoss` | boolean | `true` | Whether [`graphicsRestored`](#events) names the target once it came back empty. Turn it off for one that its owner fills again by itself, such as one of a plugin. |

A target of several colors with `mipmaps` raises `A render target with mipmaps has one color, not <count>.`, and a format that the device cannot shrink raises `The graphics API "<api>" of this device generates no mipmaps of the format "<format>". Make the render target without mipmaps or in a format whose "mipmaps" its format support holds.`. A size of 0 or less raises `Texture dimensions must be positive.`, and a size above [`graphics.maxTextureSize()`](#graphicsmaxtexturesize) raises `Texture dimensions exceed the device limit.`. A format, a sample count or a depth resolve that the device lacks raises a sentence that names it and the graphics API.

```lua
local graphics = require('haylen.graphics')

local target = graphics.newRenderTarget(320, 180, {filter = 'linear'})
print(target.width, target.height, target.texture.width)

local samples = graphics.formatSupport('rgba16Float').sampleCounts
local scene = graphics.newRenderTarget(640, 360, {
    colorFormats = {'rgba16Float', 'rgba8'},
    depthFormat = 'depth32Float',
    sampleCount = samples[#samples],
    memoryless = true,
})
print(#scene.textures, scene.sampleCount, scene.depthFormat)
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `width` | integer | read | Width in pixels. |
| `height` | integer | read | Height in pixels. |
| `texture` | Texture | read | The texture of the first color, to draw the target with. A canvas leaves colors premultiplied by their alpha there, so draw it with `blend = 'premultiplied'` wherever it is not fully opaque. |
| `textures` | list of Textures | read | The texture of each color, the first one first. |
| `depthTexture` | Texture or nil | read | The texture of the depth of a target with `depthTexture`, and `nil` otherwise. |
| `colorFormats` | list of strings | read | The pixel format of each color. |
| `depthFormat` | string or nil | read | The depth format, or `nil` for a target without depth. |
| `sampleCount` | integer | read | The samples of each pixel. |
| `memoryless` | boolean | read | Whether the samples and a depth without a texture live only inside each pass. |

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')

local target = graphics.newRenderTarget(128, 64)
local preview = graphics2d.newSprite(target.texture, {x = 64, y = 32, blend = 'premultiplied'})
```

## Image

An `Image` holds RGBA pixels on the CPU, for art that code makes, composes or packs before it becomes a texture. Examples are generated portraits, decals stamped into a map or the frames of a [runtime atlas](animation2d.md#atlasbuilder2d). Areas are rectangles of whole pixels, `{x, y, width, height}` or a `Rect2D`, and an area left out means the whole image.

Work on the task pool, such as `image:blitAsync` and `builder:buildAsync`, reads an image while Lua runs on. So an image that such work still reads is copied before Lua changes it: the work never sees a later change, and Lua never waits for it. The images of the asset cache stay as they were loaded.

### graphics.newImage(width, height, fill)

Makes an `Image` of `width` by `height` pixels, every pixel `fill`, which is transparent by default. A size under one pixel raises `An image needs a width and a height of one pixel or more.`, and a side longer than [`graphics.maxImageSize()`](#graphicsmaximagesize) raises `The image of <width> by <height> pixels is too large. An image has at most 16384 pixels on a side.`.

```lua
local graphics = require('haylen.graphics')

local canvas = graphics.newImage(256, 128, '#FF1E2A44')
print(canvas.width, canvas.height)
```

### graphics.newImageFromPixels(width, height, pixels)

Makes an `Image` of `width` by `height` pixels from raw RGBA bytes, four for each pixel, row after row from the top, such as the frame of a camera, the output of a generator or bytes of the [storage](storage.md). The pixels are a string, a view of [`dataview`](https://github.com/varn-org/varn/blob/main/docs/lua-api/dataview.md) or a float buffer, and the image keeps a copy of them. A size under one pixel raises `An image needs a width and a height of one pixel or more.`, and pixels of another length raise `The pixels of <width> by <height> are <bytes> bytes, four for each pixel, but <count> were given.`.

```lua
local graphics = require('haylen.graphics')

local rows = {}
for y = 0, 63 do
    for x = 0, 63 do
        rows[#rows + 1] = string.char(x * 4, y * 4, 128, 255)
    end
end
local ramp = graphics.newImageFromPixels(64, 64, table.concat(rows))
print(ramp:pixel(63, 0):toHex())
```

### graphics.decodeImage(bytes, options)

Decodes the bytes of a PNG, JPEG, WebP, TGA, BMP or GIF file, or of a file of a format that a plugin of the app decodes, into an `Image` on the frame thread. Bytes that are not an image raise `The image is damaged, or it is not a file of an image format that the engine or a plugin decodes, which are <extensions>.`. The `image` asset type of [`haylen.assets`](assets.md) loads the images of the package the same way, and `assets.loadAsync(path, 'image')` does it off the frame thread.

The decoder reads the size in the header of the file before it allocates a pixel. The table `options` takes `maxSize`, the longest side in pixels that the image may have, from 1 to `graphics.maxImageSize()`, which is the default. A larger image raises `The image of <width> by <height> pixels is too large to decode. The image may have at most <maxSize> pixels on a side.`. Bytes from outside the app, such as a picture that a person uploads, should name the size the app expects, so a small file that declares a huge image never takes the memory of one.

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')

local icon = graphics.decodeImage(assets.bytes('icons/star.png'))
print(icon.width, icon.height)
local avatar = graphics.decodeImage(assets.bytes('icons/avatar.png'), {maxSize = 512})
print(avatar.width)
```

### graphics.decodeImageAsync(bytes, options)

Decodes like `graphics.decodeImage`, with the same `options`, on the task pool, and returns a promise of the image. The promise rejects with the same message when the bytes are not an image or the image is too large.

The table `options` also takes two keys of the call, which `graphics.decodeImage` does not take. A call that its owner or its cancellation gives up rejects with the message `The call "graphics.decodeImageAsync" was cancelled.`. A decode that has not started yet never runs, and a decode that runs finishes without reaching the app.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local async = require('async')
local graphics = require('haylen.graphics')
local http = require('http')

async.spawn(function()
    local response = http.client.get('https://example.com/shoes.png'):await()
    local image, failure = graphics.decodeImageAsync(response.body, {maxSize = 1024}):await()
    print(image and image.width or failure)
end)
```

### graphics.decodePlaceholder(code, width, height)

Decodes a text that [`image:placeholder`](#imageplaceholderoptions) made into a blurred `Image` of `width` by `height` pixels, from 1 to 512 on each side. A texture shows it scaled up with the `'linear'` filter until the real image arrives. A placeholder may come from anywhere, so a text that is not one raises `The text is not an image placeholder.`. A size out of range raises `An image placeholder decodes to a size from 1 to 512 pixels on each side.`.

```lua
local async = require('async')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local http = require('http')
local scene = require('haylen.scene')

-- A product of a list shows its placeholder at once, and its picture with the vivid color of the picture once it downloads.
local product = {name = 'Trail shoes', placeholder = 'FUqTgEQNZQ1lDWUAaw1lDWUNZQMlDWUNZQ1l'}
local cover = graphics.newTexture(graphics.decodePlaceholder(product.placeholder, 32, 24), {filter = 'linear'})

async.spawn(function()
    local response = http.client.get('https://example.com/shoes.png'):await()
    local image = graphics.decodeImageAsync(response.body):await()
    local swatches = image:swatches()
    product.tint = swatches.vibrant or swatches.dominant
    cover = graphics.newTexture(image, {filter = 'linear'})
end)

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.draw(cover, 40, 40, {width = 320, height = 240, pivotX = 0, pivotY = 0})
    end,
})
```

### graphics.readTargetAsync(target, options)

Returns a promise of an `Image` of the pixels of the render target `target` as the current frame renders it. The GPU copies the pixels after the frame is submitted, without the frame thread waiting for it where the graphics API allows, as the [rendering guide](../graphics/rendering.md#reading-pixels-back) describes. The task pool then turns them into straight colors with the top row first, so the promise settles a frame or more later. A target that is not valid raises `A read needs a valid render target.`.

The table `options` is optional, and an unknown option raises `Unknown option "<key>".`. A call that its owner or its cancellation gives up rejects with the message `The call "graphics.readTargetAsync" was cancelled.`, while the copy of the GPU goes on without reaching the app.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `offset` | integer | `0` | The first byte to read, a multiple of 4. |
| `size` | integer | the rest of the buffer | How many bytes to read, a multiple of 4. |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local async = require('async')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local portrait = graphics.newRenderTarget(128, 128)
local camera = graphics2d.newCamera()
camera.position = {64, 64}

scene.push({
    enter = function(self)
        async.spawn(function()
            local image = graphics.readTargetAsync(portrait):await()
            print(image:pixel(64, 64):toHex())
        end)
    end,
    render = function(self)
        graphics2d.beginTarget(portrait, camera, {clear = '#FF203040'})
        graphics2d.drawCircle(64, 64, 40, '#FFFFD040')
    end,
})
```

### graphics.readTargetLightAsync(target, options)

Returns a promise of the light of the render target `target` as the current frame renders it, a table with its `width`, its `height` and its `light`, a [`FloatBuffer`](collections.md#floatbuffer) of four floats a pixel, red, green, blue and alpha, with the top row first. The floats keep each channel as the format of the target stores it, so a target of `'rgba16Float'` gives colors brighter than white, negative values and values that are not numbers as they are, while `graphics.readTargetAsync` clamps each channel to a byte. A channel that the format lacks reads as zero, and alpha as one. The GPU copies the light the same way as `graphics.readTargetAsync`, so the promise settles a frame or more later. A target that is not valid raises `A read needs a valid render target.`, and a target whose light holds more floats than a float buffer takes raises `The light of a render target of <width> by <height> pixels holds more floats than a float buffer takes. Read a smaller render target.`.

The table `options` is optional, and an unknown option raises `Unknown option "<key>".`. A call that its owner or its cancellation gives up rejects with the message `The call "graphics.readTargetLightAsync" was cancelled.`, while the copy of the GPU goes on without reaching the app.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `offset` | integer | `0` | The first byte to read, a multiple of 4. |
| `size` | integer | the rest of the buffer | How many bytes to read, a multiple of 4. |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local async = require('async')
local graphics = require('haylen.graphics')

local hdr = graphics.newRenderTarget(64, 64, {colorFormats = {'rgba16Float'}})

async.spawn(function()
    local read = graphics.readTargetLightAsync(hdr):await()
    local center = ((32 * read.width) + 32) * 4
    print(read.light[center + 1], read.light[center + 2], read.light[center + 3])
end)
```

### graphics.captureScreenAsync(options)

Returns a promise of an `Image` of everything the screen shows in the next frame the app renders, the interface and the debug overlay included. It reads the pixels back the same way as `graphics.readTargetAsync`. Save the image as a PNG file with `image:encodePngAsync()` and [`storage.writeTextAsync`](storage.md).

The table `options` is optional, and an unknown option raises `Unknown option "<key>".`. A call that its owner or its cancellation gives up rejects with the message `The call "graphics.captureScreenAsync" was cancelled.`, while the capture of the next frame goes on without reaching the app.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local async = require('async')
local graphics = require('haylen.graphics')
local storage = require('haylen.storage')

async.spawn(function()
    local shot = graphics.captureScreenAsync():await()
    local png = shot:encodePngAsync():await()
    storage.writeTextAsync('screenshots/latest.png', png):await()
    print(shot.width, shot.height, #png)
end)
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `width` | integer | read | Width in pixels. |
| `height` | integer | read | Height in pixels. |

```lua
local graphics = require('haylen.graphics')

local image = graphics.newImage(32, 16)
print(image.width * image.height .. ' pixels')
```

### image:pixel(x, y)

Returns the `Color` of the pixel at `x`, `y`, counted from 0 at the top-left corner, or a transparent color outside the image.

```lua
local graphics = require('haylen.graphics')

local image = graphics.newImage(4, 4, '#FF40C060')
print(image:pixel(0, 0):toHex(), image:pixel(10, 10).a)
```

### image:setPixel(x, y, color)

Sets the pixel at `x`, `y` to `color`. Outside the image it does nothing.

```lua
local graphics = require('haylen.graphics')

local image = graphics.newImage(8, 8)
for index = 0, 7 do
    image:setPixel(index, index, '#FFFFFFFF')
end
```

### image:readPixels(area)

Returns the RGBA bytes of an area as one string, four for each pixel, row after row from the top, so a script reads every pixel of the area in one call instead of one call for each pixel. An area that is not inside the image raises `The area <x>, <y>, <width> by <height> is not inside the image of <width> by <height> pixels.`.

```lua
local graphics = require('haylen.graphics')

local image = graphics.newImage(16, 16, '#FF336699')
local pixels = image:readPixels({0, 0, 4, 4})
local red, green, blue, alpha = pixels:byte(1, 4)
print(#pixels, red, green, blue, alpha)
```

### image:writePixels(pixels, area)

Writes raw RGBA bytes over an area in one call, four for each pixel, row after row from the top. The pixels are a string, a view of [`dataview`](https://github.com/varn-org/varn/blob/main/docs/lua-api/dataview.md) or a float buffer. An area that is not inside the image raises the sentence of `image:readPixels`, and pixels of another length than the area raise `The pixels of <width> by <height> are <bytes> bytes, four for each pixel, but <count> were given.`.

```lua
local dataview = require('dataview')
local graphics = require('haylen.graphics')

local frame = dataview.new(32 * 32 * 4)
for index = 0, #frame - 1, 4 do
    frame[index] = 255
    frame[index + 3] = 255
end
local image = graphics.newImage(64, 64)
image:writePixels(frame, {16, 16, 32, 32})
print(image:pixel(20, 20):toHex())
```

### image:fill(color, area)

Fills the part of `area` that lies inside the image with `color`, or the whole image without an area.

```lua
local graphics = require('haylen.graphics')

local flag = graphics.newImage(90, 60, '#FFFFFFFF')
flag:fill('#FFC0392B', {0, 0, 30, 60})
flag:fill('#FF2E86C1', {60, 0, 30, 60})
```

### image:fillGradient(gradient, area)

Paints a [gradient](#gradients) laid over the whole `area` into the part of it inside the image, or over the whole image without an area.

```lua
local graphics = require('haylen.graphics')

local button = graphics.newImage(200, 60)
button:fillGradient({angle = math.pi / 2, colors = {'#FF4A78C8', '#FF1E2A44'}})
```

### image:blit(source, x, y, options)

Copies the image `source`, or the area `options.source` of it, to `x`, `y`, clipped to both images. It replaces the pixels it covers, or blends over them by alpha with `options.blend = true`. Other keys raise `Unknown option "<key>".`.

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')

local sheet = graphics.decodeImage(assets.bytes('sprites/icons.png'))
local slot = graphics.newImage(64, 64, '#FF202020')
slot:blit(sheet, 8, 8, {source = {48, 0, 48, 48}, blend = true})
```

### image:blitAsync(source, x, y, options)

Returns a promise of a copy of the image with the blit done, both made on the task pool, while the image stays as it is. It takes the arguments of `image:blit`.

The table `options` also takes two keys of the call, which `image:blit` does not take. A call that its owner or its cancellation gives up rejects with the message `The call "image:blitAsync" was cancelled.`. A blit that has not started yet never runs, and a blit that runs finishes without reaching the app.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local assets = require('haylen.assets')
local async = require('async')
local graphics = require('haylen.graphics')

async.spawn(function()
    local badge = graphics.newImage(128, 128)
    badge:fill('#FF2E7D32', {8, 8, 112, 112})
    local icon = assets.loadAsync('icons/star.png', 'image'):await()
    badge = badge:blitAsync(icon, 32, 32, {blend = true}):await()
    local texture = graphics.newTexture(badge, {filter = 'linear', mipmaps = true})
    print(texture.width, texture.mipmaps)
end)
```

### image:crop(area)

Returns a new image of `area`. An area outside the image raises `The area <x>, <y>, <w> by <h> is not inside the image of <w> by <h> pixels.`.

```lua
local graphics = require('haylen.graphics')

local sheet = graphics.newImage(256, 64)
local first = sheet:crop({0, 0, 64, 64})
print(first.width)
```

### image:bleed()

Gives the transparent pixels around what shows the color of the nearest pixel that shows, and keeps their alpha at zero. This keeps the edges of a `'linear'` texture from darkening.

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')

local leaf = graphics.decodeImage(assets.bytes('props/leaf.png'))
leaf:bleed()
local texture = graphics.newTexture(leaf, {filter = 'linear'})
```

### image:visibleArea()

Returns the `Rect2D` around every pixel that shows, or `nil` for an image without visible pixels.

```lua
local graphics = require('haylen.graphics')

local image = graphics.newImage(64, 64)
image:fill('#FFFFFFFF', {10, 20, 8, 8})
local area = image:visibleArea()
print(area.x, area.y, area.width, area.height)
```

### image:clone()

Returns a copy of the image.

```lua
local graphics = require('haylen.graphics')

local original = graphics.newImage(16, 16, '#FF000000')
local copy = original:clone()
copy:invert()
print(original:pixel(0, 0):toHex(), copy:pixel(0, 0):toHex())
```

### image:encodePng()

Returns the bytes of a PNG file of the image, made on the frame thread. An empty image raises `An empty image has no PNG file.`.

```lua
local graphics = require('haylen.graphics')

local png = graphics.newImage(8, 8, '#FFFF0000'):encodePng()
print(#png .. ' bytes')
```

### image:encodePngAsync(options)

Returns a promise of the bytes of a PNG file, encoded on the task pool from the image as it is now.

The table `options` is optional, and an unknown option raises `Unknown option "<key>".`. A call that its owner or its cancellation gives up rejects with the message `The call "image:encodePngAsync" was cancelled.`. An encode that has not started yet never runs, and an encode that runs finishes without reaching the app.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local async = require('async')
local graphics = require('haylen.graphics')
local storage = require('haylen.storage')

async.spawn(function()
    local png = graphics.newImage(64, 64, '#FF40C060'):encodePngAsync():await()
    storage.writeTextAsync('exports/swatch.png', png):await()
end)
```

### image:encodeJpeg(options)

Returns the bytes of a JPEG file of the image, made on the frame thread. A JPEG file is much smaller than a PNG file for a photo. It loses some detail and has no alpha, so a transparent pixel keeps its color alone. The option `quality` goes from 1, the smallest file, to 100, the best one, and is 90 by default.

A quality out of its range raises `The quality of a JPEG file goes from 1 to 100, and <n> is outside it.`, and an empty image raises `An empty image has no JPEG file.`.

```lua
local graphics = require('haylen.graphics')

local photo = graphics.newImage(64, 64, '#FF40C060')
print(#photo:encodeJpeg({quality = 80}) .. ' bytes')
```

### image:encodeJpegAsync(options)

Returns a promise of the bytes of a JPEG file, encoded on the task pool from the image as it is now. It takes the `quality` of [`image:encodeJpeg`](#imageencodejpegoptions) with the options `owner` and `cancel` of [`image:encodePngAsync`](#imageencodepngasyncoptions), and a call that they give up rejects with the message `The call "image:encodeJpegAsync" was cancelled.`.

```lua
local async = require('async')
local graphics = require('haylen.graphics')
local storage = require('haylen.storage')

async.spawn(function()
    local jpeg = graphics.newImage(64, 64, '#FF40C060'):encodeJpegAsync({quality = 80}):await()
    storage.writeTextAsync('exports/swatch.jpg', jpeg):await()
end)
```

### image:blur(radius)

Blurs the image as softly as a Gaussian of `radius` pixels, from 0 to 64, with three box blurs whose cost does not grow with the radius. It mixes the colors premultiplied by their alpha, so the transparent pixels around a shape never darken its edge. A radius out of range raises `A blur has a radius from 0 to 64 pixels.`.

```lua
local graphics = require('haylen.graphics')

local shadow = graphics.newImage(96, 96)
shadow:fill('#C0000000', {24, 24, 48, 48})
shadow:blur(12)
```

### image:sharpen(amount)

Raises the contrast of the details by `amount`, 1 by default, by subtracting a blur of one pixel. A negative amount raises `A sharpening has an amount of 0 or more.`.

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')

local photo = graphics.decodeImage(assets.bytes('images/harbor.png'))
photo:sharpen(0.5)
```

### image:adjust(options)

Changes the colors with these keys, applied in this order:

| Option | Default | Meaning |
| --- | --- | --- |
| `hue` | `0` | Turns the hue by this angle in radians. |
| `saturation` | `1` | Scales the distance from gray. |
| `contrast` | `1` | Scales the distance from middle gray. |
| `brightness` | `0` | Adds to every channel. |

Unknown keys raise `Unknown option "<key>".`.

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')

local photo = graphics.decodeImage(assets.bytes('images/harbor.png'))
photo:adjust({saturation = 1.3, contrast = 1.1, brightness = -0.05})
```

### image:grayscale(amount)

Moves the colors toward their gray by `amount`, 1 by default for full gray.

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')

local locked = graphics.decodeImage(assets.bytes('ui/level-card.png'))
locked:grayscale()
```

### image:invert()

Inverts the colors and keeps the alpha.

```lua
local graphics = require('haylen.graphics')

local negative = graphics.newImage(32, 32, '#FF336699')
negative:invert()
print(negative:pixel(0, 0):toHex())
```

### image:tint(color, amount)

Moves the colors toward `color` by `amount`, 1 by default, weighed by the alpha of the color.

```lua
local graphics = require('haylen.graphics')

local frozen = graphics.newImage(32, 32, '#FF808080')
frozen:tint('#FF80C0FF', 0.6)
```

### image:pixelate(size)

Fills every square of `size` pixels with the average of its colors. A size below 1 raises `A pixelation has squares of 1 pixel or more.`.

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')

local censored = graphics.decodeImage(assets.bytes('images/harbor.png'))
censored:pixelate(8)
```

### image:outline(color, thickness)

Draws an outline of `color` around the pixels that show. It is solid within `thickness` pixels, 1 by default and up to 32, and fades over the pixel past it. It draws under the pixels that show and inside the image, so a sprite needs a transparent margin as wide as its outline. A thickness out of range raises `An outline has a thickness from 0 to 32 pixels.`.

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')

local selected = graphics.decodeImage(assets.bytes('units/archer.png'))
selected:outline('#FFFFE070', 3)
```

### image:applyAsync(effects, options)

Returns a promise of a copy of the image with the effects of the list applied in order on the task pool, while the image stays as it is. Each effect is a table with its name in `effect` and the options of its method:

| Effect | Keys |
| --- | --- |
| `{effect = 'blur'}` | `radius`, 0 by default. |
| `{effect = 'sharpen'}` | `amount`, 1 by default. |
| `{effect = 'adjust'}` | `brightness`, `contrast`, `saturation` and `hue`, with the defaults of `image:adjust`. |
| `{effect = 'grayscale'}` | `amount`, 1 by default. |
| `{effect = 'invert'}` | None. |
| `{effect = 'tint'}` | `color` and `amount`, 1 by default. |
| `{effect = 'pixelate'}` | `size`, 1 by default. |
| `{effect = 'outline'}` | `color` and `thickness`, 1 by default. |

An unknown name raises `The option "effect" of "applyAsync" is invalid: unknown value '<name>'.`, a table without `effect` raises `An image effect names its effect in "effect".`, and unknown keys raise `Unknown option "<key>".`. A value out of range rejects the promise with the message of its method.

The table `options` is optional, and an unknown option raises `Unknown option "<key>".`. A call that its owner or its cancellation gives up rejects with the message `The call "image:applyAsync" was cancelled.`. Effects that have not started yet never run, and effects that run finish without reaching the app.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local assets = require('haylen.assets')
local async = require('async')
local graphics = require('haylen.graphics')

-- A blurred and darkened copy of a picture behind a dialog, made on the task pool.
async.spawn(function()
    local picture = assets.loadAsync('images/harbor.png', 'image'):await()
    local backdrop = picture:applyAsync({{effect = 'blur', radius = 12}, {effect = 'adjust', brightness = -0.2}}):await()
    print(graphics.newTexture(backdrop, {filter = 'linear'}).width)
end)
```

### image:compare(reference, options)

Compares the image with a reference and returns a table, such as to check that an app still draws the picture that a test keeps of it. Colors compare as they show, scaled by their alpha, so the color of a transparent pixel never differs. Images of different sizes differ in every pixel. The table `options` is optional:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `tolerance` | integer from 0 to 255 | `2` | How far a channel of a pixel may lie from the reference, in steps of a byte, which leaves room for what GPUs round apart. |
| `share` | number from 0 to 1 | `0` | The share of the pixels that may lie further, such as `0.001` for the few pixels of an edge that two GPUs cover apart. |

| Field | Type | Meaning |
| --- | --- | --- |
| `matches` | boolean | Whether no more pixels than the `share` lie further than the `tolerance`. |
| `differing` | integer | How many pixels lie further than the `tolerance`. |
| `share` | number | Their share of all pixels, from 0 to 1. |
| `largest` | integer | The largest difference of any channel, from 0 to 255. |
| `area` | Rect2D or `nil` | The smallest area that holds every pixel that lies further, or `nil` without one. |

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')

local reference = graphics.decodeImage(assets.bytes('references/badge.png'))
local drawn = graphics.newImage(reference.width, reference.height, '#FF1B2A3A')
local result = drawn:compare(reference, {tolerance = 4, share = 0.001})
if not result.matches then
    print(result.differing .. ' pixels differ, by up to ' .. result.largest .. '.')
end
```

### image:compareAsync(reference, options)

Compares the images on the task pool and returns a promise that resolves with the table of [`image:compare`](#imagecomparereference-options), so large images hold no frame up. The options also take an `owner` and a `cancel`, and the promise rejects with the code `cancelled` when either ends first. Neither image may change until the promise settles.

```lua
local haylen = require('haylen')
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')

haylen.spawn(function()
    local reference = graphics.decodeImageAsync(assets.bytes('references/menu.png')):await()
    local screen = graphics.captureScreenAsync():await()
    print(screen:compareAsync(reference, {tolerance = 4, owner = self}):await().matches)
end, {owner = self})
```

### image:difference(reference)

Returns an opaque image that shows each pixel in the gray of its largest difference from the reference, so what differs stands out on black. The images have the same size.

```lua
local graphics = require('haylen.graphics')

local before = graphics.newImage(32, 32, '#FF000000')
local after = before:clone()
after:setPixel(4, 4, '#FFFFFFFF')
local difference = after:difference(before)
print(difference:pixel(4, 4).r)
```

### image:palette(count)

Returns up to `count` colors of the visible pixels, 8 by default and from 1 to 64, the most common first. Each entry is `{color, population}`, where `population` is the share of the pixels the color stands for. An image without visible pixels returns an empty list. The colors come from a median cut over a sample of at most 64 pixels per side, so a large image costs what a small one does. A count out of range raises `A palette has from 1 to 64 colors, not <count>.`.

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')

local cover = graphics.decodeImage(assets.bytes('images/album.png'))
for _, entry in ipairs(cover:palette(4)) do
    print(entry.color:toHex(), entry.population)
end
```

### image:swatches(count)

Returns the colors that an interface takes from the image, picked from a palette of `count` colors, 16 by default. The table holds `dominant`, the most common color, and `vibrant`, `darkVibrant`, `lightVibrant`, `muted`, `darkMuted` and `lightMuted`, the colors closest to each target of lightness and saturation. Each one is absent when no color of the palette fits it.

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')

local cover = graphics.decodeImage(assets.bytes('images/album.png'))
local swatches = cover:swatches()
local accent = swatches.vibrant or swatches.dominant
print(accent:toHex())
```

### image:placeholder(options)

Returns a short text that stands for the image while it loads, made of a few cosines of its colors on each axis. The options `columns` and `rows`, from 1 to 9, are 4 and 3 by default, and more of them keep more of the shapes in a longer text. The text holds only letters, digits, `-` and `_`, 36 characters with the defaults, so a server sends it next to the address of the image. The function [`graphics.decodePlaceholder`](#graphicsdecodeplaceholdercode-width-height) turns it back into an image. Options out of range raise `An image placeholder keeps from 1 to 9 cosines on each axis.`, unknown keys raise `Unknown option "<key>".`, and an image without pixels raises `An image placeholder needs an image with pixels.`.

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')

local picture = graphics.decodeImage(assets.bytes('images/harbor.png'))
local code = picture:placeholder({columns = 5, rows = 4})
print(code, #code)
```

### Gradients

The method `image:fillGradient(gradient, area)` paints colors that blend from stop to stop, which a texture then shows. Use it for the background of a menu, the sky behind a level, a button or the [texture of a shape](graphics2d.md#graphics2ddrawshaperect-options), whose edge stays smooth at any size. The colors blend premultiplied by their alpha, so a stop that fades out never darkens its neighbors. The table `gradient` takes these keys:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `kind` | string | `'linear'` | The kind `'linear'` runs along `angle` across the whole area, from the corner behind its direction to the corner ahead of it. The kind `'radial'` grows from `center` to `radius`, and `'conic'` turns around `center` clockwise from `angle`. |
| `stops` | list | none | The colors as pairs of an offset from 0 to 1 and a color, in increasing order, such as `{{0, '#FF1E2A44'}, {0.6, '#FF4A78C8'}, {1, '#FFF6C26B'}}`. Two stops at one offset switch colors there. |
| `colors` | list of Color | none | The colors spread evenly from 0 to 1, in place of `stops`. |
| `angle` | number | `0` | The direction of a linear gradient and the start of a conic one, in radians clockwise from the x axis, so `math.pi / 2` runs from the top down. |
| `center` | Vec2 | `{0.5, 0.5}` | The center of a radial or conic gradient as a share of the area on each axis. |
| `radius` | number or Vec2 | `0.5` | The radius of a radial gradient as a share of the width and of the height of the area, so the default reaches the middle of every side. A number sets both. |
| `dither` | boolean | `true` | Spreads the rounding of every pixel to 8 bits with an ordered pattern, so wide gradients show no bands. |

The first color holds before the first stop, and the last one after the last stop. These errors come from a wrong gradient:

| Error | Cause |
| --- | --- |
| `A gradient takes its colors from either "stops" or "colors".` | The table has both keys, or neither. |
| `A gradient needs at least one color stop.` | The list of stops or colors is empty. |
| `The stops of a gradient are a list of offset and color pairs, such as {{0, '#FF000000'}, {1, '#FFFFFFFF'}}.` | A stop is not a pair. |
| `The stops of a gradient need offsets from 0 to 1 in increasing order.` | An offset is out of range or out of order. |
| `A radial gradient needs a finite radius above 0 on both axes.` | The radius is not above 0 or not finite. |
| `A gradient needs a finite angle.` | The angle is not finite. |
| `A gradient needs a center of finite coordinates.` | The center is not finite. |
| `Unknown option "<key>".` | The table has another key. |

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local sky = graphics.newImage(4, 256)
sky:fillGradient({angle = math.pi / 2, stops = {{0, '#FF1E2A44'}, {0.7, '#FF4A78C8'}, {1, '#FFF6C26B'}}})
local skyTexture = graphics.newTexture(sky, {filter = 'linear'})

local glow = graphics.newImage(128, 128)
glow:fillGradient({kind = 'radial', stops = {{0, '#FFFFE9A0'}, {1, '#00FFB040'}}})
local glowTexture = graphics.newTexture(glow, {filter = 'linear'})

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.draw(skyTexture, 0, 0, {width = 1280, height = 720, pivotX = 0, pivotY = 0})
        graphics2d.drawShape({480, 300, 320, 72}, {radius = 36, texture = skyTexture, borderWidth = 3, borderColor = '#FFFFFFFF'})
        graphics2d.drawShape({1000, 120, 160, 160}, {kind = 'ellipse', texture = glowTexture, blend = 'additive'})
    end,
})
```

## Font

A `Font` is a TrueType or OpenType font drawn through a signed distance field, or a bitmap font drawn from its own images, as the [text guide](../graphics/text.md#fonts) explains. Every function that takes a font takes either kind. The glyphs that the `COLR` table of a TrueType font paints, such as color emoji, draw in their own colors as [color glyphs](../graphics/text.md#color-emoji). A bitmap font draws pixel for pixel at its native size, scales at other sizes and draws nothing for the characters it lacks. Two font values compare equal with `==` when they refer to the same font, such as a face read twice from a family or a font loaded twice with the same options.

The function `assets.font(path, options)` of [`haylen.assets`](assets.md#assetsfontpath-options) loads either kind by the extension of the file:

- A `.ttf` or `.otf` file takes `bakeSize`, the em size of the glyphs in the atlas, 48 by default. It takes `spread`, how far the distance field reaches past a glyph in pixels at the bake size, 8 by default, which bounds outlines, glows and blurred shadows. It takes `atlasSize`, the first size of a page of the atlas, 512 by default, which rounds up to a power of two. It takes `face`, the index from 0 of the face of a collection, a `.ttc` file, 0 by default. Each one must be positive and at most the maximum texture size of the device, or it raises an error such as `The bake size of a TrueType font must be positive and at most the maximum texture size of 4096.`.
- A `.fnt` BMFont file takes the `filter` and `wrap` of its page textures.
- A file of a [font format of a plugin](../graphics/text.md#font-formats-of-plugins) takes the options of a `.ttf` file.

The functions `graphics.newGridFont` and `graphics.newBitmapFont` make bitmap fonts from textures, and `graphics2d.defaultFont()` returns the font of the engine.

### graphics.newBitmapFont(data, pages)

Makes a bitmap `Font` from the contents of a BMFont `.fnt` file, in its text or binary format, and `pages`, a list with one texture for each of its pages, in order. The function `assets.font(path)` loads a `.fnt` file and its page images in one call, which suits most apps. A file that is not a BMFont raises an error that names the problem, such as `A BMFont file needs its "info" and "common" lines.`, and the [errors](#errors) list them all. A list with another number of textures raises `A bitmap font needs one texture for each of its <count> pages.`.

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')

local pixel = graphics.newBitmapFont(assets.bytes('fonts/pixel.fnt'), {assets.texture('fonts/pixel-0.png', {filter = 'nearest'})})
print(pixel.nativeSize, pixel.pageCount)
```

### graphics.newGridFont(texture, options)

Makes a bitmap `Font` from an image of equal cells, read left to right and top to bottom. The table `options` takes these keys:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `characters` | string | required | The characters of the cells in order, as UTF-8. |
| `cellWidth`, `cellHeight` | integer | required | The size of a cell in pixels, at least 1. |
| `spacing` | Vec2 | `{0, 0}` | The gap between cells, never negative. |
| `margin` | Vec2 | `{0, 0}` | The gap around the grid, never negative. |
| `advance` | number | `0` | The pen advance of every character, where 0 takes the width of a cell. |
| `lineHeight` | number | `0` | The height of a line, where 0 takes the height of a cell. |
| `baseline` | number | `0` | The baseline below the top of a cell, where 0 takes the height of a cell. |

Cells smaller than a pixel raise `A grid font needs cells at least one pixel wide and tall.`, a negative gap raises `A grid font cannot have a negative spacing or margin.`, and no characters raise `A grid font needs the characters of its cells.`. An image with fewer cells than characters, such as one whose margins leave no room, raises an error such as `The grid font image holds 0 cells, fewer than its 10 characters.`.

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')

local digits = graphics.newGridFont(assets.texture('fonts/digits.png', {filter = 'nearest'}), {characters = '0123456789', cellWidth = 12, cellHeight = 16, baseline = 14})
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `nativeSize` | number | read | The size the glyph images were made for: the bake size of a TrueType font or the size of a bitmap font. |
| `distanceField` | boolean | read | The value is `true` for TrueType fonts, whose text takes outlines, glows, blurs and synthetic styles. |
| `pageCount` | integer | read | The number of the last page. A TrueType font of many glyphs may have let go of earlier ones. |

```lua
local assets = require('haylen.assets')

local pixel = assets.font('fonts/pixel.fnt', {filter = 'nearest'})
print(pixel.nativeSize, pixel.distanceField, pixel.pageCount)
```

### font:measure(text, style)

Returns the width and height of `text` shaped and laid out with `style`, stretched by its `scale`, which is the block that `graphics2d.drawText` covers. The style takes the text keys of [`graphics2d.drawText`](graphics2d.md#text-style) without its draw order keys, which raise `Unknown option "<key>".` because a font draws nothing itself. A `size`, `maxWidth`, `maxHeight`, `minScale` or `lineSpacing` that is not a finite number raises `Text needs a finite size, maximum width, maximum height, minimum scale and line spacing.`.

```lua
local graphics2d = require('haylen.graphics2d')

local width, height = graphics2d.defaultFont():measure('Hello', {size = 32})
print(width, height)
```

### font:layout(text, style)

Lays `text` out with the layout keys of `style`, like `graphics2d.drawText` does, where `style` takes the same keys as `font:measure`. It returns a table with these fields. Positions are relative to the anchor point of the text block, before rotation and scale.

| Field | Type | Meaning |
| --- | --- | --- |
| `quads` | table | One entry per visible glyph in the order the lines show them, each with `position` (`Vec2`, the top-left corner), `size` (`Vec2`), `source` (`Rect2D` in the page), `page` (counted from 1) and `font`, the font that draws it. A color glyph also has `image`, the `VectorImage` of its colors, which its quad shows in place of a region of a page. Spaces and line breaks have no entry. A shaped cluster, such as a ligature or a letter with its marks, has one entry per glyph the font draws for it. |
| `size` | Vec2 | Width and height of the whole block, as `font:measure` returns them. |
| `lineCount` | integer | Number of lines after wrapping. |

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local font = graphics2d.defaultFont()
local layout = font:layout('Press start', {size = 48, anchor = {0.5, 0.5}})

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawText(font, 'Press start', 960, 540, {size = 48, anchor = {0.5, 0.5}})
        for _, quad in ipairs(layout.quads) do
            graphics2d.drawRectOutline({960 + quad.position.x, 540 + quad.position.y, quad.size.x, quad.size.y}, 1, '#80FF4040')
        end
    end,
})
```

### font:outlines(text, style, options)

Lays `text` out like `font:layout` and returns the shape that its ink covers as a list of outlines, each a list of `Vec2` points in the units of the layout with `y` pointing down, which never cross. The holes of the letters wind the other way around, so a [`Path2D`](graphics2d.md#path2d), [`m.polygon`](math.md#polygon-operations) and [`primitives.extrude`](graphics3d.md#primitives) keep them open. The outlines hold the synthetic bold and slant, the underlines and the strikes, and letters that overlap become one outline. Glyphs that draw in their own colors, such as emoji, inline images and backgrounds leave none. The optional table `options` takes `tolerance`, how far the curves may stray from the font, which is a two hundredth of the size of each letter when it is 0, the default. A bitmap font raises `A bitmap font has no outlines. Use a TrueType or an OpenType font.`.

```lua
local graphics2d = require('haylen.graphics2d')

local outlines = graphics2d.defaultFont():outlines('O', {size = 64})
print(#outlines .. ' outlines, the ring and its hole')
```

### font:hasGlyph(character)

Returns whether the font has a glyph for `character`, given as a string of one character or as a code point. A longer string raises a `bad argument` error that ends with `expected one character or a code point`, and a number outside the code points of Unicode raises one that ends with `expected a code point from 0 to 0x10FFFF`.

```lua
local graphics2d = require('haylen.graphics2d')

local font = graphics2d.defaultFont()
print(font:hasGlyph('A'), font:hasGlyph(0x4E16))
```

### font:hasColorGlyph(character)

Returns whether the glyph of `character` draws in its own colors, such as an emoji of a color font, rather than in the color of the text. The `character` is a string of one character or a code point, as for `font:hasGlyph`. A bitmap font returns `false`, since the color of the text tints its images.

```lua
local assets = require('haylen.assets')

local emoji = assets.font('fonts/noto-color-emoji-regular.ttf')
print(emoji:hasColorGlyph('\u{1F600}'), emoji:hasColorGlyph(0x2600))
```

### font:glyph(character)

Returns the glyph that `character` shapes to on its own, at the native size, as a table:

| Field | Meaning |
| --- | --- |
| `index` | The glyph index in the font, 0 for a missing glyph. |
| `source` | The `Rect2D` of the glyph in its page. A color glyph lies in no page, and its source is the box of its image at the origin. |
| `offset` | The `Vec2` from the pen on the baseline to the top-left corner of the image. |
| `advance` | How far the pen moves after the glyph. |
| `page` | The page that holds the glyph, counted from 1. |
| `visible` | Whether the glyph draws anything. |
| `ink` | The `Rect2D` that the outline of the glyph, or the paint of a color glyph, covers from the pen on the baseline, with y pointing down, which a [natural line](../graphics/text.md#line-heights) grows to hold. It is empty for a glyph without an outline, such as a space, and for every glyph of a bitmap font. |
| `image` | The `VectorImage` of the colors of a color glyph, as large as its box at the native size, and `nil` for every other glyph. It draws at any size with `graphics2d.drawVector`. |

```lua
local graphics2d = require('haylen.graphics2d')

local glyph = graphics2d.defaultFont():glyph('g')
print(glyph.index, glyph.advance, glyph.offset.y, glyph.source.height, glyph.ink.y)
```

### font:glyphByIndex(index)

Returns the glyph with an index that `font:shape` gave, as the same table as `font:glyph`. This is how an app draws shaped text from the atlas itself. The index of a glyph of a bitmap font is its code point. A negative index raises a `bad argument` error that ends with `expected a glyph index`. A TrueType font raises `The font has no glyph with index <index>.` for an index it does not have. A glyph too large for any atlas the device allows raises `The glyph is larger than the largest font atlas the device can hold.` every time it is used.

```lua
local graphics2d = require('haylen.graphics2d')

local font = graphics2d.defaultFont()
for _, shaped in ipairs(font:shape('office', {size = 48})) do
    local glyph = font:glyphByIndex(shaped.index)
    print(shaped.cluster, glyph.source.width, glyph.page)
end
```

### font:shape(text, options)

Shapes `text` as one run and returns its glyphs in visual order. Each glyph is a table with these fields:

| Field | Meaning |
| --- | --- |
| `index` | The glyph index in the font, which `font:glyphByIndex` reads. |
| `cluster` | The position of the first character of its cluster in the text, counted in code points from 1. |
| `advance` | How far the pen moves after the glyph, at the size of the options. |
| `offset` | The `Vec2` from the pen, where positive y points down. |

A TrueType font shapes with HarfBuzz in the script of the first letter. So the glyphs show ligatures, the joining forms of Arabic, the conjuncts of Indic scripts, kerning and the marks placed on their letters. A bitmap font maps every character to its glyph and applies its kerning pairs. The functions `font:layout` and the draw functions split mixed text into runs and shape each one themselves.

| Option | Default | Meaning |
| --- | --- | --- |
| `size` | the native size | The text size of the lengths. |
| `direction` | `'auto'` | The value `'auto'` reads the direction of the first strong letter of the first paragraph, and `'leftToRight'` and `'rightToLeft'` force it. |
| `language` | `''` | A BCP 47 tag such as `'fa'` or `'sr'`, which picks the forms a language prefers. |

Unknown keys raise `Unknown option "<key>".`.

```lua
local assets = require('haylen.assets')

local arabic = assets.font('fonts/noto-sans-arabic-regular.ttf')
for _, glyph in ipairs(arabic:shape('لا سلام', {size = 32, language = 'ar'})) do
    print(glyph.index, glyph.cluster, glyph.advance)
end
print(#assets.font('fonts/serif.ttf'):shape('office'))
```

### font:page(index)

Returns the texture of a page, counted from 1, with the glyphs used so far uploaded. An index out of range raises a `bad argument` error that ends with `page out of range`. A page of a TrueType font becomes a new, larger texture when it grows. So a page read earlier keeps only the glyphs of its time, and an app that draws from the page reads it again after using new glyphs. A font of many glyphs [lets go of pages](../graphics/text.md#pages-of-an-atlas) that nothing drew for a while, and asking for one raises `The font let go of page <page>, which nothing drew for a while. Ask for its glyphs again to find the page that holds them now.`. An app that draws from the pages itself asks for its glyphs with `font:glyph` or `font:glyphByIndex` in each frame.

```lua
local graphics2d = require('haylen.graphics2d')

local atlas = graphics2d.defaultFont():page(1)
print(atlas.width, atlas.height)
```

### font:toDistance(pixels, size)

Converts a length of `pixels` at a text `size` to the distance field units of the text shader, where 0.5 spans the spread of the field. This shows how far an outline or a glow can reach. Bitmap fonts return 0.

```lua
local graphics2d = require('haylen.graphics2d')

print(graphics2d.defaultFont():toDistance(3, 32))
```

### font:lineHeight(size)

Returns the height of one line of text at `size`.

```lua
local assets = require('haylen.assets')

local font = assets.font('fonts/title.ttf', {bakeSize = 64})
print(font:lineHeight(40))
```

### font:ascent(size)

Returns the distance from the top of a line to its baseline at `size`, which lines text up with other drawings.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local font = graphics2d.defaultFont()

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawText(font, 'Baseline', 100, 100, {size = 40})
        graphics2d.drawLine(100, 100 + font:ascent(40), 400, 100 + font:ascent(40), 1, '#FFFF4040')
    end,
})
```

### font:capHeight(size)

Returns how high the capital H of the font reaches above the baseline at `size`. A font without a capital H returns its ascent. Center a word of capitals or a number on a button or a badge by its cap height. The ascent keeps room for accents, so it would put the word too low.

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local font = graphics2d.defaultFont()

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawRect({100, 100, 300, 80}, '#FF2C3147')
        local baseline = 140 + font:capHeight(48) / 2
        graphics2d.drawText(font, 'SCORE', 250, baseline - font:ascent(48), {size = 48, anchor = {0.5, 0}})
    end,
})
```

## FontFamily

A `FontFamily` is the set of faces of one typeface, with fallback fonts for the characters its faces lack, as the [text guide](../graphics/text.md#font-families) explains. Rich text draws with a family, and `graphics2d.drawText` and `graphics2d.measureText` take one in place of a font. Two family values compare equal with `==` when they refer to the same family.

### graphics.newFontFamily(faces)

Makes a `FontFamily` from the table `faces`:

| Key | Type | Meaning |
| --- | --- | --- |
| `regular` | Font | The regular face, which every family needs. |
| `bold`, `italic`, `boldItalic`, `mono` | Font | The other faces, each one optional. |
| `fallbacks` | list of Font | Fonts for the characters a face lacks, such as a CJK, Arabic, Devanagari or symbol font, tried in order. |
| `systemFonts` | boolean | Draws what none of its fonts holds with the fonts of the system, `true` by default, as [fonts of the system](../graphics/text.md#fonts-of-the-system) explains. The value `false` draws the missing glyph of the face instead, which keeps the look of the text the same on every device. |

A family picks the font of every character with its marks as one unit, so a letter and its marks always come from one font. Each run of one font is shaped on its own. Rich text draws `[b]` and `[i]` with the real faces the family has and synthesizes the others. A TrueType face grows its strokes and leans its glyphs through its distance field. A bitmap face draws a bold glyph twice a native pixel apart and leans italic ones. The tag `[code]` uses the mono face, or the regular faces when the family has none.

A family without `regular` raises `A font family needs a regular face.`, a fallback that is not a font raises `A font family fallback must be a font.`, and unknown keys raise `Unknown option "<key>".`.

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')

local serif = graphics.newFontFamily({
    regular = assets.font('fonts/serif.ttf'),
    bold = assets.font('fonts/serif-bold.ttf'),
    mono = assets.font('fonts/mono.ttf'),
    fallbacks = {assets.font('fonts/cjk.ttf'), assets.font('fonts/symbols.ttf')},
})
```

### Font family files

A file with the extension `.fontfamily` describes a family as JSON, and `assets.load` reads it as the `fontFamily` asset. Its keys are those of `graphics.newFontFamily`, with the path of a `.ttf`, `.otf`, `.ttc` or `.fnt` file of the package in place of each font. Its fonts load as the assets of their files, so a family and the code that loads one of its fonts share that font. A family file that changes in development leaves the cache, so the next load reads it again.

```json
{
    "regular": "fonts/serif.ttf",
    "bold": "fonts/serif-bold.ttf",
    "mono": "fonts/mono.ttf",
    "fallbacks": ["fonts/cjk.ttf", "fonts/symbols.ttf"]
}
```

```lua
local assets = require('haylen.assets')

local serif = assets.load('fonts/serif.fontfamily')
```

A file without `regular` raises `The font family "<path>" lacks the key "regular".`, a key that is not one of the keys above raises `Unknown key "<key>" in the font family "<path>".`, a path of a file that is no font raises `The font family "<path>" names "<font>", which is no font. Name a .ttf, .otf, .ttc or .fnt file, or a file of a font format that a plugin adds.`, and an empty fallback raises `The font family "<path>" names a fallback without a path. Give every fallback the path of its font.`.

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `regular` | Font | read | The regular face. |
| `bold`, `italic`, `boldItalic`, `mono` | Font or `nil` | read | The other faces, `nil` for the faces the family lacks. |
| `fallbacks` | list of Font | read | The fallback fonts. |
| `systemFonts` | boolean | read | Whether the family draws what none of its fonts holds with the fonts of the system. |

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')

local family = graphics.newFontFamily({regular = graphics2d.defaultFont()})
print(family.regular.nativeSize, family.bold, family.italic, family.boldItalic, family.mono, #family.fallbacks)
```

### family:select(style)

Returns the face that draws a style as one table: the `font`, and `syntheticBold` and `syntheticItalic`, which tell whether bold and italic are synthesized because the family lacks the real face. Its `loading` is `false`, since a face of the family never waits for the fonts of the system. The table `style` takes `bold`, `italic` and `mono`.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')

local family = graphics.newFontFamily({regular = graphics2d.defaultFont()})
local face = family:select({bold = true})
print(face.font == family.regular, face.syntheticBold, face.syntheticItalic) -- true true false
```

### family:resolve(character, style)

Returns the font that draws `character` in a style, as the table `{font, syntheticBold, syntheticItalic, loading}` of [`family:select`](#familyselectstyle), whose `loading` tells whether a font of the system that draws it is still loading. The font is the first of these that fits:

- For a character that shows as an emoji, by default or through U+FE0F, the first of the fonts below that draws it as a color glyph, and for one that U+FE0E asks to show as text, the first that draws it in the color of the text.
- The selected face, when it has a glyph for every code point of the character.
- The first fallback that has them, which synthesizes the styles asked for.
- The first font of the system that arrived and has them, in a family that uses them.
- The selected face or the first fallback that has the base letter of the character, without its marks.
- The selected face again, which draws its missing glyph. A family that uses the fonts of the system asks them for the character then, once, and `loading` is `true` until the answer comes. The character is a code point or a string, which may hold a letter with its marks. The table `style` takes `bold`, `italic` and `mono`, and an empty string raises a `bad argument` error that ends with `expected a character`.

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')

local family = graphics.newFontFamily({regular = graphics2d.defaultFont(), fallbacks = {assets.font('fonts/cjk.ttf')}})
local face = family:resolve('世', {bold = true})
print(face.font == family.fallbacks[1], face.syntheticBold)
```

### graphics.systemFonts()

Returns the names of the faces of the system that families loaded so far, in the order they arrived, such as `'PingFangSC-Regular'` on Apple platforms, where a face is named by its PostScript name, or `'/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc#2'` elsewhere, where it is named by its file and its index in the file. The list is empty until a family asks for a character none of its fonts holds, and on the web, which has no fonts of the system, as [fonts of the system](../graphics/text.md#fonts-of-the-system) explains.

```lua
local graphics = require('haylen.graphics')

for _, name in ipairs(graphics.systemFonts()) do
    print(name)
end
```

### graphics.addFontFamily(name, family, options)

Adds a family under a name of the font library, which every lookup of a family by name shares, such as the `[font=name]` tags of rich text whose options give no family of that name, and returns a `Connection` that removes it. The argument `family` is a `FontFamily`, or a `Font` that becomes the regular face of a family that draws what it lacks with the fonts of the system. The family added last under a name answers, so a family replaces one of the engine, `default` or `monospace`, for [all text that uses it](../graphics/text.md#default-fonts), and the family before it answers again once it is removed. The family ends with the `owner` of `options`, or with the default owner, as [subscription scopes](../core/lifecycle.md#subscription-scopes) describe. The [text guide](../graphics/text.md#font-families) explains the font library.

An empty name raises `A font family needs a name.`, the names `engine` and `engineMonospace` raise `The font family name "<name>" belongs to the engine. Add the family under another name, or under "default" or "monospace" to replace the fonts of the app.`, and unknown keys of `options` raise `Unknown option "<key>".`.

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        local title = graphics.newFontFamily({regular = assets.font('fonts/title.ttf'), bold = assets.font('fonts/title-bold.ttf')})
        graphics.addFontFamily('title', title, {owner = self})
    end,
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawRichText('[font=title][b]Night 3[/b][/font] begins', 40, 40, {size = 32})
    end,
})
```

### graphics.fontFamily(name)

Returns the family that a name of the font library answers with, or `nil` for a name that no family has. The names `default` and `monospace` always answer, with the family added last under them or with the family of the default font, whose mono face is the monospace font, and with the family of the monospace font. The names `engine` and `engineMonospace` answer with the fonts that the engine embeds, whatever families replace them.

```lua
local graphics = require('haylen.graphics')

local default = graphics.fontFamily('default')
print(default.regular.nativeSize, default.mono ~= nil, graphics.fontFamily('title'))
```

### graphics.fontFamilyNames()

Returns the names of the font library, `default` and `monospace` first and then the names that families were added under, in the order they were first added, without `engine` and `engineMonospace`, which no family replaces.

```lua
local graphics = require('haylen.graphics')

for _, name in ipairs(graphics.fontFamilyNames()) do
    print(name)
end
```

### family:measure(text, style)

Returns the width and height of `text` laid out in the family with `style`, like `font:measure` does. The style takes the text keys of `graphics2d.drawText`, where `bold` and `italic` pick the faces. Every character that the selected face lacks comes from the first fallback that has it.

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')

local family = graphics.newFontFamily({regular = graphics2d.defaultFont(), fallbacks = {assets.font('fonts/noto-sans-hebrew-regular.ttf')}})
print(family:measure('Shalom שלום', {size = 32}))
```

### family:layout(text, style)

Lays `text` out in the family and returns the same table as `font:layout`, where the `font` of every quad is the face or fallback that draws it.

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')

local family = graphics.newFontFamily({regular = graphics2d.defaultFont(), fallbacks = {assets.font('fonts/noto-sans-devanagari-regular.ttf')}})
local layout = family:layout('Hindi हिन्दी', {size = 32})
for _, quad in ipairs(layout.quads) do
    print(quad.font == family.regular, quad.position.x)
end
```

### family:outlines(text, style, options)

Returns the outlines of `text` like `font:outlines`, with the faces and the fallbacks of the family.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')

local family = graphics.newFontFamily({regular = graphics2d.defaultFont()})
local outlines = family:outlines('Sign', {size = 48, bold = true})
```

## Shader

A `Shader` is a custom shader that the tooling compiled from the Haylen shader language for every shader language the engine runs. Load it from a `.shader` file with `assets.shader(path)` or `assets.load(path)`. [Materials](graphics2d.md#material2d) draw with it, and the [shader guide](../graphics/shaders.md) explains how to write one. The engine creates the GPU program for the shader language of the GPU device the first time a draw needs it. Two shaders compare equal with `==` when they are the same loaded shader.

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `name` | string | read | The name of the program in the source. |
| `uniforms` | table | read | The uniforms of the own blocks of the shader that materials set, in order, each as `{name = 'time', type = 'float', count = 1}`. The type is `float`, `vec2`, `vec3`, `vec4`, `int`, `iVec2`, `iVec3`, `iVec4` or `mat4`, the GLSL type with a capital after the `i` of an integer vector, and the count is the number of elements of an array and 1 otherwise. |
| `textures` | table | read | The names of the own textures of the shader that materials set. |
| `storageBuffers` | table | read | The names of the own [storage buffers](../graphics/rhi.md#storage-buffers) that the programs of the shader read, which a renderer of a plugin binds through the graphics device. A material takes no shader that reads one and raises `The shader "<name>" reads the storage buffer "<buffer>", which no material binds.`, followed by how a renderer of a plugin draws it. |
| `readUniforms` | table | read | The names of the uniforms that a program of the shader reads, those of its own blocks and those of the shader library such as `haylen_view_time`, in the order of their names. The compiler leaves out a uniform whose value changes no output of a program, so a renderer knows which values a shader depends on, as the 3D renderer keeps a view still while the time goes on when no shader of it reads the time. |
| `properties` | table | read | What the `@property` tags of the source say about its uniforms and textures for inspectors and editors, in order, each as `{name = 'tint', color = true, range = {min = 0, max = 2}, options = {'off', 'on'}, unit = 'm', group = 'Look'}`, where `color` is always there and every other key only when the tag gives it. The [shader guide](../graphics/shaders.md#properties-for-inspectors) explains the tags. |

```lua
local assets = require('haylen.assets')

local shader = assets.shader('shaders/ripple.shader')
print(shader.name)
for _, uniform in ipairs(shader.uniforms) do
    print(uniform.name, uniform.type, uniform.count)
end
print(table.concat(shader.textures, ', '))
for _, property in ipairs(shader.properties) do
    if property.range then
        print(property.name, property.range.min, property.range.max, property.unit)
    end
end
```

## ComputeProgram

A `ComputeProgram`, named `haylen.ComputeProgram` in messages, is a compute program of a [`Shader`](#shader), which the source declares with `@program <name> <compute stage>` as the [shader guide](../graphics/shaders.md#compute-programs) explains. A dispatch runs it on the GPU in workgroups, which write storage buffers and storage textures that later dispatches and the draws of the frame read, such as the particles of a simulation, a height map or the counts of a histogram. Two values of the same compute program are equal with `==`.

### graphics.newComputeProgram(shader, program)

Takes the compute program of the name in the shader. A render program raises `The shader program "<shader>/<program>" is a render program, which runs no dispatch. Name a compute program of the shader.`, and a device without compute programs raises `The shader "<shader>" holds "<program>" as a compute program, and the graphics API "<api>" of this device runs no compute programs. Check "compute" of "graphics.capabilities()" before dispatching it.`.

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')

local blur = graphics.newComputeProgram(assets.shader('shaders/blur.shader'), 'blur')
print(table.concat(blur.workgroupSize, ' by '))
```

### graphics.dispatch(program, options)

Runs the compute program in the frame, also when [the update draws nothing](../graphics/shaders.md#work-in-updates-that-draw-nothing). The dispatches of a frame run in the order of the calls, after the textures and the buffers that the frame writes reached the GPU and before every pass of the frame, so each dispatch sees what the ones before it wrote, and every draw of the frame sees what they all wrote. The frame keeps the program and what its bindings name until it ends. A program that did not compile yet compiles on the spot, so the result is always right while the frame waits, and the property [`ready`](#computeprogram) of the program tells when a dispatch waits no more.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `bindings` | table | `{}` | What each binding of the program reads or writes, by its name: a uniform buffer for a uniform block, or `{buffer = buffer, offset = bytes}` from an offset that is a multiple of `uniformBufferAlignment`, a storage buffer of the usage `'storage'`, `'dynamic'` where the program writes it, a storage texture for a storage image, or `{texture = texture, mipLevel = level}` for another mip level, and a texture for a texture, which a draw would sample. |
| `groups` | table | `{1, 1, 1}` | The workgroups along each axis, a list of one to three counts, each at most `maxWorkgroupCount`, where a missing axis counts 1. |
| `indirect` | `Buffer` | `nil` | A buffer of the usage `'indirect'` that holds the three counts of workgroups as 32-bit integers, which a dispatch before this one may write, instead of `groups`. |
| `indirectOffset` | integer | `0` | The offset of the counts in `indirect`, a multiple of 4 bytes. |

Every refusal names the binding and what it takes: a binding that the program lacks raises `The compute program "<shader>/<program>" has no binding "<name>". Its "bindings" list the names it takes.`, a buffer or texture that does not suit its binding raises `The binding "<name>" of the compute program "<shader>/<program>" takes ...`, a buffer or a mip level that two bindings bind while one writes it raises `... writes what the binding "<other>" binds too. Bind what a dispatch writes once.`, a texture that samples the mip level that a storage image writes raises `... samples the mip level <level> that the binding "<other>" writes. ...`, and a buffer of indirect arguments that the dispatch writes raises `... writes the buffer that the dispatch reads its workgroups from. ...`.

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')
local scene = require('haylen.scene')

local shader = assets.shader('shaders/heights.shader')
local erode = graphics.newComputeProgram(shader, 'erode')
local heights = graphics.newStorageTexture(256, 256, {format = 'rgba16Float', filter = 'linear'})
local params = graphics.newBuffer(256, {usage = {'uniform'}, update = 'dynamic'})
local drops = graphics.newBuffer(4 * 4096, {usage = {'storage'}, update = 'dynamic'})

scene.push({
    update = function(self, dt)
        params:write(0, string.pack('<ffff', dt, 0.2, 0, 0))
        local size = erode.workgroupSize
        graphics.dispatch(erode, {
            groups = {256 // size[1], 256 // size[2]},
            bindings = {erode_params = params, drops = drops, heights = heights},
        })
    end,
})
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `name` | string | read | The name of the program in the shader. |
| `shader` | `Shader` | read | The shader that holds the program. |
| `ready` | boolean | read | Whether the program compiled, so a dispatch of it never waits. The first read starts the compile in the background where the graphics API allows it, and an app that redraws on change gets frames until it ended. It is `false` again while a changed shader compiles, and a program that does not compile raises the error that names it. The [shader guide](../graphics/shaders.md#compute-programs-that-compile-in-the-background) shows how an app uses it. |
| `workgroupSize` | table | read | The invocations of one workgroup along each axis, `{x, y, z}`, as the source declares them. |
| `bindings` | table | read | The bindings of the program, each as `{name = 'heights', kind = 'storageImage', writable = true, readable = false, textureKind = 'flat', format = 'rgba16Float'}`. The `kind` is `'uniformBuffer'`, `'storageBuffer'`, `'storageImage'` or `'texture'`, a buffer has the `size` of its fixed part and the `stride` of the elements of its array in bytes, a storage image or a texture has its `textureKind`, and a storage image has its `format`. |

## TextureSimulation

A `TextureSimulation`, named `haylen.TextureSimulation` in messages, keeps the states of a simulation in textures of floats that the fragment programs of a [`Shader`](#shader) step, such as the positions and velocities of particles, the points of a cloth or the height of water. It runs on every device that draws into textures of floats, WebGL2 and OpenGL ES 3.0 among them, which run no compute programs. The [shader guide](../graphics/shaders.md#simulations-in-textures) explains how the programs read the states and how draws show them. Two values of the same simulation are equal with `==`.

### graphics.newTextureSimulation(shader, options)

Returns a simulation whose states start at zero. A device that does not draw into the format of a state raises an error with the code `unsupported`, whose message names the format and what the driver lacks, such as the extension `EXT_color_buffer_float` of WebGL2 and OpenGL ES. Ask [`graphics.formatSupport`](#graphicsformatsupportformat) for a format whose `render` and `sample` are true to know it before.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `width`, `height` | integer | required | The size of every state in texels, up to `graphics.maxTextureSize()`. |
| `states` | table | required | One to eight states by their names, each a table with the options below. A texture of the shader with the name of a state reads that state. |
| `uniforms` | table | none | The values of the uniforms and textures of the shader by their names, each a number, a table, a color or a `Texture` as a material takes it. A uniform without a value is zero, and a texture without one is white. |

Each state takes the [options of a texture](#graphicsnewtexturewidth-height-options) that say how it samples, such as `filter` and `wrap`, and these:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `program` | string | the name of the state | The program of the shader that steps the state. |
| `format` | string | `'rgba32Float'` | The format of the texels. Many devices sample `'rgba32Float'` with the `'nearest'` filter alone, while `'rgba16Float'` also takes `'linear'`. |

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')

local made, simulation = pcall(graphics.newTextureSimulation, assets.shader('shaders/springs.shader'), {
    width = 64, height = 64,
    states = {position = {}, velocity = {}},
    uniforms = {spring = {1 / 60, 9, 0, 0}},
})
if not made then
    print(simulation.code, simulation.message)
end
```

### simulation:step(options)

Steps every state once, or `count` times when `options` is a number. The programs of a step all read the states as the step before left them, with the uniforms and textures as they are at the call. The steps of a frame run in the order of the calls, before the dispatches and the passes of the frame, so every draw of the frame shows the last step. A frame that fails still runs its steps, each one once, and only a lost GPU device takes them with it, after which every state starts at zero again. While a program compiles, the steps that take it and everything after them [wait with the values of their calls](../graphics/shaders.md#steps-that-wait-for-a-program) and then run in their order, and `simulation.ready` tells when they ran. The steps of an update that draws nothing [run too](../graphics/shaders.md#work-in-updates-that-draw-nothing), besides in the background of a system that suspends apps, where they wait and a step past the bound of the queue raises an error.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `count` | integer | `1` | How many steps to take, from 1 to 1024. |
| `programs` | table | every state with its own program | The states to step and the program of each, such as `{pressure = 'jacobi'}`. The other states keep what they hold. |

```lua
simulation:step()
simulation:step(4)
simulation:step({count = 20, programs = {pressure = 'jacobi'}})
```

### simulation:write(state, texture)

Copies a flat texture of colors of the size of the simulation into the state, in the order of the steps, such as the places where particles start.

```lua
local starts = graphics.newTexture(64, 64, {format = 'rgba32Float', levels = {bytes}, filter = 'nearest'})
simulation:write('position', starts)
```

### simulation:texture(state)

Returns the texture that shows the last step of the state. It stays the same texture from step to step, so a material takes it once.

```lua
water:set('heights', simulation:texture('height'))
```

### simulation:set(name, value) and simulation:get(name)

Set and return the value of a uniform or a texture of the shader, which the steps from then on read. The texture of a state is not set this way, and [`simulation:write`](#simulationwritestate-texture) fills it. A `vec4` comes back as a `Color`, whose `r`, `g`, `b` and `a` are its four numbers.

```lua
simulation:set('spring', {1 / 60, 4, 0, 0})
print(simulation:get('spring').g)
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `width`, `height` | integer | read | The size of every state in texels. |
| `shader` | `Shader` | read | The shader whose programs step the states. |
| `states` | table | read | The states by their names, each as `{program = 'velocity', format = 'rgba32Float'}`. |
| `ready` | boolean | read | Whether the programs that the simulation ran or its states name compiled and no step waits for one, so every step that the app asked for ran or runs in this frame. A program that does not compile raises the error that names it. The [shader guide](../graphics/shaders.md#steps-that-wait-for-a-program) shows how an app uses it. |

## VectorImage

A `VectorImage` is an SVG document read into curves, a picture of a [format of a plugin](../2d/graphics.md#vector-formats-of-plugins), or the colors of a color glyph of a font, which draws sharp at any size with [`graphics2d.drawVector`](graphics2d.md#graphics2ddrawvectorimage-x-y-options). Load one from a `.svg` file with `assets.vectorImage(path)` or `assets.load(path)`, or make one with `graphics.newVectorImage`, and take the image of a color glyph from the `image` of [`font:glyph`](#fontglyphcharacter). The [rendering guide](../2d/graphics.md#vector-images) lists the parts of SVG that the engine reads and explains how it rasterizes them. Two images compare equal with `==` when they are the same image. A file that changes on disk loads anew the next time the app asks for it, and the images the app holds keep their document.

### graphics.newVectorImage(text)

Reads `text`, the text of an SVG document or the bytes of a file of a [format of a plugin](../2d/graphics.md#vector-formats-of-plugins), into a `VectorImage`, such as a document that an app builds or downloads. Images of the package load with [`assets.vectorImage`](assets.md#assetsvectorimagepath), which reads them on a worker thread and caches them. Bytes that no format reads raise `The image is damaged, or it is not a file of a format of vector images that the engine or a plugin reads, which are .svg.`, and an SVG document without a size raises `The image is not an SVG document with a size. Give its root element a view box, or a width and a height.`.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local badge = graphics.newVectorImage([[<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24"><circle cx="12" cy="12" r="10" fill="currentColor"/></svg>]])

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawVector(badge, 100, 100, {width = 48, height = 48, color = '#FF40C060'})
    end,
})
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `width` | number | read | The width the document gives itself: its view box, its width, or the extent of what it draws. |
| `height` | number | read | The height, found the same way. |

```lua
local assets = require('haylen.assets')

local star = assets.vectorImage('icons/star.svg')
print(star.width, star.height, star == assets.load('icons/star.svg'))
```

### vectorImage:areas(tolerance)

Returns what each color of an SVG document shows as a list of `{color, outlines}`, in the units of the image with `y` pointing down, such as for a mesh that raises a logo or a body of physics in its shape. The areas hold the fills and the strokes with their joins, caps and dashes, inside the size of the image, and a later shape cuts the ones that it covers, so no two areas overlap. A gradient takes its mean color. The curves stray from the document by at most `tolerance`, or by a thousandth of its longer side when it is 0, the default. The colors of a glyph of a font have no areas, so the list is empty.

```lua
local assets = require('haylen.assets')

for _, area in ipairs(assets.vectorImage('icons/star.svg'):areas()) do
    print(area.color, #area.outlines)
end
```

### vectorImage:rasterizeAsync(scale, options)

Rasterizes the whole image at `scale`, in pixels per unit of the image, on a worker thread. It returns a promise of a `Texture` of `ceil(width * scale)` by `ceil(height * scale)` pixels, for draws that need a texture of the image, such as a material or a sprite batch. The UI draws `.svg` files itself, as its [image values](ui.md#value-types) describe. The table `options` takes `filter`, `wrap` and `mipmaps` like `graphics.newTexture`, with `filter = 'linear'` by default, and two keys of the call. A texture that the graphics device cannot make rejects the promise with the code `unsupported`.

A call that its owner or its cancellation gives up rejects with the message `The call "vectorImage:rasterizeAsync" was cancelled.`. A raster that has not started yet never runs, and a raster that runs finishes without reaching the app.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

A scale that is not positive, or whose raster is larger than [`graphics.maxTextureSize()`](#graphicsmaxtexturesize), raises `A vector image rasterizes at a positive scale whose raster fits the maximum texture size of the device.`. A raster whose texture finds no room on the device, such as when the texture pool is full, makes `:await()` return `nil` and the message of the device.

```lua
local assets = require('haylen.assets')
local async = require('async')

local gear = assets.vectorImage('icons/gear.svg')
async.spawn(function()
    local texture = gear:rasterizeAsync(4):await()
    print(texture.width, texture.height)
end)
```

### vectorImage:rasterizeImageAsync(scale, options)

Rasterizes the whole image at `scale`, in pixels per unit of the image, on a worker thread, and returns a promise of an [`Image`](#image) of `ceil(width * scale)` by `ceil(height * scale)` pixels. It needs no graphics device, so the app reads, changes and encodes the pixels of an SVG document wherever it runs, such as the bytes of a PNG file of a picture that a plugin hands the system.

A scale that is not positive, or whose raster has more than [`graphics.maxImageSize()`](#graphicsmaximagesize) pixels on a side, raises `A vector image rasterizes into an image at a positive scale whose raster has at most 16384 pixels on a side.`.

The table `options` is optional, and an unknown option raises `Unknown option "<key>".`. A call that its owner or its cancellation gives up rejects with the message `The call "vectorImage:rasterizeImageAsync" was cancelled.`. A raster that has not started yet never runs, and a raster that runs finishes without reaching the app.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local assets = require('haylen.assets')
local async = require('async')

local cover = assets.vectorImage('covers/harbor.svg')
async.spawn(function()
    local image = cover:rasterizeImageAsync(2):await()
    local png = image:encodePngAsync():await()
    print(image.width, image.height, #png .. ' bytes')
end)
```

## Events

The engine publishes this event on [`haylen.events`](events.md#engine-events).

| Event | When | Value |
| --- | --- | --- |
| `graphicsRestored` | The GPU lost everything it held, such as when its driver reset, and another device replaced it. The engine already brought back what it keeps, as the [RHI guide](../graphics/rhi.md#the-app-goes-on) lists. | `{textures, renderTargets, buffers}`, the lists of the [`Texture`](#texture), [`RenderTarget`](#rendertarget) and [`Buffer`](#buffer) values that came back empty, with the size and the options that they had. |

The app writes a texture or a buffer of the lists again, and draws a render target again unless it draws it in every frame anyway. Each value compares equal to the one that the app holds. The textures of a [`TextureSimulation`](#texturesimulation) are in the lists too, since its states start at zero again. The lists leave out what the engine draws by itself and what was made with `announcesLoss = false`, and a render target stands for its textures.

```lua
local events = require('haylen.events')
local graphics = require('haylen.graphics')

local function paint(texture)
    texture:update(string.rep('\46\125\50\255', 64 * 64))
end

local minimap = graphics.newTexture(64, 64, {dynamic = true})
paint(minimap)
events.on('graphicsRestored', function(restored)
    for _, texture in ipairs(restored.textures) do
        if texture == minimap then
            paint(minimap)
        end
    end
end)
```

## Errors

These messages come from the functions and methods of the module.

| Message | Cause |
| --- | --- |
| `The app is in the background, where this system runs no work on the GPU, and <count> passes or <count> megabytes of writes wait already. Stop stepping simulations, dispatching compute programs and writing buffers and images when the app hears "appBackground", and go on when it hears "appActive".` | A step, a dispatch, a copy or a write passed the bound of the [work that waits in the background](../graphics/shaders.md#work-in-updates-that-draw-nothing). |
| `Texture dimensions must be positive.` | A texture or render target has a size of 0 or less. |
| `The "budget" of the streamed textures and meshes must be from 0 to 1099511627776 bytes.` | The `budget` of `graphics.setStreaming` is out of range. |
| `The pixels that a texture covers on the screen must be more than 0.` | The `pixels` of `texture:requestLevels` are 0 or less. |
| `A texture that streams its levels has no views, since its image changes with the levels that it holds. Load it without "stream" to make views of it.` | The method `texture:view` got a streamed texture. |
| `The texture "<path>" streams its levels and holds them from the level <first> on, so the level <level> cannot be read. Ask for it with "requestLevels" in every frame until it arrived.` | A read of a streamed texture names a level that it does not hold. |
| `The texture "<path>" let go of the level <level> before the frame read it.` | A streamed texture gave up the level between the call and the frame that reads it. |
| `A compression takes a texture of colors or values that are not compressed, not one of the format "<format>".` | The texture of `graphics.compressTextureAsync` or `graphics.compressionSupport` holds depth or blocks. |
| `The blocks of a compressed texture hold no slices of a volume. Compress a flat texture, an array or a cube.` | The texture of a compression is a volume. |
| `The texture "<path>" streams its levels from its file, so it holds only some of them. Compress its file when the app is built, with the "textures" of "haylen.json".` | The texture of a compression streams its levels. |
| `A compressed texture holds whole blocks of 4 by 4 pixels, so the sides of its source are multiples of 4, not <width> by <height>.` | The texture of a compression has another size. |
| `A compression keeps the mipmaps of its source, and this texture has none. Make the texture with "mipmaps" set to true.` | The options of a compression ask for `mipmaps` that its texture lacks. |
| `A compression encodes the formats "bc1", ... and "astc4x4", not "<format>".` | The `format` of a compression is another one. |
| `The target of a compression is a texture that a compression made before, whose blocks it replaces.` | The `target` of a compression is another texture. |
| `The target of a compression keeps its sampling and its mipmaps, so leave the options of the texture out or compress into a new one.` | A compression with a `target` takes options of a texture. |
| `The target of a compression keeps its format "<format>", so leave the "format" out or compress into a new texture.` | A compression with a `target` names another `format`. |
| `The target of a compression has the kind, the size and the layers of its source and no more mip levels than it, and this one is ...` | The `target` of a compression has another shape than its texture. |
| `A capture needs a valid render target.` | The target of `graphics.beginCapture` is not valid. |
| `A capture draws into the first color of a render target, of the format "<format>", which the graphics API "<api>" of this device does not blend into. ...` | The first color of the target of `graphics.beginCapture` is in a format that the device does not blend into. |
| `The "endCapture" call has no matching "beginCapture".` | The function `graphics.endCapture` had no open capture. |
| `A buffer of <bytes> bytes is larger than the graphics API "<api>" of this device makes, at most <most> bytes.` | The size of `graphics.newBuffer` is above `maxBufferSize` of `graphics.capabilities()`. |
| `A texture of <width> by <height> pixels with <layers> layers or slices needs <bytes> bytes to fill with a color, more than the <most> bytes that the graphics API "<api>" of this device uploads at once.` | A filled texture, such as a large volume, needs more bytes than `maxBufferSize` of `graphics.capabilities()`. |
| `Texture dimensions exceed the device limit.` | A texture or render target is larger than `graphics.maxTextureSize()`. |
| `Image dimensions cannot be negative.` | The size of `graphics.newTexture` with `pixels` is negative. |
| `The pixels of <width> by <height> are <bytes> bytes, four for each pixel, but <count> were given.` | The `pixels` of `graphics.newTexture` have another length than `width * height * 4`. |
| `The external texture has no event "<name>". Its only event is "frame".` | The method `external:on` of an external texture names another event. |
| `A render target with mipmaps has one color, not <count>.` | A render target of several colors asked for mipmaps. |
| `The graphics API "<api>" of this device generates no mipmaps of the format "<format>". Make the render target without mipmaps or in a format whose "mipmaps" its format support holds.` | A render target asked for mipmaps in a format that the device cannot shrink. |
| `A render target has from 1 to 4 colors, not <count>.` | The list `colors` of a render target is empty or holds more than four formats. |
| `The samples of a render target are a power of two from 1, not <samples>.` | The `samples` of a render target are not 1, 2, 4, 8 or a larger power of two. |
| `The graphics API "<api>" of this device draws into no color of the format "<format>". ...` | A color format of a render target is a depth or compressed format, or one the device does not draw into. |
| `The graphics API "<api>" of this device samples the format "<format>" only without filtering, and the textures of a render target filter. ...` | A color format of a render target is one the device does not filter. |
| `The graphics API "<api>" of this device samples the format "<format>" only without filtering. Give the texture the filter "nearest", also for "minFilter" and "mipFilter", ...` | A texture or a storage texture with a `'linear'` filter is in a format that the device [does not filter](#textures-that-the-device-does-not-filter). |
| `The image holds the format "<format>", which this device samples only without filtering, so it replaces no image in a format that the device filters. ...` | A changed file gives a texture that is in use an image in a format that the device does not filter. |
| `The graphics API "<api>" of this device takes no <samples> samples of the format "<format>". ...` | A format of a render target does not take its `samples`. |
| `The graphics API "<api>" of this device draws into no depth of the format "<format>". ...` | The `depthFormat` of a render target is no depth format the device draws into. |
| `A render target keeps a depth texture only with a "depthFormat".` | A render target asked for `depthTexture` without a depth. |
| `The graphics API "<api>" of this device samples no depth of the format "<format>", so a render target keeps no depth texture of it.` | The kept depth of a render target is in a format the device does not sample. |
| `A render target of several samples keeps a depth texture only of a depth format without stencil, which "<format>" has.` | A multisampled render target keeps a depth with stencil. |
| `The graphics API "<api>" of this device resolves no depth by "<mode>". ...` | The `depthResolve` of a multisampled render target with a kept depth is not one of the `depthResolves` of the device. |
| `Only a dynamic texture changes its pixels in place.` | The method `texture:update` ran on a texture that is not dynamic. |
| `The pixels do not match the size of the dynamic texture.` | The pixels of `texture:update` have another length. |
| `The region of a texture update must lie inside the dynamic texture and hold at least one pixel.` | The option `region` of `texture:update` reaches past the texture or has no width or height. |
| `The region of "texture:update" must hold whole pixels.` | The option `region` of `texture:update` has a fraction of a pixel. |
| `The image is damaged, or it is not a file of an image format that the engine or a plugin decodes, which are <extensions>.` | The bytes of `graphics.newTexture`, `graphics.decodeImage` or `graphics.decodeImageAsync` are of no format that a decoder reads. |
| `The image is damaged, or it is not a PNG, JPEG, WebP, TGA, BMP or GIF file.` | The bytes of `graphics.newTexture`, `graphics.decodeImage` or `graphics.decodeImageAsync` start like an image of one of those formats but do not decode. |
| `The image is an AVIF image, a format that neither Haylen nor a plugin of the app reads. Save it as a PNG, JPEG or WebP image.` | The bytes of `graphics.newTexture`, `graphics.decodeImage` or `graphics.decodeImageAsync` are an AVIF image and no plugin of the app decodes AVIF images. |
| `The image is an image of high dynamic range, whose light a texture keeps as half floats. Load it as a "texture" asset.` | The bytes of `graphics.decodeImage` or `graphics.decodeImageAsync` hold the light of an image of high dynamic range, such as a Radiance `.hdr` file. |
| `The image did not decode into the pixels of the image of <width> by <height> pixels that its header declares. Report it to the author of the decoder of its format.` | The decoder of a plugin decoded the bytes of `graphics.newTexture`, `graphics.decodeImage` or `graphics.decodeImageAsync` into pixels of another size than it measured. |
| `An image needs a width and a height of one pixel or more.` | The size of `graphics.newImage` is under one pixel. |
| `The image of <width> by <height> pixels is too large. An image has at most 16384 pixels on a side.` | A side of `graphics.newImage` is longer than `graphics.maxImageSize()`. |
| `The image of <width> by <height> pixels is too large to decode. The image may have at most <maxSize> pixels on a side.` | The header of the bytes of `graphics.decodeImage` or `graphics.decodeImageAsync` declares a side longer than the option `maxSize`. |
| `The image could not be decoded, because its data holds more than an image of <width> by <height> pixels.` | The compressed data of the bytes of `graphics.decodeImage` or `graphics.decodeImageAsync` inflates past the size that their header declares, so the file is damaged. |
| `The image of <width> by <height> pixels has no pixels to decode.` | The header of the bytes of `graphics.decodeImage` or `graphics.decodeImageAsync` declares a side of no pixels. |
| `The image of <count> bytes is too large to decode. An encoded image holds at most 2147483647 bytes.` | The bytes of `graphics.decodeImage` or `graphics.decodeImageAsync` are longer than a decoder reads. |
| `The option "maxSize" of a decode is from 1 to 16384 pixels.` | The option `maxSize` of `graphics.decodeImage` or `graphics.decodeImageAsync` is out of range. |
| `A read needs a valid render target.` | The target of `graphics.readTargetAsync` or `graphics.readTargetLightAsync` is not valid. |
| `The light of a render target of <width> by <height> pixels holds more floats than a float buffer takes. Read a smaller render target.` | The render target of `graphics.readTargetLightAsync` holds more than 67108864 floats. |
| `The area <x>, <y>, <w> by <h> is not inside the image of <w> by <h> pixels.` | The area of `image:crop` lies outside the image. |
| `The corner and the size of an area of an image are numbers of pixels from -1073741824 to 1073741824.` | An area of `image:fill`, `image:fillGradient`, `image:blit`, `image:crop` or another method of an image is not finite or lies farther away. |
| `An empty image has no PNG file.` | The image of `image:encodePng` has no pixels. |
| `An empty image has no JPEG file.` | The image of `image:encodeJpeg` has no pixels. |
| `The quality of a JPEG file goes from 1 to 100, and <n> is outside it.` | The `quality` of `image:encodeJpeg`, `image:encodeJpegAsync`, `texture:encodeAsync` or `texture:writeAsync` is out of range. |
| `The option "<name>" belongs to a "<format>" file, and a "<format>" file does not take it.` | The `compression` or the `quality` of `texture:encodeAsync` or `texture:writeAsync` goes with a file of another format. |
| `A blur has a radius from 0 to 64 pixels.` | The radius of `image:blur` is out of range. |
| `A sharpening has an amount of 0 or more.` | The amount of `image:sharpen` is negative or not finite. |
| `An adjustment of the colors has a finite brightness, contrast, saturation and hue.` | An option of `image:adjust` is not finite. |
| `A grayscale has a finite amount.` | The amount of `image:grayscale` is not finite. |
| `The amount of a tint must be a finite number.` | The amount of `image:tint` is not finite. |
| `The "color" of a tint must be a color of finite numbers.` | The color of `image:tint` is not finite. |
| `The "color" of an outline must be a color of finite numbers.` | The color of `image:outline` is not finite. |
| `A pixelation has squares of 1 pixel or more.` | The size of `image:pixelate` is below 1. |
| `An outline has a thickness from 0 to 32 pixels.` | The thickness of `image:outline` is out of range. |
| `The option "effect" of "applyAsync" is invalid: unknown value '<name>'.` | The method `image:applyAsync` got another effect. |
| `An image effect names its effect in "effect".` | A table of `image:applyAsync` has no `effect`. |
| `A palette has from 1 to 64 colors, not <count>.` | The count of `image:palette` or `image:swatches` is out of range. |
| `An image placeholder keeps from 1 to 9 cosines on each axis.` | The options of `image:placeholder` are out of range. |
| `An image placeholder needs an image with pixels.` | The image of `image:placeholder` has no pixels. |
| `The text is not an image placeholder.` | The text of `graphics.decodePlaceholder` is not a placeholder. |
| `An image placeholder decodes to a size from 1 to 512 pixels on each side.` | The size of `graphics.decodePlaceholder` is out of range. |
| `A font family needs a regular face.` | The faces of `graphics.newFontFamily` lack `regular`. |
| `A font family fallback must be a font.` | A fallback of `graphics.newFontFamily` is not a font. |
| `A storage texture takes no pixels, since dispatches of compute programs write them.` | A storage texture was made with pixels. |
| `A dispatch of "graphics.dispatch" takes its workgroups from "groups" or from "indirect", not from both.` | The options of `graphics.dispatch` hold both. |
| `The "groups" of "graphics.dispatch" must be a list of 1 to 3 counts of workgroups, such as {8, 8}.` | The `groups` of `graphics.dispatch` are no such list. |
| `A dispatch of the compute program "<shader>/<program>" runs from 0 to <most> workgroups along each axis, not <count>.` | A count of `groups` is negative or larger than `maxWorkgroupCount`. |
| `The indirect dispatch of the compute program "<shader>/<program>" reads its three counts of workgroups from a buffer of the usage "indirect", at an offset that is a multiple of 4 bytes with 12 bytes from there.` | The `indirect` buffer of `graphics.dispatch` lacks the usage or the room. |
| `A binding of "graphics.dispatch" takes a buffer, a texture, {buffer = buffer, offset = bytes} or {texture = texture, mipLevel = level}.` | A value of `bindings` is none of these. |
| `The graphics API of this device runs no compute programs, which the algorithms over buffers need. ...` | The device runs none of `graphics.sortBuffer`, `graphics.scanBuffer`, `graphics.reduceBuffer`, `graphics.compactBuffer`, `graphics.histogramBuffer` and `graphics.bufferAlgorithmsReady`, an error with the code `unsupported`. |
| `The algorithms over buffers need compute programs that bind 5 storage buffers and run 128 invocations in a workgroup, ...` | The compute programs of the device are too small for the same functions, an error with the code `unsupported`. |
| `An algorithm takes a buffer with the "storage" usage for the "<name>".` | A buffer of one of these functions lacks the usage. |
| `The buffer of the "<name>" holds <held> numbers of 32 bits, and the algorithm needs <count>.` | A buffer of one of these functions is too small for the `count`. |
| `An algorithm writes the buffer of the "<name>", which must have the update "dynamic".` | One of these functions writes an immutable buffer. |
| `An algorithm takes a buffer of its own for each of its options, and one buffer serves two of them.` | Two arguments of one of these functions name one buffer. |
| `An algorithm takes up to <most> for the count of the "<name>" on this device, not <count>.` | The numbers are more than the workgroups of the device take. |
| `The offset of a number in the "<name>" is a multiple of 4 bytes, not <offset>.` | An `offset` or a `counterOffset` names no whole number. |
| `The option "<name>" must not be negative.` | A count or an offset of one of these functions is negative. |
| `The "bits" of a sort are from 1 to 32, and fewer than 32 only for a radix sort of keys of the type "uint".` | The `bits` of `graphics.sortBuffer` do not fit its other options. |
| `A counting sort takes keys of the type "uint" from 0 up to a "keyCount" and sorts the lowest first.` | A counting sort has another type, no `keyCount` or `descending`. |
| `Only a counting sort takes a "keyCount" and "starts".` | Another method has one of them. |
| `A histogram takes at least one bin and a "max" above its "min".` | The range or the bins of `graphics.histogramBuffer` are empty. |
| `The frame renders, so it takes no more dispatches. ...` | A dispatch came while the frame renders, such as from a callback of a renderer. |
| `A bitmap font needs one texture for each of its <count> pages.` | The pages of `graphics.newBitmapFont` have another count. |
| `A bitmap font page needs a texture.` | A page of `graphics.newBitmapFont` is not a texture. |
| `A bitmap font needs a positive size and line height.` | The BMFont file has no positive size or line height. |
| `A bitmap font character lies on page <page>, which the font does not have.` | A character of the BMFont file names a page it lacks. |
| `A BMFont file needs its "info" and "common" lines.` | The text file lacks these lines. |
| `A BMFont file needs its "info" and "common" blocks.` | The binary file lacks these blocks. |
| `A BMFont file must name the image of every page.` | A page of the file has no image. |
| `BMFont line <line> has a quote that never ends.` | A quoted value of the text file never closes. |
| `BMFont line <line> needs a whole number for "<key>".` | A value of the text file is not a whole number. |
| `BMFont line <line> needs a page count from 0 to 65535.` | The page count of the text file is out of range. |
| `BMFont line <line> names a page the "common" line does not count, or no file.` | A page line of the text file is wrong. |
| `BMFont line <line> needs a page from 0 to 65535.` | The page of a character of the text file is out of range. |
| `Only version 3 of the binary BMFont format is supported.` | The binary file has another version. |
| `The binary BMFont file ends in the middle of a block.` | The binary file is cut short. |
| `The binary BMFont file has a block of unknown type <type>.` | The binary file holds a block it should not. |
| `The "<block>" block of the binary BMFont file is shorter than its <size> bytes of fields.` | The `info` block of the binary file holds fewer than 14 bytes, or its `common` block fewer than 15. |
| `A grid font needs cells at least one pixel wide and tall.` | The cells of `graphics.newGridFont` are too small. |
| `A grid font cannot have a negative spacing or margin.` | A gap of `graphics.newGridFont` is negative. |
| `A grid font needs the characters of its cells.` | The `characters` of `graphics.newGridFont` are empty. |
| `The grid font image holds <cells> cells, fewer than its <count> characters.` | The image of `graphics.newGridFont` has too few cells. |
| `Text needs a finite size, maximum width, maximum height, minimum scale and line spacing.` | A style of `font:measure`, `font:layout`, `family:measure` or `family:layout` has a value that is not finite. |
| `The "<property>" of <owner> must be a color of finite numbers.` | A color of a text style or of a stop of a gradient holds a number that is not finite. |
| `The font has no glyph with index <index>.` | The index of `font:glyphByIndex` is past the glyphs of a TrueType font. |
| `The glyph is larger than the largest font atlas the device can hold.` | A glyph cannot fit any atlas. |
| `The font let go of page <page>, which nothing drew for a while. Ask for its glyphs again to find the page that holds them now.` | `font:page` asks for a page that a TrueType font of many glyphs let go of. |
| `The graphics API "<api>" of this device draws into no texture of the format "<format>", which the state "<state>" of the simulation takes. ...` | The device does not draw into the format of a state of `graphics.newTextureSimulation`, an error with the code `unsupported`. |
| `The "states" of "graphics.newTextureSimulation" name each state with a table of its options, such as {position = {}, velocity = {}}.` | The `states` are missing or hold something else. |
| `The shader "<shader>" holds no program "<program>", which steps a state of the simulation. ...` | A state or a step names a program that the shader lacks. |
| `The program "<program>" of the shader "<shader>" steps no state of a simulation. ...` | The program is a compute program, reads the attributes of a mesh or a storage buffer, or writes more than one color. |
| `The program "<program>" of the shader "<shader>" compares depths, which only a renderer does. Read the texture with a plain sampler.` | A program of a simulation declares a sampler of the type `comparison`. |
| `The simulation has no state "<state>".` | A step, `simulation:write` or `simulation:texture` names another state. |
| `The texture "<name>" of the shader "<shader>" reads the state of that name. Fill the state from a texture with "write".` | A value of the simulation takes the name of a state. |
| `The state "<state>" of the simulation takes a flat texture of colors of <width> by <height> pixels.` | The texture of `simulation:write` has another kind or size. |
| `A simulation takes from 1 to 1024 steps in one call, not <count>.` | The count of `simulation:step` is out of range. |
| `The image is not an SVG document with a size. Give its root element a view box, or a width and a height.` | The text of `graphics.newVectorImage` is an SVG document without a size. |
| `The image is damaged, or it is not a file of a format of vector images that the engine or a plugin reads, which are <extensions>.` | No format reads the bytes of `graphics.newVectorImage`. |
| `A bitmap font has no outlines. Use a TrueType or an OpenType font.` | A text of `font:outlines` or `family:outlines` takes a bitmap font. |
| `The tolerance of the outlines of a text must be a finite number of 0 or more.` | The `tolerance` of `font:outlines` or `family:outlines` is negative or not finite. |
| `The tolerance of the areas of a vector image must be a finite number of 0 or more.` | The `tolerance` of `vectorImage:areas` is negative or not finite. |
| `A vector image rasterizes at a positive scale whose raster fits the maximum texture size of the device.` | The scale of `vectorImage:rasterizeAsync` is not positive or too large. |
| `A vector image rasterizes into an image at a positive scale whose raster has at most 16384 pixels on a side.` | The scale of `vectorImage:rasterizeImageAsync` is not positive or too large. |
| `The tolerance of a comparison of images needs a difference of a channel from 0 to 255 and a share of the pixels from 0 to 1.` | An option of `image:compare` or `image:compareAsync` is out of range. |
| `An image of <width> by <height> pixels has no difference to show against a reference of <width> by <height>. Give two images of the same size.` | The images of `image:difference` have different sizes. |
| `Unknown option "<key>".` | An options table has a key that the function does not take. |
| `The "usage" of "graphics.newBuffer" must be a list of usage names, such as {"vertex"}.` | The `usage` of `graphics.newBuffer` is not a list. |
| `The buffer usage "<usage>" does not exist. Use "vertex", "index", "uniform", "storage", "indirect", "copySource" or "copyDestination".` | The `usage` of `graphics.newBuffer` names another usage. |
| `The offset of "buffer:write" must not be negative.` | The method `buffer:write` got a negative offset. |
| `The offsets of "buffer:copy" must not be negative, and its size must be positive.` | An option of `buffer:copy` is out of range. |
| `The offset of "buffer:readAsync" must not be negative, and its size must be positive.` | The `offset` or the `size` of `buffer:readAsync` is out of range. |
| `The "indirectOffset" of "graphics.dispatch" must not be negative.` | The option `indirectOffset` of `graphics.dispatch` is out of range. |
| `The "bindings" of "graphics.dispatch" name each binding of the compute program by its name.` | The `bindings` of `graphics.dispatch` hold a key that is not a name. |
| `The "offset" of a binding of "graphics.dispatch" must not be negative.` | The `offset` of a buffer in the `bindings` of `graphics.dispatch` is out of range. |
| `The "programs" of a step name the program of each state that it updates, such as {pressure = 'jacobi'}.` | The `programs` of `simulation:step` hold a key or a value that is not a name. |
| `The "programs" of a step name at least one state. Leave them out to update every state.` | The `programs` of `simulation:step` are empty. |
| `The colors of a gradient are a list of colors.` | The `colors` of the gradient of a text are not a list. |
