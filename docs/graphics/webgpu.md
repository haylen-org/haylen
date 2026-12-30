# 🕸️ WebGPU

This guide explains the WebGPU device of the [render hardware interface](rhi.md), which draws web apps in browsers that offer WebGPU. It covers how the device starts, how it draws a frame, the canvas it draws into, its shaders, what it can do, how to debug it, lost devices and its limits. Apps never talk to the device, since the renderers of the engine draw through the RHI.

## Choosing the device

Web builds compile the WebGPU device and the [WebGL2 device](opengl.md). The page tries WebGPU first and WebGL2 when WebGPU cannot start, such as in a browser without WebGPU. The address of the page of the web template picks the first API to try, and the loader hands it to the runtime as `Module.haylen.graphicsApi`:

```text
http://localhost:8080/?graphicsApi=webGl2
```

The device draws through the WebGPU C API of Emdawnwebgpu, the port of Dawn for Emscripten, which the web build compiles against through the port file of the pinned and patched package, as the [build guide](../tools/build.md#emdawnwebgpu-map-recordspatch) describes. That port calls the WebGPU of the browser, so the page runs on the GPU process of the browser.

## Starting the device

A browser hands the adapter and the device of WebGPU over in a later turn of its event loop, never at once. So the platform layer calls `gpu::Devices::prepare` before the window opens. The first call starts the request, and the platform keeps running frames while it answers `false`. Once the browser answered, `gpu::Devices::create` makes the device on the connection the request made, or throws the reason the request failed, and the platform tries WebGL2.

The request follows the options of `gpu::DeviceOptions`: `lowPower` asks for the adapter of low power instead of high performance, and `software` asks for the fallback adapter, such as SwiftShader in Chrome. The device asks for every limit that the adapter reaches, since the shaders of the engine bind more textures than the defaults of WebGPU allow, and for the optional features it uses where the adapter has them.

## How it draws a frame

The uniform blocks of a program live in bind group 0, with dynamic offsets into a ring of uniform buffers. The draws of a frame write their uniforms into memory of the CPU, and the frame sends each buffer of the ring with one queue write when it is submitted. Each buffer of the ring holds a megabyte, and a uniform block holds at most 64 kilobytes, or less where the adapter binds less, so a buffer always holds every block that the draws of a pipeline read. A uniform block that reads a uniform buffer of the bindings takes the offset of its range as its dynamic offset, and the device keeps bind group 0 of each layout by the buffer that each block reads and lets go of the groups of a destroyed buffer. A stream buffer takes queue writes, which land before the commands of the frame. A write into a dynamic buffer goes into an upload ring that the frame sends with one queue write for each of its buffers, and a buffer copy that the encoder of the frame records between passes moves it into the buffer, as a copy between buffers does, so each write reaches the passes after it alone. A readback of a buffer copies it into a buffer that the device maps without waiting. Textures and samplers live in bind group 1, and the device keeps each group by the images and samplers it holds, so a frame that binds what an earlier frame bound creates no group. Groups that no frame used for a while go away, and so do the groups of the images and samplers that a frame destroys, at its end and in one pass over the groups, so the end of a large scene costs no more than that of a small one.

Queue writes carry buffers and images to the GPU in the order of the frames, so a write never touches what an earlier frame still reads. WebGPU frees a destroyed object only once the GPU finished the frames that use it, so the device hands what the engine destroyed to WebGPU once the frame that may still record it is submitted. Buffers made with data start mapped, which hands their contents over without a copy.

## The canvas

The device draws into the canvas of the page, in the format that the browser prefers for it. A window with multisampling draws into a multisampled texture that resolves into the canvas, and the depth and stencil of the frames stay between the passes of a frame, so a pass that keeps the color keeps them too.

A page may never wait for the GPU, so the device counts the frames whose work its queue finished through `wgpuQueueOnSubmittedWorkDone` and answers `canTakeFrame()` with `false` while two frames are still on the GPU, and the platform plays no frame until the GPU catches up, as [frames in flight](rhi.md#frames-in-flight-and-lifetimes) describes. The browser presents the canvas when the frame returns to its event loop, at the pace of the display, so frames never run without vertical sync on WebGPU. A transparent app configures the canvas with premultiplied alpha, and the page shows through the transparent pixels. Configuring the canvas at a new size sets the size of its drawing buffer, and the attachments of the frames follow it.

## Shaders

Shader packages carry WGSL, the `wgsl` language, with uniform blocks in bind group 0 and textures and samplers in bind group 1. Programs that run the same source share its module. The browser compiles a module in its GPU process once it is made, so `prepareProgram` makes the modules while the app loads, and the layouts of bind groups are shared by the programs whose bindings match.

A pipeline that the browser makes at once compiles in its GPU process one after another, and the frame that uses it waits there for it. So the device makes a [pipeline of a queue](rhi.md#objects) through `wgpuDeviceCreateRenderPipelineAsync`, or `wgpuDeviceCreateComputePipelineAsync` for a compute program, whose browser compiles the pipelines side by side on threads of its GPU process. Each pipeline reaches its record at the next render pass or the end of the frame after the browser called back, and `getPipelineState` answers `Ready` from then on. A compilation that fails logs the message of the browser.

The browser keeps the compiled pipelines of a page between its visits and hands none of them over, so the device keeps [no file of its own](rhi.md#pipelines-that-outlive-the-run) and counts every pipeline as compiled.

## Capabilities

| Capability | WebGPU |
| --- | --- |
| Largest image | `maxTextureDimension2D` of the adapter. |
| Array layers | `maxTextureArrayLayers` of the adapter. |
| Largest volume and cube | `maxTextureDimension3D` of the adapter, and cubes as large as flat images. |
| Largest buffer | `maxBufferSize` of the adapter. |
| Storage buffers | `maxStorageBuffersPerShaderStage` of the adapter in each stage, at most 8, each of at most `maxStorageBufferBindingSize`, as entries of the type `read-only-storage` in the bind group of the resources. |
| Indirect draws | One `drawIndirect` or `drawIndexedIndirect` of the render pass for each record, without a count from the GPU. |
| Bundles | A render bundle that a render bundle encoder records once from the calls of the bundle, which `executeBundles` runs in each pass, and which a bundle of the swapchain records again when the canvases take another sample count. |
| Samples | 1 and 4, the counts that WebGPU allows, and 1 alone for the 32-bit floats, which WebGPU resolves into no image. |
| Sample and draw into a format | Every format of the contract, and `Depth32FloatStencil8` only with the feature `depth32float-stencil8`. |
| Blend into a format | Every color format, and the 32-bit floats only with the feature `float32-blendable`. |
| Filter a format | Every color format, and the 32-bit floats only with the feature `float32-filterable`. |
| Separate blend for each color target | Yes. |
| GPU time of a frame | Timestamp queries at the start and end of every pass, with the feature `timestamp-query`, which the [GPU time](#gpu-time) explains. |
| GPU time of each pass | The same queries, with the span of each pass on its own. |
| Occlusion queries | A query set of the type `occlusion`, which every pass that runs queries names and the frame resolves into a buffer that the device maps. |
| First row of a render target | The top row. |
| Cube arrays | Yes, through the view dimension `cube-array`. |
| Views of images | Texture views of the range, which WebGPU checks by subresource. |
| Mip generation | `webgpu::MipmapGenerator` draws each level from a view of the level above with a linear filter, one pass for each layer, or for each slice of a volume through the depth slice of the attachment, for the formats that the device renders and filters, since WebGPU has no command for it. |
| Depth resolves | None, since a render pass of WebGPU resolves colors alone. |
| Transient attachments | Textures whose only usage is `RenderAttachment`. |

## GPU time

The device measures the time of a frame with timestamp queries at the start and the end of each pass. WebGPU lets the timestamp at the start of a pass be taken before the work ahead of the pass finished. The tile-based GPUs of Apple do so while they still shade the pass before, so the spans of the passes overlap, and their sum would count the same work more than once, more than twice the time of a frame of four passes.

So the device counts the work of each pass only from the end of the pass before it, since the queue runs the passes in order, and the first pass of a frame counts from the last pass of the frame before when that frame was measured. A frame with a timestamp of zero, which the queries never wrote, or with one that runs backwards gives no time, and the readouts keep the time of the last frame that gave one. Chrome rounds the timestamps of a page without its developer features to a tenth of a millisecond, so the time of light frames moves in such steps.

SwiftShader, the software rasterizer that Chrome uses for WebGPU where it has no GPU, such as a headless Chrome without `--enable-gpu`, draws on the processor. Its timestamps measure how long the processor takes to draw the passes, which matches how far apart its frames come, so the time of a frame on SwiftShader measures the processor and the rasterizer, not a GPU, and grows with the pixels of the page and with whatever else the processor runs. A page of thirty thousand sprites at the size of a desktop takes a third of a second a frame there.

## Debugging

The browser validates every call of WebGPU in every build. Errors that no scope captures reach the log of the engine as errors, and every object takes its label, which the developer tools of the browser show. The GPU tests run in a page of a headless Chrome:

```sh
haylen engine test --gpu --target web
haylen engine test --gpu --graphics-api webGpu --target web
```

## Lost devices

The browser loses the device of a page when the GPU process restarts or the GPU resets. The device reports it through `isLost`, and every loss but that of a device the engine released reaches the log as an error with the message of the browser, also a device the browser destroyed on its own. The platform layer then asks the browser for a new adapter and device through `gpu::Devices::prepare` and the app goes on with it, as the [RHI guide](rhi.md#lost-devices) describes. A replacement that the browser takes away soon after ends the app with the reason, which reaches the log and the page.

Chrome on Linux presents a WebGPU canvas only while it composites through Vulkan. A Chrome whose ANGLE runs on the OpenGL of SwiftShader, as `--use-angle=swiftshader` asks, has no shared image for the swapchain of a WebGPU canvas in its GPU process. So it takes the device of a page that presents WebGPU away as soon as the page configures its canvas, and the replacement too, and the app ends with its reason after the one replacement. Chrome does the same when its GPU process cannot start, such as when ANGLE runs on Vulkan on a machine without a Vulkan driver, since the GPU process that it starts in its place has no such shared image either. The checks of the web therefore start headless Chrome on Linux on the Vulkan of SwiftShader, with the flags and the Vulkan driver that the [testing guide](../tools/testing.md#the-gpu-tests) gives with their reasons, and every check of WebGPU pages runs there.

## Limits

- Frames always follow the display, since the browser presents the canvas.
- Queue writes take sizes in multiples of four bytes, so the device pads the last bytes of data of another size inside the buffer.
- A nearest filter samples one texel, since WebGPU allows anisotropic filtering only with linear filters.
- The device runs on the one thread of the web build, like the rest of the runtime.
