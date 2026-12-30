# 🧱 Render hardware interface

This guide explains the render hardware interface of Haylen, the RHI. It covers the layers between a Lua script and the GPU, how a frame flows through them, the contract of `gpu::Device` with its objects, passes, uploads, readbacks and lifetimes, surfaces and lost devices, capabilities, validation and profiling, what each graphics API can do, how an app chooses its API, the driver issues that the devices work around, and the status of every device on every platform. It is for people who work on the engine, write a device or port the engine to a new platform. App developers never touch the RHI, and the [rendering guide](rendering.md) covers what they draw.

## Layers

The engine draws through five layers. Each layer talks only to the one under it.

```text
Lua scripts and C++ apps          draw sprites, shapes, text, the UI and worlds of 3D
        |
Renderer2D and Renderer3D         graphics2d::Renderer2D and graphics3d::Renderer3D, side by side
        |
graphics::Device                  textures, render targets, shaders and readbacks
        |
gpu::Device                       the RHI contract, one device per graphics API
        |
platform layer                    the window, the frames, the input and gpu::Surface
```

| Layer | Where | What it does |
| --- | --- | --- |
| Scripts and apps | `haylen.graphics2d`, `haylen.graphics3d`, `haylen.ui` and the C++ API | Record draws into canvases and place models and lights in worlds that cameras see. They see design units, meters, colors, textures and materials, never a graphics API. |
| Renderer2D | `engine/src/2d/graphics/` | Sorts and batches the draws of a frame, uploads their data once and turns them into passes and draws of the device. |
| Renderer3D | `engine/src/3d/graphics/` | Draws the worlds that the cameras of the app see, with their shadows, light and effects. It draws through the same `graphics::Device` and `gpu::Device` as the 2D renderer, so both share textures, render targets and the window, as the [3D rendering guide](../3d/rendering.md) describes. |
| `graphics::Device` | `engine/src/graphics/Device.cpp` | Owns the GPU device of the app. It makes textures, font atlases and render targets, keeps the graveyard of released objects, reads render targets back and gives every renderer, of every dimension and of plugins alike, its samplers, its owners of GPU objects and the textures it keeps for a frame, as [the graphics device of the renderers](#the-graphics-device-of-the-renderers) describes. |
| `gpu::Device` | `engine/include/haylen/gpu/Device.hpp` | The RHI. Each graphics API has a device in `engine/src/gpu/<api>/` that implements it with the native API alone. |
| Platform layer | `engine/src/runtime/sdl/`, `engine/src/runtime/worker/`, `engine/src/runtime/android/` | Opens the window, hands the device a `gpu::Surface` with the native handles of the window, runs the frames and tells the device when the window changes size, goes away or comes back. |

The [architecture guide](../core/architecture.md#layers) describes the platform layers, the player and the service window around them.

### How a frame flows

1. The platform layer starts a frame and calls `Player::frame`, which runs `Engine::frame`.
2. Scripts and plugins record draws in `render` and `ui`. The renderer turns each draw into vertices or instances at once.
3. `FrameComposer::endFrame` asks every renderer to prepare its frame, where the 2D renderer sorts the canvases, merges draws into batches and writes the data of the whole frame with `writeBuffer`. The composer sends the region that changed of every changed dynamic texture in one `writeImages` call.
4. The renderers record their passes as the composer asks: the offscreen passes of render targets, lights and effects first, the captures, then the pass into the swapchain that the composer opens. Each pass applies pipelines, bindings and uniforms and draws.
5. The presenter of the engine calls `commit`, which submits the frame to the GPU and presents the swapchain, with the changes of the window when the frame asked for it, as [presents with the window](#presents-with-the-window) describes.
6. `graphics::Device::collectGarbage` hands the objects released during the frame to `destroy`, and `Device::processReads` starts the readbacks that scripts asked for. The small ranges of buffers that a frame asks for, such as the counts of the emitters of particles, were copied into one buffer right before `commit`, by `Device::gatherReads`, so all of them arrive through one readback.
7. `Player::frame` ends with `beforeInputSample` of the presenter, where the presenter of the engine calls `waitForDisplay`, which returns once the displays can take another frame, and only then does the platform read the events of the next frame, as [frame pacing](#frame-pacing) describes.

### Why scripts never see the API

A script calls functions such as `graphics2d.drawCircle` and `graphics.newRenderTarget`. Those functions take colors, sizes and design units, and the renderer decides what the GPU does. The shader packages carry the code of every shader language the build draws with, so a material works on every device. The renderer reads `gpu::Device::Capabilities` instead of the API, so a missing feature changes how the renderer draws, never what the script calls. The only trace of the API in Lua is its name in [`haylen.graphicsApi`](../lua-api/haylen.md#haylengraphicsapi), which a script may log or show.

```lua
local haylen = require('haylen')
local log = require('haylen.log')

log.info('This frame draws through ' .. haylen.graphicsApi .. '.')
```

## The graphics device of the renderers

Every renderer, the built-in ones and the renderers of plugins, reaches the GPU through the same public API of `graphics`, so a plugin can draw anything the built-in renderers draw. The `graphics::Device` of the engine owns the `gpu::Device` and gives each renderer what it needs besides the RHI itself:

- `getGpu()` returns the `gpu::Device` that the renderer records its passes and draws into.
- `getSampler(options)` returns the sampler that every texture with the `Texture::Options` shares, checked against the device. A sampler goes about a second after the last draw that asked for it once no texture holds it, so ask for it in every frame that binds it, and let a bundle bind the sampler of a texture that lives as long as the bundle or one that `makeSampler` made.
- `getOffscreenFormat()` names the format of the offscreen images that renderers draw into before the screen.
- `createRenderTarget(width, height, options, attachments)` makes a render target with its colors, its depth, its samples and its resolves, and `RenderTarget::getColorAttachment`, `getDepthAttachment` and `losesSamples` name the images that a pass draws into.
- `retain(texture)` keeps a texture alive until the frame ends with `collectGarbage`, once however many draws use it, so a draw recorded in the frame never loses its texture before the frame is submitted.
- `makeImage(desc)`, `makeView(desc)`, `makeBuffer(desc)`, `makeSampler(desc)`, `makePipeline(desc)`, `makeComputePipeline(desc)` and `makeQuerySet(desc)` make an object on the device in a `graphics::GpuObject`, which hands it to the graveyard of the device when it goes, so the device destroys it once no frame in flight uses it. The graphics device also keeps the description, so the object [comes back](#objects-that-come-back) after a lost device.
- `own(handle)` wraps an object that the renderer made or imported on the `gpu::Device` by itself in such a `graphics::GpuObject`. It does not come back after a lost device.

The handle of a texture holds a `graphics::TextureResource`, whose accessors give the image, the sampler, the format, the type, the mip levels, which renderers bind. A `graphics::Shader` makes its programs on the device with `getProgram(device, name)`, finds the vertex inputs of a program with `findAttribute`, compiles ahead with `prepare` and keeps the pipelines that renderers make from its programs under their own keys with `findPipeline` and `keepPipeline`, which go with the programs once the shader changes.

```cpp
const haylen::graphics::Shader::Program& made = shader.getProgram(device, "mesh3d");
haylen::graphics::GpuObject<haylen::gpu::Device::Pipeline> pipeline = device.makePipeline({.program = made.program.get(), .colors = colors});
haylen::gpu::Device::Bindings bindings;
bindings.textures[0] = texture.getResource()->getImage();
bindings.samplers[0] = device.getSampler(texture.getOptions());
device.retain(texture);
```

## Objects

A device makes the five kinds of objects of this table, besides the [bundles](#bundles) that it records and the [sets of occlusion queries](#occlusion-queries). Each `make` method returns a small handle, a struct with a 64-bit `id`, and `id` 0 names nothing. Every device keeps its objects in a `gpu::HandleTable`, whose ids hold the slot of an object in 24 bits and the generation of the slot in 40 bits, so the handle of a destroyed object never finds the object that takes its place later, however often the slot is taken again.

| Object | Made with | What it is |
| --- | --- | --- |
| `Buffer` | `makeBuffer(BufferDesc)` | Bytes with the usages they serve, such as vertices, indices or uniform blocks, and an update that says how they change, as [buffers](#buffers) explain. |
| `Image` | `makeImage(ImageDesc)` and `makeView(ViewDesc)` | A flat image, an array, a cube, a cube array or a volume, with mip levels and a pixel format. Its kind is a texture, a dynamic image, a render target, a depth stencil image, a storage image that [compute programs](#compute) write or an image of the [shading rates of a pass](#shading-rates-of-a-pass). A view of a range of its mip levels and layers is an image too, as [views](#views-and-mip-levels) explain. |
| `Sampler` | `makeSampler(SamplerDesc)` | Filters, a wrap for each axis with a border color, levels of detail with a bias, anisotropy and an optional compare function. |
| `Program` | `makeProgram(ProgramDesc)` | The vertex and fragment stages of a render program, or the compute stage of a compute program, in the language of the device, with the bindings that the reflection of the shader package gives. A pipeline needs its program only while it is made, so the program may be destroyed before the pipelines that came from it. |
| `Pipeline` | `makePipeline(PipelineDesc)` and `makeComputePipeline(ComputePipelineDesc)` | A render program with its vertex layout, primitive, index type, blend and write mask for each color target, depth and stencil tests, culling and sample count, or a compute program alone. A pipeline without color targets draws depth alone, such as into a shadow map. |

A device makes the native state object of a pipeline once, in `makePipeline`, and never makes one while it draws. A pipeline that draws into the swapchain takes the formats and the sample count of the swapchain, so the renderer never needs to know them.

A pipeline whose description names a `compileQueue` compiles in the background, and `makePipeline` returns at once, as `makeComputePipeline` does for the pipeline of a compute program. The queue comes from the engine that asks, such as `getPipelineQueue` of `graphics::Device`, which runs on the workers of the task pool. Each device compiles the way its graphics API allows:

| Device | Where a pipeline of a queue compiles |
| --- | --- |
| Metal | In the compiler service, through `newRenderPipelineStateWithDescriptor:completionHandler:` and `newComputePipelineStateWithFunction:completionHandler:`, up to four pipelines side by side and one at a time on a device with 2 GB of memory or less. It never starts more than the system runs at once, which `maximumConcurrentCompilationTaskCount` tells and which is two on a system without it, since a pipeline that a frame makes in place would wait behind the others. The others wait in their order, since the system ends the service when all that it compiles together takes too much memory. |
| WebGPU | In the GPU process of the browser, through `wgpuDeviceCreateRenderPipelineAsync` and `wgpuDeviceCreateComputePipelineAsync`, many pipelines side by side. |
| Vulkan and Direct3D 12 | On the queue, since their calls compile on the thread that makes them. The function `getPipelineQueue` spreads the pipelines over up to four queues, one for every two processors, and over one alone on a device with 2 GB of memory or less, so a scene of many surfaces shows sooner and half of the processors stay free for the frame. |
| OpenGL, OpenGL ES and WebGL2 | In the driver, with `GL_KHR_parallel_shader_compile` or `GL_ARB_parallel_shader_compile`. The device asks whether the program linked without waiting for it. Without the extension, the pipeline compiles when it is made. |
| Direct3D 11 | When the pipeline is made, since it only makes small state objects there. The [shaders compile ahead](direct3d.md#shaders). |

The function `getPipelineState` answers `Compiling` while a pipeline still compiles, `Ready` once it may draw or run a dispatch and `Failed` when its compilation failed. A pass that applies a pipeline that is not ready breaks the rule `PipelineCompile`. So the renderer skips the draws of that pipeline and shows nothing of what it drew, as the [3D renderer](../3d/performance.md#pipelines-that-compile-in-the-background) does with the pipelines of its surfaces. A part of the engine that runs compute programs waits for them in the same way, as [compute programs that compile in the background](shaders.md#compute-programs-that-compile-in-the-background) explains. The device takes the pipelines that compiled at the start of each render pass and as it commits a frame. A compilation that fails logs the reason that the graphics API gives. A pipeline of the swapchain never names a queue.

A renderer whose passes stand in several classes shares one count of the draws that wait, the `graphics::PipelineWaits` that `getPipelineWaits` of `graphics::FrameComposer` returns. A pass takes the queue of its pipeline from `getQueue`, which answers none for a picture that already shows, and leaves its draw out while `leavesOut` answers true, which it also does for a pipeline that failed to compile: the device wrote the reason to the log, and the picture goes on without that draw. The renderer reads `getCount` before the first pass of a picture and after the last one, and shows the picture only when no draw waited:

```cpp
graphics::PipelineWaits& waits = composer.getPipelineWaits();
gpu::Device::Pipeline pipeline = shader.findPipeline(key);
if (!waits.serves(pipeline)) {
    pipeline = shader.keepPipeline(key, device.makePipeline({.program = program, .colors = targets, .compileQueue = waits.getQueue(), .label = "glow"}));
}

composer.beginPass({.colors = attachments, .label = "glow-pass"});
if (!waits.leavesOut(pipeline)) {
    device.getGpu().applyPipeline(pipeline);
    device.getGpu().draw(0, 3, 1);
}

composer.endPass();
```

```cpp
const graphics::GpuObject<gpu::Device::Pipeline> pipeline = device.makePipeline({.program = program, .colors = targets, .compileQueue = &device.getPipelineQueue(), .label = "surface"});
if (device.getGpu().getPipelineState(pipeline.get()) == gpu::Device::PipelineState::Ready) {
    device.getGpu().applyPipeline(pipeline.get());
}
```

A device outlives the engines that ask it for pipelines, so it keeps the compilations of every queue. When an app stops or starts again, the queue of its engine drops the compilations that did not start. A pipeline that is destroyed while it compiles keeps the shaders that the compilation reads until it ended. When the device itself ends, it waits for the one that runs.

A program of Metal whose functions take constants, such as the variants of the surfaces of 3D, sets them with its first pipeline and not when it is made, because Metal compiles a function again as it takes its values. A pipeline of a queue sets them in the compiler service, so no frame waits for them, and one without a queue sets them where it is made.

Programs that the API compiles when they are made, such as Metal and Direct3D, start compiling early through `prepareProgram`. The engine calls it on the frame thread as soon as the code of a program decoded, and `makeProgram` later takes the result or waits only for what is left. The `gpu::Device::Preparation` that `prepareProgram` returns tells with `isDone` when nothing is left, so a caller that can wait makes the program without holding the frame. A device that prepares on a worker, such as Metal and Vulkan, does it on the queue of preparations of the graphics device, `graphics::Device::getPreparations`, which runs one preparation at a time on the workers of the task pool. Metal compiles a source in its compiler service, which the queue only hands it to, so the sources compile side by side and Metal calls back with each library. Those workers live as long as the engine, so however many programs the shaders hold, such as the hundreds of variants of the 3D meshes, a few long-lived threads call the driver to prepare them. The I/O pool would not do: it starts a worker for every job that waits while none is idle and ends its idle workers, and some drivers keep memory for every thread that calls them, which the end of the thread never gives back. The Vulkan driver of the Android emulator keeps one to two megabytes for each one. With an I/O job for each program, a GPU test of 3D grows the memory of the process by 300 to 600 MB, and a run of the tests calls the driver from more than 900 threads until the system is out of memory. The Direct3D devices compile on threads of their own, as [Direct3D](direct3d.md) explains, and WebGPU makes its modules on the calling thread. The Metal device loads the programs of the renderer from the Metal libraries that the Apple build precompiled, and compiles only the source of the other programs, such as the shaders of the app.

```cpp
const gpu::Device::Buffer quad = device.makeBuffer({.data = std::as_bytes(std::span(vertices)), .usage = {.vertex = true}, .label = "quad"});
const gpu::Device::Image target = device.makeImage({.width = 256, .height = 256, .kind = gpu::Device::ImageKind::RenderTarget, .label = "minimap"});
```

### Handles that outlive the device

A device that replaces a [lost](#lost-devices) one has none of its objects. An object that is made again keeps the handle it had, so nothing that holds the handle changes: its description names the old handle in `kept`. Before the first object, `continueHandles(losses, slots)` takes how many devices this one follows and the slots that a kept handle may still name, and starts every new handle past those of the devices before it. The null device that stands in for a lost one passes the `getLastSlot()` of the lost one, so what is made on it takes no slot of an object that waits, and the replacement passes 0, since every kept object comes back before a new one. So a handle of an object that was destroyed or not made again names nothing on the new device.

```cpp
replacement->continueHandles(2, 0);
const gpu::Device::Buffer same = replacement->makeBuffer({.data = std::as_bytes(std::span(vertices)), .usage = {.vertex = true}, .label = "quad", .kept = quad});
```

The kept objects come before every new one, since a new object could take the slot of a handle that is still to come. A kept handle whose slot is taken breaks the rule `KeptHandle` of the contract.

### Pipelines that outlive the run

The compiler of a driver takes most of the time of a first start, so a device keeps what it compiled for the next one. The option `DeviceOptions::pipelineCache` names a folder and the build of the app, and the player fills it with the folder `pipelines` of the cache folder of the app, which the platform keeps out of its backups and may empty while the app does not run. The next start reads the file and takes its pipelines from there. Each device keeps what its graphics API offers:

| Device | What it keeps |
| --- | --- |
| Vulkan | The data of its `VkPipelineCache`, where the driver puts pipelines into it. |
| Direct3D 12 | A library of pipeline states, and the bytecode of the HLSL that it compiled. |
| Direct3D 11 | The bytecode of the HLSL that it compiled. |
| OpenGL and OpenGL ES | The binary of each program, where the driver has a format for it. |
| Metal, WebGPU and WebGL2 | Nothing, since the system or the browser keeps the pipelines of an app itself. |

The files live here, and deleting them only makes the next start compile again:

| Platform | Folder |
| --- | --- |
| macOS, iOS, iPadOS, Mac Catalyst, tvOS and visionOS | `Library/Caches/<identifier>-cache/pipelines` of the user or of the container of the app. |
| Android | `cache/<identifier>/pipelines` of the data folder of the app. |
| Windows | `%LOCALAPPDATA%\<identifier>\Cache\pipelines`. |
| Linux | `$XDG_CACHE_HOME/<identifier>/pipelines`, by default `~/.cache/<identifier>/pipelines`. |
| The web | None. |

The class `gpu::PipelineFile` treats every file as untrusted. A record beside the file names the graphics API, the GPU, the driver, the build of the app and the size and the checksum of the bytes. A file whose record says anything else reads as none, and the device compiles and writes it again. So a new driver, another GPU, an update of the app or a file that a run was writing as it ended never reaches the driver.

The engine decides when to write. The method `graphics::Device::followPipelines` runs in every frame and calls `keepPipelines` of the device once no pipeline compiled for a few seconds, or after a longer bound while others keep compiling. The app also writes when it goes to the background and when it stops. Every write runs on the I/O pool, and a frame that compiled nothing writes nothing.

A pipeline that a renderer keeps with its shader stays for as long as the shader, so an app that shows a material again never waits for it twice. Each one takes memory of the driver, about half a megabyte on an iPad of the sixth generation, which an app with hundreds of materials notices. So on a [warning of low memory](../core/lifecycle.md) `graphics::Device::releaseIdlePipelines` lets go of those that no draw asked for in a whole minute. Their programs stay, and a later draw makes the pipeline again from them. The same happens without a warning once more of them stay than the memory of the device carries: the engine keeps one for each 10 MB of memory, 204 on a device with 2 GB and 409 with 4 GB, and past that the ones that waited longest for a draw leave first, never one that drew in the last minute. `graphics::Device::getPipelineLimit` returns the limit.

The method `getPipelineCounts` tells how many pipelines the driver compiled and how many the device took from an earlier run:

```cpp
const gpu::Device::PipelineCounts pipelines = device.getGpu().getPipelineCounts();
core::Log::info("This start compiled {} pipelines and took {} from the start before.", pipelines.compiled, pipelines.restored);
```

A driver that does not tell the two apart counts every pipeline as compiled. The statistics show both as `pipelinesCompiled` and `pipelinesRestored` in [`debug.stats()`](../lua-api/debug.md).

### Specialization constants

The bits of `constants` of a `ProgramDesc` are the ids of the boolean specialization constants that the program sets to true, which the graphics context takes from the features of `@constant` in the key of each variant, as the [shader guide](shaders.md#constants) describes. The code of Metal, WGSL and SPIR-V declares each constant with the place of its feature as its id, false unless a device sets it, so every variant that differs only in constants runs the same code, and each device specializes it for the program:

| Device | Specialization |
| --- | --- |
| Vulkan | The specialization info of every pipeline of the program, one 32-bit boolean at its id for each constant up to the last one that the program sets, while the shader modules hold the code once. The false ones go along because the driver 512.415 of the Adreno 610 finds the pipelines it already made by the values alone: with only the true ones, two variants that set one constant each are the same to it, and the second one draws as the first. |
| Metal | The function constant values of the functions of the program, from the library of each stage that the library cache keeps once for all the programs that share it. A function without constants is used as the library holds it. |
| WebGPU | The constants of each stage of every pipeline of the program, named by the decimal text of their ids, from the shader module of each stage that the programs that share its code share. WebGPU refuses a constant that a module does not declare, and the module of a stage keeps only the overrides that the stage reads, so a stage takes only the constants of its program that its module declares. |
| Direct3D, OpenGL, OpenGL ES and WebGL2 | None, since the code of each variant holds its values. |

A port whose code keeps specialization constants sets them the same way, and the null device keeps them in the record of each program, which tests read.

### Vertex layouts and primitives

A pipeline names its vertex buffers, each with the bytes from one vertex to the next, the `stride`, and whether it steps once for each instance, `perInstance`. Each attribute names the input of the shader it feeds, its buffer, its offset and its format. Strides and offsets are multiples of 4 bytes, and a value ends inside the stride of its buffer, which every device checks with the rule `Pipeline`. The function `Device::getSize(format)` gives the bytes of a value. Every graphics API has every format:

| Format | Bytes | The input of the shader | Suits |
| --- | --- | --- | --- |
| `Float`, `Float2`, `Float3`, `Float4` | 4, 8, 12, 16 | Floats as they are. | Positions and anything exact. |
| `Half2`, `Half4` | 4, 8 | Floats of 16 bits. | Colors beyond 1 and texture coordinates near 0. |
| `UByte4Normalized`, `UShort2Normalized`, `UShort4Normalized` | 4, 4, 8 | Floats from 0 to 1. | Colors, weights of a skin and texture coordinates inside the image. |
| `Byte4Normalized`, `Short2Normalized`, `Short4Normalized` | 4, 4, 8 | Floats from -1 to 1. | Normals and tangents, in `Short2Normalized` folded onto an octahedron. |
| `UInt1010102Normalized` | 4 | Three floats from 0 to 1 in steps of 1023 and a fourth one in steps of 3. | Normals and tangents scaled from -1 to 1 into 0 to 1, with the handedness in the last value. |
| `UByte4`, `UShort4`, `Short2`, `UInt` | 4, 8, 4, 4 | Whole numbers, unsigned besides `Short2`. | Joints of a skin and packed values. |

An input takes the values that its format lacks as 0, and as 1 for the fourth one.

A pipeline draws `Triangles`, a `TriangleStrip`, `Lines`, a `LineStrip` or `Points`. Lines are one pixel wide, and a point covers one pixel, because Direct3D and WebGPU know no other size and the largest size of the other APIs depends on the GPU. A vertex stage that draws points writes `gl_PointSize = 1.0`, which Vulkan and Metal ask for, and the APIs without a size leave it out. Points and lines of any other size are quads, which the vertex stage places from the values of each instance, such as the points of the [particles](../3d/particles.md) and the lines of the [debug drawings](../3d/physics.md#debug-drawing).

```cpp
#include "haylen/gpu/Device.hpp"

using haylen::gpu::Device;

// A position, a normal of 4 bytes and texture coordinates of 4 bytes: 20 bytes for each vertex, and a row of 16 bytes for each instance.
constexpr std::array buffers{Device::VertexBufferLayout{.stride = 20}, Device::VertexBufferLayout{.stride = 16, .perInstance = true}};
constexpr std::array attributes{
    Device::VertexAttribute{.location = 0, .format = Device::VertexFormat::Float3},
    Device::VertexAttribute{.location = 1, .offset = 12, .format = Device::VertexFormat::UInt1010102Normalized},
    Device::VertexAttribute{.location = 2, .offset = 16, .format = Device::VertexFormat::UShort2Normalized},
    Device::VertexAttribute{.location = 3, .buffer = 1, .format = Device::VertexFormat::Float4},
};
```

### Objects that come back

The `graphics::Device` keeps a record of every object that its `make` calls made: the description, with its own copy of the labels and the lists it names, and the content where the engine can bring it back. Once another GPU device replaced a lost one, `restore` makes every object again under the handle it had, first the samplers, the images, the views and the buffers, then the programs from their shader packages and the pipelines from those programs.

| Object | What comes back in it |
| --- | --- |
| An image with pixels in its description, a texture made from pixels | Its pixels, from a copy that a worker compresses. |
| An immutable buffer | Its bytes, from a copy that a worker compresses. |
| A dynamic texture, a render target, a depth stencil image, a storage image, a shading rate image | Nothing. A dynamic texture holds zeros until it is written again. |
| A buffer that changes | Zeros, until its owner writes it again. |

The option `keepContent` of `Texture::Options` and `Buffer::Options`, and the second argument of `makeImage` and `makeBuffer`, turn the copy off for content that its owner brings again by itself, such as the texture of a file. The field `memory.copies` of [`debug.stats()`](../lua-api/debug.md#debugstats) counts the bytes of the copies.

```cpp
haylen::graphics::GpuObject<haylen::gpu::Device::Buffer> quad = device.makeBuffer({.data = std::as_bytes(std::span(vertices)), .usage = {.vertex = true}, .label = "quad"});
haylen::graphics::GpuObject<haylen::gpu::Device::Buffer> baked = device.makeBuffer({.data = bytes, .usage = {.vertex = true}, .label = "baked"}, false);
```

## Buffers

A `BufferDesc` names the size of a buffer, or its first data, the usages it serves and how its contents change. The usages of `BufferUsage` are `vertex`, `index`, `uniform`, `storage`, `indirect`, `copySource` and `copyDestination`, and a buffer has at least one. A [storage buffer](#storage-buffers), which shaders read as an array of records, needs `hasStorageBuffers()` or `compute` of the capabilities, and the arguments of indirect draws and dispatches need `Capabilities::indirectBuffers`. The contract keeps to what the strictest graphics API allows, so every device refuses the same buffers and a renderer that runs on one runs on all of them:

- A uniform buffer is no vertex, index, storage or indirect buffer, since Direct3D 11 binds a constant buffer as nothing else.
- A buffer of any usage takes at most `maxBufferSize`. Creating a larger one through `graphics::Device` throws `std::invalid_argument` with the size asked for and the limit, as does a texture that fills with a color and needs more bytes than that, before either takes any memory.
- A storage buffer holds whole words of 4 bytes, at most `maxStorageBufferSize`, and is immutable or dynamic, never a stream buffer, since a program reads the whole buffer that each pass binds, and only a dynamic one takes the writes of compute programs.
- An index buffer is no vertex buffer, since WebGL2 binds a buffer of indices to no other target than the copies.
- A stream buffer is no copy source or destination, since each frame holds its own copy of it on Metal, Vulkan and Direct3D 11, which no copy between frames could name.
- An immutable buffer is no copy destination, since Direct3D 11 makes an immutable buffer that nothing writes after it was made.
- A uniform block reads either a uniform buffer of the bindings or the uniforms of `applyUniforms` under one pipeline, never both, since Vulkan and WebGPU pick the buffer of each block when they make the descriptor set or the bind group of the uniforms.

`BufferRules` of `engine/src/gpu/BufferRules.hpp` checks these rules for every device, which throws `gpu::ContractError` of the rule `Buffer`, `Bindings` or `Uniforms`, and `graphics::Device::createBuffer` refuses such a buffer first with a sentence that says what the app asked for. The update of `BufferUpdate` is one of three:

| Update | Contents | Writes |
| --- | --- | --- |
| `Immutable` | The data it was made with, for as long as it lives. | None, and no copy reaches it. |
| `Dynamic` | What the last write or copy left, across frames. | `writeBuffer` and `copyBuffer` of whole words at any point between passes. The passes after a write read the new bytes, and the passes before it the old ones. |
| `Stream` | What the frame wrote, for that frame alone. | `writeBuffer` before the passes of the frame that read it, each part once a frame. It is never the source or destination of a copy. |

The renderer writes the vertices of its draws into stream buffers every frame and keeps the vertices of a baked batch in an immutable buffer. A dynamic buffer suits data that changes now and then, such as the bones of a model or the instances of a field of grass, since it keeps what it holds and takes only the ranges that change.

`copyBuffer(source, sourceOffset, destination, destinationOffset, size)` copies a range of a copy source into a copy destination between passes, at offsets and of a size that are multiples of four bytes. Each device records the writes into dynamic buffers and the copies at their place among the passes of the frame, so a write or a copy between two swapchain passes ends what the device keeps open of the first one, as an offscreen pass does.

The `BlockBinding` of a uniform block names the stages that read it in its `stages`, a `Stages` with `vertex` and `fragment`, and a block that both stages read holds one slot and one binding of its language for both, so `applyUniforms` and the uniform buffers of the bindings feed both stages at once. No two blocks of a program share a slot.

A uniform block of a program reads either the bytes that `applyUniforms` gives its slot or a range of a uniform buffer, which the field `uniformBuffers` of the `Bindings` names at that slot as a `BufferRange` of a buffer and an offset. The offset is a multiple of `kUniformBufferAlignment`, 256 bytes, the strictest alignment of the graphics APIs, and the buffer holds the whole block from there. So many draws share one buffer of their uniforms, each at its own offset, and data that stays the same across frames never travels again.

```cpp
const gpu::Device::Buffer lights = device.makeBuffer({.size = 4096, .usage = {.uniform = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "lights"});
device.writeBuffer(lights, 0, std::as_bytes(std::span(sun)));
gpu::Device::Bindings bindings;
bindings.vertexBuffers[0] = quad;
bindings.uniformBuffers[2] = {.buffer = lights, .offset = 0};
device.applyBindings(bindings);
```

## Passes and draws

A pass draws into attachments. A `PassDesc` that names color attachments draws offscreen, into up to four render targets at a mip level and layer of each, with an optional depth stencil image at a mip level and a layer of its own, such as one cascade of an array of shadow maps or one face of a cube of shadows. A `PassDesc` that names no attachment draws into the swapchain of the window. Each attachment says how it loads, with `Clear`, `Keep` or `DontCare`, and how it stores, with `Store` or `Discard`. Tile GPUs skip memory traffic for `DontCare` and `Discard`. A multisampled color attachment resolves into its `resolve` image when the pass ends, at the mip level and the layer that `resolveMipLevel` and `resolveLayer` name, which is no volume, since Direct3D resolves only into flat subresources. A pass that cannot begin, such as one into an image that is not a render target, throws `gpu::ContractError` and leaves no pass open, so the next pass begins as usual. A swapchain pass that keeps the contents keeps the depth, the stencil and the multisampled color of the window only when it directly follows the swapchain pass of the same surface, with no debug group pushed or popped and no write into a dynamic buffer or copy of buffers between them. After an offscreen pass, a debug group, such a write or a copy between them, a window of one sample keeps its color alone, and a multisampled window keeps no color, since its multisampled color lives in tile memory for one run of swapchain passes. So the renderer draws the offscreen passes of a frame before its swapchain passes, and a screen whose canvases hold glass draws into an image of its own. The null device refuses a swapchain pass of a multisampled window that keeps its color after such a pass, so a renderer that would lose that color fails in the engine tests. A window system may show the images of a swapchain turned, such as Android on a phone held across its panel, and then the device draws into images that hold the window turned by quarter turns, so the window system shows them without turning them itself. The method `getPassTurns` gives the clockwise quarter turns of the pass that is open, which is 0 in every offscreen pass and on every device but Vulkan. The device turns the viewports and scissors of such a pass, which the renderer gives in the pixels of the window, and the renderer turns the positions that the vertex stages of its draws write in clip space through `gpu::SurfaceTurn`, so every pixel lands where the turn of the images takes it.

Inside a pass the renderer calls, in this order for each draw:

1. `applyViewport` and `applyScissor`, in pixels from the top left of the attachment, or of the window in a swapchain pass whose images are turned.
2. `applyPipeline`.
3. `applyBindings`, with up to four vertex buffers and their offsets, an index buffer, a uniform buffer for each uniform block that reads one, up to 32 textures and up to 12 samplers.
4. `applyUniforms` for each other uniform block of the program, up to eight, which copy their bytes into the frame.
5. `applyStencilReference` and `applyBlendColor` when the pipeline uses them.
6. `draw(first, count, instances)`.

Every device remembers what it sent last, so a binding, a pipeline or a value that does not change costs nothing. Debug groups wrap commands with `pushDebugGroup` and `popDebugGroup`, and GPU debuggers show their names. The renderers name the parts of each frame with them through the [frame composer](rendering.md#frame-composition).

### Indirect draws

An indirect draw takes its counts from a buffer instead of the CPU, so a compute program decides how much to draw, such as the particles that are still alive. `drawIndirect(IndirectDraws)` draws in place of step 6, with the pipeline, the bindings and the uniforms applied before it, on a device with `Capabilities::indirectBuffers`. Its `arguments` is a buffer of the usage `indirect` that is no stream, which holds `count` records from `offset` on, each `stride` bytes after the one before it, or right after it for a stride of 0. A record of a pipeline without indices holds four 32-bit counts, the vertices, the instances, the first vertex and the first instance, in `kDrawArgumentsSize` bytes. A record of a pipeline with indices holds five, the indices, the instances, the first index, a signed base added to each index and the first instance, in `kIndexedDrawArgumentsSize` bytes. These are the layouts of every graphics API, so one buffer serves them all.

```cpp
const std::array<std::uint32_t, 8> records{6, 100, 0, 0, 6, 40, 6, 0};
const gpu::Device::Buffer arguments = device.makeBuffer({.data = std::as_bytes(std::span(records)), .usage = {.indirect = true}, .label = "sparks"});

device.applyPipeline(pipeline);
device.applyBindings(bindings);
device.drawIndirect({.arguments = arguments, .count = 2});
```

The contract keeps to what every graphics API takes:

- The first instance of every record is 0 on a device without `Capabilities::indirectFirstInstance`, such as OpenGL ES without `GL_EXT_base_instance` and a browser whose WebGPU lacks the feature `indirect-first-instance`. A device with it moves the reads of the vertex buffers that step once for each instance to that instance.
- A shader reads `gl_InstanceIndex` only in draws that start at the instance 0, where it counts the instances from 0 on every device. In a draw that starts at a later instance the graphics APIs differ: Metal, Vulkan and WebGPU count from that instance on, and Direct3D and OpenGL still count from 0. A shader for such draws reads its instance from a vertex attribute that steps once for each instance, as the pooled meshes of 3D do with `haylen_instance_index`.
- The index buffer of an indexed draw sits at offset 0 of the bindings, since OpenGL reads indices from the start of their buffer, and the first index of each record counts from there.
- The offsets and the stride are multiples of 4, and a stride is never shorter than a record.
- The pass draws one view, since Metal draws each instance once for each view of a pass of two views.

The GPU writes the counts, so the rules check only that every record and the count lie inside their buffers. A buffer that a compute pass wrote serves as arguments in the passes after it, as [barriers and hazards](#barriers-and-hazards) describes.

`Capabilities::multiDrawIndirect` tells whether the device runs every record of one call as one command of its graphics API, as Direct3D 12 does with `ExecuteIndirect`, Vulkan with the feature `multiDrawIndirect` and OpenGL with `glMultiDrawArraysIndirect`. The other devices run one command for each record, with the same pixels. With `Capabilities::indirectDrawCount`, a `countBuffer` of the usage `indirect` holds a 32-bit count at `countOffset` that the GPU wrote, and the call draws that many records, at most `count`. Direct3D 12, Vulkan 1.2 or `VK_KHR_draw_indirect_count`, and OpenGL 4.6 or `GL_ARB_indirect_parameters` read it. A device without it refuses a count buffer, so a renderer there draws the records that the CPU counted.

The 3D renderer draws the meshes of a [mesh pool](../3d/meshes.md#many-different-meshes) through indirect draws, on the modern tier of a device with `indirectBuffers` and `indirectFirstInstance`. It [culls the copies](../3d/performance.md#culling-on-the-gpu) of large batches and runs in compute programs that write the counts of indirect draws, on the modern tier of a device with `compute`, `indirectBuffers` and 4 storage buffers in a compute program, or 5 for the copies behind occluders. The path of the CPU, one draw for each mesh and every copy of a batch that the view reaches, shows the same image everywhere else:

| Graphics API | Meshes of a pool that share a material | Copies of large batches and runs |
| --- | --- | --- |
| Metal | One indirect draw where the device has indirect buffers, one draw for each mesh on older GPUs. | Culled on the GPU where the device has indirect buffers. |
| Direct3D 11 and Direct3D 12 | One indirect draw. | Culled on the GPU. |
| Vulkan | One indirect draw with the feature `drawIndirectFirstInstance`, one draw for each mesh without it. | Culled on the GPU. |
| OpenGL 4.3 | One indirect draw. | Culled on the GPU. |
| OpenGL ES | One indirect draw from OpenGL ES 3.1 with `GL_EXT_base_instance`, one draw for each mesh without it. | Culled on the GPU from OpenGL ES 3.1 where the vertex stages read storage buffers. |
| WebGL2 | One draw for each mesh. | Drawn whole. |
| WebGPU | One indirect draw with the feature `indirect-first-instance`, one draw for each mesh without it. | Culled on the GPU. |

```cpp
if (device.getCapabilities().indirectDrawCount) {
    device.drawIndirect({.arguments = arguments, .count = kMaxBatches, .countBuffer = batches});
} else {
    device.drawIndirect({.arguments = arguments, .count = batchCount});
}
```

### Bundles

A bundle records the draws of a part of a frame that stays the same from frame to frame once, such as the static geometry of a level or a panel of the interface that did not change, and runs them in the passes of later frames with one call, so the CPU of those frames skips the calls it recorded. Between `beginBundle` and `endBundle`, outside a pass, the device takes `applyPipeline`, `applyBindings`, `draw` and `drawIndirect` with the rules of a pass into the attachments that the `BundleDesc` names, and `endBundle` returns the `Bundle`. A pass whose attachments match the bundle runs it with `runBundle`, as often as it needs, and `destroy` ends it.

```cpp
const std::array<gpu::Device::PixelFormat, 1> formats{gpu::Device::PixelFormat::Rgba8};
device.beginBundle({.colors = formats, .label = "level"});
device.applyPipeline(pipeline);
device.applyBindings(bindings);
device.draw(0, 36, 200);
const gpu::Device::Bundle level = device.endBundle();

device.beginPass(pass);
device.applyViewport(viewport);
device.runBundle(level);
device.endPass();
```

A bundle keeps to what every graphics API records ahead:

- It takes no viewport, scissor, stencil reference, blend color, uniforms of `applyUniforms` or debug group, so it draws with the viewport, the scissor and the values that the pass applied before it, and every uniform block of its programs reads a uniform buffer.
- Its bindings name no stream buffer, since a stream buffer moves its bytes from frame to frame.
- It reads its buffers, images and samplers as they are when it runs, so a renderer writes new transforms or colors into a dynamic buffer between frames and records the bundle again only when its draws change.
- After it, the pass has no pipeline and no bindings, so the next draw applies its own.
- Running a bundle whose pipeline, buffer, image or sampler was destroyed breaks the contract.

`Capabilities::nativeBundles` tells whether the graphics API records the commands of the bundle once and runs them in each pass, which WebGPU does with its render bundles. Every other device runs the calls that the bundle recorded again in the pass that runs it, through its own commands, with the same pixels. The CPU work that a static part of a frame saves on those devices comes from data that stays on the GPU between frames, such as dynamic buffers of transforms that only change where something moved, and from indirect draws whose counts a compute pass writes, which the renderers keep instead of recording the commands of the graphics API ahead: the secondary command buffers of Vulkan inherit no dynamic state and mix with the commands of their pass only with an extension that few drivers have, the bundles of Direct3D 12 fix the descriptor tables that the device fills for each frame, and the indirect command buffers of Metal read their resources through argument buffers that the shader packages do not carry. The rules check every call of a bundle in each pass that runs it, on every device, so a bundle breaks the contract in the same place everywhere.

### Attachments

`PassRules` of `engine/src/gpu/PassRules.hpp` checks the attachments of every offscreen pass for every device before the device records anything, so each device refuses the same passes: every attachment is an image of its kind at a mip level and a layer it holds, all of them have one size and one sample count, and each resolve names an image of one sample of the same format and size at its own mip level and layer. The capabilities say what else a pass may ask for:

- A multisampled depth resolves into a depth stencil image of one sample when its `DepthStencilAttachment` names a `resolve` with its `resolveMipLevel`, `resolveLayer` and `resolveMode`. The modes of `DepthResolve` are `SampleZero`, the depth of the first sample, `Min`, the nearest of the samples, and `Max`, the farthest of them, and `Capabilities::depthResolves` holds the modes that the device takes. A post effect that reads the depth of a multisampled scene, such as ambient occlusion or depth of field, reads its resolve.
- A depth resolve takes a depth format without stencil, since Vulkan resolves the stencil of a format that has it by the mode of the depth unless the GPU resolves them apart.
- A transient image, an `ImageDesc` with `transient` set, is a flat render target or depth stencil image of one mip level whose contents never leave the pass that draws into it. Each pass clears it or leaves it undefined and discards it, and nothing samples it, views it, resolves into it or reads it back. On a device with `Capabilities::memorylessAttachments` it takes no memory, since a tile GPU keeps it in the memory of its tiles for the pass alone. The multisampled color that resolves into a texture and the depth that only tests the draws of one pass are the attachments that gain most.
- A multisampled color image that is not transient may be read sample by sample instead of resolved, as a renderer that resolves by a rule of its own does, such as one that weighs each sample by its brightness. A program declares a `texture2DMS` of the [shader language](shaders.md), whose texture slot has `multisampled` set, is flat and reads `UnfilterableFloat` or integers, and reads one sample with `texelFetch(sampler2DMS(texture, sampler), pixel, sample)`. The device takes such a program only with `Capabilities::multisampledTextures`, and the image only at a count of `FormatSupport::sampledCounts` of its format.

Every device checks the transient rules whether its memory holds the image or not, so a renderer that breaks them fails on every API. Each graphics API decides what a device offers:

| Device | Depth resolves | Transient attachments |
| --- | --- | --- |
| Metal | `SampleZero`, `Min` and `Max` through the resolve texture and the depth resolve filter of the depth attachment, on the GPUs of the family Apple3 and later and on every Mac. None on the A8 and in the simulators, which draw like an Apple2 GPU. | `MTLStorageModeMemoryless` on every Apple GPU, the Apple silicon Macs included, and ordinary private images on Intel Macs and in the simulators. |
| Direct3D 12 | `Min` and `Max` through `ResolveSubresourceRegion` after the pass, where the GPU has the first tier of programmable sample positions, which that call needs. Direct3D 12 has no mode of the first sample. | Ordinary images. |
| Direct3D 11 | None, since `ResolveSubresource` resolves no depth format. | Ordinary images. |
| Vulkan | `SampleZero`, and `Min` and `Max` where the GPU reports them, through `VK_KHR_depth_stencil_resolve` or Vulkan 1.2. | `VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT` in lazily allocated memory where the GPU has such memory, as tile GPUs do, and ordinary images elsewhere. |
| OpenGL, OpenGL ES and WebGL2 | None, since `glBlitFramebuffer` resolves depth in a way that each driver chooses and no mode names. | Ordinary images, which the passes invalidate. |
| WebGPU | None, since WebGPU has no depth resolve. | Textures that render alone, with no other usage. |

### Passes of two views

A pass of two views draws every draw once for each view, into a layer of each attachment for each view, such as the two eyes of a headset or two faces of a cube, so the GPU runs the work of the draw for both views in one go. Its `PassDesc` sets `views` to `Device::kMultiviewViews`, which is 2, and the layer of each attachment is the layer of the first view, with the second view in the layer after it. Only a device with `Capabilities::multiview` takes such a pass. Its attachments are layers of arrays, or of cubes and cube arrays on a device with `Capabilities::imageViews`, since OpenGL attaches the views of an array alone and reaches the faces of a cube through an array view of them. A pass of two views is offscreen, of one sample and without resolves, since multisampled images are flat, and its depth takes a later layer only with `Capabilities::depthLayers`.

Only the pipelines of programs of two views draw in such a pass, and they draw nowhere else. The `ProgramDesc` of such a program sets `views` to 2, which the graphics context does for every program whose vertex stage declares `@requires multiview` in the [shader language](shaders.md#requirements), and its vertex stage reads `gl_ViewIndex`, such as the matrix of each eye from a uniform array.

```cpp
const gpu::Device::Image eyes = device.makeImage({.type = gpu::Device::TextureType::Array, .width = 1832, .height = 1920, .layers = 2, .kind = gpu::Device::ImageKind::RenderTarget, .label = "eyes"});
const std::array<gpu::Device::ColorAttachment, 1> colors{{{.image = eyes, .layer = 0, .clear = math::Color::black()}}};
device.beginPass({.colors = colors, .label = "eyes", .views = gpu::Device::kMultiviewViews});
device.applyPipeline(stereo);
device.applyUniforms(0, std::as_bytes(std::span(viewProjections)));
device.draw(0, vertexCount, 1);
device.endPass();
```

Each graphics API draws the views its own way. Vulkan sets the mask of the views in the rendering info or the render pass, OpenGL, OpenGL ES and WebGL2 attach the layers through `glFramebufferTextureMultiviewOVR`, and Metal draws every instance once for each view into the layer of its view through layered rendering, with the first view and the count of views in the vertex buffer 24, which the compiled vertex stage reads. Direct3D 12 draws them through view instancing: the pipeline names a layer for each view, one view of each attachment spans both layers, and the vertex stage reads `SV_ViewID`, which only the DXIL of shader model 6.1 has. The device reports the capability on a driver that runs shader model 6.1 and any tier of view instancing, since the tier only tells how much of the work the views share. Direct3D 11 and WebGPU have no views, so they report no capability, and a renderer draws one pass for each view there.

The fragment stage of a program of two views reads which face of a triangle it shades, `gl_FrontFacing`, only on a device with `Capabilities::multiviewFaces`, which every device with `multiview` has but Direct3D 12, as the [Direct3D guide](direct3d.md) explains. Without it, `makeProgram` refuses a program whose fragment stage reads the face, and a draw with such a shader fails with a sentence that names the shader and `multiviewFaces`. The 3D renderer turns the normals of back faces by it, so it draws both eyes in one pass only on a device with both capabilities.

### Occlusion queries

An occlusion query tells whether any sample of some draws passed the depth and stencil tests, so a renderer learns whether something shows behind what it already drew. A set holds from 1 to `Device::kMaxQueries` queries. The renderer makes it with `makeQuerySet`, a pass names it in `queries` of its `PassDesc`, and the draws and bundles between `beginOcclusionQuery(index)` and `endOcclusionQuery()` belong to the query of that index. `Capabilities::occlusionQueries` says whether the device has them.

```cpp
const gpu::Device::QuerySet queries = device.makeQuerySet({.count = 1, .label = "lamp"});
device.beginPass({.depthStencil = gpu::Device::DepthStencilAttachment{.image = depth, .depthLoad = gpu::Device::Load::Keep, .depthStore = gpu::Device::Store::Store}, .label = "lamp", .queries = queries});
device.applyPipeline(depthOnly);
device.applyUniforms(0, std::as_bytes(std::span(boxMatrix)));
device.beginOcclusionQuery(0);
device.draw(0, 36, 1);
device.endOcclusionQuery();
device.endPass();
device.commit();

const std::optional<bool> visible = device.getOcclusionResult(queries, 0);
```

`getOcclusionResult` never waits for the GPU. It returns what the last frame that the GPU finished found, so the answer comes a few frames after the frame that asked, and it returns nothing until the first such frame finished. A query that a later frame does not run keeps its last answer. The answer says only whether something passed and not how many samples did, since WebGPU, WebGL2 and OpenGL ES count none.

These rules hold on every device, and breaking one throws `gpu::ContractError` of the rule `Query`:

- Only a pass into images of one view runs queries. Metal draws the swapchain passes that follow one another as one pass, whose queries share one set, and the graphics APIs count the samples of several views in different ways.
- Queries never nest, and each one ends before its pass does.
- A frame runs each query of a set at most once.

| Device | How a query runs |
| --- | --- |
| Metal | `setVisibilityResultMode:offset:` with the mode `Boolean`, into a shared buffer for each frame in flight. |
| Direct3D 12 | `D3D12_QUERY_TYPE_BINARY_OCCLUSION` of a query heap, which the frame resolves into a buffer that the CPU reads. |
| Direct3D 11 | `D3D11_QUERY_OCCLUSION`, read with `D3D11_ASYNC_GETDATA_DONOTFLUSH`. |
| Vulkan | A pool of `VK_QUERY_TYPE_OCCLUSION` with a range for each frame in flight. |
| OpenGL, OpenGL ES and WebGL2 | `GL_ANY_SAMPLES_PASSED`, read once `GL_QUERY_RESULT_AVAILABLE` says that the answer is there. |
| WebGPU | A `GPUQuerySet` of the type `occlusion`, which the frame resolves into a buffer that the device maps. |

### Shading rates of a pass

The fragment stage of a pass runs once for each pixel, and a pass may run it once for a block of pixels where nobody sees the difference, such as in a flat wall or in what moves fast. A pass takes an image of such rates, whose bytes each cover one square tile of the pass, on a device whose `Capabilities::shadingRateTile` is the side of its tiles in pixels and not 0. The depth test and the edges of the triangles keep every pixel or sample, so only the shading gets coarser.

```cpp
const int tile = device.getCapabilities().shadingRateTile;
const gpu::Device::Image rates = device.makeImage({.width = (1920 + tile - 1) / tile, .height = (1080 + tile - 1) / tile, .format = gpu::Device::PixelFormat::R8, .kind = gpu::Device::ImageKind::ShadingRate, .label = "rates"});
const gpu::Device::Pipeline wall = device.makePipeline({.program = lit, .colors = formats, .coarseShading = true, .label = "wall"});

device.copyBlocks(rateBuffer, 0, rates, 0, 0);
device.beginPass({.colors = colors, .label = "surfaces", .shadingRates = rates});
device.applyPipeline(wall);
device.draw(0, 36, 1);
device.endPass();
```

A byte holds the exponent of the width of the block in its bits 2 and 3 and the exponent of the height in its bits 0 and 1, the encoding that the graphics APIs share:

| Byte | Block of one run of the fragment stage |
| --- | --- |
| `0` | One pixel, which a new image holds in every tile. |
| `1` | One pixel wide and two pixels high. |
| `4` | Two pixels wide and one pixel high. |
| `5` | Two by two pixels. |

These rules hold on every device:

- The image is flat, of `PixelFormat::R8`, one mip level and one sample. It takes its bytes through [`copyBlocks`](#blocks-from-a-buffer) alone, with a row of tiles as a row of blocks, so a compute program writes them into a storage buffer. No draw samples it.
- Only an offscreen pass of one view into images of the device takes it, and it holds a tile for every part of the pass. It may hold more, so a pass whose size follows the load of the GPU keeps one image.
- Only the draws of a pipeline with `coarseShading` take the rates. The other draws of the pass shade every pixel, such as the ones that cut holes by an alpha. In a pass without an image, or on a device without the capability, `coarseShading` changes nothing.

| Device | Shading rates |
| --- | --- |
| Direct3D 12 | `RSSetShadingRateImage` on a GPU of the second tier of variable rate shading, whose tiles are 8, 16 or 32 pixels wide. |
| Vulkan | The rate attachment of `VK_KHR_fragment_shading_rate`, on a device of Vulkan 1.2 with dynamic rendering, with the smallest square tile that the GPU takes. Vulkan runs it or the maps of density that foveate the views of a headset, never both, so a device that an XR runtime makes takes the maps. |
| Metal | None. Its rasterization rate maps scale whole columns and whole rows of a pass, so they follow neither the contrast nor the motion of a part of the image. |
| Direct3D 11, OpenGL, OpenGL ES, WebGL2 and WebGPU | None, since these APIs have no shading rate. |

## Uploads

Two calls bring data from the CPU into a frame:

- `writeBuffer(buffer, offset, data)` writes part of a stream or dynamic buffer at an offset that is a multiple of four bytes, as [buffers](#buffers) explain. A frame writes each part of a stream buffer once, before a pass binds the buffer, and the buffer holds in that frame only what the frame wrote. A dynamic buffer takes writes of whole words between passes, which each device stages in its upload memory and copies into the buffer at that place among the passes.
- `writeImages(writes)` replaces a region of a mip level and a layer of dynamic images of uncompressed formats, which have any type and any number of mip levels, and keeps their other pixels. Each write names its image, its `mipLevel` and its `layer`, the slice of a volume at that level, its `Region` of whole pixels from the first row and column, and the pixels of the region alone, row after row without a gap. A frame makes one call before its first pass and its first `generateMipmaps`, so the device stages every region before it copies any and no copy waits for another. Several writes may reach one layer as long as their regions do not overlap, and the device copies them in any order, so a write that overlaps another one of the call breaks the contract. Metal blits each region from its upload arena, Vulkan copies it from its staging arena into the image, which leaves its resting layout with its contents, Direct3D 12 copies it from upload memory at the footprint of its size, Direct3D 11 hands its box to the driver, which discards the old pixels only for a write of the whole image, OpenGL and OpenGL ES copy it from the pixel unpack buffer, and WebGL2 and WebGPU hand it to the browser.

Each device moves this data through upload memory of its own for each frame in flight. That memory stays mapped where the API allows it, and it grows only when a frame needs more room, so a frame that writes what the frame before it wrote allocates nothing, even when the GPU falls behind. A device opens its frame, which waits for the frame in flight that used the same memory, before it stages any data. The engine tests check this with `test::AllocationTracker`.

### Blocks from a buffer

A compute program encodes blocks of a compressed format into a storage buffer, and `copyBlocks(source, offset, destination, mipLevel, layer)` copies them into one whole mip level and layer of a dynamic image of that format, so an app compresses a texture that it made on the GPU without a trip through the CPU. The call takes its place among the passes, writes and copies of the frame, like `copyBuffer`. The passes after it sample the new blocks.

The layout of the blocks in the buffer is one for every device:

- The buffer has the usages `storage` and `copySource`.
- The offset of the first block is a multiple of `Device::kBlockOffsetAlignment`, 512 bytes.
- Each row of blocks starts a multiple of `Device::kBlockRowAlignment`, 256 bytes, after the row above it, at the nearest multiple that holds the blocks of a row. The last row takes its whole multiple too.
- The top row comes first, and each block holds the bytes of its format.
- A mip level rounds up to whole blocks on each side, so a level of 2 by 2 pixels of `Bc7` is one block, which takes a row of 256 bytes.

These are the strictest alignments of the graphics APIs, which come from Direct3D 12, so no device moves the blocks to another layout before the copy. `gpu::ImageInfo::getBlockRowPitch` and `getBlockCopyBytes` tell the bytes of a row and of a level.

An image of a compressed format is dynamic only where `FormatSupport::blockCopies` holds for its format. It takes blocks through this call alone, never through `writeImages`, and a mip level and a layer hold no value until a copy wrote them. Each device copies the blocks with what its graphics API has:

| Device | Copy | `blockCopies` of a compressed format |
| --- | --- | --- |
| Metal | `copyFromBuffer:toTexture:` of a blit encoder. | Every format that the GPU samples. |
| Direct3D 12 | `CopyTextureRegion` from the footprint of the level in the buffer. | Every format that the GPU samples. |
| Direct3D 11 | `d3d11::BlockCopier` writes each block into a texel of a texture of integers with a small compute program, and `CopySubresourceRegion` copies the texels as blocks, since Direct3D 11 has no copy from a buffer into a texture. | `Bc1` to `Bc5` with their `Srgb` and `Snorm` forms. Direct3D documents no copy between integers and `Bc6hUfloat`, `Bc6hFloat`, `Bc7` or `Bc7Srgb`, so those have none. |
| Vulkan | `vkCmdCopyBufferToImage`. | Every format that the GPU samples. |
| OpenGL and OpenGL ES | `glCompressedTexSubImage2D` and `glCompressedTexSubImage3D`, one call for each row of blocks, with the buffer bound as the pixel unpack buffer. | Every format that the context samples, with compute programs, which start with OpenGL 4.3 and OpenGL ES 3.1. |
| WebGL2 | None, since WebGL2 has no compute programs that write the blocks. | None. |
| WebGPU | `copyBufferToTexture` of the command encoder. | Every format that the adapter samples, with storage buffers in compute programs. |

## Views and mip levels

A view shows a range of the mip levels and layers of an image as an image of its own, which bindings take in a texture slot in the place of an image. `makeView(ViewDesc)` names the image, the type of the view, its first mip level with `baseMipLevel` and `mipLevels`, and its first layer with `baseLayer` and `layers`, which count faces as the image does. A view needs `Capabilities::imageViews`. Every graphics API with views makes them for these types, so the contract keeps to them:

| Image | Views |
| --- | --- |
| Flat | Flat, of a range of mip levels. |
| Array | Array, of a range of mip levels and layers. |
| Cube | Cube, of a range of mip levels, and Array, of a range of its faces. |
| Cube array | Cube array, of whole cubes from a layer that is a multiple of six, and Array, of a range of its faces. |
| Volume | Volume, of a range of mip levels with every slice. |

Direct3D sets these rules: a shader resource view of the type `TEXTURE2D` has no first layer and one of the type `TEXTURECUBE` has no first face, so a flat view of one layer and a cube view of one cube of a cube array would have no view there. A shader reads one layer of an array or one face of a cube through an array view of it. A multisampled image has no views, and a view is never an attachment, since attachments name the mip level and the layer of the image itself. Destroying an image destroys its views with it, and destroying a view leaves its image.

A pass samples a view of the mip levels and layers that it neither draws nor resolves into, while it draws into another mip level or layer of the same image, as a chain of bloom or a pyramid of depth needs: each step draws into one level while it samples a view of the level above. Each device keeps what this needs. Vulkan keeps every subresource of an image in its resting layout and moves only the mip level and layer that a pass or a copy reaches, Direct3D 12 moves the resource states of exactly the subresources that each use reaches, and Metal, Direct3D 11, OpenGL and WebGPU track the subresources themselves.

`generateMipmaps(image)` fills every smaller mip level of every layer of a dynamic image or a render target from its first level, outside a pass, at its place among the passes, writes and copies of the frame, so the passes after it read the new levels. Each level is the box filter of the level above it, and a volume halves its slices too. The format takes `FormatSupport::mipmaps`, and the image has more than one mip level and one sample. Each device generates them on the GPU:

| Device | Mip generation | `mipmaps` of a format |
| --- | --- | --- |
| Metal | `generateMipmapsForTexture:` of a blit encoder. | The formats that the GPU renders and filters. |
| Direct3D 12 | `d3d12::MipmapGenerator` draws each level of each layer or slice with a small program of its own that samples the level above with a linear filter, since Direct3D 12 has no command for it. | The formats with render target, linear sample and mip support. |
| Direct3D 11 | `GenerateMips` on a view of the whole image, which has the bind of render targets and `D3D11_RESOURCE_MISC_GENERATE_MIPS`. | The formats with `D3D11_FORMAT_SUPPORT_MIP_AUTOGEN`. |
| Vulkan | A chain of `vkCmdBlitImage` with a linear filter, level by level. | The formats whose optimal tiling has blit source, blit destination and linear filtering. |
| OpenGL, OpenGL ES and WebGL2 | `glGenerateMipmap`. | The formats that the context renders into and filters. |
| WebGPU | `webgpu::MipmapGenerator` draws each level of each layer, or each slice through the depth slice of the attachment, with a small program of its own, since WebGPU has no command for it. | The formats that the device renders and filters. |

The engine never generates mip levels on the CPU in the place of the GPU. A format without `mipmaps` keeps mipmaps only through the levels that a texture brings.

## Images of other owners

`importImage(ExternalImage)` makes an image over an image of the graphics API that something outside the device owns and shows, such as the image of an eye that an XR runtime hands a frame. The device draws into it without owning it, so destroying the image leaves the image of its owner as it was, and it stays valid only while its owner keeps it, such as one frame of an XR session. The kind `Texture` names a texture, or one layer of an array of textures, of a color format that renders or a depth format, which becomes a render target or a depth stencil image of one mip level that passes draw into and that nothing samples, views, generates mipmaps for or reads back. The kind `Cube` names one face of a cube texture of a color format, by its layer from 0 to 5 in the order positive x, negative x, positive y, negative y, positive z and negative z, such as a face of the cube layer of an XR session, which OpenGL, OpenGL ES and WebGL2 attach through the target of that face and the other APIs through the layer of the texture. The kind `Framebuffer` names a framebuffer of OpenGL, OpenGL ES or WebGL2 whose attachments its owner keeps, such as the framebuffer of the layer of a WebXR session, which is the only attachment of the passes that draw into it and never a resolve target. The handle is what the graphics API names the object by:

| Device | Handle | Status |
| --- | --- | --- |
| OpenGL, OpenGL ES and WebGL2 | The name of a texture, of an array of textures or of a framebuffer. | Takes textures, framebuffers and the faces of cubes. In textures and framebuffers the bottom row of the picture is the first one, as in the swapchain, and in the faces of cubes the top row, as OpenGL reads them. |
| WebGPU | A `WGPUTexture`, which the device keeps a reference to while the image lives. | Takes textures, such as the images of `XRGPUBinding`. |
| Metal | An `id<MTLTexture>`, such as a texture of a drawable of the compositor of visionOS, and in `foveation` the `id<MTLRasterizationRateMap>` of its owner, whose screen size is the size of the image. | Takes textures, and draws every pass into them with the rate map of their foveation, so the pixels away from where the person looks shade at a lower rate. |
| Vulkan | A `VkImage` that its owner made on the `VkDevice` of the device, such as an image of a swapchain of an OpenXR session, in the layout of a color or a depth attachment, where it rests between the passes that draw into it, since its owner hands it in that layout and takes it back in it, and in `foveation` the `VkImage` of its map of density, of the format `VK_FORMAT_R8G8_UNORM` with a layer for each layer of the image, which its owner keeps in the layout `VK_IMAGE_LAYOUT_FRAGMENT_DENSITY_MAP_OPTIMAL_EXT`. | Takes textures and the faces of cubes, and draws every pass into them with the map of their foveation through `VK_EXT_fragment_density_map`, as the attachment of the map of dynamic rendering or of the render pass, whose first and last layout is the layout of maps, so the owner moves the map itself. |
| Direct3D 12 and 11 | An `ID3D12Resource` or an `ID3D11Texture2D`, such as an image of a swapchain of an OpenXR session. On Direct3D 12 it rests in the state of a render target or of depth writes between the passes that draw into it, since its owner hands it in that state. | Takes textures and the faces of cubes. |

Destroying the image retires the views, the framebuffers and the references that the device made of it with the frame that holds the destroy, as the device retires its own images. The device lets go of them once the GPU finished that frame, in the first frame it opens after it, so the owner destroys its image from then on, and the APIs that count references, Metal and Direct3D, count only the reference of the owner then. The [GPU tests](../tools/testing.md#the-gpu-tests) check it on every device with an image that the test makes with the graphics API itself.

`graphics::Device::importRenderTarget(RenderTarget::External)` gives the renderers a render target over a color image and an optional depth image of the same size, which a [capture of the frame](rendering.md#frame-composition) draws into like any render target. A device without `Capabilities::externalImages`, or without `externalFramebuffers` for a framebuffer, refuses the import with `gpu::ContractError`, and the renderers check the capability first and name the graphics API in their sentence.

### Frames of buffers of the platform

`importFrame(ExternalFrame)` makes a texture over a frame of a video that a producer outside the device made in a buffer of the platform, such as a frame of a camera, a video decoder or the renderer of a plugin, so the device samples its pixels without a copy. Its `kind`, `format`, `matrix` and `range` are the enums `gpu::FrameKind`, `gpu::FrameFormat`, `gpu::ColorMatrix` and `gpu::ColorRange` of the plugin contract, which plugins name in the `gpu::PlatformFrame` of a [video stream](../platform/plugins.md#streams) too. A frame has the `format` of its pixels, one plane of `Rgba8` or `Bgra8` colors, or video in two planes, a plane of luma and a plane of chroma at half its width and height, of 8 bits in `Nv12` and of 10 bits in the high bits of 16 in `P010`, of an even size. A frame of video names the `matrix` of its colors, `Bt601`, `Bt709` or `Bt2020`, and its `range`, `Video` or `Full`, and the device imports its planes as they are, so the colors are made when a program samples them. A producer that does not know one of them leaves it `Unknown`, which is its default, and only a frame of a `HardwareBuffer` may, since a buffer of Android keeps no dataspace that an app reads. Its device then takes what the driver picks for the buffer, while a frame of video of another kind without both fails with `gpu::ContractError`. Every frame is of a size up to `maxTextureSize`, and programs sample a frame of colors as any flat texture of one mip level, while a frame of video binds only at a [frame slot](#frame-slots). Nothing draws into it, views it or reads it back. The producer keeps the buffer as it is until the device runs the `release` of the frame, once on the frame thread when the GPU no longer reads the buffer, or at once when the import fails. So a producer that recycles its buffers, such as the pool of a camera, takes a buffer back only then. The `fence` of a frame is what the GPU waits for before it reads the buffer, -1 for a frame that its producer finished, which a plugin tells without `hasFence` in its `gpu::PlatformFrame`, and the producer keeps it open until the release too. `Capabilities::frameImports` holds the kinds of buffers that the device imports, which `hasFrameImport(kind)` reads, and `Capabilities::frameFormats` the formats, which `hasFrameFormat(format)` reads, and a device refuses a kind or a format outside them with `gpu::ContractError`:

| Kind | Handle | Fence | Devices that import it |
| --- | --- | --- | --- |
| `PixelBuffer` | A `CVPixelBufferRef` over an IOSurface in `kCVPixelFormatType_32BGRA`, `kCVPixelFormatType_32RGBA`, the 8-bit video of `kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange` and `FullRange` or the 10-bit video of `kCVPixelFormatType_420YpCbCr10BiPlanarVideoRange` and `FullRange`. | None, since Core Video hands finished buffers. | Metal, through a `CVMetalTextureCache`, in every format. |
| `IoSurface` | An `IOSurfaceRef` in the pixel formats of `PixelBuffer`, such as a surface that another process shares. | None, since its producer hands finished surfaces. | Metal, through a pixel buffer that Core Video makes over the surface and a `CVMetalTextureCache`, in every format. |
| `HardwareBuffer` | An `AHardwareBuffer*` of Android that the GPU samples, of the size of the frame. | A sync file descriptor, which the GPU waits for through a semaphore on Vulkan and a native fence of EGL on OpenGL ES. | Vulkan, through `VK_ANDROID_external_memory_android_hardware_buffer` and a transfer from the foreign queue of the producer, for buffers that Vulkan reads as `R8G8B8A8_UNORM` in `Rgba8` and, on a GPU with the conversions of YCbCr of Vulkan 1.1, for the video of `AHARDWAREBUFFER_FORMAT_Y8Cb8Cr8_420` in `Nv12`, of `AHARDWAREBUFFER_FORMAT_YCbCr_P010` in `P010` and of the layouts of the driver, such as the `ImageFormat.PRIVATE` of a camera, in `Nv12`, through `VkExternalFormatANDROID` where Vulkan names no format, whose conversion of YCbCr takes its colors in this order: the matrix and the range that the frame names, which the Java push of a plugin reads from the standard and the range of the `DataSpace` that its producer names, such as the dataspace of an image of an `ImageReader`, and the model and the range that the driver suggests for the buffer through `VkAndroidHardwareBufferFormatPropertiesANDROID` where the frame leaves them `Unknown`, with the places of chroma and the order of the components that the driver suggests, and OpenGL ES, through an image of EGL of `EGL_ANDROID_image_native_buffer` that `glEGLImageTargetTexture2DOES` gives a texture, for buffers of `AHARDWAREBUFFER_FORMAT_R8G8B8A8_UNORM` in `Rgba8` and, with `GL_OES_EGL_image_external_essl3`, for the video of `AHARDWAREBUFFER_FORMAT_Y8Cb8Cr8_420` and of the layouts of the driver in `Nv12`, in an external texture whose colors the driver makes itself, since OpenGL ES takes no matrix and no range, so the ones that a frame names change nothing there. OpenGL ES imports no `P010`, whose 10 bits its external textures do not promise. |
| `VideoFrame` | The id of a `VideoFrame` that the engine side of the page keeps. | None, since the browser hands finished frames. | WebGPU, in a browser that has `VideoFrame`, through `importExternalTexture`, whose external texture the frame slots of its programs sample in any format of its planes with the colors that the browser converts, as `Rgba8`, and WebGL2, in a browser that has `VideoFrame`, through `texImage2D`, which copies the frame on the GPU into a texture of its own as `Rgba8` colors whatever the format of its planes, so the device runs the release at once. |
| `SharedHandle` | The NT handle of a shared texture of Direct3D 11 that shaders sample, made with `D3D11_RESOURCE_MISC_SHARED_NTHANDLE`, of the size of the frame, one layer and one sample, in `DXGI_FORMAT_R8G8B8A8_UNORM` or `DXGI_FORMAT_B8G8R8A8_UNORM` or their typeless families. | The NT handle of a shared fence of Direct3D, which reaches `fenceValue` once the frame is done, and which the context of Direct3D 11, the queue of Direct3D 12 or a timeline semaphore of Vulkan waits for. | Direct3D 11, through `OpenSharedResource1`, Direct3D 12, through `OpenSharedHandle` with the texture in the common state, which the draws that sample it promote, and Vulkan, through `VK_KHR_external_memory_win32` with a transfer from the external queue of the producer and `VK_KHR_external_semaphore_win32` on a GPU with the timeline semaphores of Vulkan 1.2 whose driver says that it imports the fences of Direct3D, all in `Rgba8` and `Bgra8`, and Direct3D 11 and Direct3D 12 also in `Nv12` and `P010`, as `DXGI_FORMAT_NV12` and `DXGI_FORMAT_P010` textures whose planes the GPU samples. The producer makes the texture on the GPU of the device, whose LUID `adapter` of `gpu::NativeHandles` holds. |
| `DmaBuf` | The file descriptor of a DMA-BUF, with the `stride` and `offset` of its first plane and its format `modifier`, and for video the `chromaHandle`, `chromaStride` and `chromaOffset` of its plane of chroma, whose handle is -1 where both planes share one descriptor. | A sync file descriptor, which the GPU waits for through a semaphore. | Vulkan, through `VK_EXT_external_memory_dma_buf` and `VK_EXT_image_drm_format_modifier` with a transfer from the foreign queue of the producer, for a modifier that the GPU samples in one plane of memory, in `Rgba8`, the `DRM_FORMAT_ABGR8888` of Linux, and `Bgra8`, its `DRM_FORMAT_ARGB8888`. The producer makes the buffer on the GPU of the device, whose render node `adapter` of `gpu::NativeHandles` names. |

`graphics::Device::replaceTexture(texture, frame)` shows a frame in a flat dynamic texture of the renderers, whose handles stay the same, and a later image of pixels replaces the frame in the same texture. The device imports the buffer without a copy and converts it once on the GPU, in the frame that it arrives in, through the `stream` program of the engine, which samples the frame at its [frame slot](#frame-slots) and draws its colors into an image that the engine keeps for the texture while frames of its size and format arrive, `Rgba8` for frames of 8 bits and `Rgba16Float` for the 10 bits of `P010`, so every renderer samples that image as any other texture and no program of the renderers or of the materials has a variant for frames. The buffer goes back to its producer once the GPU read it for the conversion. A kind outside `Capabilities::frameImports` or a format outside `graphics::Device::getFrameFormats`, the formats that the device imports and converts, which leaves out `P010` on a device that draws no half floats, fails with a sentence that names the kind or the format and the graphics API, after the release of the frame ran. Once an engine drew a `graphics::ExternalTexture`, its `importsFrames(kind, format)` tells from any thread whether the graphics API of that engine imports such frames, so a producer that can hand over pixels instead picks the buffer only where it shows. The [video streams of plugins](../platform/plugins.md#streams) hand their frames of buffers to the external texture of the stream, which shows the newest one at the start of a frame.

```cpp
haylen::gpu::Device::ExternalFrame frame{
    .kind = haylen::gpu::FrameKind::PixelBuffer,
    .handle = reinterpret_cast<std::uintptr_t>(CVPixelBufferRetain(pixelBuffer)),
    .width = width,
    .height = height,
    .format = haylen::gpu::FrameFormat::Bgra8,
    .release = [pixelBuffer]() { CVPixelBufferRelease(pixelBuffer); },
};
device.replaceTexture(texture, std::move(frame));
```

### Frame slots

A program that samples the frames of a stream names each texture that takes one in the `frames` of its `ProgramDesc`, a `FrameBinding` with the `stage` and the `texture` slot, which is a flat texture of filtered floats of that stage, and the shader compiler writes them in the reflection of every program whose source reads a `textureFrame`. A frame slot takes every image that its texture slot takes. How the slot reads the two planes of video follows the shader language of the device. In MSL, HLSL and GLSL the `planes` of the binding name a texture slot of the `chroma` plane and the slot of the `conversion` block, a uniform block of three rows of a matrix and the count of the planes, which the device fills from the `matrix`, the `range` and the bits of the frame and binds with the chroma itself, so the bindings of a draw leave both slots empty. In SPIR-V the slot is a combined image sampler, which Vulkan reads through a linear sampler of the device clamped to the edges, and a frame of video through the sampler of its conversion of YCbCr, which the layout of the slot names as its immutable sampler, so the device draws with a pipeline of the program for each conversion of the frames that a draw binds, made the first time a draw binds them, and in WGSL it is an external texture, which WebGPU binds over the external texture of a `VideoFrame` and over the view of any other image. An image that `importFrame` made binds only at a frame slot, so a plain texture slot never reads the luma of a frame of video alone or a `VideoFrame` that WebGPU imports as an external texture, and a draw that binds one there fails with `gpu::ContractError`. A program refuses a frame slot of a compute program, a slot of another kind or stage, planes in a language that has none and a frame slot without planes in a language that needs them, with `gpu::ContractError`. OpenGL, OpenGL ES and WebGL2 read no frame in two planes, so their chroma unit reads the texture of the frame, and the block of a frame of colors tells the program to read its colors as they are. The video of a `HardwareBuffer` lies in an external texture of OpenGL ES, and a sampler of GLSL reads one kind of texture, so on a driver with `GL_OES_EGL_image_external_essl3` every program with frame slots also compiles for each choice of its frames that read external textures, and a draw takes the program of the frames that it binds. An external texture reads through a linear sampler of its own clamped to the edges, whatever sampler the bindings name.

### Runtimes that draw with the device

A runtime that composes what the device draws on the same GPU, such as the [OpenXR runtime](../xr/openxr.md) of the system, and a plugin that records with the device, such as an upscaler, need two things of the device. Before the device exists, each names what the device must meet in a `gpu::DeviceRequest` of the `requests` of `gpu::DeviceOptions`: the name of its owner for the sentences of the errors, whether it is required, the oldest version of the graphics API that it takes, the adapter of DXGI that Direct3D draws on, the libraries that load before the device, and on Vulkan the extensions of the instance and of the device, the layers, the features as the structs of Vulkan that hold them and the calls of an owner that makes the instance and the device of Vulkan itself, and on WebGPU the features that the device asks of its adapter. A device that cannot meet a required request throws `std::runtime_error` with a sentence that names its owner, so the player tries the next graphics API of the app, and a device that cannot meet an optional request starts without any part of it and tells its owner why. Every device meets them through one list, so a version, an adapter or a maker of the objects of Vulkan that two requests give differently refuses the later one the same way on every graphics API.

Once the device exists, `getNativeHandles()` returns its objects as a `gpu::NativeHandles`, which the service `haylen.gpu.NativeInterop` of the plugin contract hands plugins of every language too through `getHandles`: the instance, the physical device, the device and the queue of Vulkan, the device and the queue of Direct3D, and the display, the configuration and the context of OpenGL with the window system that `gpu::Windowing` names. Its `adapter` names the GPU of the device, on which a producer makes the buffers of the [frames](#frames-of-buffers-of-the-platform) that the device imports: the LUID of the adapter of Windows on Direct3D and Vulkan, and the numbers of the DRM render node of Vulkan on Linux. A field that the graphics API does not have is 0.

```cpp
const haylen::gpu::NativeHandles handles = engine.getClient<haylen::gpu::NativeInteropClient>().getHandles();
if (handles.api == haylen::gpu::Api::Vulkan) {
    auto* device = reinterpret_cast<VkDevice>(handles.device);
}
```

A runtime wraps the device of a graphics API through the registry `gpu::Devices`, as the sections [writing a device](#writing-a-device) and [a device of a plugin](#a-device-of-a-plugin) show, and adds its request to the options before it makes the device under its wrapper.

### The creation of the device

The creation of the device is a stage of the process that plugins take part in through the registry `gpu::DeviceRequests`, which plugins of every language reach as the service `haylen.gpu.DeviceRequests` of the kernel. Before the player creates the device of each graphics API that it tries, it asks every requester, in the order they were added, for its request for that API, loads the libraries of the requests from the folders of the libraries of the app, and hands the device the requests with the options. A requester that asks nothing of an API answers nothing, and one whose request fails is left out with an error in the log. Once the device started or failed, the player tells each requester that asked something how it went, with `met`, `declined` or `failed` and the sentence that says why, so a plugin turns on its work only where the device met its request. A required request that an API cannot meet makes the player try the next API of the order of the app, and the requesters hear that API as `failed`.

```cpp
class UpscalerRequests final : public haylen::gpu::DeviceRequests::Requester {
  public:
    std::optional<haylen::gpu::DeviceRequest> request(haylen::gpu::Api api) override {
        if (api != haylen::gpu::Api::Vulkan) {
            return std::nullopt;
        }

        haylen::gpu::DeviceRequest asked{.owner = "The upscaler plugin", .required = false};
        asked.vulkan = haylen::gpu::DeviceRequest::Vulkan{.deviceExtensions = {"VK_KHR_push_descriptor"}};
        return asked;
    }

    void answer(haylen::gpu::Api api, Outcome outcome, const std::string& reason) override {
        enabled = outcome == Outcome::Met;
    }

    bool enabled = false;
};

haylen::gpu::DeviceRequests::add(std::make_shared<UpscalerRequests>(), plugin.getLifetime());
```

A plugin of C writes the items of its request, the libraries, the extensions, the layers, the structs of the features of Vulkan and the features of WebGPU, into the sink of `request` of its `haylen.gpu.DeviceRequester`, and a requester that makes the objects of Vulkan itself answers `createVulkanInstance`, `getVulkanPhysicalDevice` and `createVulkanDevice` with the structs of Vulkan that the device made, which hold the extensions, the layers and the features of every request. A request names the features of Vulkan by the structs that the device itself chains, the struct of each extension and `VkPhysicalDeviceVulkan12Features`, since Vulkan refuses a chain that names one feature twice, which the validation layers report. Scripts never ask, since the device starts before any script of the app runs.

### Native scopes

A plugin that brings an SDK of its own, such as an upscaler of a GPU maker, the draws of a middleware of interfaces or a pass of a runtime of XR, records commands of the graphics API itself inside the frame of the device. The call `getNativeImage(image)` returns the object of the graphics API behind an image of the device as a `gpu::Device::NativeImage`, with its native format and the state it rests in between the calls of the device, and `getNativeBuffer(buffer)` does the same for a buffer, with the bytes before the buffer in the native object that it shares. The state is a `VkImageLayout` on Vulkan and a `D3D12_RESOURCE_STATES` on Direct3D 12, and the other graphics APIs track how their objects are used themselves, so their states are 0.

A native scope hands the plugin the commands of the frame. Between passes, `beginNativeScope(uses)` ends what the device records, makes every write of the frame visible to the scope, moves each image and buffer of `uses`, a `gpu::Device::NativeUse`, into the state it asks for, and returns a `gpu::Device::NativeScope` with the object that records: the `VkCommandBuffer` of Vulkan, the `ID3D12GraphicsCommandList` of Direct3D 12, the `ID3D11DeviceContext` of Direct3D 11, the `id<MTLCommandBuffer>` of Metal and the `WGPUCommandEncoder` of WebGPU, while OpenGL, OpenGL ES and WebGL2 record through their context, which is current on the frame thread. The call `endNativeScope(left)` takes back the state that the plugin left each use in, names each use once in any order, makes the writes of the scope visible to what follows and returns every use to the state it rests in, so the device tracks its objects as before. Inside the pass that is open, such as the pass that the [frame composer](rendering.md) hands a frame source in `composite`, the scope names no uses and keeps the attachments of the pass: it also hands the encoder of the pass on Metal and WebGPU, the target of the pass, which is the `VkRenderPass` of Vulkan, 0 where its passes render dynamically, the render target view of the first color of Direct3D 12 and the framebuffer of OpenGL, and the native formats and the samples of the pass, so the plugin makes pipelines that draw into it. The pass then goes on as it began, with the viewport and the scissor over its attachments, the default stencil reference and blend color and no pipeline or bindings, so the next draw of the device applies its own. Every field of the scope is 0 where the frame records nothing, such as on a lost device or in a pass into a window that shows nothing, and the plugin then records nothing either.

```cpp
const haylen::gpu::Device::NativeImage color = device.getNativeImage(frameColor);
const std::array<haylen::gpu::Device::NativeUse, 1> uses{{{.image = frameColor, .state = VK_IMAGE_LAYOUT_GENERAL}}};
const haylen::gpu::Device::NativeScope scope = device.beginNativeScope(uses);
upscaler.dispatch(reinterpret_cast<VkCommandBuffer>(scope.commands), reinterpret_cast<VkImage>(color.handle));
device.endNativeScope(uses);
```

The rule class `FrameRules` refuses with the rule `NativeScope` a scope inside a scope, a bundle or a compute pass, uses inside a pass, an image or a buffer that the uses name twice or a use that names neither or both, an end that leaves out a use or names one that the scope did not use, and every call that records while a scope is open, a pass, a draw, a dispatch, a write, a copy, a readback, a debug group or the commit, since the commands belong to the scope. With validation on Direct3D 12, the debug layer checks that each resource is in the state that the end names, and Vulkan leaves the layouts to its validation layers. Plugins of every language reach the same calls through the service `haylen.gpu.NativeInterop` of the [plugin contract](../tools/contract.md), which names an image or a buffer by its id and answers a broken rule with `invalid` and an object that is gone with `stale`. The frame ends a scope of the service that a plugin left open as it failed, while C++ that calls `gpu::Device::beginNativeScope` itself, such as a port, ends its scope also when its commands fail. Each device brings a clear of an image with its own graphics API to the GPU tests, which run it in a native scope between two passes of the device and read the pixels back.

## Reading pixels and bytes back

`readBuffer(buffer, offset, size)` copies a range of a buffer that is a copy source, of whole words, into memory that the CPU reads, after the frame that wrote it was committed, and its `Readback` hands the bytes over as they are once the GPU finished the copy. `readImage(image, width, height, layout)` starts copying the first mip level and layer of a render target after the frame that drew it was committed, which is the first slice of a volume on every device. It copies a region of the width and height from the top row and the first column, so a reader of a few pixels, such as picking, copies only those, and every device refuses a region without a pixel or larger than the render target, and a render target of a depth format, whose values no layout of colors holds. It returns a `Readback`, whose `poll` gives nothing until the GPU finished the copy, then hands over the pixels in the `PixelLayout` that the read names, whatever the format, and gives nothing again after that. The layout `Rgba8` gives four bytes a pixel, red, green, blue and alpha, which clamp each channel to the range from 0 to 1. The layout `RgbaFloat` gives four floats of 32 bits a pixel in the same order and the byte order of the machine, which keep each channel as the format stores it, above 1, below 0, infinite or not a number, so a test reads the light of an `Rgba16Float` target before tone mapping. A channel that the format lacks reads as a sampler reads it, zero for a color and one for alpha. Every device returns the same `Readback`, `gpu::MappedReadback` of `engine/src/gpu/MappedReadback.hpp`, over a staging object of its graphics API, the `Staging` of its folder, which holds the copy and maps it once the GPU finished it, without waiting: a buffer in shared storage behind its command buffer on Metal, a staging resource behind an event query on Direct3D 11, a buffer of a readback heap behind the fence of the frame on Direct3D 12, a buffer behind its own fence on Vulkan, a pixel buffer behind a fence sync on OpenGL and a buffer that WebGPU maps. `MappedReadback` hands the rows of the mapping, which lie as far apart as the API stores them, to `gpu::PixelConverter::convertImage`, which writes either layout from every color format that renders, so the conversion is the same on every graphics API. The rows start with the top row on every device, since render targets keep their top row first, as textures do. A copy that the GPU never finishes, as on a lost device, makes `poll` throw `std::runtime_error` with one sentence on every device, which names the pixels of a render target or the bytes of a buffer and says to read again once the app has its new graphics device. The [rendering guide](rendering.md#reading-pixels-back) shows how each API copies.

## Frames in flight and lifetimes

The CPU records a frame while the GPU still draws the frames before it. Each device keeps a fixed number of frames in flight behind fences or semaphores, and the next frame waits only when that many frames are still on the GPU.

| Device | Frames in flight |
| --- | --- |
| Metal | 2 |
| Direct3D 12 | 2 |
| Direct3D 11 | 2 |
| Vulkan | 2 |
| OpenGL and OpenGL ES | 3 |
| WebGL2 | 3, read from the fence of each frame without waiting. |
| WebGPU | 2, counted through the callbacks of the work that its queue finished. |

A page may never wait for the GPU, so the WebGPU and WebGL2 devices cannot wait for their frames in flight as they open a frame. Instead `canTakeFrame()` answers `false` while the GPU still runs as many frames as the device keeps in flight, which WebGPU counts through the work that its queue finished and WebGL2 reads from the fence of its oldest frame without waiting, and the player plays no frame then, so the next frame that plays takes the time of the frames it skipped. Every other device waits for its frames itself and answers `true`, besides Metal for one refresh after [a late frame](#a-late-frame-on-metal). Without the bound, a page whose frames take the GPU longer than the processor takes to record them, such as a page of heavy offscreen passes on SwiftShader, would queue frames without end, and the GPU would still run them seconds after the page stopped asking. The engine tests play their frames the same way, through `test::EngineFixture`.

Two frames in flight keep the GPU drawing one frame while the CPU records the next, and a third would only let the input of a frame wait behind one more frame. Direct3D 11 waits for the frames in flight on a fence of Direct3D 11.4, which blocks the thread without spinning.

### Frame pacing

The input of a frame reaches the screen as soon as the display allows when the frame reads that input only once the display can take it. So every device waits for the display in `waitForDisplay`, and never inside a frame after its input, besides Metal, whose frames start at the refreshes of the display themselves. The platform calls it between frames, before it reads the events of the next frame: `Player::frame` ends with it, through `beforeInputSample` of the [presenter](rendering.md#presenters), on every platform layer, the main callbacks of SDL, the frame thread of Android and the worker of the web, since each of them reads the events of the next frame after the frame before returned. The wait covers every surface that the frames since the last wait presented, the window and the surfaces beyond it, and a frame that presented nothing leaves nothing to wait for. The readbacks that the engine starts once a frame committed come before the wait, and some devices record them into the next frame, so only a call inside a pass breaks the contract and throws `gpu::ContractError` with `Rule::PassOrder`. The tests `InputAgeTest` measure the age of a key on the display of the headless platform, one refresh for a frame that ends in time.

| Device | What `waitForDisplay` waits for |
| --- | --- |
| Metal | The slot of the next frame, once the GPU finished the frame before the last. The frames start at the refreshes of the display, so a frame rarely finds the three drawables of its layer taken, and the first of its passes into the window then waits for the next one. |
| Direct3D 12 and Direct3D 11 | The frame latency waitable object of every swapchain that presented, which DXGI signals once the swapchain can take a frame. The swapchains let one frame wait to be shown, the fewest that DXGI allows, and a wait ends after one second at most, the bound that the documentation of DXGI waits with. |
| Vulkan with `VK_KHR_present_id` and `VK_KHR_present_wait`, besides the swapchains that the library of Android paces | The display showing the frame that each swapchain with vsync presented before the last one, through `vkWaitForPresentKHR`, and the fence of the frame before the last, whose slot the next frame takes. A window system that holds the presents of a surface, such as a compositor whose outputs sleep, shows nothing while it holds them, so the wait ends after `gpu::Surface::kHeldPresentSeconds`, the time after which a window system counts as holding the frames of a surface. |
| Vulkan without them, and every swapchain that the library of Android paces | The fence of the frame before the last, whose slot the next frame takes. On Android the [Android Frame Pacing library](#paced-frames-on-android) then keeps the frames at the pace of the display. |
| OpenGL and OpenGL ES | The fence of the frame before the last, since OpenGL tells nothing of when a display shows a frame. |
| WebGL2 and WebGPU | Nothing. The browser paces the frames of a page by its animation frames, and a page may not wait for the GPU. |

#### A late frame on Metal

A frame that comes late would leave a mark on every frame after it. The frames start at the refreshes of the display, and the thread rests between the end of one and the start of the next. A late frame takes that rest away. The next frame then finds the three drawables of the layer taken, waits for the one that the display gives back at the next refresh, and ends only as the frame after it is due. That frame waits in turn, and so does every one after it, so the input of each shows one refresh later for as long as the page plays. On an iPhone 13 at 60 refreshes a second, one frame that came 20 ms late raised the age of the input on the screen from 37 to 49 ms for good. In that state, a frame waits longer for its drawable than the thread rested before it, and the GPU has nothing left to draw by the end of that wait. So the device compares the two, and after a few such frames in a row `canTakeFrame()` answers `false` for one refresh. The thread gets its rest back, the screen changes in that refresh too, since the display shows a drawable that waited, and the next frame takes the time of both refreshes. While the GPU is what is slow, the device leaves out no frame.

An app whose work on the processor takes about a whole refresh falls into that state by itself, and a refresh without a frame buys it nothing. So the device counts the frames until the late state comes back. When they are fewer than a second of them, the frame left out was no help, and the next one waits for a pause that doubles each time, while one that helped halves the pause again. Late frames also come close together, such as the first ones of an app or a scene, and there the frame left out is undone by the next late one and not by the work of the app. So an app whose thread waits and rests for more than three fifths of the time between its frames waits only an eighth of that pause, half a second after the first one, and its input is young again soon after the last late frame. An app with one late frame in every second gets its rest back each time, and an app with a busy processor keeps its pictures, all but about one in a hundred. `gpu::metal::DrawableBacklog` holds the rule and its bounds. The frame left out itself shows no gap, since the display still holds the drawable that waited. What it costs lies with the next late frame: the old state keeps one finished picture in store, which covers a frame that comes late, while an app whose input is young has none, so the picture before a late frame stays for one refresh more. With nine late frames in half a minute, an iPad 6 showed 10 refreshes without a new picture instead of 3, while the frames with old input fell from 72 to 2 percent. The times were measured at 60 refreshes a second, and no display of 120 has been measured.

#### Paced frames on Android

Android holds two images of a swapchain at once, the one that shows and the one that shows next, and names two as the least. With three images, a frame that keeps the GPU busy for about one refresh finds none free and waits, and the app falls to two pictures in three refreshes. With four, one for each frame in flight beside those two, no frame waits, but the queue of the window then fills with one more picture, and every input shows a refresh later.

So a Vulkan swapchain of Android takes both together: four images, and the Android Frame Pacing library, which presents each frame at the refresh that it aims at and keeps the queue short. The library paces every phone that it runs on, also one whose driver has `VK_KHR_present_wait`, and the device then asks for no present wait, since the library already decides when each frame shows. A swapchain that nothing paces takes three images: one of an app with `"framePacing": false`, one without vertical sync and one of a device that the library does not run on. A phone with an Adreno 610 and Android 10 played three pages of the test project three times each. The table holds the worst of the nine plays of each way, from an input to its picture as the median of a play, and a picture is late when it comes more than 25 milliseconds after the one before it:

| Swapchain | Frames a second | From an input to its picture | Late pictures |
| --- | --- | --- | --- |
| Three images | 59 | 51.6 ms | 23 of 880 |
| Three images with the library | 40 | 79.5 ms | 337 of 674 |
| Four images | 60 | 67.8 ms | 9 of 1007 |
| Four images with the library | 60 | 48.2 ms | 6 of 882 |

The library can also pick the pace by itself, and the engine turns that off. By itself it shows a frame only at every second refresh once a tenth of the frames of two seconds came late, and it goes back only after two seconds without a single late one. So one heavy moment left the pages after it at 30 frames a second, although they fit 60. The same phone played 180 pages of the test project one after the other, light and heavy ones, each for about two seconds:

| Way | Frames a second, mean of the pages | Pages at 30 or less | Pages between 31 and 55 |
| --- | --- | --- | --- |
| The library with a pace of its own | 53.6 | 29 | 18 |
| No library, three images | 57.2 | 0 | 30 |
| The library at every refresh, as the engine asks | 57.6 | 3 | 18 |

The three pages at 30 or less draw more than a refresh allows or compile their shaders for the first time. A finger that drags a list saw no difference, 54 to 57 ms from the finger to the picture both ways.

The driver of that phone has `VK_GOOGLE_display_timing` and no `VK_KHR_present_wait`. No phone with `VK_KHR_present_wait` was measured, so the table says nothing about one.

Three images hold the pace only by luck: other plays of one of these pages stayed at 40 frames a second from their start to their end.

The fourth image takes about 10 MB on a screen of 1080 by 2280 pixels. OpenGL ES shows its frames as soon as they are ready, for two reasons:

- EGL has no call for the number of images of a window, and the library makes a swapchain of three images slower, as the table shows.
- The version 2.1.3 of the library keeps a pointer to its first instance in a variable of the thread that swaps. Once an app let go of that instance and started another one, as it does when its window goes and comes back, the next swap on that thread calls freed memory and ends the app. Its Vulkan side keeps no such pointer.

#### Who paces the window, and the age of the input

A device whose graphics API offers the frames of the window itself paces the window through `paceWindow(framesPerSecond, due)`, which calls `due` on the frame thread whenever the window can take another frame and returns `true`, so the platform plays a frame at each call. Every device of the engine returns `false`, and the platform plays the frames at its own display links, frame callbacks or animation frames, while a device of a plugin or a port may pace the window by what its graphics API offers. An empty `due` stops the pacing, as for a window that shows nothing.

The moment the wait ends is the moment the next frame reads its input, and on Metal the refresh at which the frame starts, right after the platform read its events. So a device whose graphics API reports when the display showed a frame measures the age of that input on the screen, which `getInputAge` gives for the window and [`debug.stats`](../lua-api/debug.md#debugstats) shows as `frame.inputAge`:

| Device | When the display showed a frame |
| --- | --- |
| Metal | The `presentedTime` of the drawable of the window, which its presented handler reads. The drawables of the simulators have no presented handler, so the age is unknown there. |
| Direct3D 12 and Direct3D 11 | The `SyncQPCTime` of the frame statistics of DXGI, for the present whose count they name. |
| Vulkan with `VK_GOOGLE_display_timing` on Linux and Android | The `actualPresentTime` of the past presentation timing of the swapchain, on the monotonic clock. |
| OpenGL, OpenGL ES, WebGL2, WebGPU and Vulkan without it | Unknown, so the age is unknown too. |

The null device counts the waits, and how many of them followed frames that presented, for the engine tests, and takes the age of the input that a test sets with `setInputAge`. The GPU tests measure the age of the input in frames on every device that waits: frames whose GPU work takes far longer than their recording on the CPU present a surface, and once the wait after a frame returns, the GPU finished the frame before it.

`destroy` never frees an object that a frame on the GPU may still use, and never allocates. Metal, Direct3D 12 and Vulkan keep it in the shared `gpu::RetireQueue` of `engine/src/gpu/RetireQueue.hpp` until the frames that may use it finished, and WebGPU keeps it there until its frame is submitted, since WebGPU keeps alive what submitted commands use. Every object that such a device makes holds its room in the queue from the moment it is made, so its destroy only moves it into that room, and each device names its own entry and how it releases one. Direct3D 11 and OpenGL hand it to their API, which keeps it alive while queued commands use it. The engine itself destroys objects only between frames, through the graveyard of `graphics::Device`, and only on the frame thread.

## Memory held for later

A device keeps some memory for the frames to come, so a frame like the one before it allocates nothing. Metal, Direct3D 12 and Vulkan write uniforms and the bytes of copies into the shared `gpu::FrameArena` of `engine/src/gpu/FrameArena.hpp`, which gives each frame in flight chunks of its own that stay mapped and that the frame writes again from their start once the GPU finished their earlier use, with a chunk of its own for a write larger than a chunk, such as a whole atlas of glyphs, whose size rounds up to a power of two so a write that grows a little in every frame seldom needs another one, and which stays with its frame too, while each device makes and releases the chunks on its graphics API. The other devices keep the form that their graphics API asks for: Direct3D 11 hands the driver a buffer that it renames on every discard, OpenGL and OpenGL ES write a region of one buffer for each frame in flight through a mapping that each frame opens where the context has no persistent mapping, and WebGPU and WebGL2 hand their bytes to the browser, whose queue writes and buffer writes stage them. Its upload memory grows to the largest frame, and the memory allocator of Vulkan keeps an empty block of each memory type after its objects are gone. After a burst of loads, such as a scene that loads its art and then lets it go, that memory would stay with the app. `getSpareBytes()` tells how many bytes the device holds for later beyond what its objects take, and `trim()` gives them back to the system.

The Vulkan device places its buffers and images in blocks of memory, and an object that fills a large part of a block gets memory of its own. The size of the blocks follows the memory of the device: a sixty-fourth of what the system lets the app take, which `VK_EXT_memory_budget` tells where the driver has it, between 16 MB and 256 MB. So a phone, whose apps share one memory with the system, keeps little of it in blocks that are half empty.

A trim runs outside a pass and never waits for the GPU. What the GPU finished with goes at once. The upload memory of a frame in flight goes when that frame finished, as the device starts its next frame there. Between frames, once every frame finished, the objects destroyed since the last frame go at once too, so a trim in the background, where no frame runs, gives everything back.

| Device | What `trim` gives back |
| --- | --- |
| Metal | The objects that the finished frames released, and the upload chunks that the last frame of each slot left empty. Metal frees every object that the device releases. |
| Direct3D 12 | The objects that the finished frames released, the upload chunks that the last frame of each slot left empty, and the blocks of small buffers that hold no buffer. |
| Direct3D 11 | The memory that the driver keeps for the device, such as the copies of the dynamic buffers it hands out, through `IDXGIDevice3::Trim`, after the context let go of every bound object. The rings of the device keep their size. |
| Vulkan | The objects that the finished frames released, the staging and uniform chunks that the last frame of each slot left empty, and the empty memory blocks of the Vulkan Memory Allocator, through `vmaFreeEmptyBlocks` of the [patch](../tools/build.md#vulkan-memory-allocator-empty-blockspatch). |
| OpenGL and OpenGL ES | The upload ring down to what the last frame of each region wrote. OpenGL frees every object that the device deletes. |
| WebGL2 | Nothing, since every upload goes to the browser without a ring of the device. |
| WebGPU | The chunks of the uniform ring that the last frame did not reach, with their bind groups, and those of the ring that carries the writes into dynamic buffers. The browser holds every other upload. |

The engine trims in two moments. `graphics::Device::followSpareMemory`, which runs at the end of every frame, trims once the device held more spare bytes than the last trim left it in every frame of `graphics::Device::kTrimDelay`, two seconds. So what a burst left behind goes back, also while a video goes on uploading its frames, and a frame that draws what the frame before drew trims nothing and allocates nothing. Memory that comes back right after a trim is what the frames take in turns, so each trim in a row waits twice as long as the one before, up to `graphics::Device::kLongestTrimDelay`. On Vulkan the spare bytes also count the free room of the memory blocks that hold objects, which only the objects themselves give back. A low memory warning of the system trims at once, after `assets.releaseUnused` and the listeners of `appLowMemory` released what they could. An app trims on its own with [`graphics.trim`](../lua-api/graphics.md#graphicstrim), such as after it left a level, and [`debug.stats`](../lua-api/debug.md#debugstats) reports the spare bytes as `memory.gpuSpare`.

## What stays after a screen

An app that went through hundreds of screens holds what its last screens use, and what the engine keeps of the others has a limit:

| What | Limit | When it leaves |
| --- | --- | --- |
| The pages of the glyphs of every font | A sixty-fourth of the memory of the device, from 32 MB to 256 MB | The page used longest ago gives its room to the new glyphs. |
| The buffers that drew new glyphs | The largest glyph drawn | After 120 frames without a new glyph. |
| The layouts of plain text of a font | 512 texts and 131,072 glyphs | The text used longest ago gives its place to the new one. |
| The rasters of vector images | 8 pages of 1024 by 1024 pixels | The page drawn longest ago starts over for the new raster. A page beyond them, or of a raster larger than a page, leaves after 600 frames without a draw. |
| The pictures of the UI that nothing shows | 64 MB | The ones shown longest ago leave, once a second. |
| The images that the passes of a frame shared | 32 MB | After 120 frames without a pass that needs their size and format. |
| The pipelines of the shaders of materials | A sixteenth of the memory of the device, at 640 KB for each | Once a minute, those that no draw asked for in the last one. |
| The levels of streamed textures and meshes | 256 MB, or the budget of the app | The ones that the frames ask for least. |
| The memory of the GPU device for later | What the steady frames take | 2 seconds after the frames stopped taking it. |

An asset is in none of these rows, since the engine keeps only weak references and frees it with its last holder. On a [warning of low memory](../core/lifecycle.md) the pages of glyphs and of vector images, the pictures of the UI, the images of passes, the levels of the textures that stream and the memory for later leave at once where the last frames did not use them, and the pipelines where no draw asked for them in the last minute.

## Surfaces

The platform layer hands a device a `gpu::Surface`: the kind of window, its native handles, its `gpu::Surface::Size`, the sample count, whether vertical sync is on and whether the window is transparent. A device made without a surface draws offscreen only, which the GPU tests use. The sample count is the one that the app asks for, and a device draws the window with the most samples that both the color and the depth of its swapchain take up to that count, so no graphics API fails for it. The class `WindowSamples` of `engine/src/gpu/` chooses it for every device, and the log says a lower count once with both numbers. A window of OpenGL takes its samples before the device exists, so the platform lowers them there as it opens the window.

The size holds the drawable that the swapchain passes draw into and the window that shows it, both in pixels. They differ while the app [caps its pixel density](rendering.md#pixel-density) on a denser display, and then the drawable is smaller and is stretched over the window with a linear filter:

| Device | How a smaller drawable fills its window |
| --- | --- |
| Metal | The drawable of the `CAMetalLayer` takes the size of the drawable, and the layer stretches it over its bounds. |
| Direct3D 12 and Direct3D 11 | The buffers of the swapchain take the size of the drawable, which DXGI stretches over the window, and the visual of a transparent window scales them in DirectComposition. |
| Vulkan | The passes draw into an image of the size of the drawable for each image of the swapchain, which the frame copies into that image with `vkCmdBlitImage` and a linear filter, since the surface of a window of Windows, X11 or Wayland fixes the size of its images. A surface that takes no copies into its images throws `std::runtime_error`. |
| OpenGL, OpenGL ES and WebGL2 | The passes draw into a framebuffer of the size of the drawable, with the samples of the window, which the device draws over the default framebuffer of the window before it swaps it, since a blit cannot scale into a multisampled framebuffer. |
| WebGPU | The canvas takes the size of the drawable, and the browser stretches it over the box of the canvas as it composes the page. |

A platform whose window takes buffers of the size of the drawable, such as the native window of Android, reports the drawable as the window, so no device scales there. The null device checks that a window is never smaller than its drawable and keeps the size it got last.

| Kind | Handles | Devices |
| --- | --- | --- |
| `MetalLayer` | A `CAMetalLayer` | Metal |
| `Win32` | An `HWND` and the `HINSTANCE` | Direct3D 12, Direct3D 11 and Vulkan |
| `Xlib` | An X11 `Window` and its `Display` | Vulkan |
| `Wayland` | A `wl_surface` and its `wl_display` | Vulkan |
| `Android` | An `ANativeWindow` | Vulkan |
| `WebCanvas` | The selector of the canvas | WebGPU |
| `Gl` | A `gpu::GlContext` that owns the drawable | OpenGL, OpenGL ES and WebGL2 |
| `Port` | Handles that only the device of a port reads | The device of a [port](../platform/ports.md) |

The surface changes while the app runs, and the device keeps every object it made through each change:

- `resizeSurface(size)` follows a new size of the drawable and of its window from the next frame. The player resizes the device to the surface of `haylen.platform.Window` whenever the window reports the event `resized` or changes its pixel density cap, before the app hears it, and hands a device only a drawable with an area. A window without one, such as a canvas that its page hides with `display: none`, leaves the device with the last surface, the engine draws no frame and lays nothing out until the window has an area again, and a page whose canvas has none at the start holds the start until it shows. The null device refuses a surface without area, so a platform that hands one over fails in the engine tests.
- `setVsync(enabled)` turns the wait for the refresh of the display on or off from the next frame, for the window and every surface beyond it, since one surface that waits would hold back the others. A Vulkan swapchain is made again with another present mode, and the other devices change the interval of their presents. The [table of capabilities](#capability-matrix) says which graphics APIs always wait.
- `detachSurface` lets go of the window when the platform has none, such as an Android app in the background, and `attachSurface` takes the new window when it comes back.
- A swapchain that its API reports out of date or suboptimal is made again before the next frame.

A device may also draw into surfaces beyond the window, such as the windows of the outputs of an app on other displays. `addSurface(surface)` makes a swapchain on another surface, with the color format, the samples and the depth and stencil of the swapchain of the window, so the swapchain pipelines draw into it too, and returns its number from 1. A device without a window, such as the device of an app that only a display of a plugin shows, takes the color format of the first surface it adds, and the window that comes later takes that format where its surface offers it. A swapchain pass names that number in the field `surface` of its `PassDesc`, where 0 is the window. `resizeSurface(surface, size)` follows its drawable, `removeSurface(surface)` lets it go once the frames in flight finished with it, and `commit` presents every surface that a pass drew into. Every device draws into several surfaces. Metal makes another drawable of each `CAMetalLayer`. Vulkan makes another `VkSurfaceKHR` and swapchain on the same device and queue, checks that the queue presents to the new surface, and submits each frame once, waiting for the image of every swapchain it draws into and presenting each one. Direct3D 11 and Direct3D 12 make another flip model swapchain of DXGI on the new window, and Direct3D 12 keeps the views of its buffers in its heaps while the surface lives. OpenGL and OpenGL ES take a surface of the kind `Gl` whose `gpu::GlContext` is another drawable of the context of the window, such as the context of the window drawing into the window of the output through SDL or another window surface of the same EGL context on Android, so every object of the context serves every surface, and the device makes the drawable current for the passes that draw into it and swaps it once a pass into another drawable leaves it, or at the commit. Some drivers, such as the software rasterizer of Mesa, keep the back buffer of a drawable only while it is current, so a drawable that waited for the commit would show nothing. WebGPU configures another canvas of the page with the same device. A WebGL2 context belongs to its one canvas and shares nothing with another context, so the web platform shows outputs only through WebGPU. A device whose surface cannot take the format of the other surfaces, or whose queue cannot present to it, throws `std::runtime_error`, which ends an output as `unsupported`. Windows gives a process that a service or a remote shell starts no desktop to show a window on, and no graphics API makes a swapchain there, so Direct3D and Vulkan throw `std::runtime_error` with the sentence that the process has no desktop, which `gpu::Desktop` of `engine/src/gpu/Desktop.hpp` reads from the window station of the process, and the GPU tests of swapchains skip with that sentence. So on every device the swapchain passes of a frame into one surface follow one another, with offscreen passes allowed between them. The null device checks that a pass names a surface it has and that the passes into one surface follow one another, and the GPU tests draw into surfaces beyond the window on every device whose machine gives them one: a `CAMetalLayer` on Apple platforms, a hidden window on Windows, a window of X11 on Linux while a display server runs, a canvas of the page on the web, and another drawable of the offscreen context of OpenGL.

## Presents with the window

A frame that moves something of the window, such as a native view of a GUI, calls `presentWithWindow` before `commit`, so the frame of the GPU shows together with the changes that the platform made to the window in the same frame. Metal presents the drawables of that frame in the transaction of Core Animation of the main thread, through `presentsWithTransaction` of each `CAMetalLayer`: the commit waits until the GPU scheduled the commands of the frame, which takes far less than drawing them, and presents each drawable then, while every other frame presents as soon as the GPU drew it. A page shows a frame of WebGPU or WebGL2 with the changes of the document that the same task made, so it presents with the window already. The swapchain of Vulkan and the swap of the window surface of EGL join no transaction of the window, so a platform that offers its transactions hands the device a `gpu::WindowTransactions` in `transactions` of the surface, as Android does from Android 14 on. The device of Vulkan then draws such a frame into one of three images in the hardware buffers of the platform, of the size, turns and formats of the images of the swapchain, and hands the window the buffer with the fence that its submission signals, which the window shows over the surface in the transaction that moves the native views. The next frame that moves nothing presents through the swapchain again, which hides that buffer in the frame that it shows, and a frame waits until the window showed the frame before it and let go of the image it draws into, as the acquire of a swapchain waits. A GPU without the extensions of those buffers, `VK_ANDROID_external_memory_android_hardware_buffer`, `VK_EXT_queue_family_foreign` and `VK_KHR_external_semaphore_fd`, and a swapchain format that no hardware buffer holds present every frame through the swapchain. The device of OpenGL ES draws such a frame into one of three renderbuffers whose storage an image of EGL takes from a hardware buffer of the size of the drawable of the window, through a multisampled framebuffer that resolves into the buffer when the window has samples, and hands the window the buffer with the native fence of EGL that signals once the GPU drew it, while the GPU waits for the fence with which the window let go of a buffer before it draws into it. The compositor shows the first row of a buffer at the top, so the passes into such a frame keep the first row at the top, as the passes into render targets do. A context without `GL_OES_EGL_image` and a display of EGL without `EGL_ANDROID_get_native_client_buffer`, `EGL_ANDROID_image_native_buffer`, `EGL_KHR_image_base`, `EGL_ANDROID_native_fence_sync` and `EGL_KHR_wait_sync` present every frame through the swap. Direct3D, and OpenGL on the desktops, hand their frames to the window system through presents that join no transaction of the window, so they present as always. The null device records the request in `withWindow` of the record of the frame, which the engine tests read.

A transparent window composites the alpha of its pixels as premultiplied where the platform allows it: through the `opaque` property of the layer on Apple platforms, DirectComposition on Windows with Direct3D, the composite alpha of the Vulkan surface and the alpha mode of the WebGPU canvas.

On Windows a platform that stacks the frames of the app with visuals of its own, such as the native views of plugins over and under the app, hands Direct3D 11 or Direct3D 12 a surface of the kind `DirectComposition`: an `IDCompositionVisual` in `layer`, the `IDCompositionDevice2` that made it in `display` and the `HWND` whose composition shows it in `window`. The device makes a swapchain for composition with `CreateSwapChainForComposition`, sets it as the content of the visual, scales the visual from the drawable to the window and commits what it changed through that device, so the platform places the visual through the visual it adds it to. Such a swapchain never tears, as every swapchain for composition, and takes the alpha of a transparent surface as premultiplied. Vulkan and OpenGL draw into no visual and throw `std::runtime_error` for such a surface.

### The depth of the window

A window carries a color alone by default. The renderers of the engine draw with depth only into images of their own, so a depth and a stencil in the pass of the window would be work that no draw reads: on the Adreno 610 of a phone with a screen of 1080 by 2280 pixels they cost 0.65 ms of an empty pass, 0.14 ms under transparent layers and 0.2 to 0.3 ms under text.

A plugin that draws with depth has two ways:

- **An image of its own.** It draws into a render target with a depth and shows the color, as a view of 3D does. This works in every app.
- **Straight into the window.** The app sets `window.depthStencil` to `true` in [`haylen.json`](../reference/haylen-json.md), and every swapchain of the device carries a depth and a stencil from its first frame on, so nothing is made again while the app runs.

The capability `windowDepth` tells which one a device has. A pipeline that tests the depth or the stencil of a window without them is refused as it is made, with a sentence that names the pipeline and the key. OpenGL draws into the window as the system made it, which holds a depth either way, and it follows the same rule, so a plugin behaves alike on every graphics API.

### Extended range

A device made with `extendedRange` in its `gpu::DeviceOptions` makes swapchains of extended range, so a display of high dynamic range shows light brighter than the white of standard content, such as the sun or a glowing sign. The player sets it for an app whose `window.dynamicRange` of `haylen.json` is `"extended"`. Its pixels are half floats of `Rgba16Float` that hold the colors of sRGB with the curve of sRGB continued past 1, and 1 is the white of standard content. So a renderer that draws standard content draws the same values as on a swapchain of standard range, and only values above 1 reach the brighter light of the display. The device settles the range when it is made, since every swapchain pipeline takes the color format of the swapchain, and every surface that it draws into, the window and the surfaces that `addSurface` makes, takes that range. A screen whose canvases read what lies under them, such as glass, draws into an image of half floats on such a device, so the light above white reaches the swapchain, and the tone mappings of the 3D views on the screen map their light to the headroom of the display of the window. The method `getDynamicRange()` returns `{extended, missing}`: whether the swapchains hold the extended range, and the sentence that says why the device makes no swapchain of extended range on this system, empty where it makes one.

| Device | Extended range |
| --- | --- |
| Metal | Yes, besides tvOS, whose `CAMetalLayer` offers no extended range, so a TV shows the standard range and `missing` says so. The layer takes `MTLPixelFormatRGBA16Float`, the color space `kCGColorSpaceExtendedSRGB` and `wantsExtendedDynamicRangeContent`, so the system shows the light above 1 on every display that has the headroom for it. |
| Vulkan | Where the loader offers the extension `VK_EXT_swapchain_colorspace` and the surface offers half floats of `VK_FORMAT_R16G16B16A16_SFLOAT` in `VK_COLOR_SPACE_EXTENDED_SRGB_NONLINEAR_EXT`, as Android does on displays of high dynamic range. Otherwise the swapchains take the standard format and `missing` says which of the two the system lacks. |
| WebGPU | Where the browser takes the extended tone mapping of canvases. The canvas takes `rgba16float` with the tone mapping `extended` in the color space `srgb`, and the device reads the configuration of the canvas back, so a browser that ignores the tone mapping shows standard range and `missing` says so. |
| Direct3D 12 and Direct3D 11 | Yes. Windows shows light above white only from swapchains of linear light, so the passes into the swapchain draw extended sRGB into an image of `Rgba16Float`, and a pass of the device, `direct3d::ExtendedRange`, shows that image on a swapchain of `DXGI_FORMAT_R16G16B16A16_FLOAT` in the color space `DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709`, where 1 is 80 nits. It takes the curve of sRGB off each pixel and scales it by the SDR white that the settings of Windows give the monitor of the window over 80 nits, so standard content keeps its white, and it reads that white again when the window moves to another monitor and when the display information of the window tells through `AdvancedColorInfoChanged` that the advanced color of its monitor changed, which Windows tells a desktop app from Windows 11 22H2. The device asks the driver through a small swapchain for composition when it is made, and a driver that shows no swapchain in that color space leaves the device in standard range, with `missing` that says so. |
| OpenGL, OpenGL ES and WebGL2 | No. These APIs offer no swapchain of extended range that every driver takes. |
| Null | Yes. The null device takes the range that its options ask for, since it shows nothing. |

### Display P3

A device made with `displayP3` in its `gpu::DeviceOptions` shows the window in the colors of Display P3 where the platform offers it, so a display of wide gamut shows the deep reds and greens that sRGB cannot hold. The player sets it for an app whose `window.colorSpace` of `haylen.json` is `"displayP3"`. The renderers keep drawing in the colors of sRGB, and a color outside the gamut of sRGB is a value of extended sRGB, below 0 or above 1 in one of its channels, so a device of extended range already holds every color of Display P3 and shows it. A device of standard range shows Display P3 through a swapchain whose pixels hold the encoded colors of Display P3, so the frame composer draws the screen into an image of half floats and converts it into Display P3 in the copy into the swapchain, which costs that image and one copy of the screen. The 3D renderer fits the light of the views on the screen into the gamut of Display P3 instead of the gamut of sRGB once the device shows it. The method `getGamut()` returns `{displayP3, missing}`: whether the window shows the colors of Display P3, and the sentence that says why it does not on this system, empty where it does or where the app did not ask for it.

| Device | Display P3 |
| --- | --- |
| Metal | Yes. The `CAMetalLayer` takes the color space `kCGColorSpaceDisplayP3` in standard range, in place of the `kCGColorSpaceSRGB` that it names for every other app, so a color of the app always looks like the same color of a native view, and the extended range of `kCGColorSpaceExtendedSRGB` holds every color of Display P3. |
| Vulkan | Where the loader offers the extension `VK_EXT_swapchain_colorspace` and the surface offers an 8-bit format in `VK_COLOR_SPACE_DISPLAY_P3_NONLINEAR_EXT`, as Android does on displays of wide gamut, or in extended range. Otherwise `missing` says what the system lacks. |
| WebGPU | Where the browser takes the color space `display-p3` of canvases, which the device reads back from the configuration of the canvas, or in extended range. |
| WebGL2 | Where the browser takes `drawingBufferColorSpace` of `display-p3` on the canvas. |
| OpenGL ES on Android | Where EGL offers `EGL_EXT_gl_colorspace_display_p3_passthrough`, whose window surface shows the encoded colors of Display P3. |
| OpenGL on desktops | No. The contexts of the desktops make no drawable of Display P3. |
| Direct3D 12 and Direct3D 11 | Only in extended range, since Windows shows colors outside sRGB only through a swapchain of linear light. In standard range `missing` says to set `window.dynamicRange` to `"extended"`. |
| Null | Yes. The null device takes the colors that its options ask for, since it shows nothing. |

## Lost devices

A device is lost when the GPU resets or is removed, when its driver fails or updates, when the system revokes the GPU, or when an OpenGL or WebGL context is lost. `isLost` then answers `true`, and the device stops waiting for the GPU and recording work. Every device acts the same way from then on, wherever the loss found it: each `make` returns a handle of its own that names nothing on the lost device, under which the device that replaces it makes the object, each import returns such a handle too, `destroy` ignores them, the writes, copies, passes, draws and debug groups do nothing, `commit` ends the frame wherever it stood, inside a pass or a debug group as well, and a read returns a `Readback` whose `poll` fails with the sentence of a copy that the GPU never finished, so the frame thread meets no exception until the player replaces the device. A driver that failed may also never tell. After a GPU hung, a command buffer of Metal can stay scheduled for good, without an error, while a new queue works at once. So no device waits for its GPU without a bound: a GPU that finishes none of the work that the device waits for within `Device::kSilenceLimit`, 10 seconds, loses the device. A driver that draws on the processor, such as WARP of Windows, shares it with everything else that the machine runs, so there the limit is `Device::kProcessorSilenceLimit`, 10 minutes. The GPU of such a device may still work and read its memory, so nobody destroys the device: `finish` lets go of its windows and its threads and answers `false`, and `gpu::DeviceOwner`, which owns every device that draws, keeps the device until the process ends. Only the time in which the app runs counts, so a debugger that halts it, a system that suspends it or a machine that sleeps loses nothing, and neither does a capture of Metal that takes long. On Metal every error of a command buffer loses the device too, since the images and the buffers that the failed work writes hold nothing that the app can go on with, except the refusal of work in the background, which never started. The class `gpu::metal::CommandFailure` lists every error with its reason. A window can also stop getting images to draw into, since the system may never give back the ones of a layer whose frames failed. A layer without a free image hands one out late, after its limit of a second, so the Metal device takes the length of the wait as the sign and is lost once the layer held its images back for the limit while the GPU had nothing left to do and a display showed the window. When the player readies what the new device draws through, the window asks the layer for all of its images but the one that the display may show. One that does not hand them out at once leaves the window for a new layer, while after any other loss the new device draws into the layer of the one before. `gpu::NullDevice::lose` loses the null device the same way for the engine tests, and `fallSilent` lets its GPU finish no more frames. The player checks it at the start of every frame on every platform, logs which API stopped and makes a new device through the same API, on a new context for OpenGL and OpenGL ES and on the restored context of the canvas for WebGL2, and the app [goes on with it](#the-app-goes-on). An EGL context of Android that reports itself lost counts that loss through `getLossCount` of `gpu::GlContext`, so the OpenGL ES device that draws through it reports itself lost. A replacement that cannot start gives way to the next API of the order, so a Vulkan device that cannot start again gives way to OpenGL ES. A replacement that is lost within `GraphicsStartup::kRepeatedLoss`, one minute from its first frame, or from its start while it showed none, shows a GPU that keeps no device for the app, so the player ends the app through `Player::fail`, whose reason reaches the log and the web page, and a window of the desktop closes with the exit status 1. One that is lost later met a new loss, and another device replaces it. No API that starts for the next app ends the app the same way. The class `platform::GraphicsStartup` holds these rules for every platform layer, and its tests drive it with a window and devices of the graphics APIs that record what it asks for. A lost surface is not a lost device: the platform calls `detachSurface` and `attachSurface` and the app goes on.

A page gets its WebGL2 context back from the browser instead of making another one, since a browser keeps one context for each canvas and answers that context, still lost, to every later request. The engine side of the web runtime, `HaylenContextLoss` in `haylen-runtime.js`, calls `preventDefault` on the event `webglcontextlost` of the canvas, on the page and on the `OffscreenCanvas` of the Worker mode alike, which lets the browser restore the context, and the browser then fires `webglcontextrestored`. The platform layer of SDL and the worker layer log that the app waits for the browser, and the device that replaces the lost one waits frame after frame while the `isContextLost` of `haylen.platform.Window` answers `true`, as a WebGPU device waits for its adapter. Once the browser restored the context, the class `platform::web::GlContextLoss` enables the extensions of the context again, which a restored context forgets, and the new device starts on it. The runtime also counts the losses that reach each canvas, which `gpu::GlContext::getLossCount` hands the OpenGL device. A device whose context counted a loss since it made its objects is lost, so a loss that the browser restored before a frame of the app ran, as in a page whose frames stopped in the background, gives the app a new device too, and the layers look for a loss at every refresh before the device answers whether it takes a frame, since the frames that the old device left in flight on that context never end. The restored context keeps none of the objects of the old device, and it refuses a delete of one of them with an error that the new device would read as its own, so a lost OpenGL device leaves its objects to the context and calls no function of OpenGL to delete them, as it ends or as the renderer destroys them. A browser that never restores the context leaves the app waiting, since only the browser decides when a context comes back. A lost WebGPU device gives way to a new device of the adapter, which needs no event of the page.

### The app goes on

The app keeps running on the device that replaces the lost one, with its scripts, its scenes and everything it computed on the CPU, and the apps that it [embeds](../platform/embedded-apps.md) go on the same way. It plays no frame until the new device starts.

The picture stands still while the app waits, so the input of that time is not kept: a click, a key or a finger over it never acts on a screen that the person did not see. What the person held when the device was lost lets go before the app waits. The app hears its keys and mouse buttons go up, its fingers cancelled and the pointer leave the window, nothing of the UI clicks, and a button of a gamepad that is still down counts again once it was let go. A text field that edits goes on with the text it had, which the native field takes again. The news of the system and of the window, such as a pause, the focus, a display, a link or a request to quit, wait and reach the app in their order before its next frame. Only the last of several sizes or places of the window counts.

The log tells each step with its time: why the device was lost, how long the app was without one, how many assets it loads again, and that it goes on with what came back empty. An app that still stands still after a few seconds says in the log what it waits for, with the path of an asset.

The engine brings back what the GPU held:

| What | How it comes back |
| --- | --- |
| Textures, models and other assets of files | From their files before the next frame. An asset whose file has to download comes back once it arrived, and the event names its textures. |
| Textures and immutable buffers that the app made from its own data | From a copy of the data, which a worker compressed when they were made. |
| Meshes | From a copy of their bytes, and a dynamic mesh with its last update. |
| Fonts, the shapes and the gradients of the UI, the frame of a video, the terrain and its weights | From what the CPU keeps of them. |
| Programs and pipelines | From the shader packages. |
| The GUIs of a [surface](../lua-api/ui.md#uinewsurfaceoptions) | The UI draws them again in the next frame that shows the surface. |
| Dynamic textures, storage textures, textures that [compressed](rendering.md#compressing-textures-while-the-app-runs) while the app ran, render targets and dynamic buffers | Empty, with the same size and the same handle. |
| The states of a [simulation](../lua-api/graphics.md#texturesimulation) | At zero, as a new simulation starts. |
| Particles that the GPU simulates | Their emitters go on and start without particles. |
| Views of 3D | They draw again what the GPU held, such as shadows, reflections of the sky and the records of the instances. Effects that gather frames start over, and the automatic exposure measures the light anew. |
| Captures and picks of 3D that wait | They draw again and answer later. |

Then `graphics::Device::GraphicsRestored`, the event `graphicsRestored` in Lua, names the textures, the render targets and the buffers that are empty, so the app writes or draws its own again. The lists leave out what the engine draws again by itself, and a plugin leaves out its own objects with the option `announcesLoss = false` that they are made with. A plugin that reaches the engine through the [plugin contract](../tools/contract.md) sets `quietLoss` for the same, listens to `GraphicsRestored` through `haylen.core.Events` and asks `describe` of `haylen.graphics.Textures` or `haylen.graphics.RenderTargets` whether its object is `emptied`, as [textures of plugins](rendering.md#textures-of-plugins-of-any-language) shows. An app that draws them in every frame has nothing to do. The faces of a sky that `captureSky` drew are such textures too, so the app captures that sky again. A transition between scenes that shows an image of the scene before shows it empty until the next scene shows alone. The picture of a paused embedded app is empty until that app goes on.

```lua
local events = require('haylen.events')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')

local Badge = {target = graphics.newRenderTarget(256, 256)}

function Badge.draw()
    graphics2d.beginTarget(Badge.target)
    graphics2d.drawCircle(128, 128, 96, '#FF2E7D32')
end

events.on('graphicsRestored', function(restored)
    for _, target in ipairs(restored.renderTargets) do
        if target == Badge.target then
            Badge.draw()
        end
    end
end)
```

The copies cost memory, which `memory.copies` of [`debug.stats()`](../lua-api/debug.md#debugstats) shows. The option `keepContent = false` of [`graphics.newTexture`](../lua-api/graphics.md#graphicsnewtexturewidth-height-options), [`graphics.newBuffer`](../lua-api/graphics.md#graphicsnewbuffersize-options) and [`graphics3d.newMesh`](../lua-api/graphics3d.md#graphics3dnewmeshoptions) keeps none, and the event then names the texture or the buffer too.

### Another graphics API

An object belongs to the features and the formats of the GPU that it was made for. So an app starts again when another GPU or another graphics API takes the place of the lost one, such as OpenGL ES after a Vulkan device that cannot start again, or WebGL2 on a page whose browser gives WebGPU no more. It also starts again when the same GPU comes back with other capabilities, such as after an update of its driver.

The new start is a restart of the app with a fresh script state, so what the app holds in memory is gone and what it saved is there. The app hears of it before: `graphics::Device::GraphicsChanged`, the event `graphicsChanged` in Lua, names the graphics API that the app starts on. The app starts again right after its listeners ran, and then stops as at any restart, with the event `appStopping`, the preferences and the resume state written. So an app that wants the person back in the same place saves it in the listener:

```lua
local events = require('haylen.events')
local storage = require('haylen.storage')

local Place = {level = 'harbor', coins = 12}

events.on('graphicsChanged', function(changed)
    print('The app goes on with ' .. changed.api .. '.')
    storage.writeSlot('place', Place)
end)
```

A page opens every graphics API in a canvas of its own, since a canvas that gave one context gives no other. So the page puts a new canvas in the place of the one before, with its attributes, its style and its focus, before the next API opens. A page that opens no graphics API at all shows its splash again with the reason and a button that loads the page anew.

A renderer of a plugin that makes its objects through the `make` calls of `graphics::Device` gets them back under [the handles they had](#objects-that-come-back). One that writes into them only once, such as a table that it computed, follows the device with `graphics::Device::follow` and writes them again in `refill`, and one that made objects on the `gpu::Device` by itself lets go of them in `released` and makes them again in `restored`:

```cpp
device.follow({.refill = [this] { writeNoise(); }}, getLifetime());
```

## Storage buffers

A storage buffer is a buffer that a program reads as an array of records, as large as the device allows, where a uniform block holds a few kilobytes. The renderers keep in storage buffers what grows with the scene, such as the lights of a view and the records of the instances of a draw. Render programs read storage buffers and never write them, so every graphics API reads them the same way and no draw waits for another, while [compute programs](#compute) also write the storage buffers that they declare writable.

A program declares a storage buffer in the shader language as a `readonly buffer` of the std430 layout, whose binding is its slot and whose last member may be an array without a size, as the [shader guide](shaders.md#storage-buffers) shows. The reflection of the program gives each storage buffer its slot, its stage, the bytes before its array and the stride of a record of the array, which the `ProgramDesc` hands the device as a `StorageBinding` with the binding of its language. The slots of the storage buffers of a program run from 0 to `kMaxStorageBuffers`, 8, and no two buffers of a program share a slot, while a slot of a storage buffer and a slot of a uniform block are separate.

The field `storageBuffers` of the `Bindings` names at each slot the whole buffer that the program reads, a buffer made with the usage `storage` that holds at least the bytes before the array and one record of it, since WebGPU binds no smaller buffer to an array:

```cpp
const gpu::Device::Buffer lights = device.makeBuffer({.size = lightCount * 64, .usage = {.storage = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "lights"});
device.writeBuffer(lights, 0, std::as_bytes(std::span(records)));
gpu::Device::Bindings bindings;
bindings.vertexBuffers[0] = quad;
bindings.storageBuffers[0] = lights;
device.applyBindings(bindings);
```

A program reads past the end of its buffer as a fault of the program, never as data, so the renderer hands each draw the count of the records it reads in a uniform block. A program never asks for the length of a storage buffer, which the shader compiler refuses, since Metal hands a stage no length of a buffer.

Each graphics API binds a storage buffer in its own way, which the binding of the `StorageBinding` names:

| Graphics API | Binding |
| --- | --- |
| Metal | A buffer argument of its stage, after the uniform blocks and before the vertex buffers. |
| Direct3D 12 | A root shader resource view of the register `t32` and after, which reads the buffer as a `ByteAddressBuffer`. |
| Direct3D 11 | A raw shader resource view of the register `t32` and after. |
| Vulkan | A descriptor of the type `VK_DESCRIPTOR_TYPE_STORAGE_BUFFER` in the set of the resources, at binding 32 and after. |
| OpenGL and OpenGL ES | The binding point `GL_SHADER_STORAGE_BUFFER` of its slot. |
| WebGPU | An entry of the type `read-only-storage` in the bind group of the resources, at binding 32 and after. |

OpenGL ES 3.0 and WebGL2 have no storage buffers. OpenGL ES 3.1 has them in the compute stage alone unless the driver reports them in the vertex and fragment stages, which many phones do not. So the capabilities report the storage buffers that each stage reads, `maxVertexStorageBuffers` and `maxFragmentStorageBuffers`, and `hasStorageBuffers()` is true only when both stages read at least `kMinStorageBuffers`, 4. A device with fewer reports none, the shaders of its programs compile without them, and a renderer that reads storage buffers keeps the same data in data textures there, as the [tiers of 3D](../3d/post-processing.md#tiers) describe.

The shader compiler compiles each stage that reads storage buffers twice: once with the macro `HAYLEN_STORAGE_BUFFERS` for the languages that read them and once without it for GLSL ES 3.00, the language of OpenGL ES 3.0 and WebGL2. A package keeps the reflection of every code, so the two codes of a program describe different storage buffers. The OpenGL ES device runs the `glsl310es` code, GLSL ES 3.10, on a context of OpenGL ES 3.1 or later whose stages both read `kMinStorageBuffers`, and the `glsl300es` code everywhere else, which `Device::getLanguage()` reports. The device of OpenGL 4.3, whose stages always read storage buffers, refuses to start on a driver that reports fewer than `kMinStorageBuffers` in a stage.

## Compute

A compute program runs one stage, the compute stage, in workgroups of invocations, and draws nothing. It reads uniform blocks, storage buffers and textures as a render program does, and it also writes storage buffers and storage images, which later dispatches, draws, indirect draws and readbacks read. The field `compute` of the capabilities tells whether a device runs compute programs: every device of Metal, Direct3D 12, Direct3D 11, Vulkan and WebGPU does, the device of OpenGL 4.3 does, and the OpenGL ES device does on OpenGL ES 3.1 or later where it runs the `glsl310es` code, while OpenGL ES 3.0 and WebGL2 run none. A device without compute refuses a compute program with `gpu::ContractError` of the rule `Program`, a storage image with the rule `Image` and a compute pass with the rule `Dispatch`, so a renderer that needs compute checks the field and does the same work through render programs where it is false.

A `ProgramDesc` of a compute program names the code of its compute stage in `compute` instead of a vertex and a fragment stage, the invocations of one workgroup along each axis in `workgroupSize`, as the reflection of the shader package gives them, and its bindings, which all lie in the compute stage. A `StorageBinding` whose `writable` holds is a storage buffer that the program writes, and a `StorageImageBinding` is a storage image that it writes at its slot, from 0 to `kMaxStorageImages`, 4, of a type, flat, array or volume, and of a format, `Rgba8`, `Rgba16Float`, `R32Float` or `Rgba32Float`. A storage image whose `readable` holds is one that the program reads too, which only `R32Float` is, on a device with `readableStorageImages`. `ProgramSlots` checks that the workgroup fits `maxWorkgroupSize` and `maxWorkgroupInvocations`, that the storage buffers and images fit `maxComputeStorageBuffers` and `maxStorageImages`, and that a render program writes nothing. `makeComputePipeline` makes the pipeline of a compute program from a `ComputePipelineDesc`, which names the program and a label alone.

A storage image is an image of the kind `ImageKind::Storage`: flat, an array or a volume of one sample, of a format whose `FormatSupport::storage` holds, which compute programs write a mip level at a time and which draws and compute programs then sample through texture slots, as they sample a render target. A buffer that a compute program writes is a storage buffer of the update `Dynamic`, which may also serve as the arguments of indirect draws and dispatches with the usage `indirect`.

A compute pass runs dispatches between the passes of a frame, never inside one, in this order:

1. `beginComputePass(label)`, outside every pass.
2. `applyComputePipeline` with a compute pipeline.
3. `applyComputeBindings` with a `ComputeBindings`: the uniform buffer of each uniform block as a `BufferRange`, since a compute pass takes no `applyUniforms`, each storage buffer at its slot, each storage image as a `StorageImage` of an image and the mip level that the program writes, and the textures and samplers.
4. `dispatch(x, y, z)` with the workgroups along each axis, each at most `maxWorkgroupCount`, or `dispatchIndirect(buffer, offset)`, which reads the three counts as 32-bit integers from a buffer of the usage `indirect` at an offset that is a multiple of 4.
5. `endComputePass()`.

```cpp
const gpu::Device::Pipeline fill = device.makeComputePipeline({.program = fillProgram, .label = "fill"});
gpu::Device::ComputeBindings bindings;
bindings.uniformBuffers[0] = {.buffer = params, .offset = 0};
bindings.storageBuffers[0] = results;
bindings.storageImages[0] = {.image = heights, .mipLevel = 0};
device.beginComputePass("simulation");
device.applyComputePipeline(fill);
device.applyComputeBindings(bindings);
device.dispatch(32, 32, 1);
device.dispatchIndirect(arguments, 0);
device.endComputePass();
```

Each dispatch sees what the dispatches before it wrote, and every pass, copy and readback after the compute pass sees what the pass wrote, so a renderer places no barrier of its own. Each device orders the work the way its API asks, as [barriers and hazards](#barriers-and-hazards) describes. `FrameRules` keeps the rules of a compute pass for every device: a dispatch comes after a compute pipeline and its bindings, a draw pass never opens inside a compute pass, a storage buffer or a mip level of a storage image that the bindings write is bound once, a texture never samples the mip level that a storage image of the same bindings writes, and an indirect dispatch never reads its counts from a buffer that its bindings write. A call that breaks one of them throws `gpu::ContractError` of the rule `PassOrder`, `PipelineState`, `Bindings` or `Dispatch`.

## Barriers and hazards

A GPU runs commands side by side, so a command that reads what an earlier one wrote waits for that write, and a command that writes what earlier ones read or wrote waits for them. Such a wait is a barrier. The renderers never place one: every device knows what each command reads and writes and orders the work itself.

The devices of Vulkan and Direct3D 12 derive their barriers from the state of each resource. The device keeps an `AccessState` of `engine/src/gpu/AccessState.hpp` for every buffer that is no stream and for every mip level of a storage image. A state holds the kind of access that wrote last, the reads that already see that write and the reads since it. A use asks the state for its barrier: a read waits only for a write that it does not see yet, and a write waits for every access before it. The kinds of access are the bits of `gpu::Accesses`: vertex input, indirect arguments, uniform reads, shader reads, compute reads and writes, and copy reads and writes. `BindingAccesses` tells every device the same accesses of a draw or a dispatch from its bindings.

- A dispatch waits, in one barrier, for the writes before it of what it reads or writes and for the reads before it of what it writes, so two dispatches that touch different resources run side by side.
- A compute pass makes its writes visible, as it ends, to every read that the usages of what it wrote allow, so the passes after it need no barrier inside their render passes.
- A copy into a buffer waits for what its source and its destination ask and makes its write visible to every read that the usages of the destination allow.
- Images that passes draw into rest in one layout between passes, and the transitions in and out of a pass carry their own barriers.

Vulkan records each barrier as one memory barrier with the stages and accesses that the states ask for, which costs the GPU no more than a barrier for each resource. Direct3D 12 moves buffers and mip levels between its resource states through transitions, which wait for the accesses they leave, and places a barrier of unordered access before a dispatch only on the resources that an earlier dispatch of the pass wrote and that it writes too. Metal tracks the hazards of its resources, WebGPU and Direct3D 11 order the writes of each dispatch before the work after it, and OpenGL and OpenGL ES call `glMemoryBarrier` after each dispatch.

The null device keeps the same states and records each barrier in `FrameRecord::barriers`, with the accesses it waits for, the accesses it makes visible and the label of the resource, so the engine tests check which barriers a frame needs:

```cpp
gpu::NullDevice device;
device.beginComputePass("simulate");
device.applyComputePipeline(pipeline);
device.applyComputeBindings(bindings);
device.dispatch(64, 1, 1);
device.dispatch(64, 1, 1);
device.endComputePass();
device.commit();

for (const gpu::NullDevice::BarrierRecord& barrier : device.getLastFrame().barriers) {
    core::Log::info("{} waits for {} before {}.", barrier.resource, barrier.before.bits, barrier.after.bits);
}
```

A call that would race with the GPU breaks the contract, and its `gpu::ContractError` names the hazard with `getHazard`, the label of the open pass with `getPass` and the label of the buffer or image with `getResource`, while its message stays the same internal error:

| Hazard | When |
| --- | --- |
| `ReadAfterWrite` | A readback reads a buffer or an image that the frame that records wrote, an indirect dispatch reads its counts from a buffer that its bindings write, or the bindings of a dispatch read what they write. |
| `WriteAfterWrite` | Two attachments or resolves of a pass reach one mip level and layer of an image, or the bindings of a dispatch write one buffer or mip level twice. |
| `SampledAttachment` | A draw samples a mip level and a layer that its pass draws or resolves into. |
| `OutOfBounds` | A draw reads vertices or indices past the end of its buffers, a vertex or index offset lies past them, or an indirect draw or dispatch reads its records or its counts past the end of their buffer. |

```cpp
try {
    device.applyBindings(bindings);
} catch (const gpu::ContractError& error) {
    if (error.getHazard() == gpu::ContractError::Hazard::SampledAttachment) {
        core::Log::info("The pass {} samples {}, which it draws into.", error.getPass(), error.getResource());
    }
}
```

Each graphics API binds what a compute program writes in its own way:

| Graphics API | Storage buffers that it writes | Storage images |
| --- | --- | --- |
| Metal | Buffer arguments of the compute stage. | Texture arguments of the access `write`, or `read_write` for a readable one. |
| Direct3D 12 | Root unordered access views of raw buffers. | A descriptor table of unordered access views. |
| Direct3D 11 | Raw unordered access views. | Unordered access views of the mip level. |
| Vulkan | Descriptors of the type `VK_DESCRIPTOR_TYPE_STORAGE_BUFFER`. | Descriptors of the type `VK_DESCRIPTOR_TYPE_STORAGE_IMAGE` in the layout `VK_IMAGE_LAYOUT_GENERAL`. |
| OpenGL and OpenGL ES | The binding point `GL_SHADER_STORAGE_BUFFER` of its slot. | The image unit of its binding through `glBindImageTexture`. |
| WebGPU | Entries of the type `storage` in the bind group of the resources. | Entries of the access `write-only`, or `read-write` for a readable one. |

The graphics device of the renderers makes the textures that compute programs write with `graphics::Device::createStorageTexture`, in a format that the device writes and samples, and filters when the texture blends its pixels, and `graphics::ComputeProgram` takes a compute program of a shader by its name and binds what each dispatch names, which `graphics::FrameComposer::dispatch` queues and runs in one compute pass of each frame, as the [shader guide](shaders.md#compute-programs) shows.

## Capabilities

`getCapabilities()` returns what the device and its GPU can do, read from the API when the device starts. The renderer reads these values and never uses a capability that a device lacks. The method `hasStorageBuffers()` tells whether both stages read at least `kMinStorageBuffers` [storage buffers](#storage-buffers), and buffers take the usage `storage` only then.

| Field | Meaning |
| --- | --- |
| `maxTextureSize` | The largest side of a flat image in pixels. |
| `maxArrayLayers` | The most layers of an array image. |
| `maxVolumeSize` | The largest side of a volume, along its width, its height and its slices. |
| `maxCubeSize` | The largest side of the square faces of a cube and of a cube array. |
| `cubeArrays` | Whether images take the type `CubeArray` and programs sample cube arrays. |
| `imageViews` | Whether `makeView` makes views of ranges of the mip levels and layers of images. |
| `multisampledTextures` | Whether programs read the samples of a multisampled image one by one through a multisampled texture slot, as a resolve of a renderer's own does. OpenGL ES before 3.1 and WebGL2 lack it. |
| `colorlessFragmentDepth` | Whether a draw whose pipeline writes no color keeps the depth that its fragment stage writes. A driver of the table of driver issues lacks it. |
| `depthReadsBesideComparisons` | Whether a draw that samples a depth image through a sampler that does not compare keeps the comparisons of its other samplers, as GLSL ES 3.00 and OpenGL ES 3.0 give each texture unit the comparison of the sampler bound to it. A driver of the table of driver issues lacks it, and 3D views draw without shadows there. |
| `largeComputePrograms` | Whether the driver compiles compute programs as large as the one that traces the paths of 3D. A driver of the table of driver issues never finishes them, and 3D views trace no paths there. |
| `depthLayers` | Whether a pass draws depth into a layer after the first of a depth stencil image of an array, a cube or a cube array, such as the later cascades of an array of shadow maps. Only a driver of the [driver issues](#driver-issues) lacks it. |
| `windowDepth` | Whether the passes into the swapchains carry a depth and a stencil, as `DeviceOptions::windowDepth` asks. The [depth of the window](#the-depth-of-the-window) says when. |
| `depthRange` | The range of depth in clip space, `ZeroToOne` or `NegativeOneToOne` of `math::Mat4::DepthRange`, which the vertex stages write and the projections of the renderers take. |
| `independentBlend` | Whether each color target of a pipeline takes a blend and a write mask of its own. Without it, every target takes those of the first. |
| `depthResolves` | The modes of `DepthResolve` that a pass resolves a multisampled depth by, as bits that `hasDepthResolve(mode)` reads, 0 on a device without depth resolves. |
| `memorylessAttachments` | Whether transient images take no memory. |
| `mobileGpu` | Whether the GPU is the one of a phone, a tablet, a television or a headset, which shares a small budget of power with the whole device. |
| `gpuTiming` | Whether `getGpuFrameTime` measures the time the GPU took for a frame. |
| `passTiming` | Whether `getPassTimes` returns the time the GPU took for each pass, while `setPassTiming` asks for it. |
| `occlusionQueries` | Whether passes run [occlusion queries](#occlusion-queries). |
| `maxAnisotropy` | The most samples of anisotropic filtering that a sampler takes, 1 without anisotropic filtering. |
| `maxLodBias` | The largest bias of the level of detail that a sampler adds in either direction, 0 where samplers take no bias. |
| `borderColors` | Whether samplers read a border color through `Wrap::Border`. |
| `maxBufferSize` | The most bytes of one buffer of any usage, and of a texture that fills with a color. |
| `maxVertexStorageBuffers` | The most storage buffers that a vertex stage reads, at most `kMaxStorageBuffers`. |
| `maxFragmentStorageBuffers` | The most storage buffers that a fragment stage reads, at most `kMaxStorageBuffers`. |
| `maxStorageBufferSize` | The most bytes of one storage buffer. |
| `indirectBuffers` | Whether buffers take the usage `indirect`, the arguments of [indirect draws](#indirect-draws) and dispatches. |
| `multiDrawIndirect` | Whether one indirect draw runs its records as one command of the graphics API. |
| `indirectDrawCount` | Whether an indirect draw reads how many records it draws from a buffer that the GPU wrote. |
| `indirectFirstInstance` | Whether the records of indirect draws start their instances at another one than 0. |
| `nativeBundles` | Whether a [bundle](#bundles) runs as commands that the graphics API recorded once, instead of the calls it recorded. |
| `compute` | Whether the device runs [compute programs](#compute), makes storage images and opens compute passes. |
| `maxComputeStorageBuffers` | The most storage buffers that a compute stage reads and writes, at most `kMaxStorageBuffers`. |
| `maxStorageImages` | The most storage images that a compute stage writes, at most `kMaxStorageImages`. |
| `readableStorageImages` | Whether a compute stage reads the `R32Float` storage images that it writes, which the Apple GPUs before the A11 and the browsers without the language feature `readonly_and_readwrite_storage_textures` of WGSL lack. |
| `maxWorkgroupSize` | The most invocations of a workgroup along each axis. |
| `maxWorkgroupInvocations` | The most invocations of a workgroup in all. |
| `maxWorkgroupCount` | The most workgroups of a dispatch along each axis. |
| `subgroups` | Whether fragment and compute stages call the subgroup functions of GLSL, the basic, vote, ballot, shuffle and arithmetic ones, which programs that `@requires subgroups` need. Metal has them from the Apple7 and Mac2 families, Vulkan where the GPU reports them for the fragment stage, WebGPU where the adapter has the feature `subgroups`, and Direct3D 11, Direct3D 12, OpenGL and OpenGL ES lack them. |
| `externalImages` | Whether `importImage` takes the textures of other owners, as the section [images of other owners](#images-of-other-owners) describes. |
| `externalFramebuffers` | Whether `importImage` takes the framebuffers of other owners, which only OpenGL, OpenGL ES and WebGL2 have. |
| `frameImports` | The bits of the kinds of `FrameKind` whose buffers `importFrame` takes, which `hasFrameImport(kind)` reads, as the section [frames of buffers of the platform](#frames-of-buffers-of-the-platform) lists for each device. |
| `frameFormats` | The bits of the formats of `FrameFormat` that `importFrame` takes, which `hasFrameFormat(format)` reads. |
| `shadingRateTile` | The side in pixels of the square tiles of the [shading rates of a pass](#shading-rates-of-a-pass), or 0 on a device without them. |
| `foveatedImages` | Whether `importImage` takes the foveation of the owner of a texture in `foveation` of `ExternalImage`, which Metal has on a GPU whose rasterization rate maps take one layer, and Vulkan on a GPU with `VK_EXT_fragment_density_map` and its feature of images that are not subsampled, since a pass that a map shades draws into the depth images of the device too. Every other device refuses a foveation with `gpu::ContractError`. |
| `multiview` | Whether a pass draws two views in one draw, whose vertex stage reads the view index, which programs that `@requires multiview` need, as the section [passes of two views](#passes-of-two-views) describes. Vulkan has it with the feature `multiview`, Metal on the Apple5 and Mac2 families, OpenGL and OpenGL ES with `GL_OVR_multiview2`, WebGL2 with `OVR_multiview2`, Direct3D 12 with shader model 6.1 and view instancing, and Direct3D 11 and WebGPU lack it. |
| `multiviewFaces` | Whether the fragment stage of a program of two views reads `gl_FrontFacing`. Every device with `multiview` has it but Direct3D 12, whose runtime refuses such a pipeline. |
| `maxUniformBlockSize` | The most bytes of one uniform block of a program, whether a uniform buffer feeds it or `applyUniforms` takes it. |
| `formats` | What the device does with each pixel format, a `FormatSupport` for each value of `PixelFormat`, which `getFormat(format)` returns. |

A `FormatSupport` holds ten values:

| Field | Meaning |
| --- | --- |
| `sample` | Textures of the format can be made and sampled. |
| `filter` | Linear filters sample the format, through texture slots of the type `SampleType::Float`. The other formats sample only through slots of `SampleType::UnfilterableFloat` with samplers of `SamplerType::NonFiltering`. |
| `render` | Render targets, or depth stencil images for a depth format, can be made in the format. |
| `blend` | Pipelines blend into the color format. |
| `storage` | Compute programs write the color format as a storage image. |
| `mipmaps` | The dynamic images and render targets of the format generate their smaller mip levels on the GPU with `generateMipmaps`. |
| `blockCopies` | The dynamic images of the block compressed format take blocks from a buffer with [`copyBlocks`](#blocks-from-a-buffer). |
| `compareFilter` | A sampler with a compare function and linear filters blends the comparisons of the four nearest texels of the depth format, as the soft edges of shadow maps need. Metal, WebGPU, OpenGL, OpenGL ES and WebGL2 blend every depth format they sample, Direct3D the formats that report the comparison of samples, and Vulkan the formats whose optimal tiling filters linearly. A depth format without it compares through nearest filters alone. |
| `sampleCounts` | The sample counts that render targets and depth stencil images of the format take, as bits whose values are the counts, so `5` holds one sample and four. A color format that takes more samples than one also resolves into an image of one sample. |
| `sampledCounts` | The counts above one of the multisampled render targets of the color format that programs read sample by sample, as bits like `sampleCounts`, on a device with `multisampledTextures`, and none elsewhere. |

For example, the light map of lit canvases is `Rgba16Float` only when that format renders, blends and filters, as the [lighting section](../2d/graphics.md#lighting) explains.

### The device in the plugin contract

Plugins of every language read the device through the service `haylen.gpu.Device` of the [plugin contract](../tools/contract.md), which the built-in plugin `haylen.graphics` provides: the graphics API, `gpu::Api`, the shader language, `gpu::Language`, the capabilities above without the formats, and the capture tool, `gpu::CaptureTool`, whose call fails with `unsupported` and the sentence that says what is missing on a device without one. The enums are the ones the devices use, and `gpu::SurfaceKind` names what the native handles of a surface are, for the windows of the platforms and the outputs of plugins alike. The objects of the graphics API and the native scopes are the service `haylen.gpu.NativeInterop`, as [native scopes](#native-scopes) describes. A C++ plugin reads the same values through the client:

<!-- example
struct ShaderPicker {
    bool useStorageBuffers = false;
    haylen::gpu::Language language{};
    void start(haylen::core::Engine& engine);
};
-->
```cpp
#include "haylen/core/Engine.hpp"
#include "haylen/gpu/DeviceClient.hpp"

void ShaderPicker::start(haylen::core::Engine& engine) {
    const haylen::gpu::DeviceClient device = engine.getClient<haylen::gpu::DeviceClient>();
    useStorageBuffers = device.getCapabilities().maxFragmentStorageBuffers > 0;
    language = device.getLanguage();
}
```

### The device of the app

The same service hands a plugin the device itself. `getGraphicsDevice` returns an object of the interface `haylen.gpu.GraphicsDevice`, whose functions are those of `gpu::Device`, so a plugin of any language makes its own buffers, images, programs and pipelines and records its own passes, draws and dispatches in the frames that the engine draws. This is how a plugin draws with its own pipelines on every graphics API. A plugin that only fills images uses the simpler [textures of plugins](rendering.md#textures-of-plugins-of-any-language) instead.

The object follows the device that draws the app. A plugin asks for it once and keeps it while it runs, also when [another device replaces a lost one](#lost-devices). A plugin records between the passes of the frame in `renderOffscreen` of a [frame source](rendering.md#frame-sources-of-plugins-of-any-language), and its draws join the pass of the composer in `composite`. This renderer clears an image of its own in every frame:

<!-- example
struct Glow {
    haylen::gpu::DeviceClient service;
    haylen::gpu::GraphicsDeviceClient device;
    HaylenHandle image = 0;
    int side = 0;
    void start(haylen::core::Engine& engine);
    void makeObjects();
    void renderOffscreen(std::uint64_t frame);
    void stop(haylen::core::Engine& engine);
    haylen::core::Lifetime getLifetime();
};
-->
```cpp
#include <algorithm>
#include <array>

#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/gpu/DeviceClient.hpp"
#include "haylen/gpu/GraphicsDeviceClient.hpp"
#include "haylen/graphics/Device.hpp"

using Graphics = haylen::gpu::GraphicsDeviceClient;

void Glow::start(haylen::core::Engine& engine) {
    service = engine.getClient<haylen::gpu::DeviceClient>();
    device = service.getGraphicsDevice();
    makeObjects();
    engine.getEvents().on<haylen::graphics::Device::GraphicsRestored>([this](const haylen::graphics::Device::GraphicsRestored&, haylen::core::EventBus::Event&) { makeObjects(); }, {.owner = getLifetime()});
}

// The objects depend on what the device can do, so each time they are made they read it first.
void Glow::makeObjects() {
    const haylen::gpu::DeviceCapabilities capabilities = service.getCapabilities();
    side = std::min(512, capabilities.maxTextureSize);
    image = device.makeImage({.width = side, .height = side, .layers = 1, .mipLevels = 1, .sampleCount = 1, .format = haylen::gpu::PixelFormat::Rgba8, .kind = haylen::gpu::ImageKind::RenderTarget, .label = "glow"});
}

void Glow::renderOffscreen(std::uint64_t) {
    const std::array<HaylenGpuGraphicsDeviceColorAttachment, 1> colors{Graphics::ColorAttachment::toC({.image = image, .clear = haylen::math::Color::fromHex(0xFFFFB300)})};
    device.beginPass({.colors = colors, .label = "glow", .views = 1});
    device.endPass();
}

void Glow::stop(haylen::core::Engine&) {
    device.destroyImage(image);
}
```

These rules hold for the device of the app:

- **Values.** The structs of the contract start with every field at 0, so a plugin gives each count that `gpu::Device` starts at 1, such as the `layers`, the `mipLevels` and the `sampleCount` of an image and the `views` of a pass.
- **Objects.** What a plugin makes belongs to the plugin, which destroys it with the `destroy` functions before it stops. An object can go while a frame that uses it still runs on the GPU.
- **Image writes.** A frame writes every image in one call before its first pass, so `writeImages` of the device of the app joins that call. A plugin writes into the dynamic images that it made with `makeImage`, as often as it likes, in an update, in an event or in `prepare` of a frame source. The engine copies the pixels, and the next frame shows them. Where two writes reach the same pixels, the later one keeps them. Once the frame wrote its images, such as in `upload` or `renderOffscreen`, a write fails with `invalid` until the frame ends. There a plugin draws into a render target instead. The textures of the engine take new pixels through [`haylen.graphics.Textures`](rendering.md#textures-of-plugins-of-any-language).
- **Passes.** The calls `beginPass`, `beginComputePass` and `generateMipmaps` run only inside the frame, once it wrote its images: in `renderOffscreen` of a frame source, in a step of the render graph, in a pass or in an effect. Before that, such as in an update or in `prepare`, they fail with `invalid`. The calls `writeBuffer`, `copyBuffer` and `copyBlocks` and the records of a bundle run at any moment between passes.
- **Losses.** Between the loss and the replacement every call acts as on any [lost device](#lost-devices): it does nothing, and a `make` returns a handle that names nothing. The objects of the plugin and the surfaces that it added end with the lost device, and their handles fail on the new one. The plugin hears `GraphicsRestored`, reads the graphics API and the capabilities again and makes its objects again before it draws. The app goes on only on a device of the same GPU with the same graphics API and the same capabilities. On any other device the app [starts again](#the-app-goes-on), and the plugin starts again with it, so `start` reads the new values.
- **Queues.** `getPreparationQueue` and `getPipelineQueue` hand out the queues that the engine compiles on. `prepareProgram` takes the first one. A pipeline that names the second one in its options compiles in the background, and the plugin draws with it once `getPipelineState` answers `ready`.
- **What the engine keeps.** The engine ends each frame and looks after the window, so `commit`, `presentWithWindow`, `waitForDisplay`, `paceWindow`, `attachSurface`, `detachSurface` and the changes of a surface that no plugin added fail with a sentence that says so. `release` does nothing, since the device belongs to the engine, which draws the whole app on it and ends it itself.
- **Failures.** A call that breaks a rule of `gpu::Device` fails with `invalid` and a sentence that says what is wrong and what to do instead. A call that names an object that is gone fails with `stale`. A plugin ends each pass, bundle, occlusion query, debug group and native scope in the call that began it. A frame where one stays open fails with a sentence that names it, and the engine ends what is open, so the next frame draws again.

The [dedicated server](../network/dedicated-server.md) and the headless player run on a device that checks every call and draws nothing, so a plugin needs no path of its own there. Where no plugin provides the service, its calls fail with `unsupported`.

## Pixel formats

`PixelFormat` names every format of images, and its `core::EnumNames` specialization names each one the way Lua writes it. The formats fall into three groups:

- Uncompressed color formats: `R8`, `Rg8`, `Rgba8`, `Rgba8Srgb`, `Bgra8`, `Rgb10A2`, `Rg11B10Float`, `R16Float`, `Rg16Float`, `Rgba16Float`, `R32Float`, `Rg32Float` and `Rgba32Float`. `Rg11B10Float` holds three floats without a sign in 32 bits, which HDR color buffers take at half the memory of `Rgba16Float`.
- Depth formats: `Depth16`, `Depth32Float`, `Depth24Stencil8` and `Depth32FloatStencil8`, which belong to depth stencil images. A draw samples their depth, and a sampler with a compare function compares it, as shadow maps need.
- Block compressed formats, which hold blocks of pixels that the GPU decodes as it samples them: the BC family, `Bc1` to `Bc7` with their `Srgb`, `Snorm` and float forms, the ETC2 and EAC family, `Etc2Rgb8`, `Etc2Rgb8A1`, `Etc2Rgba8`, `EacR11` and `EacRg11` with their `Srgb` and `Snorm` forms, and the ASTC family, every block size from `Astc4x4` to `Astc12x12` in its plain, `Srgb` and `Hdr` forms.

`gpu::ImageInfo` of `engine/src/gpu/ImageInfo.hpp` tells every device and the resources of the engine what a format holds: the pixels and bytes of one block, which is one pixel for an uncompressed format, the bytes of a row of blocks and of a region, and the compression family of a format. Every size of the contract counts in blocks. The rows of a level of a compressed image are rows of blocks, and a level smaller than a block takes one whole block on each side it lacks.

A block compressed image follows rules that hold on every graphics API:

- It is a texture, or a dynamic image that takes its blocks [from a buffer](#blocks-from-a-buffer) where `FormatSupport::blockCopies` holds, and never a render target, a depth stencil image or a storage image.
- It is flat, an array or a cube, never a volume, since most APIs have no compressed volumes.
- Its width and height hold whole blocks, as Direct3D and WebGPU require. Its smaller mip levels round up to whole blocks.
- Its format is one that the device samples. A device that lacks the format of an image refuses it, and the engine never decodes blocks on the CPU in its place. An app ships the formats of each target, as the [texture guide](rendering.md#compressed-textures) explains.

Each device fills the table of formats from its graphics API when it starts.

| Device | Formats |
| --- | --- |
| Metal | Every uncompressed and depth format. The ETC2, EAC and ASTC formats on Apple GPUs, with the HDR profile of ASTC from the A13 and M1 on. The BC formats where the device reports `supportsBCTextureCompression`, which every Mac and the iPads of the M1 on do, from iOS and tvOS 16.4 on. |
| Direct3D 12 and 11 | What `CheckFeatureSupport` and `CheckFormatSupport` report for the DXGI format, the BC formats on every GPU of the feature level the devices need. Direct3D has no ETC2, EAC or ASTC format. |
| Vulkan | What the format properties of the GPU report, with the BC, ETC2 and ASTC families only where the device has the features `textureCompressionBC`, `textureCompressionETC2` and `textureCompressionASTC_LDR`, which it turns on, and the HDR profile of ASTC with the feature of Vulkan 1.3 or of the extension `VK_EXT_texture_compression_astc_hdr`. |
| OpenGL | Every uncompressed format, the BC4 to BC7 formats of OpenGL 4.3, ETC2 and EAC, BC1 to BC3 with `GL_EXT_texture_compression_s3tc` and their sRGB forms with `GL_EXT_texture_sRGB`, and ASTC with `GL_KHR_texture_compression_astc_ldr` and its HDR profile with `GL_KHR_texture_compression_astc_hdr`. |
| OpenGL ES | Every uncompressed format, ETC2 and EAC of OpenGL ES 3.0, ASTC from OpenGL ES 3.2 on or with its extension, and the BC formats with `GL_EXT_texture_compression_s3tc`, `GL_EXT_texture_compression_s3tc_srgb`, `GL_EXT_texture_compression_rgtc` and `GL_EXT_texture_compression_bptc`. |
| WebGL2 | Every uncompressed format, and each compressed family with the extension of WebGL that the browser offers: `WEBGL_compressed_texture_s3tc`, `WEBGL_compressed_texture_s3tc_srgb`, `EXT_texture_compression_rgtc`, `EXT_texture_compression_bptc`, `WEBGL_compressed_texture_etc` and `WEBGL_compressed_texture_astc`, with the HDR profile of ASTC where that extension lists `hdr` among its profiles. |
| WebGPU | Every uncompressed format, and each compressed family with the features `texture-compression-bc`, `texture-compression-etc2` and `texture-compression-astc`. WebGPU has no HDR profile of ASTC. `Rg11B10Float` renders only with the feature `rg11b10ufloat-renderable`. |

The formats that compute programs write as storage images are the ones that the API lists for its storage images or image units: from the format support of the GPU on Direct3D and Vulkan, the uncompressed color formats on Metal with the sRGB one only on Apple GPUs, the formats of the image units of OpenGL 4.3 and OpenGL ES 3.1, and `Rgba8`, `Rgba16Float`, `R32Float`, `Rg32Float` and `Rgba32Float` on WebGPU. OpenGL ES 3.0 and WebGL2 have no storage images.

## Samplers

A `SamplerDesc` names the filters of minification, magnification and mipmaps, a wrap for each axis `U`, `V` and `W`, the levels of detail that lookups stay within from `minLod` to `maxLod`, a `lodBias` that each lookup adds to its level of detail, the most samples of anisotropic filtering in `maxAnisotropy`, an optional compare function that turns the sampler into one that compares depth, as shadow maps read, and the `BorderColor` that `Wrap::Border` reads outside the image. `gpu::SamplerRules` of `engine/src/gpu/SamplerRules.hpp` checks every description on every device before it makes a sampler, and a description that breaks a rule throws `ContractError` of the rule `Sampler`:

- `maxAnisotropy` runs from 1 to `Capabilities::maxAnisotropy`, and more than one needs linear filters for minification, magnification and mipmaps, as WebGPU requires.
- `minLod` is 0 or more and at most `maxLod`.
- `lodBias` lies within `Capabilities::maxLodBias` in either direction. Metal, OpenGL ES, WebGL2 and WebGPU have no bias in their samplers, so their `maxLodBias` is 0.
- `Wrap::Border` needs `Capabilities::borderColors`. The border colors are transparent black, opaque black and opaque white, the ones that every API with border colors has. WebGL2 and WebGPU read no border color, so on the web no API has them and the gap stays, while Metal reads them on Apple GPUs from the A14 and M1 on and on every Mac.

No device clamps a value of a sampler to what its API takes, since the rules refuse it before.

## Validation and profiling

The option `validation` of `gpu::DeviceOptions` turns on the validation of the API. Debug builds of the player and every GPU test turn it on.

| Device | Validation |
| --- | --- |
| Metal | The Metal API validation layer through `MTL_DEBUG_LAYER`, and the execution status of each encoder in the error of a failed command buffer. |
| Direct3D 12 and 11 | The debug layers of Direct3D and DXGI, from the optional feature Graphics Tools of Windows, and on Direct3D 12 the breadcrumbs and page faults of removed devices. |
| Vulkan | The validation layers of the Vulkan SDK when the machine has them. |
| OpenGL and OpenGL ES | The debug output of `KHR_debug`, or `glGetError` after each pass and frame where the context lacks it. |
| WebGL2 | `glGetError` after each pass and frame. |
| WebGPU | The browser validates every call in every build. |

Each device turns the messages of its API into lines of the engine log, errors as errors, and every error in the log fails a GPU test. Every object takes the `label` of its description, and debug groups become the markers of GPU debuggers.

For profiling, `getGpuFrameTime()` returns the seconds the GPU took for the last frame it finished and the number of that frame, where `Capabilities::gpuTiming` is true. The time stays until the GPU finishes another frame, so a reader that adds times up compares the numbers and takes each frame once. OpenGL ES and WebGL2 measure no frame that holds a pass of two views, since their queries do not work around such a pass. The function `readPools(pools)` reports how many objects of each kind exist. The debug overlay and [`debug.stats()`](../lua-api/debug.md) show both.

The device also measures each pass of a frame, where `Capabilities::passTiming` is true. The measuring costs the GPU a little for every pass, so it is off until `setPassTiming(true)`. From then on `getPassTimes()` returns a `PassTime` for each pass and compute pass of the last frame that the GPU finished, in their order, with the label of the pass, whether it is a compute pass, its seconds and the number of its frame. The list is empty on a device without the capability, while nothing measures and until the first measured frame finished, so a time that nobody measured never reads as 0. The OpenGL devices also drop a frame whose driver answers more seconds for a pass than passed since the frame began, as llvmpipe does for the first pass of a context. The debug plugin turns the measuring on with `setPassTiming`, which [`debug.setPassTiming`](../lua-api/debug.md#debugsetpasstimingenabled) reaches from Lua, and a trace turns it on while it records.

```cpp
device.setPassTiming(true);

for (const gpu::Device::PassTime& pass : device.getPassTimes()) {
    core::Log::info("{} took {:.2f} ms.", pass.label, pass.seconds * 1000.0);
}
```

A GPU overlaps the work of passes that follow one another, so the time of a pass counts from the end of the pass before it, and the times of the passes add up to the time the GPU worked on them. A swapchain pass that keeps what the one right before it drew runs as part of that one on Metal, whose time then holds both. A frame of more than 128 passes leaves the ones after them out.

## Frame captures

A frame capture records every command of the device during some frames into a file that the debugger of a capture tool opens, which replays each pass and draw with its pipeline, bindings, buffers and images. Each device names its tool with `getCaptureSupport()`, which returns `{tool, missing}`: the `gpu::CaptureTool` it captures with, named by its `core::EnumNames` specialization, or `None` with the sentence that says what is missing and how to get it. A capture tool hooks the graphics API before the device exists, so a device finds its tool when it starts and never loads one itself. Every device answers its capture calls through one `gpu::FrameCapture` of `engine/src/gpu/FrameCapture.hpp`, which holds the `FrameCapture::Tool` that the device found, or the sentence of what is missing, and keeps the order of the captures in the rules of the device.

| Device | Capture tool | What the app needs |
| --- | --- | --- |
| Metal | The frame capture of Metal, through `MTLCaptureManager`, into a `.gputrace` document that Xcode opens. | The environment variable `MTL_CAPTURE_ENABLED` set to 1 when the process starts, or the key `MetalCaptureEnabled` of the `Info.plist`. Metal reads them as it loads, before any code of the app runs, so the Debug runs of `haylen app run` start the player of macOS and Apple apps with the variable, while shipped apps run without the capture layer, which costs time on every call. |
| Direct3D 12 | The programmatic capture of PIX, into a `.wpix` file, or else RenderDoc. | PIX launched the app for a GPU capture, which loads `WinPixGpuCapturer.dll`, or RenderDoc launched it. |
| Direct3D 11, Vulkan, OpenGL and OpenGL ES | The in-application API of RenderDoc, into an `.rdc` file. | RenderDoc launched the app, through its "Launch Application" panel or `renderdoccmd capture`, which loads `renderdoc.dll` on Windows, `librenderdoc.so` on Linux and its layer `libVkLayer_GLES_RenderDoc.so` on Android. |
| WebGPU and WebGL2 | None. | Browsers give a page no capture tool, so the device always reports `None`. |
| The null device | None, unless a test makes it with a tool, which records when captures begin and end without writing a file. | Nothing. |

`beginCapture(path)` starts a capture between passes, at a path without its extension, which the tool adds, and `endCapture()` ends it after the commit of the last frame and returns the path of the file. RenderDoc adds the number of the first frame to the name, such as `_frame482.rdc`. A capture that begins or ends inside a pass throws `gpu::ContractError` of the rule `PassOrder`, and one that begins while another one records or ends while none does throws it with the rule `Capture`. A device without a tool throws `std::logic_error`, and a tool that refuses or writes no file throws `std::runtime_error` with its reason.

`graphics::Device::captureFrames` counts the frames: it begins a capture at once and ends it after the given number of frames was submitted, then hands the path to its callback on the frame thread. An app that stops during a capture ends it and drops its callback. The [debug reference](../lua-api/debug.md#gpu-captures) shows how apps, the developer console and `haylen app capture` ask for one, and where the files go.

## The rules of the null device

`gpu::NullDevice` in `engine/src/gpu/NullDevice.hpp` is the device of the headless platform. It draws nothing, and it throws `gpu::ContractError` of `haylen/gpu/ContractError.hpp` on every call that breaks the contract, in every build, so the engine tests fail on a renderer that a real device would reject. Every device of the engine throws the same error for a call that breaks the contract, since the rules live once in `engine/src/gpu/` and every device calls them first in each entry: `FrameRules` keeps the order of the calls of a frame, `ObjectRules` refuses a call that names an object that does not exist, `BufferRules`, `ImageRules`, `PassRules`, `PipelineRules`, `ProgramSlots` and `SamplerRules` check the objects that the calls make and bind, and `SurfaceRules` checks the window and the surfaces that the device draws into. `ProgramSlots` also checks that the code of a program comes in the form of the language of the device and gives each device the check of the binding numbers and the sets that its graphics API takes. Only these classes throw `gpu::ContractError`, and only the table of `gpu::Api` names the graphics APIs. A GPU device reaches the platform only through `haylen/platform/BoundaryGuard.hpp`. Only a bug of the engine or of a port makes such a call, so the message of the error says `Haylen hit an internal error in its graphics device. Report it with the steps that led to it.`, and the rule that the call breaks, such as `Rule::PassOrder` or `Rule::MissingObject`, is a value of the error that tests check with `getRule`, never part of its message. In short, the null device checks that:

- Objects exist when they are used, and images fit their type, size, layers, mip levels, sample count, format and kind, with cube arrays only on a device that has them and no depth volume.
- A view takes a type that its image has a view of and a range of mip levels and layers that the image holds, on a device with views, and goes with its image.
- An image of a block compressed format is a texture, or a dynamic image where the device copies blocks, of whole blocks that is no volume, in a format that the device samples, as the [pixel formats](#pixel-formats) say.
- A copy of blocks reads whole rows of blocks inside a storage buffer that is a copy source, at an aligned offset, and fills a mip level and a layer that a dynamic image of the format holds, outside a pass.
- A sampler follows the [rules of samplers](#samplers): anisotropy within the device and with linear filters, levels of detail in order, a bias within the device and border colors only where the device has them.
- Passes open and close in turn, with attachments of one size and sample count, and a pipeline draws only in a pass whose attachments match it.
- A pipeline of a queue draws only once it compiled, and the swapchain takes none. The null device compiles every pipeline at once, and `holdPipelines` keeps the pipelines of its queues compiling until a test lets them finish, `holdComputePipelines` those of compute programs alone, while `refusePipelines` makes every pipeline fail as one that does not compile, and `exhaustPipelines` as one that finds no memory.
- A draw comes inside a pass, after a pipeline, its bindings and every uniform block of its program, and reads only indices its buffer holds and records of instances that each buffer of its instances holds past its offset.
- An indirect draw follows the [rules of indirect draws](#indirect-draws): records and a count inside buffers of the usage `indirect` that are no streams, at offsets and a stride of whole words, a count buffer only with `indirectDrawCount`, indices from offset 0 of their buffer and a pass of one view.
- A bundle follows the [rules of bundles](#bundles): it records outside a pass into attachments that a pass takes, only pipelines of those attachments, bindings without stream buffers and draws, and runs only in a pass of the same attachments, which then has no pipeline.
- A buffer follows the [rules of buffers](#buffers): usages that the device has and that serve together, data for an immutable buffer, no copy of a stream buffer, writes, copies and readbacks of whole words inside the buffer, vertex, index and uniform buffers with those usages, uniform buffers at aligned offsets with room for their block, which no `applyUniforms` of the same slot meets, and a storage buffer of the usage `storage` at every storage slot of the program, holding at least the bytes before its array and one record of it.
- A texture slot takes an image or a view of its type, one that filters never takes a format the device cannot filter, a multisampled slot takes a multisampled color image at a count that its format reads and a slot of one sample takes none, and a pass never samples a mip level and a layer that it draws or resolves into, while it samples a view of the others.
- Depth stencil attachments and resolves name a mip level and a layer that their image holds, of the size of the pass, a depth attachment takes a layer after the first only with `depthLayers`, a resolve image is no volume, and a depth resolve takes a mode the device has and a format without stencil, as the shared [rules of attachments](#attachments) say.
- A transient image is a flat attachment of one mip level that each pass clears or leaves undefined and discards, and which nothing samples, views, resolves into or reads back.
- Writes reach a mip level and a layer of a dynamic image once a call, and mip levels generate only for dynamic images and render targets of a format with `mipmaps`, outside a pass and after the writes of the frame.
- Stream buffers and dynamic images take their data before the passes that read them, once a frame.
- A compute pass opens only on a device with `compute`, outside every pass, and runs each dispatch after a compute pipeline and its bindings, with workgroups within `maxWorkgroupCount`, while no draw pass opens inside it.
- The bindings of a compute pass bind a storage buffer of the update `Dynamic` at each writable slot and a mip level of a storage image of its type and format at each storage image slot, bind what they write once, sample no mip level that they write, and an indirect dispatch reads its counts from a buffer of the usage `indirect` that they do not write.
- No readback reads a buffer or an image that the frame that records wrote, and every hazard names its pass and its resource, as [barriers and hazards](#barriers-and-hazards) lists.
- Debug groups close inside the pass that opened them, and the surface goes and comes back in turn.
- A readback reads a region inside a color render target of one sample, or inside the first slice of a volume, and hands its pixels over once.
- The swapchain passes of a frame into one surface follow one another.
- Pools hold at most the sizes that `NullDevice.hpp` declares, so a leak of GPU objects fails a test.
- A capture begins and ends in turn outside a pass, only on a device that a test made with a capture tool.
- An occlusion query follows the [rules of occlusion queries](#occlusion-queries). The null device answers a query with `true` when it ran a draw, unless a test set `hideQueries`, and only after the commit of its frame.
- The null device measures no pass, so it reports no `passTiming`, until a test names the seconds of every pass with `measurePasses`.
- The wait for the display comes outside a pass.
- A trim comes outside a pass. The device holds the memory of the buffers and images it destroyed as spare bytes until a trim gives it back, the way a device keeps its empty memory blocks, and `getTrimCount` tells how often the engine trimmed it.

The [testing guide](../tools/testing.md#the-headless-platform) lists every check and how tests read what a frame did.

## The devices and their graphics APIs

| Device | Folder | Graphics API | Shader language | Platforms |
| --- | --- | --- | --- | --- |
| [Metal](metal.md) | `engine/src/gpu/metal/` | Metal | MSL for macOS, iOS and the iOS simulator | macOS, iOS, iPadOS, Mac Catalyst, tvOS and visionOS |
| [Direct3D 12](direct3d.md) | `engine/src/gpu/d3d12/` | Direct3D 12 | DXIL of shader model 6.1, or HLSL for shader model 5.0 on an older driver | Windows |
| [Direct3D 11](direct3d.md) | `engine/src/gpu/d3d11/` | Direct3D 11.4, with a driver of WDDM 2.0 or later | HLSL for shader model 5.0 | Windows |
| [Vulkan](vulkan.md) | `engine/src/gpu/vulkan/` | Vulkan 1.1 | SPIR-V | Windows, Linux and Android |
| [OpenGL](opengl.md) | `engine/src/gpu/opengl/` | OpenGL 4.3 core | GLSL 4.30 | Windows and Linux |
| [OpenGL ES](opengl.md) | `engine/src/gpu/opengl/` | OpenGL ES 3.0 or later | GLSL 3.00 ES, or GLSL 3.10 ES with storage buffers | Android |
| [WebGL2](opengl.md) | `engine/src/gpu/opengl/` | WebGL2 | GLSL 3.00 ES | The web |
| [WebGPU](webgpu.md) | `engine/src/gpu/webgpu/` | WebGPU | WGSL | The web |

The folder `engine/src/gpu/direct3d/` holds what both Direct3D devices share: the adapters, the formats, the shader compiler and the swapchain.

### Capability matrix

The matrix lists what each device reports. "From the GPU" means that the device asks the API at start, so the value differs between machines.

| Capability | Metal | Direct3D 12 and 11 | Vulkan | OpenGL | OpenGL ES | WebGL2 | WebGPU |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Largest image | 16384, or 8192 on the A7 and A8 GPUs | 16384 | From the GPU | From the GPU | From the GPU | From the GPU | From the adapter |
| Array layers | 2048 | 2048 | From the GPU | From the GPU | From the GPU | From the GPU | From the adapter |
| Largest volume | 2048 | 2048 | From the GPU | From the GPU | From the GPU | From the GPU | From the adapter |
| Largest cube | As large as a flat image | 16384 | From the GPU | From the GPU | From the GPU | From the GPU | As large as a flat image |
| Cube arrays | Every Mac and the Apple GPUs of the A11 and later | Yes | With the feature `imageCubeArray` | Yes | On OpenGL ES 3.2 | No | Yes |
| Views of images | Yes | Yes | Yes | With `glTextureView` | With `GL_EXT_texture_view` or `GL_OES_texture_view` | No | Yes |
| Depth into later layers | Yes | Yes | Yes | Yes | Yes, but not on the translator of the Android emulator on SwiftShader 4.0.0.1 | Yes | Yes |
| Mip generation | A blit | A draw on Direct3D 12, `GenerateMips` on Direct3D 11 | Blits | `glGenerateMipmap` | `glGenerateMipmap` | `glGenerateMipmap` | A draw |
| Sample counts of each format | 2, 4 and 8 where the GPU takes them, and the 32-bit floats only where the GPU filters them | The counts of each format that the GPU draws into and resolves | The counts of each format in its image format properties | The counts of each format in `GL_SAMPLES` | The counts of each format in `GL_SAMPLES` | The counts of each format in `GL_SAMPLES` | 1 and 4, and 1 alone for the 32-bit floats |
| Multisampled textures | Yes, each color format at its sample counts | Yes, the color formats with the support `MULTISAMPLE_LOAD` | Yes, the counts of the color formats that the GPU samples, in the image format properties with sampling and in `sampledImageColorSampleCounts` | Yes, as textures of `GL_TEXTURE_2D_MULTISAMPLE` at the counts of each format in `GL_SAMPLES` | From OpenGL ES 3.1, as on OpenGL | No | Yes, the color formats at 4 samples |
| Sample and draw into formats | Every format, `Depth24Stencil8` as `Depth32FloatStencil8` | From the GPU | From the GPU | Every format | Float targets with extensions | Float targets with extensions | Every format, `Depth32FloatStencil8` with its feature |
| Blend into 32-bit floats | From the A14 and M1 on, and on Intel Macs | From the GPU | From the GPU | Yes | With `GL_EXT_float_blend` | With `GL_EXT_float_blend` | With the feature `float32-blendable` |
| Filter 32-bit floats | Where the GPU supports it | From the GPU | From the GPU | Yes | With `GL_OES_texture_float_linear` | With `GL_OES_texture_float_linear` | With the feature `float32-filterable` |
| Filtered comparisons of depth formats | Every depth format | The depth formats whose support reports the comparison of samples | The depth formats whose optimal tiling filters linearly | Every depth format that the device samples | Every depth format that the device samples | Every depth format that the device samples | Every depth format, `Depth32FloatStencil8` with its feature |
| Draw into `Rg11B10Float` | Yes | From the GPU | From the GPU | Yes | With `GL_EXT_color_buffer_float` | With `EXT_color_buffer_float` | With the feature `rg11b10ufloat-renderable` |
| BC formats | Every Mac, and Apple GPUs that report them from 16.4 on | Yes | With `textureCompressionBC` | BC4 to BC7, and BC1 to BC3 with S3TC | With their extensions | With their extensions | With the feature `texture-compression-bc` |
| ETC2 and EAC formats | Apple GPUs | No | With `textureCompressionETC2` | Yes | Yes | With `WEBGL_compressed_texture_etc` | With the feature `texture-compression-etc2` |
| ASTC formats | Apple GPUs | No | With `textureCompressionASTC_LDR` | With `GL_KHR_texture_compression_astc_ldr` | From OpenGL ES 3.2 or with its extension | With `WEBGL_compressed_texture_astc` | With the feature `texture-compression-astc` |
| Blocks from a buffer | Every compressed format it samples | Every BC format on Direct3D 12, and `Bc1` to `Bc5` on Direct3D 11 | Every compressed format it samples | Every compressed format it samples | From OpenGL ES 3.1, every compressed format it samples | No | Every compressed format it samples |
| HDR profile of ASTC | From the A13 and M1 on | No | With the feature of Vulkan 1.3 or its extension | With `GL_KHR_texture_compression_astc_hdr` | With `GL_KHR_texture_compression_astc_hdr` | With the profile `hdr` of `WEBGL_compressed_texture_astc` | No |
| Compute programs | Yes | Yes | Yes | Yes | From OpenGL ES 3.1 where the device runs the `glsl310es` code | No | Yes |
| Storage images | The uncompressed color formats | From the GPU | From the GPU | The formats of the image units | From OpenGL ES 3.1 | No | `Rgba8`, `Rgba16Float`, `R32Float`, `Rg32Float` and `Rgba32Float` |
| Readable storage images | From the A11 and on every Mac | Yes | Yes | Yes | Yes | No | With the language feature `readonly_and_readwrite_storage_textures` |
| Workgroups | From the GPU, as `maxThreadsPerThreadgroup`, which allows 1024 invocations from the A11 on and on every Mac and 512 before | 1024 invocations along `x` and `y`, 64 along `z` and 1024 in all, and 65535 workgroups along each axis | From the GPU, as `maxComputeWorkGroupSize`, `maxComputeWorkGroupInvocations` and `maxComputeWorkGroupCount` | From the GPU, as `GL_MAX_COMPUTE_WORK_GROUP_SIZE`, `GL_MAX_COMPUTE_WORK_GROUP_INVOCATIONS` and `GL_MAX_COMPUTE_WORK_GROUP_COUNT` | As on OpenGL | No | From the adapter, as `maxComputeWorkgroupSizeX`, `maxComputeInvocationsPerWorkgroup` and `maxComputeWorkgroupsPerDimension` |
| Subgroups | The families Apple7 and Mac2 | No | Where the GPU reports the basic, vote, ballot, shuffle and arithmetic operations for the fragment stage | No | No | No | With the feature `subgroups` |
| Independent blend | Yes | Yes | Where the GPU has the feature | Yes | On OpenGL ES 3.2 or with an extension | No | Yes |
| Depth resolves | `SampleZero`, `Min` and `Max` on the family Apple3 and later and on every Mac | `Min` and `Max` on Direct3D 12 with programmable sample positions, none on Direct3D 11 | `SampleZero`, and `Min` and `Max` where the GPU reports them | No | No | No | No |
| Memoryless attachments | Every Apple GPU outside the simulators | No | Where the GPU has lazily allocated memory | No | No | No | No |
| Mobile GPU | On iOS, iPadOS, tvOS and visionOS | No | On Android | No | On Android | On a page whose main input is a finger | On a page whose main input is a finger |
| Anisotropic filtering | 16 | 16 | From the GPU, with the feature `samplerAnisotropy` | From the GPU, with its extension | From the GPU, with its extension | From the GPU, with its extension | 16 |
| Bias of the level of detail | No | From -15.99 to 15.99 | From the GPU, as `maxSamplerLodBias` | From the GPU, as `GL_MAX_TEXTURE_LOD_BIAS` | No | No | No |
| Border colors | From the A14 and M1 on, and on every Mac | Yes | Yes | Yes | On OpenGL ES 3.2 or with `GL_EXT_texture_border_clamp` | No | No |
| Largest buffer | From the GPU, as `maxBufferLength` | 2 GiB | From the GPU, as the smaller of `maxMemoryAllocationSize` and, on Vulkan 1.3, `maxBufferSize` | 2 GiB less 1 byte, since OpenGL names no limit | 2 GiB less 1 byte, since OpenGL ES names no limit | 2 GiB less 1 byte, since WebGL2 names no limit | From the adapter, as `maxBufferSize` |
| Storage buffers in each stage | 8 | 8 | From the GPU, as `maxPerStageDescriptorStorageBuffers`, at most 8 | From the GPU, as `GL_MAX_VERTEX_SHADER_STORAGE_BLOCKS` and `GL_MAX_FRAGMENT_SHADER_STORAGE_BLOCKS`, at most 8 | As on OpenGL from OpenGL ES 3.1, and 0 when a stage reads fewer than 4 | 0 | From the adapter, as `maxStorageBuffersPerShaderStage`, at most 8 |
| Largest storage buffer | The largest buffer of the GPU | 128 MiB on Direct3D 11, and the same on Direct3D 12 | From the GPU, as `maxStorageBufferRange` | From the GPU, as `GL_MAX_SHADER_STORAGE_BLOCK_SIZE` | From the GPU, as `GL_MAX_SHADER_STORAGE_BLOCK_SIZE` | 0 | From the adapter, as `maxStorageBufferBindingSize` |
| Indirect buffers | Every Mac and the A9 and later | Yes | Yes | Yes | From OpenGL ES 3.1 | No | Yes |
| Indirect records in one command | No | On Direct3D 12 | With the feature `multiDrawIndirect` | Yes | With `GL_EXT_multi_draw_indirect` | No | No |
| Count of indirect draws from the GPU | No | On Direct3D 12 | On Vulkan 1.2 with the feature `drawIndirectCount`, or with `VK_KHR_draw_indirect_count` | On OpenGL 4.6 or with `GL_ARB_indirect_parameters` | No | No | No |
| First instance of indirect records | Where it has indirect buffers | Yes | With the feature `drawIndirectFirstInstance` | Yes | With `GL_EXT_base_instance` | No | With the feature `indirect-first-instance` |
| Bundles recorded by the graphics API | No | No | No | No | No | No | Render bundles |
| Largest uniform block | The largest buffer of the GPU | 65536 bytes | From the GPU, as `maxUniformBufferRange` | From the GPU, as `GL_MAX_UNIFORM_BLOCK_SIZE` | From the GPU, as `GL_MAX_UNIFORM_BLOCK_SIZE` | From the GPU, as `GL_MAX_UNIFORM_BLOCK_SIZE` | From the adapter, at most 65536 bytes |
| GPU timing | Yes | Yes | Where the queue writes timestamps | Yes | With `GL_EXT_disjoint_timer_query` | With `EXT_disjoint_timer_query_webgl2` | With the feature `timestamp-query` |
| Timing of each pass | Where the GPU samples timestamps at the boundaries of a stage, as the Apple GPUs outside the simulators do | Yes | Where the queue writes timestamps | Yes | With `GL_EXT_disjoint_timer_query` | With `EXT_disjoint_timer_query_webgl2` | With the feature `timestamp-query` |
| Occlusion queries | Yes | Yes | Yes | Yes | Yes | Yes | Yes |
| First row of a render target | Top | Top | Top | Top | Top | Top | Top |
| Range of depth | 0 to 1 | 0 to 1 | 0 to 1 | 0 to 1 with `glClipControl` of OpenGL 4.5 or `GL_ARB_clip_control`, -1 to 1 without | 0 to 1 with `GL_EXT_clip_control`, -1 to 1 without | 0 to 1 with `EXT_clip_control`, -1 to 1 without | 0 to 1 |
| Passes of two views | The Apple5 and Mac2 families, through layered rendering | On Direct3D 12 with shader model 6.1 and view instancing, without `gl_FrontFacing` | With the feature `multiview` | With `GL_OVR_multiview2` | With `GL_OVR_multiview2` | With `OVR_multiview2` | No |
| Shading rates by an image | No | On the second tier of variable rate shading | With `VK_KHR_fragment_shading_rate` | No | No | No | No |
| Images of other owners | Textures, with the foveation of their owner | Textures | Textures, with the foveation of their owner where the GPU has maps of density | Textures and framebuffers | Textures and framebuffers | Textures and framebuffers | Textures |
| [Frames of buffers of the platform](#frames-of-buffers-of-the-platform) | `PixelBuffer` and `IoSurface`, in every format | `SharedHandle` in `Rgba8` and `Bgra8`, and in `Nv12` and `P010` where the GPU samples them | `HardwareBuffer` on Android, `SharedHandle` on Windows and `DmaBuf` on Linux, where the driver has their extensions | No | `HardwareBuffer` in `Rgba8`, where EGL imports it | `VideoFrame` in `Rgba8`, in a browser that has it | `VideoFrame` in `Rgba8`, in a browser that has it |
| Frame capture | The frame capture of Metal in the Debug runs of `haylen app run` | PIX or RenderDoc on Direct3D 12, RenderDoc on Direct3D 11, when one launched the app | RenderDoc when it launched the app | RenderDoc when it launched the app | RenderDoc when it launched the app | No | No |
| Vertical sync off | On macOS and Mac Catalyst | Yes, with tearing where the display allows it | Mailbox or immediate where the surface offers them | Swap interval 0 | Swap interval 0 | No, the browser paces the canvas | No, the browser paces the canvas |

The device pages explain how each graphics API reaches these values: [Metal](metal.md#capabilities), [Direct3D](direct3d.md#capabilities), [Vulkan](vulkan.md#capabilities), [OpenGL](opengl.md#capabilities) and [WebGPU](webgpu.md#capabilities).

### 3D on each graphics API

Every device draws the 3D of the engine: the materials and the surface shaders of apps, models with their skins and morph targets, every kind of light with its shadows, environments, decals, lines, points, text, sprites, particles, splats, terrain and water. The one exception is the [OpenGL ES of SwiftShader 4 in the Android emulator](#driver-issues), whose bugs leave its views without shadows and end the emulator at a lit surface, so start the emulator with `-gpu swangle` or `-gpu host`.

What differs is how some parts run. The 3D renderer reads the capabilities of the device once at its start, takes the way that the device allows and says so once in the log where the image changes. The [tier](../3d/post-processing.md#tiers) sums up the largest difference. The modern tier keeps the records of instances, lights and decals in storage buffers, and the portable tier hands them to the shaders as attributes and as a data image.

These rows change the image or an effect:

| Part of 3D | Metal | Direct3D 12 and 11 | Vulkan | OpenGL | OpenGL ES | WebGL2 | WebGPU | Without it |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Tier | Modern | Modern | Modern | Modern | Modern from OpenGL ES 3.1 where both stages read 4 storage buffers, portable elsewhere | Portable | Modern | |
| [Light in half floats](../3d/rendering.md#color-formats) | Yes | Yes | Yes | Yes | With `GL_EXT_color_buffer_float` or `GL_EXT_color_buffer_half_float` | With `EXT_color_buffer_float` or `EXT_color_buffer_half_float` | Yes | Views draw into 8 bits of sRGB. The effects that keep light or motion in half floats, such as bloom, depth of field and temporal antialiasing, do not run, blended surfaces sort in place of [weighted transparency](../3d/materials.md#weighted-transparency), `pcss`, `vsm` and `evsm` shadows take `pcf`, transmissive surfaces cast whole shadows and blended surfaces cast none. |
| [Ambient occlusion](../3d/post-processing.md#ambient-occlusion) by horizons | By default | By default | By default | By default | By default on the modern tier | When the effect asks for it | By default | Points of the hemisphere measure it. |
| [Global illumination of the screen](../3d/post-processing.md#global-illumination-of-the-screen) | Yes | Yes | Yes | Yes | On the modern tier | No | Yes | Surfaces take the indirect light of the sky alone. |
| [Caustics](../3d/lighting.md#shadows-of-transparent-surfaces) of transmissive surfaces | Yes | Yes | Yes | Yes | On the modern tier | No | Yes | Their shadows keep the tint without the bright spots. |
| Samples [weighed by their light](../3d/rendering.md#smooth-edges) | Yes | Yes | Where the GPU samples them | Yes | From OpenGL ES 3.1 | No | Yes, at 4 samples | The GPU averages them, so the edges of very bright surfaces may show steps. |
| [Reversed depth](../3d/cameras.md) | Yes | Yes | Yes | With `glClipControl` of OpenGL 4.5 or `GL_ARB_clip_control` | With `GL_EXT_clip_control` | With `EXT_clip_control` | Yes | Far surfaces of a view with a huge range of distances lose precision, which logarithmic depth brings back. |

These rows change only the cost, and the image stays the same:

| Part of 3D | Metal | Direct3D 12 and 11 | Vulkan | OpenGL | OpenGL ES | WebGL2 | WebGPU | Without it |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| [Clusters of lights](../3d/lighting.md#the-lights-that-a-view-takes) sorted on the GPU | Yes | Yes | Yes | Yes | On the modern tier | No | Yes | The CPU sorts them. |
| [Culling of copies](../3d/performance.md#culling-on-the-gpu) on the GPU | Every Mac and the A9 and later | Yes | Yes, and behind occluders with 5 storage buffers in a compute stage | Yes | On the modern tier with 4 storage buffers in a compute stage, and behind occluders with 5 | No | Yes | A batch draws the [blocks](../3d/performance.md#levels-of-a-batch) of its copies that the view reaches, or all its copies where it has no blocks. |
| Meshes of a [pool](../3d/meshes.md#many-different-meshes) in one indirect draw | Every Mac and the A9 and later | Yes | With the feature `drawIndirectFirstInstance` | Yes | On the modern tier with `GL_EXT_base_instance` | No | With the feature `indirect-first-instance` | Each mesh takes a draw of its own. |
| Casters with [skins and morph targets](../3d/render-worlds.md#skinned-and-morphed-instances) bent once for every shadow map | Yes | Yes | Yes | Yes | On the modern tier | No | Yes | Each shadow map bends their vertices again. |
| [Splats](../3d/rendering.md#gaussian-splats) sorted on the GPU | Yes | Yes | With 5 storage buffers in a compute stage | Yes | On the modern tier with 5 storage buffers in a compute stage | No | Yes | The workers of the task pool sort them. |
| Both eyes of [XR](../xr/rendering.md) in one pass | The Apple5 and Mac2 families | No | With the feature `multiview` | With `GL_OVR_multiview2` | With `GL_OVR_multiview2` | With `OVR_multiview2` | No | Each eye draws in passes of its own. |
| Pipelines of surfaces [compiled in the background](../3d/performance.md#pipelines-that-compile-in-the-background) | Yes | On Direct3D 12 | Yes | With `GL_KHR_parallel_shader_compile` or `GL_ARB_parallel_shader_compile` | With `GL_KHR_parallel_shader_compile` | With `KHR_parallel_shader_compile` | Yes | A pipeline compiles when its first draw needs it. |

An app asks at run time with [`graphics3d.capabilities()`](../lua-api/graphics3d.md#graphics3dcapabilities), which tells how every feature, effect and antialiasing runs on the device, and never by the name of a graphics API:

```lua
local graphics3d = require('haylen.graphics3d')

local bounce = graphics3d.capabilities().effects.screenGlobalIllumination
if bounce.state ~= 'supported' then
    print('The light of the walls does not bounce here. ' .. bounce.reason)
end
```

The renderer draws by the same answers. The test `DrawsEachFeatureAsTheCapabilitiesTell` of `GpuRenderer3DTest` draws every feature, effect and antialiasing on the device of a graphics API and fails where the views and the answers disagree. It passes on Metal, Vulkan, OpenGL, OpenGL ES, WebGPU and WebGL2, and it has not run on Direct3D yet.

A plugin that needs a capability of its own reads it from the capabilities of `graphics.capabilities()`, and an effect of a plugin answers its `getSupport` in the same way. The table [3D and XR](../tools/distribution.md#3d-and-xr) lists which platform draws through which graphics API.

## Choosing the graphics API

A build compiles the device of every API of its platform, which the CMake list `HAYLEN_GRAPHICS_APIS` names, as the [build guide](../tools/build.md#cmake-options) describes. When the app starts, the platform layer tries the APIs in an order and keeps the first one whose device starts. It logs the API it chose and why each earlier one failed, such as a machine without Vulkan or a driver that cannot draw into the window that the system gave the app.

| Platform | Default order |
| --- | --- |
| macOS, iOS, iPadOS, Mac Catalyst, tvOS and visionOS | Metal |
| Windows | Direct3D 12, Direct3D 11, Vulkan, OpenGL |
| Linux | Vulkan, OpenGL |
| Android | Vulkan, OpenGL ES |
| Web | WebGPU, WebGL2 |
| A port with a device of its own | The API `port`, then the APIs of the engine it compiles |

Three things change the order. Each one puts its APIs first, and the APIs of the build that it leaves out follow in the default order:

- The key `window.graphicsApis` of `haylen.json`, an array of names such as `["vulkan", "openGl"]`. A name that is not a graphics API stops the app with an error, and a name that the build lacks is skipped, so one list serves every platform.
- The option `--graphics-api <name>` of the player, which replaces the list of `haylen.json`. An Android app takes it from the extra `dev.haylen.graphicsApi` of the intent that launches it, as the [development mode](../tools/distribution.md#development-mode) describes.
- On the web, the address of the page, such as `?graphicsApi=webGl2`, which the page hands to the runtime as `Module.haylen.graphicsApi`.

```json
{
  "window": {
    "graphicsApis": ["vulkan", "openGl"]
  }
}
```

```sh
haylen --dev my-app --graphics-api openGl
```

The class `platform::GraphicsStartup` of the player walks that order for every platform layer, for the first app, for each app after it and for each device that replaces a lost one, starting from the API that started last. Each API opens the window through the surface part of `haylen.platform.Window`, with `openFor`, and starts its device through `gpu::Devices` on the surface that `getSurface` describes, and the first that starts keeps the window. An API that fails closes the window, logs why and gives way to the next one, and the app ends with a sentence once no API is left. Some APIs need other window flags than others, such as an OpenGL context or a Metal layer, so the window opens again for each API that the startup tries. WebGPU gets its adapter and device from the browser in a later turn of the event loop, so `gpu::Devices::prepare` starts the request and the platform layer keeps running frames until it is ready.

The option `adapter` of `gpu::DeviceOptions` asks a device for the most powerful GPU, `HighPerformance`, the GPU that uses the least power, `LowPower`, or the software rasterizer of its API, `Software`, such as WARP on Direct3D, Mesa lavapipe on Vulkan or the fallback adapter of WebGPU. The GPU tests set them through `HAYLEN_TEST_GPU_SOFTWARE` and `HAYLEN_TEST_GPU_LOW_POWER`, as the [testing guide](../tools/testing.md#the-gpu-tests) describes.

### Machines with two GPUs

Many laptops have two GPUs: an integrated GPU that saves power and a discrete GPU that draws faster. The player and the apps draw on the discrete GPU unless the app asks for the other one with the key `window.adapter` of `haylen.json`, which sets the option `adapter` of every device it makes.

```json
{
  "window": {
    "adapter": "lowPower"
  }
}
```

Direct3D, Vulkan and WebGPU list every GPU, and each device takes the one that the option asks for. OpenGL lists no GPU. On Windows, the drivers of NVIDIA and AMD pick the GPU of OpenGL for the whole process from two variables that the executable exports, `NvOptimusEnablement` and `AmdPowerXpressRequestHighPerformance`. Every executable of the engine on Windows exports them: the player, the apps that the backends and `haylen_add_app` build, and the test programs. The drivers read them when the process starts and again when the first context of OpenGL opens, and a 1 in either read takes the discrete GPU. So the executable exports them at 0, and `gpu::Devices::prepare` sets them before the first context opens: to 1 for an app that wants the discrete GPU, and left at 0 for an app whose adapter is `lowPower`, so OpenGL draws on the integrated GPU as well. An executable that a project builds in another way compiles the file `src/gpu/windows/AdapterPreferenceExports.cpp` of the engine to get the same choice. The settings of the driver and the graphics settings of Windows, where a person picks the GPU of an app, come before what the app asks for.

## Driver issues

Some drivers have bugs that the tests on their GPUs showed, which the devices work around. The table `gpu::DriverIssues` of `engine/src/gpu/DriverIssues.cpp` lists them, each with the reason that the device logs. An entry names the graphics API, a piece of the name the driver gives its GPU, which an entry for every GPU leaves out, and the versions that have the bug where they are known, as a piece of the version text of the driver or, where the API numbers its drivers, the last version number, so a newer driver that fixed it leaves the entry.

| Driver | Issue | What the device does |
| --- | --- | --- |
| Vulkan of the PowerVR Rogue GE8320, up to the driver 5776728 | Some pipelines fail with `VK_ERROR_OUT_OF_HOST_MEMORY`, and `vkCreateGraphicsPipelines` never returns for others. | The Vulkan device refuses the GPU, so the platform draws through OpenGL ES, the next API of the order, and logs why. |
| OpenGL ES of the Xclipse GPUs, through ANGLE | The driver names `GL_OES_texture_float_linear` but samples the 32-bit float formats with the nearest texel. | The `filter` of the 32-bit float formats in `Capabilities::formats` is `false`. |
| OpenGL ES of Qualcomm, before the driver version 490 | `glClipControl` of `GL_EXT_clip_control` applies the origin `GL_UPPER_LEFT` wrongly, so every pass into a render target comes out upside down, as on the Adreno 610 with Android 10. Other drivers of Qualcomm take the range of the depth over only once `glDepthRangef` sets it again. | On OpenGL ES the vertex stages turn the images on every driver, the origin stays at the lower left, and the device sets the depth range once more after `glClipControl`. |
| OpenGL ES of the Mali-G72, driver r19p0 | Some draws of a pass that follows another pass whose commands the driver still holds reset the context as guilty, and the frame is lost, so a scene leaves its target untouched in some runs. | Every pass ends with `glFlush`. With it the renderer scenes passed 45 times out of 45 on the Mali-G72 of Android 10, where 23 runs out of 24 failed without it. |
| OpenGL ES of AMD, driver 25.10 | The driver names `GL_EXT_disjoint_timer_query` and measures its queries, but refuses `GL_GPU_DISJOINT_EXT` in `glGetIntegerv`, `glGetInteger64v`, `glGetBooleanv` and `glGetFloatv` with `GL_INVALID_ENUM`, an error that the debug output reports in each frame whose timing the device reads. | The GPU timer reads no disjoint state, as on OpenGL, which has none. A probe on the AMD Radeon PRO V620 found the call, and the tests of the OpenGL ES context passed there with the entry. |
| OpenGL of AMD | The GPU hangs in the first frames that draw with new programs while the compiler threads of the driver still work on the shaders it compiled before, and the GPU reset that follows loses the context. On the AMD Radeon PRO V620, the render benchmark hung in its scene of shapes in every run with an empty shader cache, with the driver 25.10 on Linux, where the host reset the GPU, and with the driver 25.1.1 on Windows, which logged a timeout detection and recovery of the GPU. On Linux it hung even with `glFinish` after each frame, a flush after each pass or the link of each program awaited, and never once the cache held the shaders. | The device asks the context to compile on the thread that asks for it, with `glMaxShaderCompilerThreadsKHR(0)` of `GL_KHR_parallel_shader_compile` or `GL_ARB_parallel_shader_compile`. With it the scene passed every run with an empty cache on both systems, and the first frames take as long to compile as with the compiler threads. |
| OpenGL of AMD | A pass of two views that starts at the second layer of an array draws nothing of the first view, and one that starts later nothing of both, while it clears their layers, in every run and format on the AMD Radeon PRO V620 on Windows. The passes that start at the first layer, such as both eyes of XR, keep both views there, and the drivers of NVIDIA and Mesa keep them at every layer. | Such a pass attaches an array view of the image that starts at its layer, as a pass into the faces of a cube does. |
| Vulkan of the Adreno 610, up to the driver 512.415 | The swapchain takes no timeout in `vkAcquireNextImageKHR` but an endless one, which it waits for whatever the call asks, and logs `non-infinite timeouts not yet implemented` at every other timeout, so every frame of Android 11 wrote a warning to the log. | The swapchain waits for its next image without a timeout. Elsewhere it waits at most one second and leaves a frame without an image when the window system keeps every image that long. |
| Vulkan of the Adreno 610, driver 512.415 | A pipeline whose SPIR-V holds a function with a parameter of medium precision fails with `VK_INCOMPLETE`, and the log says `Failed to link shaders.` without a reason, so nothing of 2D draws. The same precision on locals, results, globals and outputs links. | No function of a shader takes a parameter `mediump` or `lowp`, and a value that needs the precision is copied into a local of it. The test `ShaderPrecisionTest` refuses such a parameter in every shader of the repository. |
| Vulkan of the Adreno 610, driver 512.415 | A lit surface of 3D that reads the occlusion image before the loop of the lights and keeps any of its values through the loop loses the light of the sun in blocks of two by two pixels, or over most of a floor. The picture stays wrong with the four channels packed into one number, with every channel raised to 1 and with the use of the value behind a branch that never runs. | A light that has a contact shadow, a shadow volume or a planar shadow reads the occlusion image inside the loop, and the ambient light reads it after the loop, so no value of it lives through the loop. The floor of the test `G3D-001` is then right, and its view takes 43.5 ms instead of 48. |
| Vulkan of the Adreno 610, driver 512.415 | A dispatch after `vkCmdSetViewport` or `vkCmdSetScissor` in a command buffer that has no graphics pipeline bound yet reads the missing pipeline and ends the app, as a pass that waits for its pipelines and draws nothing before the culling of 3D did. | The viewport, the scissor, the blend color and the stencil reference are recorded right before a draw, once its pipeline is bound, so a pass that draws nothing leaves none of them behind. The test `GpuComputeTest.RunsAfterAPassThatDrawsNothing` runs that frame. |
| OpenGL ES of the Adreno 610, driver 415.0 | The compiler ends with `Internal compiler error: Error: array indexing out of boundary` on a function that takes a `samplerExternalOES` as a parameter, whatever the function does with it, while a stage that reads the same texture where it declares it compiles. So no frame of a camera or a video of a plugin drew on Android 10. | On every OpenGL ES the function that reads a stream frame becomes a definition of the preprocessor in the program of external textures, so no function takes one as a parameter. The test `GpuShaderPackageTest.MakesEveryProgramOfTheRenderer` makes that program. |
| OpenGL ES of the Adreno 610, driver 415.0 | `glCompressedTexSubImage3D` counts the size of the data from the top of the level instead of from its `yoffset`, so a row of 32 bytes at the second row of blocks takes 64 and one at the third 96, and every row but the first one fails with `GL_INVALID_VALUE`. `glCompressedTexSubImage2D` counts right. | Blocks from a buffer reach a layer of an array or a cube array as one whole level in one call on every driver, from rows that a copy packed when they hold bytes between them. The test `GpuTextureTest.CopiesBlocksFromABufferIntoEveryLevelAndLayer` copies every compressed format that way. |
| OpenGL ES of the Adreno 610, driver 415.0 | `glBlitFramebuffer` into an array texture lands in the first layer of the mip level, whatever layer `glFramebufferTextureLayer` attached, from a target of one sample and of several. `glClear`, `glReadPixels`, draws and blits that read a later layer reach that layer. | A resolve into a later layer blits into a flat image of its own and draws that image into the layer with `opengl::DrawnResolve`. The test `GpuTextureTest.ResolvesIntoAMipLevelAndALayer` reads that layer. |
| OpenGL ES of the Adreno 610, driver 415.0 | A dispatch runs before a `glCopyBufferSubData` in front of it when a dispatch came before that copy too, so the copy reads what the later dispatch wrote. `glMemoryBarrier` changes nothing, and a flush after the copy keeps the order. Draws, uploads and dispatches that read the buffer keep their place. | A dispatch whose program writes a buffer that a copy since the last such flush reads flushes first, and no other dispatch does. The test `GpuComputeTest.OrdersCopiesBetweenComputePassesThatWriteOneBuffer` copies between two passes. |
| OpenGL ES of the Adreno 610, driver 415.0 | A dispatch inside a `GL_TIME_ELAPSED` query, which the GPU timer places around each pass, reads the uniforms of the dispatch before it when their buffer changed and stayed bound and a flush came between the two, however the bytes reached the buffer. So a texture that took several frames to compress lost every part but the first and the last. A binding of the same range, a storage buffer and a draw read the new bytes. | A write to a uniform buffer lets the device bind its range again. The test `GpuTextureCompressionTest.CompressesALargeTextureOverSeveralFramesIntoItsTarget` compresses over three frames. |
| OpenGL ES of the Adreno 610, driver 415.0 | A pass that starts with `glInvalidateFramebuffer` is lost when an earlier pass of the frame cleared the same framebuffer inside a timer query, a `GL_TIME_ELAPSED` query or a pair of timestamps, so the target keeps the cleared color. The first copy into a state of a texture simulation went missing that way. A flush between the two passes keeps the pass, and so does a clear in place of the invalidate, while an invalidate at the end of a pass loses nothing. | A pass clears the attachments whose old contents it does not need instead of invalidating them, which spares the GPU loading them too. The test `GpuTextureSimulationTest.StepsTheStatesAsTheCpuDoes` copies into a state and steps it. |
| OpenGL ES translator of the Android emulator, on ANGLE and SwiftShader | `glCompressedTexSubImage3D` drops the blocks at the start of a buffer, whose offset of 0 it reads as no data, and the blocks of a level smaller than a block when the call names one layer, and reports no error for either. The same blocks from memory, at another offset and into a flat texture arrive. | The device reports `blockCopies` as false for every format there, so textures compress on no GPU of that emulator, and the test of the copied blocks says that the device takes none. |
| OpenGL ES translator of the Android emulator, on ANGLE and SwiftShader | `glGetProgramBinary` hands over the code of a program, and `glProgramBinary` links no program from it, not even in the same context, and gives no reason. | The device keeps no programs between the runs of an app there and compiles them in every run. |
| Vulkan of Android 10, on every GPU | A swapchain that another one replaced through `oldSwapchain` has no window any more, and `vkDestroySwapchainKHR` still asks that window to stop its frame timestamps, so an app that reads them with `VK_GOOGLE_display_timing` ends as the phone turns. | A swapchain that measures its display goes before the next one comes, on every version, so none replaces another. The GPU finished its frames by then. |
| Vulkan of the Adreno 630, up to the driver 512.331 | A pass that loads the depth of a format without stencil, discards it and clears the stencil that the format has no plane for reads that depth as cleared. | A pass that keeps the depth of a format without stencil also stores the depth and keeps the stencil. With it the test of kept depth passed on the Adreno 630 of Android 9 with 32-bit and 16-bit depth. Without it the test failed with every other change tried there: the depth resting in its attachment layout or in the general layout, the image without the sampled usage or in transient memory, a pass between them that only keeps the depth, a barrier on all commands before each pass, and a store of the depth alone. |
| OpenGL ES of the Android emulator through its translator on SwiftShader 4.0.0.1, the `-gpu swiftshader_indirect` of the x86_64 images on a Linux host | `glClear`, `glClearBufferfv`, `glReadPixels` and `glBlitFramebuffer` reach the first layer of an array or a volume texture whatever layer `glFramebufferTextureLayer` attached, while draws reach that layer. A probe on the x86_64 image of Android 17 cleared layer 1 of an array into layer 0, read layer 0 back for layer 1 and blitted nothing into any layer, and a draw into layer 1 wrote layer 1. Faces of a cube clear correctly. | A pass clears a color attachment at a later layer of an array, a cube array or a volume by drawing the clear color over it with a small program of its own, `opengl::DrawnClear`, in a framebuffer that holds that layer alone, which clears the depth and the stencil of such a layer by drawing too, and clears every other attachment with `glClearBufferfv`. A resolve into a later layer blits into a flat image of its own and draws that image into the layer with `opengl::DrawnResolve`. |
| OpenGL ES of the Android emulator through its translator on SwiftShader 4.0.0.1, the `-gpu swiftshader_indirect` of the x86_64 images on a Linux host | The draws of a pass into a layer after the first of a depth texture of an array land in another layer, for every depth format: the depth drawn into the third layer of an array of three reads in the second one, and the third one keeps none. | The OpenGL device reports `depthLayers` as false there and refuses a depth attachment at a later layer, and the GPU test that draws depth into one layer of an array skips with that reason. |
| OpenGL ES of SwiftShader 4.0.0.1, directly and through the translator of the Android emulator, the `-gpu swiftshader_indirect` of the x86_64 images on a Linux host | `glClearBufferfv` on a multisampled renderbuffer of `GL_SRGB8_ALPHA8`, `GL_RGB10_A2` or a float format clears one of its samples, so the resolve that `glBlitFramebuffer` makes reads the clear color divided by the count of samples, while a draw reaches every sample and `GL_RGBA8` clears every sample. A draw whose draw buffers leave the first color attachment out reaches only one sample of a multisampled renderbuffer at a later attachment, in every format. A probe on SwiftShader 4.0.0.1 on Linux and the GPU tests on the x86_64 image of Android 17 showed it with 2 and 4 samples, and a probe there that drew into the second of two attachments of 4 samples left three samples of it as they were. | A pass clears every multisampled color attachment by drawing the clear color over it with `opengl::DrawnClear` in a framebuffer that holds that attachment alone, which reaches every sample. |
| OpenGL ES of SwiftShader 4.0.0.1, directly and through the translator of the Android emulator, the `-gpu swiftshader_indirect` of the x86_64 images on a Linux host | A draw writes the depth of a texture of `GL_DEPTH_COMPONENT32F` in other places than the lookups of that texture read, so the test `GpuDepthStencilTest.DrawsDepthWithoutColorTargets`, whose plane covers the left half of a shadow map, read every other whole row as covered. A probe of the `libGLESv2` of SwiftShader that the Linux emulator ships, with the calls of the device, showed the rows with and without a color attachment, through the viewport and the scissor, and with `glTexStorage2D` and `glTexImage2D`, while clears, `GL_DEPTH_COMPONENT16`, `GL_DEPTH_COMPONENT24`, `GL_DEPTH24_STENCIL8` and `GL_DEPTH32F_STENCIL8` kept every texel. | A texture of `Depth32Float` is made as `GL_DEPTH32F_STENCIL8`, whose depth a pass attaches and clears alone, so it keeps 32-bit float depth. The same probe read the half that the plane covered with that format. |
| OpenGL ES of SwiftShader 4.0.0.1, directly and through the translator of the Android emulator, the `-gpu swiftshader_indirect` of the x86_64 images on a Linux host | A draw whose color writes are all closed, by `glColorMask` or by `GL_NONE` draw buffers, skips its fragment stage and loses the depth that the stage writes through `gl_FragDepth`, so the depth prepass of a view with logarithmic depth leaves the depth of clip space, which the lit draws fail against. | The device reports `colorlessFragmentDepth` as false, and 3D views with logarithmic depth draw without their depth prepass, with the same image, which the log says once. |
| OpenGL ES translator of the Android emulator on SwiftShader 4.0.0.1, the `-gpu swiftshader_indirect` of the x86_64 images on a Linux host | A draw that samples any depth texture through a sampler that does not compare, beside the lookups of a sampler that compares, breaks those comparisons, so every light that reads a shadow map comes out as 0, against GLSL ES 3.00 §8.8 and OpenGL ES 3.0 §3.8.2, which give each unit the comparison of its own sampler. | The device reports `depthReadsBesideComparisons` as false, and 3D views draw without shadows there, as on a device that samples no depth image, which the log says once. |
| OpenGL ES of SwiftShader 4.0.0.1, which the Android emulator draws through with `-gpu swiftshader` or `-gpu swiftshader_indirect` on a Linux host | A lit surface of 3D ends the emulator. The driver crashes in the code that it makes for a stage whose functions hold many local values together, although OpenGL ES 3.0 sets no such limit. A probe on the libraries of the emulator drew a fragment stage of 35 functions with an array of 100 `vec4` each and crashed with 36, which fits a room of 4096 vectors for the locals of all functions of a stage, and the smallest lit program of the engine takes more. The kernel log of the host shows a `segfault` of a `RenderThread` of the emulator. | Nothing in the app can keep the driver from crashing. Start the emulator with `emulator -avd <name> -gpu swangle`, which draws OpenGL ES through ANGLE on the Vulkan of SwiftShader, or with `-gpu host` on a machine with a GPU. The [GPU tests](../tools/testing.md#the-gpu-tests) start theirs with `swangle`. |
| OpenGL ES translator of the Android emulator, on ANGLE and SwiftShader with `-gpu swangle` | The driver names `GL_OVR_multiview` and `GL_OVR_multiview2` and compiles programs of two views, but `glFramebufferTextureMultiviewOVR` attaches nothing and reports no error, so the framebuffer has the status `GL_FRAMEBUFFER_INCOMPLETE_MISSING_ATTACHMENT`, which a probe of the driver without the engine showed. | Every OpenGL device asks a framebuffer of two layers for its status as it starts, and reports `multiview` as false where the views do not attach, so each view draws in a pass of its own. |
| OpenGL ES of ANGLE on SwiftShader, which the Android emulator draws through with `-gpu swangle` | The compute program that traces the paths of 3D never finishes compiling. On a Linux host the emulator held 13 GB of memory after 12 minutes and still compiled, and a machine with 16 GB ended it. The Vulkan of the same SwiftShader compiles the program. | The device reports `largeComputePrograms` as false, and 3D views trace no paths there, which the log says once with the reason. |
| OpenGL of Mesa llvmpipe, up to Mesa 26.0 | Anisotropic filtering takes its samples and its level of detail from the slopes of the coordinate between neighboring pixels and ignores the slopes that `textureGrad` gives the lookup. So a material that reads its texture at points that jump from one pixel to the next, which `haylen_texture` reads at the footprint of the pixel, reads the smallest level instead, and the test `GpuRenderer2DTest.ReadsTexturesAtThePixelFootprintWherePointsJump` read no texel of the full texture on Mesa 26.0.8 in Linux. Mesa 26.1 passes the slopes of the lookup to anisotropic filtering, and the test passed with anisotropic filtering on Mesa 26.2.4. | Samplers filter without anisotropy. OpenGL names no number for its drivers, so the device numbers a driver of Mesa from the version of Mesa in its version text, as Mesa numbers its Vulkan drivers, and a newer Mesa leaves the entry. |
| Vulkan of gfxstream in the Android emulator, up to Mesa 24.2, the `-gpu swiftshader_indirect` of the x86_64 image of Android Automotive 16 on a Linux host | `vkSetDebugUtilsObjectNameEXT` reads the handle of an image as an object of the Vulkan runtime of Mesa, which the images of gfxstream are not, and crashes on a null pointer, so the first texture that the engine made ended the app. | Objects take no names, so GPU debuggers show them without the labels of the engine. |
| WebGL2 of Chrome and the browsers built on Chromium, which Chrome 159 on macOS showed | The framebuffer bound to `READ_FRAMEBUFFER` does not stay bound for the GPU process of the browser, although the page binds no other and `getParameter` still names it. Every `blitFramebuffer` after that fails with `INVALID_OPERATION`, since its source lacks a color attachment or is its own target, until the page binds the framebuffer again. So a multisampled 3D view keeps its last image. A page of a few calls without the engine, which binds the framebuffer once, showed it as an app does: in runs of 20 seconds with the software GPU, at least 442 of its 3,280 blits failed, and at least 597 of the 2,847 of the app of `engine/tests/data/web-context-loss` with a multisampled view. On the GPU of a Mac about 1 of 1,000 failed. | Every blit and readback flushes and binds the framebuffer that it reads again, through the default framebuffer, since Chromium skips a binding that repeats the last one. With it none of the 5,410 blits of the page failed and none of the 2,963 of the app, while the binding without the flush left 3 of 3,039 failing. |
| WebGL2 of every browser, which Chrome 159 on macOS showed through ANGLE on Metal | `invalidateFramebuffer` of an attachment that is a layer of an array or a volume texture loses every layer of its mip level, for colors and depths, although OpenGL ES 3.0 invalidates the attached layer alone. So of the pictures of decals and cookies of 3D, which passes without the old contents copy into the layers of one array, only the last one stayed. A page of plain WebGL2 showed the same in the same browser, where a clear in place of the invalidate left the other layers as they were, the faces of cubes stayed, and SwiftShader kept every layer. Safari hides the name of its driver, so no page can tell which browsers draw through ANGLE on Metal. | A pass clears such a layer whose old contents it does not need, which spares a tile GPU loading it as the invalidate does, and keeps one that it would discard. Cubes and flat images keep the invalidate. |
| WebGL2 of Chrome and the browsers built on Chromium, which Chrome 159 on macOS showed | `getError` answers `INVALID_OPERATION` once a fence passes a copy into a buffer of indices whose usage is `STREAM_READ`, `STATIC_READ` or `DYNAMIC_READ`, although the bytes arrive right. The browser copies such a buffer ahead of its read and binds it to a target that takes no indices for that. A page of a few calls without the engine showed it on the software GPU and on the GPU of a Mac, and showed no error without the fence or with the usage `STREAM_COPY`. | A readback of a buffer of indices, such as the one of the triangles that the debug view `wireframe` shows, copies them into a buffer of the usage `STREAM_COPY`. |
| WebGL2 of Chrome and the browsers built on Chromium, which Chrome 159 on macOS showed | `getError` answers `INVALID_VALUE` after the page deleted a program that the driver still linked. The browser watches the link of every program for the extension `KHR_parallel_shader_compile`, and once such a program is gone it counts the link as done and reads its result from the program that no longer exists, which the GPU process of Chromium 159 does in `ProcessQueries` of its passthrough decoder. The next frame then logged an error of a pass that did nothing wrong, such as the first frame of a scene after one that the person left while it loaded. On SwiftShader the links ended before the page deleted their programs. | A program whose link the device has not read yet is deleted once the driver tells that it is done, which each frame asks without waiting. |

A new entry comes with the evidence of a test on the GPU, a unit test in `DriverIssuesTest` and a row in this table.

The Direct3D 11 driver of the NVIDIA GeForce MX110 copies a part of a buffer of the usage `D3D11_USAGE_IMMUTABLE` from the first byte of the buffer, whatever byte the box of `CopySubresourceRegion` starts at, while it copies the same part of a buffer of the usage `D3D11_USAGE_DEFAULT` right, and the software device copies the immutable one right too. So the Direct3D 11 device makes every immutable buffer that is a `copySource` with the default usage on every GPU, which `GpuBufferTest.ReadsASmallBufferBackWhileTheFrameUploadsIntoItsNeighbors` checks.

The same translator of the Android emulator on SwiftShader 4.0.0.1 compiles a constant array that a shader indexes with a value it computes, such as `const vec3 directions[6]` read at `directions[face]`, into a read of one fixed element, whether the array is global or local and whatever type it holds, while arrays that are not constant and uniform arrays read the element of their index. No shader of the engine indexes a constant array that way, and a shader of an app that must run on that emulator computes the value or keeps the array in a uniform block instead.

The OpenGL ES of SwiftShader 4.0.0.1, directly and through the translator of the Android emulator, compiles two kinds of jumps inside loops wrong. A pixel that takes `continue` leaves the loop, so the march of the reflections of the screen, whose first step lay in front of the floor, ran one step and found no surface. A `return` inside a loop gives values that change from frame to frame, which drew the box of the test `GpuRenderer3DTest.MirrorsAGlowingBoxInAPolishedFloorWithTheReflectionsOfTheScreen` over the bottom rows of the floor. A probe of the `libGLESv2` that the Linux emulator ships, with the GPU tests of the engine, showed both, and `break` works there. So the shader compiler rewrites every `continue` and every `return` inside a loop of the code of `glsl300es` and `glsl310es` into a flag and a `break` with the same meaning, which every compiler takes, and the shaders of the engine and of apps keep every form of loop.

The OpenGL ES of SwiftShader 4.0.0.1, directly and through the translator of the Android emulator, crashed in the code that it generated for a fragment stage that wrote `gl_FragDepth` from both the depth and the `w` of `gl_FragCoord`, and through the translator the crash ended the emulator, while the same stage with either one alone ran. No shader of the engine reads both, since logarithmic depth takes the distance of a fragment from the `w` alone, and a shader of an app that must run there reads one of them.

The Vulkan driver of the Android 16 (API 36) emulator images crashes inside `vkSetDebugUtilsObjectNameEXT` when the device names an image, which it does only with validation on, in Debug builds and tests. The driver of the Android 17 (API 37) images names every object correctly, so the GPU tests of CI run on an API 37 image, and an app that draws through Vulkan with validation on an older emulator image needs a newer image.

WebGL2 of Chrome 159 on macOS, through ANGLE on Metal on an Apple M4, gave derivatives inside a branch over a uniform wrong values at the edges of the triangles, although GLSL ES 3.00 defines them there. The water of 3D showed it as squares of two pixels along its mesh, while the same water on WebGPU of the same browser had none. The cause inside the driver is not known. A shader that takes its derivatives before the branch does not depend on it, as the water does.

Metal on the A10X of the first Apple TV 4K, of the Apple3 family, with tvOS 26.6.1, ended a program of a lit surface with an address fault of the GPU, `kIOGPUCommandBufferCallbackErrorPageFault`. The program read the cascades of the sun in a loop inside its loop of the lights. A probe that drew one sheet with it, without the engine, failed in each of 4 runs, while the validation of shaders on an Apple M4 reported nothing. Four versions of the program each passed 4 runs: with a single cascade, without the tint of transparent casters, with the blend of the cascades written another way over the same reads, and with the reads of the sun before the loop of the lights. The version that makes the same reads points to the machine code and not to an address of the shader, but the exact construct that fails is not known. The shader library reads the sun before the loop of the lights, which is also faster there, as [the next section](#blended-draws-over-several-samples) shows.

### Blended draws over several samples

A blended draw over several samples costs more on the A10X the more values its fragment stage holds at once. A probe drew a sheet of 1920 by 1080 with fragment stages of the same amount of work, and took the time of the GPU over 4 samples:

| Vectors of four 32-bit floats held at once | Opaque | Blended |
| --- | --- | --- |
| 4 | 123 ms | 138 ms |
| 8 | 134 ms | 287 ms |
| 16 | 130 ms | 361 ms |
| 32 | 238 ms | 1251 ms |

The lit surface of the engine takes about 9 ms opaque and 10 ms blended with one sample, and 13 ms opaque and 50 ms blended over 4, while a short stage blends over 4 samples as fast as over one, so neither the blending nor the samples are the cost by themselves. An alpha of 1 and the depth writes change almost nothing. So a fragment stage that draws blended reads what needs many values, such as the filter of a shadow, first, while it holds few others.

### Cube arrays and multisampled textures on OpenGL ES

GLSL ES 3.00 has no multisampled textures, which GLSL ES 3.10 brings, so the shader compiler writes the `glsl300es` code of a program that reads one as GLSL ES 3.10, `#version 310 es`. The OpenGL ES device reports `multisampledTextures` from OpenGL ES 3.1 on, where its multisampled images that programs may read are textures of `GL_TEXTURE_2D_MULTISAMPLE` made by `glTexStorage2DMultisample`, and WebGL2 has none. GLSL ES 3.00 has no cube arrays, and GLSL ES 3.10 has them only behind an extension. So the shader compiler writes the `glsl300es` code of a program that samples a cube array as GLSL ES 3.20, `#version 320 es`, and every other program as GLSL ES 3.00. An OpenGL ES context compiles that code only from OpenGL ES 3.2 on, so the OpenGL ES device reports `cubeArrays` only there and refuses such a program elsewhere. WebGL2 runs GLSL ES 3.00 alone and has no cube map array target, so it never has cube arrays. The graphics layer refuses an image of the type `CubeArray` and a shader that samples one on a device without them, with a sentence that names the graphics API.

## Status of the devices

This table separates what is implemented, what compiles and what was tested, on each platform. "Tested" means that the GPU tests, the conformance suite and the reference images of the 2D renderer, passed there, unless the row says otherwise.

| Device | Platform | Implemented | Compiled | Tested |
| --- | --- | --- | --- | --- |
| Metal | macOS | Yes | Yes, for Apple silicon and Intel Macs, while CI compiles only Apple silicon | On the Apple GPU of a Mac, with the engine tests, the headless test project, the test port and the SDK check. No Intel Mac, since CI runs only the common platforms, which leave Intel Macs out. |
| Metal | iOS and iPadOS | Yes | For devices and the simulator, with the GPU test app signed for an iPhone | On the iPhone and iPad simulators of iOS 27 with `haylen engine test --gpu --target ios-simulator`, and on an iPhone 13, an A15 with iOS 27.0.1, with `haylen engine test --gpu --target ios`: the GPU tests, the whole test project in Debug, turns between landscape and portrait, Haylen Island, an app in portrait and the protected release of the test project. On the iPad Pro 13-inch (M5) simulator, the UI tests of `haylen app test samples/tests` resized the window of the Debug test project in Windowed Apps, tiled it to each half and resized it there, and resized it by its corner in Stage Manager, and at every size the framebuffer followed the window and the surface check logged no error. No physical iPad. |
| Metal | Mac Catalyst | Yes | Yes | On the Apple GPU of a Mac with `haylen engine test --gpu --target catalyst`. |
| Metal | tvOS | Yes | For devices and the simulator | On the Apple TV simulator of tvOS 27 with `haylen engine test --gpu --target tvos-simulator`, and on the first Apple TV 4K, an A10X of the Apple3 family with tvOS 26.6, with `haylen engine test --gpu --target tvos`: the GPU tests, a sprite batch whose last texture binds at slot 31, the whole test project in Debug, Haylen Island and the protected release of the test project in Release. |
| Metal | visionOS | Yes | For devices and the simulator, in the `xros` and `xros-simulator` slices of `Haylen.xcframework`, with the test project for the simulator | On the Apple Vision Pro simulator of visionOS 27 with `haylen engine test --gpu --target visionos-simulator`, where the GPU tests passed, and with the whole test project in Debug, which ran 451 tests without a failure. The UI tests of `haylen app test` tapped a category of the menu of the test project, which the simulator delivers as a look and a pinch, and played the start of Haylen Island, both without an error in the log. No physical Apple Vision Pro. |
| Direct3D 12 | Windows | Yes | Yes, with MSVC in one build with the other three APIs of Windows | On an NVIDIA GPU, on an Intel GPU with `HAYLEN_TEST_GPU_LOW_POWER=1` and on WARP with `HAYLEN_TEST_GPU_SOFTWARE=1`. The whole test project passed in a window. On the NVIDIA Tesla T4 of a cloud machine with Windows Server 2022 and the driver 596.86, with the debug layer, the benchmarks and the four stress tours in a window. On the AMD Radeon PRO V620 of a cloud machine, a quarter of the GPU that the host shares, with Windows Server 2025 and the driver 25.1.1 (32.0.12033.5037), with the benchmarks, the sprite benchmark and the four stress tours in a window, but without the debug layer, which the Graphics Tools of Windows did not install in 20 minutes. |
| Direct3D 11 | Windows | Yes | Yes, in the same build | On an NVIDIA GPU, on an Intel GPU and on WARP, as Direct3D 12. The whole test project passed in a window. On the NVIDIA Tesla T4 and on the AMD Radeon PRO V620 of cloud machines, as Direct3D 12. |
| Vulkan | Windows | Yes | Yes, in the same build | On an NVIDIA GPU, and on an Intel GPU with `HAYLEN_TEST_GPU_LOW_POWER=1`. The whole test project passed in a window. On the NVIDIA Tesla T4 and on the AMD Radeon PRO V620 of cloud machines, with the validation layers of the Vulkan SDK, the benchmarks and the four stress tours in a window. |
| Vulkan | Linux | Yes | Yes | On the NVIDIA Tesla T4 of a cloud machine with Ubuntu 24.04 and the driver 595.91, with the validation layers, the engine tests in a Release build, the benchmarks and the four stress tours in an Xvfb window, on the AMD Radeon PRO V620 of a cloud machine with Ubuntu 24.04 and the kernel 6.8, both on Mesa RADV 25.2.8 and on the Vulkan driver of AMD 25.10, with the validation layers, the benchmarks and the four stress tours in a Weston window, and on Mesa lavapipe, the software rasterizer, in a container, with the engine tests, the headless test project and the test port. |
| Vulkan | Android | Yes | Yes | On the Android emulator and on six phones and tablets. The GPU tests run from an installed test app, since a program that `adb shell` starts finds no Vulkan GPU on the Mali-G72 of Android 10. They passed on the PowerVR DXT-48-1536 and the Adreno 830 of Android 16, the Xclipse 530 of Android 14, the PowerVR GE8320 of Android 13 and the Mali-G72 of Android 10. The whole test project ran on Vulkan without a failure on the PowerVR DXT-48-1536, the Adreno 830, the Xclipse 530, the Mali-G72 and the Adreno 630 of Android 9. On the Adreno 630 every GPU test passed but the one of kept depth, which passes with the ops that the device uses there, as the [driver issues](#driver-issues) say. A 32-bit depth with stencil still loses the depth that a pass keeps while it clears the stencil, which the 24-bit depth with stencil keeps, so that format stays a limit of that driver. On the PowerVR GE8320 the driver fails one pipeline of the test project with `VK_ERROR_OUT_OF_HOST_MEMORY` and stops for good inside `vkCreateGraphicsPipelines` at the test `CAM-013`, so the device refuses that driver. Device Farm refuses its Android 8.1 device, the Pixel 2 XL, because its own check finds the minimum SDK of 27 above that of the device, although Android 8.1 is API 27, so Android 8.1 ran on no device. |
| OpenGL | Windows | Yes | Yes, in the same build | On the GPU that the OpenGL driver of the laptop gives a hidden window. The whole test project passed in a window. On the NVIDIA Tesla T4 of a cloud machine, with the benchmarks and the four stress tours in a window, once the basic display adapter of the machine was turned off, since the OpenGL of a window on that adapter is the OpenGL 1.1 of Windows. On the AMD Radeon PRO V620 of a cloud machine with the driver 25.1.1, with the GPU tests, the benchmarks, the sprite benchmark and the four stress tours in a window, and the render benchmark three times with an empty shader cache, once the device compiled on its own thread, as the [driver issues](#driver-issues) say. |
| OpenGL | Linux | Yes | Yes | On the NVIDIA Tesla T4 of a cloud machine through EGL without a display, with the engine benchmarks, and on Mesa llvmpipe, the software rasterizer, through EGL without a display. On the AMD Radeon PRO V620 of a cloud machine with Ubuntu 24.04, on the OpenGL driver of AMD 25.10 through EGL without a display, with the benchmarks and the four stress tours in a Weston window. There every GPU test passed on OpenGL and OpenGL ES, and the render benchmark passed three times with an empty shader cache, once the device compiled on its own thread and read no disjoint state on OpenGL ES, as the [driver issues](#driver-issues) say. Mesa radeonsi did not run, since the OpenGL driver of AMD takes the EGL of the machine once it is installed. |
| OpenGL ES | Android | Yes | Yes | On the Android emulator and on six phones and tablets. The `android-gpu` job of CI runs the GPU tests on the x86_64 emulator image of Android 17 with `-gpu swangle` on a Linux host. The GPU tests passed on the PowerVR DXT-48-1536 and the Adreno 830 of Android 16, the ANGLE of the Xclipse 530 of Android 14, after the device stopped marking its 32-bit float formats filterable, and the Adreno 630 of Android 9. On the PowerVR GE8320 of Android 13 the whole test project ran on OpenGL ES without a failure. Its compiler drew no glyph while the vertex stage of text ran the flips of sprites with flags that are always zero, and the text scene passes, checked by pixels, since text takes the rectangle of its glyph as it is. On the Mali-G72 of Android 10 the driver r19p0 dropped passes, which a flush at the end of each pass prevents, as the [driver issues](#driver-issues) say. That driver never finishes a timer query that spans such a flush, so the GPU time of OpenGL adds up a query around each pass, and every GPU test of OpenGL ES passed there. |
| WebGL2 | Web | Yes | Yes | In headless Chrome. No other browser. |
| WebGPU | Web | Yes | Yes | In headless Chrome on SwiftShader and on the Apple GPU of a Mac. No other browser. |

The reference images of the 3D renderer in `engine/tests/data/gpu/3d/` are not part of "Tested" above. This table says where the tests that compare against them, `GpuRenderer3DReferenceTest` and the shadow filters of `GpuRenderer3DTest`, ran and passed. It covers those images alone, not the other GPU tests of 3D.

| Device | Platform | Reference images of 3D |
| --- | --- | --- |
| Metal | macOS | All passed on the Apple M4 of a Mac, in a Debug build. |
| Metal | iOS, iPadOS, Mac Catalyst, tvOS and visionOS | Not run yet. |
| Direct3D 12 and Direct3D 11 | Windows | Not run yet. |
| Vulkan | Windows, Linux and Android | Not run yet. |
| OpenGL and OpenGL ES | Windows, Linux and Android | Not run yet. |
| WebGL2 and WebGPU | Web | Not run yet. |

The [context loss check of the web](../tools/testing.md#the-context-loss-check-of-the-web) drives the WebGL2 path in headless Chrome with losses that the extension `WEBGL_lose_context` makes, which the browser handles as any other loss. No device of another API has met a real lost device yet. Their paths that replace a lost device run in code, but no GPU reset or removed adapter drove them. No physical iPad or Apple Vision Pro ran any device.

## Writing a device

A new graphics API of the repository gets a folder in `engine/src/gpu/<api>/` with a `device.cmake`, which adds its sources to `haylen-gpu` and defines `HAYLEN_GPU_<API>`, a value in `gpu::Api` with its name in `core::EnumNames<gpu::Api>`, its shader language in `gpu::Language`, a case in `gpu::BuiltInDevices` of `engine/src/gpu/BuiltInDevices.cpp`, which hands its factory to `gpu::Devices`, a place in the default order of its platforms and its shader languages in `haylen_shader_languages_<api>` of `engine/cmake/haylen-gpu.cmake`, and its name in `GraphicsApi.NAMES` of `tools/haylen/model/graphics_api.py`. The GPU tests then run the whole conformance suite and the reference images on it. A graphics API that the repository cannot hold, such as the API of a game console, comes through a [port](../platform/ports.md) instead.

The class `gpu::Devices` of `engine/include/haylen/gpu/Devices.hpp` is a registry of providers of devices, a `gpu::Devices::Provider` for each graphics API with its `prepare` and `create`. The devices that the build compiled are its first providers, which last for the whole process. The call `gpu::Devices::add(api, provider, owner)` adds a provider of a plugin over them until its owner, a `core::Lifetime`, ends, and the provider added last answers for its API, so a plugin adds a device of an API that the build lacks, replaces the device of an API, or wraps it. A wrapper reaches the provider under it with `gpu::Devices::prepareUnder` and `createUnder`, such as a provider that records every call of the device it wraps, and the provider under it answers again once the owner of the wrapper ends. An API joins `getApis` in the default order while it has a provider. The tests use providers to start devices of APIs that the machine lacks, and to start devices that refuse to start.

```cpp
class RecordingProvider final : public gpu::Devices::Provider {
  public:
    bool prepare(const gpu::DeviceOptions& options) override {
        return gpu::Devices::prepareUnder(gpu::Api::Vulkan, *this, options);
    }

    std::unique_ptr<gpu::Device> create(const std::optional<gpu::Surface>& surface, const gpu::DeviceOptions& options) override {
        return std::make_unique<RecordingDevice>(gpu::Devices::createUnder(gpu::Api::Vulkan, *this, surface, options));
    }
};

core::LifetimeSource owner;
gpu::Devices::add(gpu::Api::Vulkan, std::make_unique<RecordingProvider>(), owner.getLifetime());
```

### A device of a plugin

A plugin of any language reaches the same registry as the service `haylen.gpu.Devices` of the plugin contract, which the process provides. A factory implements `haylen.gpu.DeviceFactory` with its `prepare` and `create`, and the device that it makes implements `haylen.gpu.GraphicsDevice`, whose functions are those of `gpu::Device`: the objects, the passes, the draws, the compute, the surfaces, the copies to memory and the captures. The engine draws on that device as it draws on its own. The [reference of the contract](../reference/contract.md) lists every function with its errors.

The plugin takes the scope of the process, so its factory is there before the player starts the first device. The call `add` returns the handle of the factory, and the factory passes this handle to `prepareUnder` and `createUnder` to reach the device under it. This factory wraps the Vulkan device of the engine:

```cpp
class RecordingFactory final : public haylen::gpu::DeviceFactoryProvider {
  public:
    RecordingFactory(haylen::gpu::DevicesClient registry, HaylenOwner owner) : devices(registry), handle(registry.add(haylen::gpu::Api::Vulkan, getClient(), owner)) {}

    bool prepare(const haylen::gpu::DeviceFactoryClient::Options& options) override {
        return devices.prepareUnder(handle, options);
    }

    haylen::gpu::GraphicsDeviceClient create(const haylen::gpu::GraphicsDeviceClient::Surface& surface, const haylen::gpu::DeviceFactoryClient::Options& options) override {
        // The device releases itself and the device under it in its `release`.
        return (new RecordingDevice(devices.createUnder(handle, surface, options)))->getClient();
    }

    void release() noexcept override {}

  private:
    haylen::gpu::DevicesClient devices;
    HaylenHandle handle = 0;
};
```

These rules hold for every device of a plugin:

- **Who ends what.** The engine releases a device once, when the player ends it or replaces it after a loss, and releases a factory once it leaves the registry. The devices that a factory made go on without it. A wrapper releases the device under it.
- **Surfaces.** A surface, with its OpenGL context and the transactions of its window, stays valid until the device lets go of it, with `removeSurface`, the next `attachSurface` or its `release`. The text of its canvas lasts only for the call.
- **Structs and lists.** The structs, lists and texts of a call last for that call. A device that needs them later copies them.
- **Queues.** A queue that a call hands over lasts for the call, and the works that the device posted there still run. A device of the engine takes only the queues of the engine, so a wrapper passes on the queue that it received.
- **Failures.** A device that cannot start fails in `create` with a sentence, and the player logs it and tries the next graphics API. A call that breaks the contract of `gpu::Device` fails, as it does on a device of the engine.
- **Losses.** A device that answers `true` in `isLost` is replaced through the same factory, on which the app goes on with its state.
- **Objects of a wrapper.** A wrapper that keeps objects of its own on the device under it, such as the image of an effect, makes them in its first `beginPass` and never in `create`, in `continueHandles` or in a call that makes an object. After a loss, the objects of the engine [take their handles again](#handles-that-outlive-the-device) before the first pass, and an object that the wrapper made earlier could hold the place of one of them, which then fails and ends the app.
- **Cost.** Each call of a wrapped device crosses the contract twice. A frame that repeats allocates nothing on the way.
