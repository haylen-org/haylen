# 🎨 Graphics

Graphics draws everything an app shows: the GPU device and its graphics APIs, textures and render targets, shaders, text in every script and the mapping of design units to the screen.

## Guides

| Name | Description | Link |
| --- | --- | --- |
| Color | Encoded colors and linear light, HDR colors brighter than white, the temperature of light in kelvin, the color spaces of screens with sRGB, Display P3 and HDR10, and the physical units of light with the exposure of a camera. | [`color.md`](color.md) |
| Direct3D | The devices of Direct3D 12 and Direct3D 11 on Windows: what the machine needs, how each one draws a frame, swapchains, transparent windows, shaders, capabilities, debugging, lost devices and limits. | [`direct3d.md`](direct3d.md) |
| Effects | The effects that run in real time: glass and backdrop blur over what lies behind, glass surfaces of the UI, dithered fades and masks, distortion, sprite effects and post-processing, effects of your own as `.shader` files on a draw, a canvas or a glass, and what they cost. | [`effects.md`](effects.md) |
| Metal | The device of Metal on macOS, iOS, iPadOS, Mac Catalyst, tvOS and visionOS: the GPU it draws on, how it draws a frame, drawables and tile memory, shaders compiled ahead, capabilities, debugging, lost devices and limits. | [`metal.md`](metal.md) |
| OpenGL | The device of OpenGL, OpenGL ES and WebGL2: its context, shaders, the upload ring and frames in flight, passes and their framebuffers, the state cache, reading pixels back, its capabilities on each platform and its limits. | [`opengl.md`](opengl.md) |
| Render hardware interface | The layers from scripts to the GPU, the contract of `gpu::Device` with its objects, passes, uploads, readbacks, lifetimes, surfaces, lost devices, capabilities, validation and profiling, the rules of the null device, the capability matrix of the graphics APIs, choosing the API and the status of every device. | [`rhi.md`](rhi.md) |
| Rendering | What every renderer draws through: the GPU device of each graphics API, the pixel density of the window, textures with their filters, mipmaps and compressed formats, external textures, render targets, reading pixels back and the pools of GPU objects. | [`rendering.md`](rendering.md) |
| Shaders | Fragment shaders of an app: the Haylen shader language, compiling with `haylen-shaderc` for every graphics API, the shader library, sprite data, uniforms and textures, post-processing, the game shaders of the test project, the shader package and load time. | [`shaders.md`](shaders.md) |
| Text | Fonts, bitmap fonts and font families, how glyphs are made and drawn, shaping, directions and line breaking, layout and fitting, rich text with its markup, effects and typewriter reveal, and text in the UI. | [`text.md`](text.md) |
| Video | Video files played into a texture: the path from the file through the decoder of each platform to the screen, drawing the picture in canvases and the UI, playback, sound on a bus, the pause and owners, formats on each platform with what to do without a decoder, and the cost. | [`video.md`](video.md) |
| Vulkan | The device of Vulkan on Windows, Linux and Android: what the machine needs, how it picks a GPU and draws a frame, swapchains, shaders, capabilities, debugging, lost devices and limits. | [`vulkan.md`](vulkan.md) |
| WebGPU | The device of WebGPU in browsers: how it starts, how it draws a frame, the canvas, shaders, capabilities, debugging, lost devices and limits. | [`webgpu.md`](webgpu.md) |

## Lua API

| Name | Description | Link |
| --- | --- | --- |
| `haylen.graphics` | The graphics API and the texture limit, textures from pixels, colors, images or image files, external textures, render targets, images on the CPU with their effects, gradients, palettes and placeholders, pixels read back from the GPU, TrueType and bitmap fonts, font families, shaders and vector images. | [`lua-api/graphics.md`](../lua-api/graphics.md) |
| `haylen.text` | Text laid out once for drawing it every frame, rich text with its effects and icons, the measures of text, and the documents of editors with their buffers, undo, highlighting, ranges, line heights and search. | [`lua-api/text.md`](../lua-api/text.md) |
| `haylen.video` | Video files of the package played into a texture with the decoder of each platform, with play, pause, seek, loop, speed, sound through a bus of the mixer, events and asynchronous loads. | [`lua-api/video.md`](../lua-api/video.md) |
| `haylen.viewport` | The design size and the scaling policy, which change while the app runs, the visible area, the safe area, the edges that native views reserve, conversions between design units and pixels, and the simulated safe area of other devices. | [`lua-api/viewport.md`](../lua-api/viewport.md) |
