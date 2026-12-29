# 🪟 Direct3D

This guide explains the two devices that draw on Windows through Direct3D: the device of Direct3D 12 and the device of Direct3D 11. It covers what each one needs from the machine, how each one draws a frame, how they show frames in a window, how they compile shaders, what they can do, how to debug them and their limits. Apps never talk to these devices. The renderers of the engine draw through the [render hardware interface](rhi.md), so an app draws the same way on every device.

## Choosing a device

A Windows build compiles both devices. The player tries Direct3D 12 first and Direct3D 11 next, and it moves on to the next graphics API when one cannot start on the machine. An app can change the order with `window.graphicsApis` in `haylen.json`:

```json
{
  "window": {
    "graphicsApis": ["direct3D11", "direct3D12"]
  }
}
```

Each device tries the GPUs of the machine in turn. It takes the most powerful GPU first, then the other GPUs, and last WARP, the software rasterizer of Windows. A machine without a GPU, such as a virtual machine of continuous integration, still runs both devices on WARP. The option `lowPower` of `gpu::DeviceOptions` starts from the GPU that uses the least power instead, such as the integrated GPU of a laptop that has two, and the option `software` takes WARP alone, which draws the same pixels on every machine.

## What the machine needs

Both devices run on Windows 10 version 1903 and later, the oldest version that the engine supports, on any GPU of feature level 11_0 or later. Shader model 5.0 is the shader model of feature level 11_0, so older GPUs cannot run the shaders of the engine.

| Need | Direct3D 11 | Direct3D 12 |
| --- | --- | --- |
| GPU | Feature level 11_0 or later. | Feature level 11_0 or later. |
| Runtime | Direct3D 11.4, which Windows 10 has, with the constant buffer offsets and constant buffers that map without waiting of Direct3D 11.1, which every driver of Windows 10 has. | Root signatures of version 1.1 and render passes, which Windows 10 version 1809 and later have. |
| Driver | The display driver model WDDM 2.0 or later, whose fences the device waits for the GPU with. A GPU with an older driver does not start the device, and the player moves on to the next graphics API with the reason in the log. | WDDM 2.0 or later, which Direct3D 12 needs. |
| Shader compiler | `d3dcompiler_47.dll`, which Windows ships in its system folder. | The same compiler. |
| Transparent windows | `dcomp.dll`, which Windows ships in its system folder. | The same library. |

The devices load the shader compiler and DirectComposition when they start, so an executable never fails to open because one of them is missing. A device that cannot start says why in its error, and the player then tries the next graphics API.

## How the Direct3D 12 device draws a frame

The Direct3D 12 device records each frame into two command lists. The transfer list holds the copies into buffers and images and the copies out of render targets. The list of passes holds the passes and their draws. The transfer list runs first, so a pass always sees the data that its frame wrote.

The CPU runs at most two frames ahead of the GPU. A fence marks the end of each frame, and the device reuses the memory of a frame only once the GPU has finished it. Objects that the engine destroys wait for the same fence before they go, so the GPU never reads a destroyed object. The device holds the place of that wait from the moment it makes an object, so destroying an object never allocates memory.

Immutable and stream buffers that serve only vertices, indices, uniform blocks or indirect arguments take a range of a large block, as the next paragraph says, and dynamic buffers, the sources and destinations of copies and storage take resources of their own, whose states the device follows. A write into a dynamic buffer and a copy between buffers go into the list of passes at their place, from upload memory and with barriers into and out of `D3D12_RESOURCE_STATE_COPY_DEST`. A readback of a buffer copies it into a readback heap in the transfer list, as a readback of a render target does, and a uniform block that reads a uniform buffer binds the address of its range as its root constant buffer view, which the root signature marks volatile since a dynamic buffer takes new bytes while a view of it is set.

Buffers up to a megabyte take a range of a large block of GPU memory instead of memory of their own, since memory of its own costs a call to the kernel and 64 kilobytes however small the buffer is. A range comes back to its block once the GPU finished the frames that used it, and free ranges next to each other join, so making and destroying many small buffers every frame stays cheap. The buffers of a block share one state on the GPU, so the device keeps the state of each block while a frame uploads into some of its buffers and reads others back. A dynamic buffer, the destination of copies and storage keep memory of their own.

The device keeps the data of each frame in memory that the CPU writes and the GPU reads. That memory stays mapped, so writing uniforms and buffers costs one copy and no call to the driver. Uniform blocks bind as root constant buffer views that point into this memory. Textures and samplers bind as descriptor tables in heaps that the shaders read. When a frame binds the same textures twice, the second draw reads the table of the first one, so redundant bindings cost nothing. The tables promise Direct3D 12 that the images they point to stay as they are while a table is set, and a pass may draw into an image that a table of an earlier pass points to, so each pass sets its tables again.

The root signature of each program comes from the reflection of its shader package. Each uniform block becomes a root constant buffer view, and the textures and samplers of each stage become one descriptor table each. Programs with the same layout share one root signature, so switching between their pipelines keeps every binding.

Images rest in the state that shaders read. A pass moves its attachments into the states it draws in and back when it ends, and every pass is a render pass of Direct3D 12. A multisampled attachment resolves as its render pass ends, which lets tile GPUs resolve without writing every sample to memory.

## How the Direct3D 11 device draws a frame

The Direct3D 11 device draws on the immediate context. It writes uniforms into one large dynamic buffer and binds a window of that buffer to each draw, which Direct3D 11.1 allows. Each piece of data goes after the previous one without waiting for the GPU, and when the buffer is full the driver hands the device a fresh copy while the GPU keeps reading the old one. The fresh copy lacks the blocks that the pipeline applied before, which its next draws still read, so the device keeps the bytes of each block it applied since the pipeline and writes them into the fresh copy again. A uniform block holds at most 64 kilobytes, the largest constant buffer of Direct3D 11, so the buffer always holds every block of a pipeline. A stream buffer holds in a frame only what that frame wrote into it, so the first write of a frame asks the driver for a fresh copy of the buffer and the CPU writes straight into it, while the GPU keeps reading the copy of the frame before. A dynamic buffer is a buffer of default usage, whose writes go through an upload ring of its own and `CopySubresourceRegion`, which the immediate context orders with the passes, as it does the copies between buffers. A uniform buffer is a constant buffer whose size the device rounds up to 256 bytes, bound by its ranges with `VSSetConstantBuffers1` and `PSSetConstantBuffers1`, and a readback of a buffer copies it into a staging buffer behind an event query.

The device remembers what the context holds: the pipeline, the shaders, the states, the buffers, the textures and the samplers. A call that would set what the context already holds is skipped. A fence of Direct3D 11.4 keeps the CPU at most two frames ahead of the GPU: the context signals it at the end of each frame, and a frame that must wait for the GPU sleeps on its event instead of asking the GPU again and again.

## Windows and swapchains

Both devices show frames through a flip model swapchain of three buffers. A window with vertical sync waits for the refresh of the display. A window without vertical sync presents at once and lets the display tear where it supports it, so frames reach the screen as soon as they are ready.

The swapchains pace the frames through the frame latency waitable object of DXGI, with one frame at most waiting to be shown. Presenting never blocks. Instead, the wait for the display between frames, `waitForDisplay`, returns once every surface that the frames presented can take the next frame, so the next frame reads its input only when the display can show it soon, which keeps the time from a key or a touch to the screen as short as the display allows. A swapchain takes no wait when it is made, so one frame stays on the GPU while the CPU records the next one, and a frame may take the longer time of the two instead of their sum. A wait gives up after the second that the documentation of DXGI waits with, and the frame then goes on.

A flip model swapchain holds one sample per pixel. A window with multisampling draws into a multisampled image of its own, and the device resolves that image into the swapchain when it presents the frame. A window takes 1, 2, 4 or 8 samples, the most that the GPU takes for the color and the depth of the swapchain together [up to the ones it asks for](rhi.md#surfaces). A surface beyond the window, such as the window of an output on another display, draws with the samples of the window through the pipelines of the swapchain, and a window that comes back with another sample count makes the multisampled images of every surface again. A surface that the device cannot draw into fails to be added and gives back every view it took.

A transparent window shows what lies behind it through the alpha of its pixels. Only a swapchain for composition keeps that alpha, so the devices show a transparent window through DirectComposition, which composites the frames over the desktop with premultiplied alpha. The window must have no redirection bitmap, which the platform asks for with the extended style `WS_EX_NOREDIRECTIONBITMAP`, or Windows draws an opaque background behind the frames.

A window that changes size resizes the swapchain before its next frame. Direct3D 11 then trims its device, so the driver lets go of the buffers of the earlier sizes at once instead of keeping them while a drag resizes the window every frame. On a laptop with an NVIDIA GeForce MX110, a window that resized every frame for 20 seconds held 15 MB of dedicated GPU memory on average with the trim and 72 MB without it. Direct3D 12 has no such trim. A minimized window has no drawable, so its passes into the swapchain record nothing until the window comes back. The platform can let go of the window and give a device a new one, and the device keeps every object it made.

## Shaders

Shader packages carry HLSL for shader model 5.0, the `hlsl5` language, and the packages of Windows also carry DXIL of shader model 6.1, the `dxil` language, which DXC compiled and signed for Direct3D 12. Direct3D 12 runs the DXIL on a driver of shader model 6.1, so the device compiles nothing and hands the driver the code as it is. Direct3D 11, and Direct3D 12 on an older driver, compile the HLSL with `D3DCompile` when a program is made, unless the package carries its [bytecode](#bytecode-that-ships-with-an-app). Uniform blocks use the `b` registers, textures the `t` registers and samplers the `s` registers, and vertex inputs use the semantic `TEXCOORD` with the location as its index. Each block, texture and sampler of a stage takes a slot and a register of its own, and a program whose bindings of one stage share a slot or a register breaks the contract of the device, which throws `gpu::ContractError` with the rule `Program`.

Compiling HLSL takes time, so the engine asks the device to prepare programs as soon as it knows them. A device that runs HLSL then compiles them on threads of its own, and making the program later takes the result, waits only for its own compilation while it runs, or compiles it at once when it still waits behind other compilations. The compiler of Direct3D unrolls loops that sample textures, so a shader with nested loops, such as an outline that searches around each pixel, can take more than ten seconds to compile. It also unrolls every loop that writes a component of a vector, or an entry of an array inside a structure, by an index that changes in the loop, and it refuses the shader when such a loop is long or its end is not a constant. Such a shader writes the whole vector instead, or keeps the array outside the structure. It can also drop the writes to an array at an index that the loop counts, such as the stack of a walk through a tree, when the turns of the loop end early with `continue`, so each turn of such a loop picks one of its cases with `else` instead. No compilation can stop, so the device never runs them on the pools of the engine, which a quit or a restart waits for. When the device goes away, the compilations that did not start never run, and the ones that run finish on their threads. A compilation holds only the library of the compiler and never the compiler of the device, so one that still runs keeps no queue alive that would start the next.

The compiler hands its bytecode over in an `ID3DBlob`, whose `AddRef` and `Release` count without a lock in the `d3dcompiler_47.dll` of Windows: four threads that take and drop references at once leave a wrong count. The frame thread shares the bytecode of a program with the threads that compile pipelines and with those that compile HLSL, so the engine copies it into memory of its own as soon as the compiler returns, and no blob crosses threads.

Direct3D 12 also compiles the pipeline state for the GPU, in the call that makes it. The device makes a [pipeline of a queue](rhi.md#objects), of a render program or a compute program, on that queue, from a copy of the description that keeps its code and its root signature.

Both devices keep the bytecode that they made with `D3DCompile` [for the next start](rhi.md#pipelines-that-outlive-the-run), so a later start compiles no HLSL again. The Direct3D 12 device also keeps its pipeline states in an `ID3D12PipelineLibrary`, which Direct3D itself refuses when it comes from another GPU or driver. A device whose driver has no such library keeps the bytecode alone.

### Bytecode that ships with an app

A few programs take the compiler of Direct3D a long time: on a machine with four processors, the largest one of [path tracing](../3d/path-tracing.md) about 40 seconds, and those that bake [lightmaps](../3d/lightmaps.md) and light probes from 15 to 20. So the release of a Windows app carries the bytecode of its shaders next to their HLSL, and the device takes it as it is, without compiling anything, from the first start on. A Release build on Windows makes it with the same `d3dcompiler_47.dll` and the same optimization as the device, for the packages of 3D that the app keeps and for the shaders of the app and of its plugins alike. The packages of 2D and the others that the engine embeds carry theirs from an SDK that a Windows machine built in the Release configuration.

The packages of 3D of the engine and every [material graph](../3d/material-graphs.md) without a list of `features` of its own, that of a material of a model included, get their bytecode once the app lists the features of 3D that it draws with, and every other shader always gets it:

```json
{
    "graphics3d": {
        "features": ["shadows", "screenEffects"]
    }
}
```

An app without the list carries every variant of the shaders of 3D, more than twelve thousand stages, and the graph of a lit surface some six hundred more, whose bytecode would take a build many hours, so they keep the HLSL alone and the build names them in a note. An app that lists its features carries only the stages of those: one with shadows, skinning, effects of the screen, path tracing, vertex colors, alpha masks and the textures of materials has about 1300. The first Release build compiles each stage once, on all the processors of the machine. For that app it takes about five minutes on four processors, and its packages of 3D grow from 1.2 to 2.6 MB.

The compiler keeps the bytecode in the [folder of stages](../tools/build.md#the-shader-compiler) of the apps, so a later build compiles only what changed.

The device still compiles HLSL in these cases, and it keeps the result for the next start:

- A Debug build, whose shaders change while the app runs.
- The packages of 3D of the engine and the material graphs without `features`, in an app that does not list its features of 3D.
- A release that another system built, such as `content publish` on Linux, since only Windows has the compiler. The build says so in a note.
- An SDK whose engine was built in the Debug configuration, for the packages that the engine embeds.

## Capabilities

| Capability | Direct3D 11 | Direct3D 12 |
| --- | --- | --- |
| Largest image | 16384 pixels a side. | 16384 pixels a side. |
| Layers of an array | 2048. | 2048. |
| Largest volume and cube | 2048 pixels along each side of a volume and 16384 pixels a side of a cube. | The same. |
| Largest buffer | 2 GiB, the most that Direct3D gives any resource. | The same. |
| Storage buffers | 8 in each stage, as raw shader resource views of the registers `t32` to `t39`, each of at most 128 MiB. | 8 in each stage, as root shader resource views of the same registers, each of at most 128 MiB. |
| Indirect draws | One `DrawInstancedIndirect` or `DrawIndexedInstancedIndirect` for each record, without a count from the GPU. | One `ExecuteIndirect` for every record, through a command signature of the kind and the stride of the records, with the count of a count buffer. |
| Bundles | The calls that a bundle recorded, made again in each pass that runs it. | The calls that a bundle recorded, made again in each pass that runs it, into the command list of the frame. |
| Samples | 2, 4 and 8 for each format that the GPU draws into with them and, for a color, resolves, from `CheckMultisampleQualityLevels` and the format support of the driver. A window takes the counts that both its color and its depth take. | The same, from `CheckFeatureSupport`. |
| Sample and draw into a format | Every format that the GPU samples and draws into, which the device reads from the driver. | The same. |
| Blend into a color format | Every color format that the GPU blends into, which the device reads from the driver. | The same. |
| Separate blend for each color target | Yes. | Yes. |
| GPU time of a frame | Timestamp queries inside a disjoint query. | Timestamp queries from the start of the transfer list, which runs first, to the end of the passes, which the fence of the frame hands over. |
| GPU time of each pass | Timestamp queries before and after each pass, inside the disjoint query of the frame. | Timestamp queries before and after each pass, which the frame resolves with its own. |
| Occlusion queries | Queries of the type `D3D11_QUERY_OCCLUSION`. | A query heap of the type `D3D12_QUERY_TYPE_BINARY_OCCLUSION`. |
| First row of a render target | The top row. | The top row. |
| Cube arrays | Yes, `TextureCubeArray` of feature level 10.1 and later. | The same. |
| Views of images | Shader resource views of the range of mip levels and layers, whose conflicts with render target views the runtime tracks by subresource. | Shader resource views of the range, and the device moves the states of exactly the subresources that a use reaches, so a pass samples a view of the levels it does not draw into. |
| Mip generation | `GenerateMips`, for the formats with `D3D11_FORMAT_SUPPORT_MIP_AUTOGEN`, on images with the bind of render targets and `D3D11_RESOURCE_MISC_GENERATE_MIPS`. | `d3d12::MipmapGenerator` draws each level of each layer or slice from a view of the level above with a linear filter, since Direct3D 12 has no command for it, for the formats with render target, linear sample and mip support. |
| Depth resolves | None, since `ResolveSubresource` takes no depth format. | `Min` and `Max` of `ResolveSubresourceRegion` on the depth plane once the render pass ends, which keeps the samples for it, where `ProgrammableSamplePositionsTier` of `D3D12_FEATURE_DATA_D3D12_OPTIONS2` is at least the first tier, as the specification of that call requires. |
| Shading rates of a pass | No. | `shadingRateTile` is the `ShadingRateImageTileSize` of `D3D12_FEATURE_DATA_D3D12_OPTIONS6` on the second tier. The image of the rates is of `DXGI_FORMAT_R8_UINT`, and the command list overrides the rate of a draw with the one of the image only for a pipeline of coarse shading. |
| Passes of two views | No. | View instancing with a layer for each view, on a driver of shader model 6.1 whose `ViewInstancingTier` of `D3D12_FEATURE_DATA_D3D12_OPTIONS3` is at least the first tier. The runtime refuses a pipeline of view instancing whose pixel stage declares `SV_IsFrontFace`, so `multiviewFaces` is `false`. |
| Transient attachments | Ordinary textures. | Ordinary committed resources. |

The specification of view instancing names no limit for `SV_IsFrontFace`, so the limit is a measured one: `CreatePipelineState` answers `E_INVALIDARG` for a pixel stage that declares it, used or not, with the runtime of Windows builds 26100 and 26300 and with the runtime 1.621.0 of the Agility SDK, on WARP and on the driver of a GPU alike, while the same pipeline without the input is made.

## Debugging

The devices validate everything they do when validation is on, which debug builds and tests turn on. Validation turns on the debug layers of Direct3D and DXGI and moves every message they find into the log of the engine. Errors and warnings both become errors of the log, which fail the tests, since a warning of a debug layer names a use of the API that the engine never means to make. The debug layers come with the optional feature Graphics Tools of Windows. On a machine without it, the device logs a warning that says how to add it and runs without validation.

On Direct3D 12, validation also turns on the breadcrumbs and page faults of removed devices. When the GPU stops working, the device logs the last operation each command list finished and the address of a page fault.

Every buffer, image, sampler, shader, pipeline and pass takes the label the engine gives it, and debug groups become markers. GPU debuggers such as PIX show those names in their captures.

Besides the pools of every device, the Direct3D 12 device reports the views that its passes draw through in the pools `renderTargetViews` and `depthStencilViews`, the descriptors that the render targets, the depth stencil images and the swapchains take, so a leak of views shows in `debug.stats()`.

## Lost devices

A device is lost when the GPU is removed or reset, or when its driver fails or updates. The device notices it when it presents a frame or checks the GPU at the end of each frame, and it logs the reason that Windows gives. A Direct3D 12 command list that fails to close, or a queue that refuses to signal the end of a frame, loses the device the same way, since the GPU cannot run that frame. So does any call that fails because the GPU went away, such as the one that makes a texture between two frames: the device asks Windows whether the GPU was removed, whatever the error of the call was, and the call then ends as every call of a lost device does instead of throwing. The platform then makes a new device, on which the app goes on. A lost device never blocks: every wait for the GPU ends at once. A present that fails for another reason makes the commit throw `std::runtime_error` with the reason, once every surface presented and the frame ended.

## Limits

- Dynamic images take their pixels for their first mip level, every layer at once.
- A readback copies the first mip level and the first layer of a render target of one sample.
- The heap of samplers that shaders read holds 2048 descriptors, the most that Direct3D 12 allows, and a frame reuses the table of each set of samplers it binds. A frame that binds more different samplers than the heap holds goes on in a fresh heap, while the GPU reads the old one until it finished the frames that used it. A heap of textures that runs out of room makes way for one twice as large the same way.
- Each image of the Direct3D 12 device has memory of its own, so making many images in one frame costs more than making buffers. Small buffers share large blocks, so GPU debuggers show them under the name of their block rather than their own label.
