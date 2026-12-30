# ✨ Shaders

This guide explains how an app shades its draws with fragment shaders of its own. It is for developers who want effects that the built-in options lack, such as a ripple, a palette swap or a screen filter. It covers the Haylen shader language, compiling for every graphics API, the shader library, uniforms and textures, post-processing, the game shaders of the test project and what loading a shader costs. The [`Material2D` reference](../lua-api/graphics2d.md#material2d) and the [`Shader` reference](../lua-api/graphics.md#shader) list the Lua API.

## How custom shaders work

A custom shader goes through four steps:

1. You write a source in the [Haylen shader language](#the-haylen-shader-language), annotated GLSL, under `content/shaders/`.
2. The tooling compiles every source ahead of time with the Haylen shader compiler into a `.shader` package. The package holds the code of every shader language the engine runs.
3. The engine loads the package as a `Shader`.
4. A material, `graphics2d::Material2D` or a surface material of 3D, draws with the shader and holds the values of its uniforms and textures.

A material shades sprites, batches, nine-slices, rectangles, lines, circles, shapes, polygons, meshes and text in every canvas. It also runs over the whole image of a world or render target canvas as a [post-processing](#post-processing) pass.

## A first shader

A source includes the shader library and writes a fragment shader that ends with `haylen_output`. It declares one program whose vertex shader is `haylen_vs`:

```glsl
// The file `content/shaders/ripple.glsl`.
@include haylen/material.glsl

@fs ripple_fs
@include_block haylen_fragment
layout(binding=1) uniform ripple_params {
    float time;
    float strength;
    vec4 tint;
};

void main() {
    vec2 wave = vec2(sin(uv.y * 40.0 + time * 4.0), cos(uv.x * 40.0 + time * 3.0)) * strength;
    vec4 base = haylen_base(uv + wave);
    haylen_output(vec4(base.rgb * tint.rgb, base.a));
}
@end

@program ripple haylen_vs ripple_fs
```

The tooling compiles it into the package `content/shaders/ripple.shader` whenever the app runs or builds. In Lua, [`haylen.assets`](../lua-api/assets.md#assetsshaderpath) loads the file and [`graphics2d.newMaterial`](../lua-api/graphics2d.md#material2d) makes a material of it:

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local scene = require('haylen.scene')

local ripple = graphics2d.newMaterial(assets.shader('shaders/ripple.shader'), {strength = 0.01, tint = '#FFC0E0FF'})
local camera = graphics2d.newCamera()

scene.push({
    render = function(self)
        ripple:set('time', haylen.elapsed())
        graphics2d.beginWorld(camera)
        graphics2d.draw(graphics.whiteTexture(), 0, 0, {width = 200, height = 200, color = '#FF4080C0', material = ripple})
        graphics2d.drawText(nil, 'Ripple', 0, 150, {size = 48, anchor = {0.5, 0.5}, material = ripple})
    end,
})
```

## The Haylen shader language

A source is GLSL 4.50 in the dialect that SPIR-V compilers read. It uses separate `texture2D` and `sampler` objects, and every uniform block, texture and sampler has a `layout(binding=N)`. A few tags split the source into stages, pair the stages into programs and share code between stages and files. A tag is a line whose first word starts with `@`:

| Tag | What it does |
| --- | --- |
| `@vs <name>`, `@fs <name>`, `@cs <name>` | Starts a vertex stage, a fragment stage or a [compute stage](#compute-programs). Its GLSL ends at `@end` and has a `void main()` as its entry point. |
| `@block <name>` | Starts a block of code, closed by `@end`, which stages and other blocks paste in with `@include_block <name>`. |
| `@include <path>` | Reads the stages, blocks and programs of another file, once however many files include it. |
| `@program <name> <vertex stage> <fragment stage>` | Pairs a vertex stage and a fragment stage into a program. |
| `@program <name> <compute stage>` | Makes a compute stage a [compute program](#compute-programs). |
| `@requires <capability>` | Marks the stage or the block it follows with a capability that only some devices have, `subgroups` or `multiview`, as [requirements](#requirements) explain. |
| `@sample_type <texture> <type>` | Gives a texture that holds floats the sample type `unfilterable_float` or `depth`. One of the type `unfilterable_float` takes textures with the filter `'nearest'` alone, in every format that the device samples, such as `'rgba32Float'`, and one of the type `depth` the depth of render targets. |
| `@sampler_type <sampler> <type>` | Gives a sampler the type `nonfiltering`. |

A uniform block that the vertex stage and the fragment stage both declare, with the same binding and the same members, is one block of the program that both stages read, so one value of its uniforms reaches both. The compiler gives inputs and outputs their locations, so a stage declares them without `layout(location=N)`. Every input of the fragment stage reads the output of the vertex stage with the same name. A texture and a sampler combine where the stage samples, such as `texture(sampler2D(sprite_texture, sprite_sampler), uv)`. The repository of the compiler, [haylen-shader-compiler](https://github.com/haylen-org/haylen-shader-compiler), holds the complete reference of the [language](https://github.com/haylen-org/haylen-shader-compiler/blob/main/docs/language.md), its errors and its command line, and of the [package format](https://github.com/haylen-org/haylen-shader-compiler/blob/main/docs/format.md).

Some compilers of OpenGL ES compile a `continue` or a `return` inside a loop wrong, as the [driver issues](rhi.md#driver-issues) describe. So for `glsl300es` and `glsl310es` the compiler rewrites each one into a flag and a `break` with the same meaning, and a shader keeps every form of loop that GLSL has.

A modest GPU computes a color of medium precision twice as fast, so a shader may mark one with `mediump`. Never write `mediump` or `lowp` on a parameter of a function. The Vulkan driver of the Adreno 610, the GPU of many modest phones, refuses the whole program and gives no reason, and only a draw on such a phone shows it. Copy the value into a local instead:

```glsl
mediump vec4 shade(vec4 color, float share) {
    mediump vec4 tone = color;
    return tone * share;
}
```

Every GPU links at most 15 locations between the vertex stage and the fragment stage, where each input and output takes one, whatever its size. A program that hands over more fails on some GPUs, so join small values in one vector.

### Storage buffers

A storage buffer is a buffer that a stage reads as an array of records, far larger than a uniform block, such as the lights of a view. A stage declares it as a `readonly buffer` whose binding is its slot from 0 to 7, with the members of the std430 layout and an array without a size at its end. OpenGL ES 3.0 and WebGL2 have none, so the compiler compiles every stage that reads one twice: with `HAYLEN_STORAGE_BUFFERS` defined for the languages that read storage buffers, and without it for `glsl300es`, where the stage reads the same data another way, such as from a texture of data with `texelFetch`:

```glsl
#ifdef HAYLEN_STORAGE_BUFFERS
layout(binding=0) readonly buffer haylen_lights {
    vec4 lights[];
};
vec4 light_record(int index) {
    return lights[index];
}
#else
layout(binding=4) uniform texture2D haylen_light_records;
layout(binding=4) uniform sampler haylen_data_sampler;
vec4 light_record(int index) {
    return texelFetch(sampler2D(haylen_light_records, haylen_data_sampler), ivec2(index % 256, index / 256), 0);
}
#endif
```

A stage never asks for the length of a storage buffer, since Metal hands a stage no length, so the count of the records travels in a uniform block. The shader library of the engine and the renderers of plugins bind storage buffers, as the [render hardware interface](rhi.md#storage-buffers) describes, and a material reads only those of the shader library, whose names start with `haylen_`. A shader whose programs read a storage buffer of their own loads and names it in `Shader::getStorageBuffers`, the property `storageBuffers` in Lua, for the renderer that draws it, while a material of it fails with a sentence that names the buffer. The uniforms that a program reads, of its own blocks and of the shader library, are in `Shader::getReadUniforms` and `Shader::readsUniform`, the property `readUniforms` in Lua, so a renderer knows which values a shader depends on, as the 3D renderer holds a view still while the time goes on when no shader of it reads the time.

### Requirements

A stage may call functions that only some GPUs have. The line `@requires subgroups` inside a fragment stage lets it call the subgroup functions of GLSL, such as `subgroupAdd` and `subgroupBallot`, which share values between the invocations that the GPU runs together, and the compiler enables their extensions itself. The line `@requires multiview` inside a vertex stage lets it read `gl_ViewIndex`, the view that a pass of two views draws, such as the two eyes of a headset. A block that holds `@requires` hands the requirement to every stage that pastes it in.

```glsl
@fs heat_fs
@requires subgroups
layout(location=0) out vec4 frag_color;
void main() {
    float total = subgroupAdd(1.0);
    frag_color = vec4(total / 64.0, 0.0, 0.0, 1.0);
}
@end
```

A program with a requirement compiles only for the languages that have it: subgroups for Metal, WGSL and SPIR-V, and multiview for Metal, DXIL, GLSL and SPIR-V. A program that requires multiview draws only in the passes of two views that the [RHI guide](rhi.md#passes-of-two-views) describes, so `Shader::getProgram` hands it only to a renderer that names two views, and the 2D and 3D renderers, which draw passes of one view, refuse it with a sentence that says so. A device runs such a program only when `getCapabilities()` of its `gpu::Device` reports the capability, the fields `subgroups` and `multiview` of `graphics.capabilities()` in Lua, so an app checks them and draws another shader where they are false. The fragment stage of a program that requires multiview reads `gl_FrontFacing` only where `multiviewFaces` is true too. A draw with such a program on a device that lacks the capability fails with a sentence that names the shader, the program and the field to check, and the device never compiles it ahead.

```lua
local graphics = require("haylen.graphics")

local heat = graphics.capabilities().subgroups and "shaders/heat-subgroups.shader" or "shaders/heat.shader"
```

### Constants

A feature of variants that only changes values or branches can be a constant instead of a define. The line `@constant <feature> <name>` outside the stages declares the feature and the boolean that the code reads, which is `true` in the variants that take the feature and `false` in the others, and `@variants` lists the feature like any other. The targets of Metal, WGSL and SPIR-V keep the boolean as a specialization constant, so the variants that differ only in constants share one code in the package, and the device of each graphics API sets the constants of a variant when it makes its program: Vulkan through the specialization info of its pipelines, Metal through the function constant values of its functions and WebGPU through the constants of the stages of its pipelines. The other targets compile the value of each variant into its code and leave out the branch that the variant never runs. Both forms cost nothing at run time, and a package with many variants of constants stays small. Write a constant alone in its condition, and put any other test in an `if` inside it, so those targets drop the whole branch.

This [post material of 3D](../3d/post-processing.md#post-materials) colors a view, and its feature `night` turns the colors toward blue:

```glsl
// The file `content/shaders/mood.glsl`.
@include haylen/3d/post3d.glsl
@constant night MOOD_NIGHT
@variants mood [night] [stereo]

@fs mood_fs
@include_block haylen_post3d_fragment

vec4 haylen_post(HaylenPost p) {
    vec3 color = p.color.rgb;
    if (MOOD_NIGHT) {
        color = mix(color, vec3(0.05, 0.1, 0.3) * p.color.a, 0.5);
    }
    return vec4(color, p.color.a);
}

@include_block haylen_post3d_main
@end

@program mood haylen_post3d_vs mood_fs
```

A pass of the material picks the variant by its features, as it does with defines:

```lua
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')

local shader = assets.shader('shaders/mood.shader')
graphics3d.addPostEffect('day', graphics3d.newPostMaterial(shader))
graphics3d.addPostEffect('night', graphics3d.newPostMaterial(shader, {passes = {{features = {'night'}}}}))

local camera = graphics3d.newCamera()
camera.post = {effects = {'night'}}
```

The engine hands the device the constants of the variant in the `constants` of its `ProgramDesc`, which the [RHI guide](rhi.md#specialization-constants) describes.

## Compute programs

A compute program runs one stage on the GPU, the compute stage, which draws nothing. It works on data instead: it reads and writes storage buffers and storage images, such as the particles of a simulation, a height map or the counts of a histogram, which later dispatches and the draws of the frame read. A stage starts at `@cs <name>` and ends at `@end`, and the line `@program <name> <compute stage>` makes a program of it, which names one stage instead of two. A compute stage runs in workgroups, groups of invocations that the GPU runs together, as many along each axis as its line `layout(local_size_x=X, local_size_y=Y, local_size_z=Z) in;` says, where a missing axis counts 1. A dispatch runs a number of workgroups along each axis, so a dispatch of 32 by 32 workgroups of 8 by 8 invocations runs once for each pixel of an image of 256 by 256. Each invocation finds its place in `gl_GlobalInvocationID`.

```glsl
// The file `content/shaders/ripple-heights.glsl`.
@cs ripple_cs
layout(local_size_x=8, local_size_y=8) in;
layout(binding=0) uniform ripple_params {
    vec4 wave;
};
layout(binding=0) buffer ripple_results {
    uint crests;
    float heights[];
};
layout(binding=0, rgba16f) uniform writeonly image2D ripple_image;
void main() {
    ivec2 pixel = ivec2(gl_GlobalInvocationID.xy);
    ivec2 size = imageSize(ripple_image);
    if (pixel.x >= size.x || pixel.y >= size.y) {
        return;
    }
    float height = sin(distance(vec2(pixel), wave.xy) * wave.z - wave.w);
    heights[pixel.y * size.x + pixel.x] = height;
    imageStore(ripple_image, pixel, vec4(height * 0.5 + 0.5, 0.2, 0.6, 1.0));
    if (height > 0.99) {
        atomicAdd(crests, 1u);
    }
}
@end

@program ripple ripple_cs
```

A compute stage reads uniform blocks, storage buffers and textures as the other stages do. It also writes the storage buffers that it declares without `readonly`, whose binding is a slot from 0 to 7 shared with the storage buffers it reads. The atomic functions of GLSL, such as `atomicAdd`, change a `uint` or an `int` of a writable storage buffer for every invocation without losing one of their writes, as the count `crests` above does.

A storage image is a mip level of an image that a compute stage writes pixel by pixel with `imageStore`. A stage declares it as `layout(binding=N, <format>) uniform writeonly image2D`, `image2DArray` or `image3D`, with a slot from 0 to 3 and one of the formats `rgba8`, `rgba16f`, `r32f` and `rgba32f`, which hold the pixel formats `Rgba8`, `Rgba16Float`, `R32Float` and `Rgba32Float` of the storage texture that the dispatch binds. A stage reads with `imageLoad` the `r32f` images that it declares without `writeonly`, on a device whose capabilities report `readableStorageImages`. The compiler also takes the formats of integers and of signed normalized values, which no texture of Haylen holds, so a compute program that writes one fails as the app takes it, with a sentence that names the formats to use. A stage that samples what another dispatch wrote binds it as a texture, through a texture and a sampler, since a storage image that a stage writes is not one that it samples.

The compiler compiles a compute stage for every shader language but `glsl300es`, since OpenGL ES 3.0 and WebGL2 run no compute stage. A device runs compute programs when the field `compute` of its capabilities is true, which `graphics.capabilities()` reports in Lua, and taking a compute program on another device fails with a sentence that names the field. An app that dispatches checks it and draws another way where it is false, as it does for a [requirement](#requirements). The [render hardware interface](rhi.md#compute) lists the graphics APIs that run compute programs and the limits that each one reports.

A dispatch runs in the frame. The function `graphics.dispatch` in Lua, or `graphics::FrameComposer::dispatch` in C++, queues the dispatch of a `ComputeProgram` with what its bindings name by their names in the source, and the frame runs its dispatches in the order of the calls, after the textures and buffers that the frame writes reached the GPU and before every pass of the frame, so each dispatch sees what the ones before it wrote and every draw of the frame sees what they all wrote. A frame that fails still runs its dispatches, each one once, so a simulation that queues one step in every frame never misses a step. A storage texture, which `graphics.newStorageTexture` makes, is the texture that a storage image writes and that draws then sample. The [Lua reference](../lua-api/graphics.md#computeprogram) lists every option and every refusal.

```lua
local assets = require("haylen.assets")
local graphics = require("haylen.graphics")
local scene = require("haylen.scene")

local Ripple = {}

function Ripple.load(self)
    self.program = graphics.newComputeProgram(assets.shader("shaders/ripple-heights.shader"), "ripple")
    self.image = graphics.newStorageTexture(256, 256, {format = "rgba16Float", filter = "linear"})
    self.params = graphics.newBuffer(16, {usage = {"uniform"}, update = "dynamic"})
    self.results = graphics.newBuffer(4 + 4 * 256 * 256, {usage = {"storage"}, update = "dynamic"})
    self.time = 0
end

function Ripple.update(self, dt)
    self.time = self.time + dt
    self.params:write(0, string.pack("<ffff", 128, 128, 0.2, self.time * 4))
    graphics.dispatch(self.program, {
        groups = {256 // 8, 256 // 8},
        bindings = {ripple_params = self.params, ripple_results = self.results, ripple_image = self.image},
    })
end

if graphics.capabilities().compute then
    scene.push(Ripple)
end
```

C++ takes the same program through `graphics::ComputeProgram` and queues its dispatches on the frame composer, with the resource of each binding at the place that `findBinding` gives it:

```cpp
#include <cstddef>
#include <optional>
#include <string_view>

#include "haylen/core/Engine.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/FrameComposer.hpp"

// Writes the ripple of each frame into a storage texture of 256 by 256 pixels, which the draws of the frame sample.
class Ripple final {
  public:
    Ripple(haylen::graphics::Device& device, const haylen::graphics::Shader& shader) : program(device, shader, "ripple") {}

    void dispatch(haylen::core::Engine& engine, const haylen::graphics::Buffer& params, const haylen::graphics::Buffer& results, const haylen::graphics::Texture& image) {
        haylen::graphics::Device& device = engine.getGraphics();
        haylen::graphics::ComputeProgram::Dispatch frame;
        frame.groups = {32, 32, 1};
        getResource(device, frame, "ripple_params").buffer = params;
        getResource(device, frame, "ripple_results").buffer = results;
        getResource(device, frame, "ripple_image").texture = image;
        engine.getFrameComposer().dispatch(program, frame);
    }

  private:
    haylen::graphics::ComputeProgram::Resource& getResource(haylen::graphics::Device& device, haylen::graphics::ComputeProgram::Dispatch& frame, std::string_view binding) const {
        const std::optional<std::size_t> place = program.findBinding(device, binding);
        return frame.resources.at(place.value());
    }

    haylen::graphics::ComputeProgram program;
};
```

Every capability of the engine works on a device without compute, such as OpenGL ES 3.0 and WebGL2, and a part of the engine that runs compute programs where a device has them does the same work another way elsewhere, as its guide says. The 3D renderer lists the lights of the clusters of its views through the compute programs of `clusters3d` on a device with compute and on the CPU elsewhere, with the same lists, as the [lights of 3D](../3d/lighting.md#the-lights-that-a-view-takes) describe. It bends the skinned and morphed instances that cast shadows through the compute program of `preskin3d` once for every pose on a device with compute and storage buffers in its vertex stages, and in the vertex stage of every shadow map elsewhere, as [skinned and morphed instances](../3d/render-worlds.md#skinned-and-morphed-instances) describe. It also tests the copies of large batches and runs through the compute programs of `culling3d` on a device with compute and indirect draws, and draws them whole elsewhere, as [culling on the GPU](../3d/performance.md#culling-on-the-gpu) describes.

### Compute programs that compile in the background

A driver compiles a compute program before it runs it for the first time, which can take longer than a frame. A dispatch of a program that did not compile yet compiles it on the spot, so what it writes is always right, and the frame waits for the compiler. An app that wants no such wait asks for the program ahead: the property [`ready`](../lua-api/graphics.md#computeprogram) of a program in Lua, or `ComputeProgram::isReady` in C++, starts the compile in the background with its first call and tells whether it ended. So the app shows a loading view, or leaves the effect out, until the answer is `true`.

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')

local Water = {program = graphics.newComputeProgram(assets.shader('shaders/ripple-heights.shader'), 'ripple')}

-- The water stays flat in the frames before its program is ready, and no frame waits for the compiler.
function Water:update(options)
    if self.program.ready then
        graphics.dispatch(self.program, options)
    end
end
```

```cpp
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/FrameComposer.hpp"

// Runs the dispatch once its program compiled, and tells whether it ran.
bool dispatchWhenReady(haylen::core::Engine& engine, const haylen::graphics::ComputeProgram& program, const haylen::graphics::ComputeProgram::Dispatch& dispatch) {
    if (!program.isReady(engine.getGraphics())) {
        return false;
    }

    engine.getFrameComposer().dispatch(program, dispatch);
    return true;
}
```

The compile goes on by itself once it started. An app whose `window.redraw` is `onChange` gets frames until it ended, so its update sees the program become ready. The compile runs in the background on the graphics APIs that [compile pipelines there](rhi.md#objects). On the others, such as an OpenGL driver without that extension, the first call compiles the program and answers `true`. A program that does not compile raises an error that names the shader and the program, in `ready` and in a dispatch, until the shader takes new contents. A program that found no memory raises an error too, and compiles again by itself after a few more calls, where the graphics API tells that the memory ran out, as Vulkan and Direct3D do. A shader that hot reload changed compiles again, so `ready` is `false` until its new program is there.

The engine asks for its own compute programs in the same way, so a frame waits for none of them: an emitter of 2D on the GPU [holds its time](../2d/particles.md#gpu-simulation), a simulation in textures [keeps its steps waiting](#steps-that-wait-for-a-program), a compression [keeps its blocks waiting](rendering.md#compressing-textures-while-the-app-runs) and a view of 3D [does the work another way or waits](../3d/performance.md#pipelines-that-compile-in-the-background).

## Algorithms over buffers

Many effects need the same few steps between their own dispatches: sort particles by their distance, find the neighbors in a grid, keep only the objects that a view shows or measure how bright an image is. The engine brings these steps ready as compute programs over the 32-bit numbers of storage buffers, in C++ as `graphics::GpuAlgorithms` and in Lua as functions of `haylen.graphics`. They run in the frame in the order of the calls, between the dispatches of the app, so the numbers never leave the GPU.

| Step | Lua | What it gives |
| --- | --- | --- |
| Sort | [`graphics.sortBuffer`](../lua-api/graphics.md#graphicssortbufferkeys-options) | The keys in order, with a value that moves with each one. |
| Scan | [`graphics.scanBuffer`](../lua-api/graphics.md#graphicsscanbuffernumbers-options) | The sum of the numbers before each one, which turns counts into places. |
| Reduce | [`graphics.reduceBuffer`](../lua-api/graphics.md#graphicsreducebuffernumbers-target-options) | One number for all: the sum, the lowest or the highest. |
| Compact | [`graphics.compactBuffer`](../lua-api/graphics.md#graphicscompactbufferflags-target-options) | Only the numbers with a flag, side by side, and how many they are. |
| Histogram | [`graphics.histogramBuffer`](../lua-api/graphics.md#graphicshistogrambuffernumbers-target-options) | How many numbers fall into each part of a range. |

A sort has three methods. The radix sort, the default, suits most work: it takes the same time for any keys, keeps equal keys in their order and takes fewer steps when `bits` says that the keys are small. The bitonic sort works in the buffers of the keys and values alone, so it saves memory and suits a few thousand keys. The counting sort is the one for the cells of a grid: it sorts small integers in one pass and tells where the keys of each cell start, so a particle finds its neighbors without a search.

```lua
local graphics = require('haylen.graphics')

-- Draws the far particles first: a dispatch of the app writes the distances and the indices, and the sort moves the indices with them.
local function orderParticles(measure, groups, bindings, distances, indices)
    graphics.dispatch(measure, {groups = {groups}, bindings = bindings})
    graphics.sortBuffer(distances, {values = indices, type = 'float', descending = true})
end
```

```cpp
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/GpuAlgorithms.hpp"

// Sorts particles by the cell that holds each one, so the particles of the cell `n` lie from `starts[n]` up to the place before `starts[n + 1]`.
void sortByCell(haylen::core::Engine& engine, const haylen::graphics::Buffer& cells, const haylen::graphics::Buffer& particles, const haylen::graphics::Buffer& starts, std::size_t cellCount) {
    using haylen::graphics::GpuAlgorithms;
    engine.getFrameComposer().getAlgorithms().sort(cells, {.values = particles, .method = GpuAlgorithms::SortMethod::Counting, .keyCount = cellCount, .starts = starts});
}
```

The algorithms need compute programs that bind 5 storage buffers and run 128 invocations in a workgroup, which some devices of OpenGL ES 3.1 lack, as every device without compute does. There the calls answer with the code `unsupported` and the reason, and `GpuAlgorithms::getRefusal` tells it before. Their programs [compile like those of the app](#compute-programs-that-compile-in-the-background): [`graphics.bufferAlgorithmsReady`](../lua-api/graphics.md#graphicsbufferalgorithmsready) and `GpuAlgorithms::isReady` compile them in the background and tell when they are ready, and a call before that compiles what it needs on the spot. An app then does the work on the CPU, such as in a job, as the 3D renderer does: it orders the splats of a [gaussian splat cloud](../3d/rendering.md#gaussian-splats) with this radix sort where the device runs it and on the workers of the task pool elsewhere.

## Simulations in textures

A simulation that keeps its numbers in textures runs in fragment programs, so it also works where no compute program runs, such as WebGL2 and OpenGL ES 3.0. The function `graphics.newTextureSimulation` in Lua, or the class `graphics::TextureSimulation` in C++, keeps each state of the simulation, such as the positions and the velocities of particles, in a pair of textures of floats of the same size. Each texel is one element, such as one particle or one point of a cloth or of water. A step draws the program of each state over one texture of its pair, while every program reads what all the states held before the step from the other ones. Then the pairs trade places, so the texture that the simulation hands out always shows the last step.

A program of a simulation pairs the vertex stage `screen_vs` of `haylen/screen.glsl`, which covers the texture, with a fragment stage that writes one color. A texture of the shader with the name of a state reads that state, and `texelFetch` at `gl_FragCoord` reads the texel of the element that the stage draws:

```glsl
@include haylen/screen.glsl

@block springs
layout(binding=0) uniform spring_params {
    vec4 spring;
};

@sample_type position unfilterable_float
layout(binding=0) uniform texture2D position;
@sampler_type position_sampler nonfiltering
layout(binding=0) uniform sampler position_sampler;
@sample_type velocity unfilterable_float
layout(binding=1) uniform texture2D velocity;
@sampler_type velocity_sampler nonfiltering
layout(binding=1) uniform sampler velocity_sampler;

out vec4 frag_state;

vec4 read_position() {
    return texelFetch(sampler2D(position, position_sampler), ivec2(gl_FragCoord.xy), 0);
}

vec4 read_velocity() {
    return texelFetch(sampler2D(velocity, velocity_sampler), ivec2(gl_FragCoord.xy), 0);
}
@end

@fs position_fs
@include_block springs
void main() {
    frag_state = read_position() + read_velocity() * spring.x;
}
@end

@fs velocity_fs
@include_block springs
void main() {
    frag_state = read_velocity() - read_position() * spring.y * spring.x;
}
@end

@program position screen_vs position_fs
@program velocity screen_vs velocity_fs
```

The states hold 32-bit floats unless their `format` says otherwise, and most phones sample those without a filter alone, which is what the tags `@sample_type` and `@sampler_type` declare. A state that a draw samples between its texels, such as the height of water, takes the format `rgba16Float` with the filter `linear` and a shader without the two tags.

```lua
local assets = require("haylen.assets")
local graphics = require("haylen.graphics")
local scene = require("haylen.scene")

local Springs = {}

function Springs.load(self)
    self.simulation = graphics.newTextureSimulation(assets.shader("shaders/springs.shader"), {
        width = 64, height = 64,
        states = {position = {}, velocity = {}},
        uniforms = {spring = {1 / 60, 9, 0, 0}},
    })
    local places = {}
    for _ = 1, 64 * 64 do
        places[#places + 1] = string.pack("<ffff", math.random() * 2 - 1, math.random() * 2 - 1, 0, 1)
    end
    self.simulation:write("position", graphics.newTexture(64, 64, {format = "rgba32Float", levels = {table.concat(places)}, filter = "nearest"}))
end

function Springs.update(self)
    self.simulation:step()
end

if graphics.formatSupport("rgba32Float").render then
    scene.push(Springs)
end
```

The same step in C++ goes through the frame composer of the engine:

```cpp
#include <array>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureSimulation.hpp"

// Bodies on springs, one in each texel of the two states.
class Springs final {
  public:
    Springs(haylen::core::Engine& engine, haylen::graphics::Shader shader) : simulation(engine.getFrameComposer(), {.shader = std::move(shader), .width = 64, .height = 64, .states = {{.name = "position"}, {.name = "velocity"}}}) {}

    void update(haylen::core::Engine& engine, float seconds) {
        simulation.set("spring", std::array{seconds, 9.0F, 0.0F, 0.0F});
        simulation.step(engine.getFrameComposer());
    }

    const haylen::graphics::Texture& getPositions() const {
        return simulation.getTexture("position");
    }

  private:
    haylen::graphics::TextureSimulation simulation;
};
```

A draw reads a state like any texture, in its fragment stage and in its vertex stage. A [raw shader of 3D](../3d/raw-shaders.md) that takes the texture of the positions places each vertex or each instance where its texel says, so points and meshes follow the simulation without a number crossing back to the CPU:

```glsl
vec3 place = texelFetch(sampler2D(places, places_sampler), ivec2(uv0), 0).xyz;
gl_Position = haylen_raw_clip((haylen_raw_model() * vec4(position + place, 1.0)).xyz, (haylen_raw_previous_model() * vec4(position + place, 1.0)).xyz);
```

A step can name the states that it updates and a program for each one, with `programs` in Lua and `TextureSimulation::Update` in C++. That suits a solver that repeats one program, such as the pressure of a fluid, and a state that needs what another state holds after the step, as waves do when the height reads the new velocity: step the velocity alone, then the height alone.

The steps run on the GPU in the order of the calls, before the dispatches and every pass of the frame, with the uniforms as they were at each call. A step never waits for the GPU. A frame that fails still runs its steps and copies, each one once, and those of a frame that never reached the GPU, such as the frame of an embedded app while the app around it is in the background, run in the next one, so a simulation never misses a step. Only a lost GPU device takes them with it, and every state then starts at zero again. A device draws into textures of floats when `graphics.formatSupport` tells `render` and `sample` for the format, which WebGL2 and OpenGL ES do through the extension `EXT_color_buffer_float`. Where it is missing, making the simulation fails with the code `unsupported` and a sentence that says so.

### Work in updates that draw nothing

An update can run without drawing, such as in a minimized desktop app whose `lifecycle.halt` is `"never"`, in a hidden tab, or on a phone while a native screen covers the picture. The steps, copies, dispatches and writes that the app queued in such an update still run on the GPU at the end of it, in a frame of the GPU that draws no canvas and presents nothing. The simulation goes on as if the app drew, and a read of a buffer or of a texture settles there too. A read or a capture of the screen waits for the next frame that draws. An update that queued nothing gives the GPU no work.

iOS, iPadOS, tvOS, visionOS, Mac Catalyst and Android suspend apps in the background and run no work of theirs on the GPU there. On these systems the queue waits while the app is in the background, and the work runs in order in the first frame after the app comes back. The queue takes up to 1024 passes, dispatches and copies and 16 megabytes of writes. The next call raises an error that says so, such as `simulation:step`, `graphics.dispatch` or `buffer:write`. An app that keeps updating in the background stops its GPU work at `appBackground` and goes on at `appActive`:

```lua
local events = require('haylen.events')

function Springs.enter(self)
    self.stepping = true
    events.on('appBackground', function() self.stepping = false end, {owner = self})
    events.on('appActive', function() self.stepping = true end, {owner = self})
end

function Springs.update(self)
    if self.stepping then
        self.simulation:step()
    end
end
```

The simulations of the engine, such as the particles, the cloth and the water that run on the GPU, wait by themselves there.

A lost GPU device takes the queue with it, since the work that waits reads and writes textures and buffers of that device. An app that runs a step or a dispatch only once, such as a map that it bakes, asks for it again when it hears [`graphicsRestored`](rhi.md#the-app-goes-on).

### Steps that wait for a program

The programs of the states start to compile in the background when the app makes the simulation, and a program that only `programs` names starts with the first step that takes it. A step whose program still compiles waits, and the frame does not. The step keeps the uniforms and textures of its call, and every step and copy after it waits behind it, so their order never changes and nothing that the app asked for is lost, such as a drop that falls into the water in the first frame. Until then each state shows what it held. Once the program compiled, the steps that waited run in the order of their calls, those of up to four frames in each frame, so the simulation reaches the place where it would stand without the wait and no single frame pays for all of them.

A frame whose steps still wait is not complete, so the splash screen stays over it, and an app whose `window.redraw` is `onChange` gets frames until every step ran. Most apps need nothing else, since they step in every frame. An app that steps once and then reads the state, such as a map that it bakes while a scene loads, waits until the property [`ready`](../lua-api/graphics.md#texturesimulation) of the simulation in Lua, or `TextureSimulation::isReady` in C++, is `true`. Every step that the app asked for has then run, or runs in this frame before anything reads its state:

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')
local timer = require('haylen.timer')

local Erosion = {}

-- Runs the rain over a height map while the scene loads, and returns the texture of the ground that it leaves. The `load` hook of a scene calls it.
function Erosion.bake(heights)
    local simulation = graphics.newTextureSimulation(assets.shader('shaders/erosion.shader'), {
        width = heights.width, height = heights.height,
        states = {ground = {}, water = {}},
    })
    simulation:write('ground', heights)
    simulation:step(400)
    while not simulation.ready do
        timer.waitAsync(0):await()
    end
    return simulation:texture('ground')
end
```

A program that does not compile raises an error that names the shader and the program, in the frame whose steps waited for it and in every step after that, until the shader takes new contents, or until it compiles in a later try when it only found no memory. The steps that waited are dropped with it.

## Compiling

The tooling compiles every `.glsl` file under `content/shaders/` that declares an `@program`, every surface shader of 3D, a file that includes `haylen/3d/surface3d.glsl` or one of the libraries of particles, skies and fog on it, `haylen/3d/particles3d.glsl`, `haylen/3d/skydome3d.glsl` and `haylen/3d/fog3d.glsl`, whose library declares the program, as the [surface shaders guide](../3d/surfaces.md) explains, every sky shader of 3D, a file that includes `haylen/3d/sky3d.glsl`, whose library declares the program `sky3d`, as the [environment guide](../3d/environment.md#the-sky-of-a-shader) explains, and every raw shader of 3D, a file that includes `haylen/3d/raw3d.glsl` and declares the program `raw3d`, as the [raw shaders guide](../3d/raw-shaders.md) explains. It also compiles every `.materialgraph` file there, a [material graph](../3d/material-graphs.md), into the package of its name, and the material graphs that the preparation of a model makes of its [procedural graphs](../3d/models.md#procedural-graphs), into packages beside the model. It leaves the other files alone, since the sources include them. Every preparation of an app, which `app prepare`, `app build`, `app run` and `app package` start with, the protected releases of the `content` commands and the package of `app serve` compile the shaders that changed, and the development server of `haylen app run` compiles a shader again as soon as its source or a file it includes is saved and sends the package to the running app, so no command compiles shaders by hand. A folder that the desktop player runs directly holds no compiled shader, so an app with shaders of its own runs through `haylen app run`, which plays the package with them.

The tooling runs `haylen-shaderc`, the Haylen shader compiler. Unless the environment variable `HAYLEN_SHADER_COMPILER` names a build of it, the tooling uses the release that `engine/cmake/haylen-shader-compiler.json` pins and keeps it in `.tools/`. It downloads the binary of that release for the machine and checks its SHA-256. Only on a machine that the release ships no binary for does it build the compiler from the source of the pinned commit, as the [build guide](../tools/build.md) describes.

It passes `engine/shaders/include` with `--include`, which is how `@include haylen/material.glsl` finds the shader library. For a surface or raw shader of 3D and for a material graph it also passes `--without` with every feature of the shaders of 3D that `graphics3d.features` of `haylen.json` leaves out, as the content tool of the SDK of this machine reads them, and for a graph with [features of its own](../3d/material-graphs.md#the-features-of-a-graph) every feature that those leave out, so the package holds only the variants the app draws with, and it compiles no surface or raw shader for an app whose list is empty, as [features of 3D](../3d/rendering.md#features-of-3d) describe. It writes the `.shader` file of each source into the import cache of the app, `build/apps/<app>-<hash>/imported/`, at the package path of the source, such as `imported/content/shaders/ripple.shader` for `content/shaders/ripple.glsl`, and the package of the app carries it from there like any asset, so the folder of the app keeps its sources alone and a package whose source goes away leaves the cache. The tooling decides by the content of the files, never by their dates. It keeps in `haylen-shaders.json` of the build folder of the app, `build/apps/<app>-<hash>/`, a digest of the inputs of each package and a digest of the package it wrote. The inputs are the source, every source of the app under `content/shaders/`, which it may include, every file of the shader library, for a surface or raw shader of 3D and for a material graph the features of 3D that the app or the graph leaves out, the compiler, which is the pin in `engine/cmake/haylen-shader-compiler.json` or the build that `HAYLEN_SHADER_COMPILER` names, and the shader tool of a port with the language it reads. A source compiles again when any of these inputs changed, when its package is missing or differs from the one the tooling wrote, and when the app has no record yet, such as in a fresh checkout. The compiler keeps the stages that it compiled in a [folder that the builds of the machine share](../tools/build.md#the-shader-compiler), so a source that compiles again compiles only the stages that the change reaches. An `@include` path of the app resolves against the folder of the file that includes it first, and then against the shader library.

```sh
haylen app run my-game
```

The tooling also compiles the shaders under `content/shaders/` of every plugin that the app lists, wherever the plugin comes from: its folder `plugins/<id>/`, a `path` or a `git` repository. Each package lies in the import cache of the app at `imported/plugins/<id>/content/shaders/`, the package of the app carries it in `plugins/<id>/content/shaders/`, and a material loads it as `@<id>/shaders/<name>.shader`, as [the content of a plugin](../platform/plugins.md#content-of-a-plugin) shows. A shader of a plugin that does not compile stops the command with a sentence that names the file and the plugin, and in a development run the terminal and the app show that sentence until the source compiles.

A source of a material or an effect declares exactly one `@program`, whose vertex shader is `haylen_vs` for a material, `haylen_output3d_vs` for a [tone mapping of 3D](../3d/post-processing.md#tone-mappings-of-an-app) or `haylen_post3d_vs` for a [post material of 3D](../3d/post-processing.md#post-materials), or it is a surface, a sky or a raw shader of 3D. The source of a [simulation in textures](#simulations-in-textures) and the source of [compute programs](#compute-programs) declare as many programs as they need. For any other source the tooling stops with `The shader "<path>" must declare exactly one "@program" whose vertex shader is "haylen_vs" from "haylen/material.glsl", "haylen_output3d_vs" from "haylen/3d/output3d.glsl" or "haylen_post3d_vs" from "haylen/3d/post3d.glsl", include "haylen/3d/surface3d.glsl" for a surface of 3D or "haylen/3d/sky3d.glsl" for a sky of 3D, include "haylen/3d/raw3d.glsl" and declare the program "raw3d" for a raw shader of 3D, include "haylen/screen.glsl" and give every "@program" its vertex shader "screen_vs" for a simulation in textures, or declare programs of one compute stage each, such as "@program sort sort_cs", for a compute shader.`. A post material compiles into its program and the variants that its source declares with `@feature` and `@variants`, which its [passes](../3d/post-processing.md#passes-of-post-materials) draw, each also with the feature `stereo` for the views of two eyes. A tone mapping compiles into the thirty-two variants that `haylen/3d/output3d.glsl` declares: the program itself and the program with each combination of the features `lut`, `auto`, `additive`, `layer` and `untoned`, from `<program>_lut` to `<program>_lut_auto_additive_layer_untoned`, where the sixteen with `layer` read the layer of one eye of a pair, which an app whose `graphics3d.features` leaves out `stereoViews` leaves out. A material compiles into the ten variants that `haylen/material.glsl` declares: one for each kind of draw, and each also with the feature `lit` for lit canvases. The library declares them with `@feature` and `@variants *`, so the tooling passes no variant to the compiler.

| Variant of a program `ripple` | Defines | Draws |
| --- | --- | --- |
| `ripple`, `ripple_lit` | none, `HAYLEN_LIT` | Sprites, batches, nine-slices, rectangles, lines and post-processing. |
| `ripple_batch`, `ripple_batch_lit` | `HAYLEN_BATCH`, `HAYLEN_BATCH HAYLEN_LIT` | Sprite batches with several textures or with [sprite data](#sprite-data). |
| `ripple_text`, `ripple_text_lit` | `HAYLEN_TEXT`, `HAYLEN_TEXT HAYLEN_LIT` | Text. |
| `ripple_mesh`, `ripple_mesh_lit` | `HAYLEN_MESH`, `HAYLEN_MESH HAYLEN_LIT` | Meshes and polygons. |
| `ripple_shape`, `ripple_shape_lit` | `HAYLEN_SHAPE`, `HAYLEN_SHAPE HAYLEN_LIT` | Circles, rings, arcs, shapes and glass, whose `uv` goes from 0 to 1 across the rectangle of the shape. |

Each program compiles for every target of the compiler, so one package runs on every graphics API:

| Target | Graphics API |
| --- | --- |
| `msl-macos`, `msl-ios`, `msl-ios-simulator` | Metal on macOS, iOS and the iOS simulator. |
| `hlsl5` | Direct3D 11, and Direct3D 12 on a driver without shader model 6.1. |
| `dxil` | Direct3D 12 on a driver of shader model 6.1. |
| `glsl430` | Desktop OpenGL. |
| `glsl300es` | Android and WebGL2. |
| `glsl310es` | Android on a driver of OpenGL ES 3.1 or later whose vertex and fragment stages read storage buffers. |
| `wgsl` | WebGPU. |

A compile error stops the command with the file, the line and the column of every error:

```text
Error: The shader my-game/content/shaders/ripple.glsl does not compile, and the Haylen shader compiler names the lines below.
/home/me/my-game/content/shaders/ripple.glsl:14:34: error: Undeclared identifier ("wave").
```

Browsers cannot run the shader compiler, so the web editor and the web runtime never compile shaders. An app compiles its shaders on a machine with the tooling and ships the `.shader` files in its package. An edited source reaches the browser once its `.shader` file is compiled again.

In development, the development server of `haylen app run` and `haylen app serve` keeps compiling the sources that change and pushes the new `.shader` files to the app, on every target. The app reloads every changed `.shader` file in place. The materials that use it draw with the new programs from the next frame, and keep the values that still fit its uniforms. A source with an error prints every line that the compiler names in the terminal of `haylen app run`, keeps the last `.shader` file that compiled in the package and stops the app on the error screen with the file and the line of its first problem, such as `content/shaders/glow.glsl:12`, as a syntax error of Lua does. A problem that lies in a file that the source includes names that file and its line after the sentence. Once every shader compiles again and the app holds the new `.shader` files, the app resumes from the error screen by itself, unless another error shows.

## The shader library

The library keeps the files of each dimension apart. The files of 3D live in the folder `haylen/3d/` and end with `3d`, such as `haylen/3d/surface3d.glsl` and `haylen/3d/view3d.glsl`, and a shader of 2D or a file of the library without a dimension, such as `haylen/screen.glsl`, includes none of them. The programs of the renderer of 3D live in `engine/shaders/3d/`, and those of its post chain, such as the bloom, the antialiasing and the tone mappings, in `engine/shaders/3d/post/`.

The file `haylen/material.glsl` holds what every material shares:

- The vertex shader `haylen_vs`, which places sprites, glyphs, mesh vertices and shapes exactly like the programs of the engine.
- The block `haylen_vertex`, with the body of `haylen_vs` as the function `haylen_vertex_main()`. A vertex shader with attributes of its own includes it and calls it, which also hands the fragment shader the point of the canvas that `haylen_output` fades by.
- The block `haylen_fragment`, which a fragment shader includes first. It declares these names:

| Name | Kind | Meaning |
| --- | --- | --- |
| `uv` | `in vec2` | Texture coordinate of the pixel in the texture of the draw. |
| `color` | `in vec4` | Color of the draw, or of the mesh vertex. |
| `sprite_texture`, `sprite_sampler` | texture and sampler at binding 0 | The texture of the draw, the image before the pass in post-processing, and the atlas of text. |
| `haylen_texture(vec2 point)` | `vec4` | The texture of the draw at a point, at the mip level of the area that the pixel covers. A point that jumps from one pixel to the next, such as one turned by a hash, snapped to a cell or clamped into the source, reads the level of the texture coordinate of the draw instead of a tiny level that would smear the texture. A texture of a single level, such as the atlas of text or a render target, has no level to pick, so its lookups take no slopes. A sprite of a batch with several textures picks its own texture. |
| `haylen_texture_grad(vec2 point, vec2 slopeX, vec2 slopeY)` | `vec4` | The texture of the draw at a point, with the slopes of the point across a pixel, `dFdx` and `dFdy`, which pick its mip level. A loop that samples the texture takes the slopes once before it starts and passes them to each step, so the compilers of every graphics API keep the loop instead of unrolling it, which keeps the shader small and quick to compile. |
| `haylen_source` | `in vec4` | The source rectangle of the draw in texture coordinates, with its smallest corner in `xy` and its largest in `zw`. A source that reaches past its texture runs below 0 or past 1. Meshes, strokes and shapes have the whole texture. |
| `haylen_data` | `in vec4` | The four numbers of the [sprite data](#sprite-data) of a sprite of a batch, and zeros in the other draws. |
| `haylen_inside(vec2 point)` | `vec2` | The point moved inside the texels of the source rectangle of the draw, half a texel in from its sides. So filtering never reads the texels around the region of a sprite, such as its neighbors in an atlas. Meshes keep their point, and shapes keep it inside the texture. |
| `haylen_sprite(vec2 point)` | `vec4` | The texture color inside the source of the draw times the draw color, mixed toward the flash color of the sprite, which is how sprites and meshes draw. A shape paints its border color over it in the band along its edge. A draw of the white texture, such as a rectangle or a shape without a texture, skips the lookup, since every texel of it is 1. |
| `haylen_draw_sprite()` | `vec4` | The function `haylen_sprite` at the texture coordinate of the draw, which is how the programs of the engine draw sprites, meshes and shapes. The coordinate moves linearly across the draw, so the texture takes its mip level from the coordinate itself without slopes or a lookup by gradients, which costs a modest phone a fraction of what `haylen_sprite(uv)` costs. A material that reads the draw where it lies, such as one that only changes its colors, calls it instead of `haylen_base(uv)` outside the text programs. |
| `haylen_text(vec2 point)` | `vec4` | The glyph at a point with its fill and outline, which is how text draws. The text programs read the point at the nearest of 256 places between two texels of the glyph, so a glyph draws the same pixels wherever the atlas holds it. Its weight, outline and softness, with the smoothing of the edge on screen, stop a sixteenth of the field short of the border of the quad of the glyph and shrink together beyond it. |
| `haylen_base(vec2 point)` | `vec4` | The function `haylen_text` in the text programs and `haylen_sprite` in the others: the color the draw has without the material. |
| `haylen_world_normal(vec3 tangent)` | `vec2` | Turns a tangent-space normal, with y pointing up the image, into the world through the flips and rotation of the sprite. |
| `haylen_output(vec4 color)` | function | Writes the result, a straight color. It multiplies the color by its alpha for draws whose blend mode needs that, `multiply` and `screen`. A shape fades the alpha by how much of the pixel it covers, so its edge stays smooth whatever color the material writes, every draw fades it by the [fade](../2d/graphics.md#fades) it draws in, and multiplies it by the [tint](../2d/graphics.md#transforms-and-tints) pushed around it. In lit canvases it also writes the emission, surface and info images that the light pass reads, with a flat normal. |
| `haylen_backdrop(vec2 shift)` | `vec4` | Only with `HAYLEN_SHAPE`: what lies behind a [glass](effects.md#glass) draw at the pixel, moved by a shift in units of the canvas, with premultiplied colors. The image behind is ready up to the `refraction` of the glass past its edge. |
| `haylen_output_point` | `in vec2` | The point of the canvas where the pixel lies, in units of the canvas, which the fade of the draw reads. |
| `haylen_output_surface(vec4 color, vec2 normal, float specular, float shininess)` | function | Only with `HAYLEN_LIT`: writes the result with a world normal, a specular strength and a shininess divided by 255, for materials that light their own surface. |
| `haylen_surface`, `haylen_info` | `vec4` uniforms | Only with `HAYLEN_LIT`: the lighting of the draw, which `haylen_output` applies. |

A material reads its colors through `haylen_base`, so the same source shades sprites, meshes, shapes and text, and it rarely needs to tell the programs apart. Code that only makes sense in one of them checks the defines, such as `#ifdef HAYLEN_LIT`. Lit canvases light the draws of a material like any other draw, with its `unshaded`, `emission`, `lightMask` and layer. They use a flat normal unless the material writes its own with `haylen_output_surface`.

The library keeps the names that start with `haylen_`, the names `uv` and `color`, and the outputs `frag_color`, `frag_emission`, `frag_surface` and `frag_info`. The compiler rejects a uniform or texture that repeats a name of the program. The shaders of the engine in `engine/shaders` include the same library, so a material draws exactly where the program of the engine would.

The file `haylen/3d/view3d.glsl` holds what the programs of the [effects of 3D views](../3d/post-processing.md#effects-of-the-screen) read the G-buffer of a view with. A program pastes it into its fragment stage with `@include_block haylen_view3d`, and passes on the four rows of `ViewEffect3D::Reconstruction`, which it takes in a uniform block of its own: the size, the projection, the offsets and the depth. Every pixel it names is a point of the framebuffer, as `gl_FragCoord` gives it, so the functions read and place the pixels alike on every graphics API.

| Name | Kind | Meaning |
| --- | --- | --- |
| `haylen_fold_normal(vec3 n)` | `vec2` | A normal of length 1 folded onto an octahedron and that onto a square, as the image of normals of the G-buffer keeps it in its red and green channels: each side takes 254 steps of a byte around 127, so a normal along an axis of the world stays exact. |
| `haylen_unfold_normal(vec2 folded)` | `vec3` | The normal of the world that the red and green channels of the image of normals hold. |
| `haylen_view_distance(float depth, vec4 size, vec4 offsets, vec4 numbers)` | `float` | The distance along the camera of the point whose depth the depth image holds, in meters in front of the camera, through the projection of the view or through its logarithmic depth. |
| `haylen_log_depth(float distance, vec4 numbers)` | `float` | The depth that logarithmic depth writes for a distance in meters along the camera, from 0 at the near plane to 1 at the far plane, reversed where the third number is 1, with the numbers of the depth row: 1 over the near distance, 1 over the base 2 logarithm of the far distance over the near one, 1 for reversed depth and 1 over the far distance. Reversed depth takes the logarithm of the far distance over the distance, so far depths lie close to 0, where floats step finely. |
| `haylen_fragment_distance(vec4 position, vec4 numbers)` | `float` | The distance in meters along the camera of a fragment of logarithmic depth, from its position in the framebuffer, `gl_FragCoord`, as the numbers of the view give it: the first plus the second over the `w` of the position, which holds the reciprocal of the `w` of clip space. Every program that draws a surface gets the same position, so a depth prepass and the draws that test against it write the same depth. |
| `haylen_view_position(vec2 pixel, float depth, vec4 size, vec4 projection, vec4 offsets, vec4 numbers)` | `vec3` | The point in the space of the camera that the pixel shows at the depth, with the camera looking along negative `z`. |
| `haylen_view_toward(vec3 point, vec4 offsets)` | `vec3` | The direction of length 1 from a point in the space of the camera toward the eye. In an orthographic view it runs along the axis of the camera for every point. |
| `haylen_view_pixel(vec3 point, vec4 size, vec4 projection, vec4 offsets)` | `vec2` | The pixel of the framebuffer where a point in the space of the camera lands. |

```glsl
@include haylen/3d/view3d.glsl

@fs haze_fs
layout(binding=0) uniform haze_params {
    vec4 view_size;
    vec4 view_projection;
    vec4 view_offsets;
    vec4 view_depth;
};
@sample_type depth_image depth
@sampler_type depth_sampler nonfiltering
layout(binding=0) uniform texture2D depth_image;
layout(binding=0) uniform sampler depth_sampler;

out vec4 frag_color;

@include_block haylen_view3d

void main() {
    float depth = texelFetch(sampler2D(depth_image, depth_sampler), ivec2(gl_FragCoord.xy), 0).r;
    float distance = haylen_view_distance(depth, view_size, view_offsets, view_depth);
    frag_color = vec4(1.0 - exp(-distance * 0.02));
}
@end
```

The file `haylen/tone.glsl` holds what the tone mappings of every renderer share, so they read one source: the decoding of sRGB values that a sampler does not decode, `haylen_decode_srgb`, which a program pastes into its fragment stage with `@include_block haylen_srgb`, the encoding of linear colors with the curve of sRGB, `haylen_encode_srgb`, with `@include_block haylen_encode`, and the curves that take linear light to linear colors, with `@include_block haylen_tone`. Each curve takes the peak of the display, the brightest light that it shows as a multiple of the white of standard content, which is 1 on standard range, and returns colors from 0 to that peak that may reach a little past them, which the output clamps.

| Name | Kind | Meaning |
| --- | --- | --- |
| `haylen_agx(vec3 light, vec4 look_slope, vec4 look_power, float peak)` | `vec3` | AgX on light with the primaries of sRGB, with the slope, the power and, in the fourth number of the slope, the saturation of a look, which applies when the fourth number of the power is 1, up to the peak. |
| `haylen_aces(vec3 light, float peak)` | `vec3` | The fit of the reference transforms of ACES on light with the primaries of sRGB, up to the peak with middle gray where standard range puts it. |
| `haylen_reinhard(vec3 light, float white, float peak)` | `vec3` | The extended curve of Reinhard on each channel, which reaches the peak at the white point. |
| `haylen_cineon(vec3 light, float peak)` | `vec3` | The filmic curve of Cineon, back in linear light, up to the peak with middle gray where standard range puts it. |
| `haylen_neutral(vec3 light, float peak)` | `vec3` | The neutral curve, which keeps light below 0.76 and compresses the light above it toward the peak. |

The file `haylen/3d/tone3d.glsl` includes it and holds the rest of the output of a 3D view: the grading of the light before the curves, the expansion of the light of a view of 8 bits and the fit of a color into a gamut, as the [post-processing guide](../3d/post-processing.md#tone-mapping) explains. A program pastes them with the curves into its fragment stage with `@include_block haylen_tone3d`, the fit alone with `@include_block haylen_gamut3d`, the expansion of the light of a view of 8 bits alone with `@include_block haylen_expand3d`, and the encoding of extended sRGB, `haylen_encode_extended`, which keeps the sign of a channel below 0, with the clamp of light into the gamut of Display P3, `haylen_clamp_display_p3`, with `@include_block haylen_wide3d`.

| Name | Kind | Meaning |
| --- | --- | --- |
| `haylen_grade_light(vec3 light, vec4 red, vec4 green, vec4 blue)` | `vec3` | The light through the rows of a matrix, such as the white balance, hue and saturation of a grading. |
| `haylen_contrast(vec3 light, float contrast)` | `vec3` | Light without channels below 0 through a contrast, as a factor of its stops around middle gray. |
| `haylen_fit_gamut(vec3 light, vec3 weights)` | `vec3` | The light moved toward the gray of its luminance, by the weights of the luminance of its space, until no channel falls below 0, so a color outside the gamut keeps its hue. |
| `haylen_expand_light(vec3 compressed)` | `vec3` | The light that a view of 8 bits keeps compressed as `x / (1 + x)`, expanded back. |
| `kHaylenBrightestLight` | `float` | The brightest light that a program writes to the image of a view, 32256. The block of the fit alone holds it too. |

```glsl
@include haylen/3d/tone3d.glsl

@fs filmic_fs
@include_block haylen_tone3d

vec3 shown(vec3 light) {
    return haylen_aces(light * 2.0, 1.0);
}
@end
```

The file `haylen/3d/alpha3d.glsl` holds the threshold of [hashed alpha](../3d/materials.md#hashed-alpha), which a program pastes into its fragment stage with `@include_block haylen_alpha3d`. The function `haylen_hashed_alpha_threshold(vec3 point, vec2 pixel, float turn)` returns a threshold from 0 to 1 that a surface draws a point above. With a `turn` below 0, it is noise that stays on `point`, a point in the space of the mesh, in grains about one pixel wide. With a `turn` from 0 to 1, it is noise spread evenly over the pixels of the screen at `pixel`, turned by that much, which a view that gathers frames changes every frame. A program passes `gl_FragCoord.xy`, which counts its rows from the top of the image on every graphics API, so the noise falls on the same pixels everywhere.

```glsl
@include haylen/3d/alpha3d.glsl

@fs leaf_fs
@include_block haylen_alpha3d
in vec3 object_position;

void main() {
    if (0.4 < haylen_hashed_alpha_threshold(object_position, gl_FragCoord.xy, -1.0)) {
        discard;
    }
}
@end
```

The function `haylen_fade_leaves_out(vec2 pixel, float share, float turn)` of the same block tells whether a surface leaves a pixel out while its level of detail changes, for a `share` above 0 for the level that comes and below 0 for the level that leaves. A program that writes its own fragment stage without `haylen_raw_write` discards the pixel when `haylen_fade_leaves_out(gl_FragCoord.xy, haylen_draw_receiver.z, haylen_draw_settings.w)` is true, in its `mask` variants.

The file `haylen/3d/brdf3d.glsl` holds the terms of the reflection of light that every lit surface of 3D is made of, which the lights of the surface contract use and a program that lights by a model of its own pastes into its fragment stage with `@include_block haylen_brdf3d`. They read no texture and no buffer, and the GPU tests compare each one with its formula on every graphics API.

| Name | Kind | Meaning |
| --- | --- | --- |
| `kHaylenPi` | `float` | The number pi. |
| `haylen_distribution_ggx(float n_dot_h, float alpha)` | `float` | The distribution of microfacets of GGX at the cosine between the normal and the half vector, for a width `alpha` that is the roughness squared. |
| `haylen_visibility_smith(float n_dot_l, float n_dot_v, float alpha)` | `float` | The visibility of Smith correlated by height, which holds the denominator of the specular reflection. |
| `haylen_fresnel_schlick(vec3 f0, vec3 f90, float cosine)` | `vec3` | The reflectance of Schlick at the cosine between the view and the half vector, from `f0` at a head-on view to `f90` at a grazing one. |
| `haylen_diffuse_lambert()` | `float` | The diffuse light of Lambert for each unit of the diffuse color, 1 over pi. |
| `haylen_diffuse_burley(float n_dot_l, float n_dot_v, float l_dot_h, float roughness)` | `float` | The diffuse light of Burley for each unit of the diffuse color, which darkens a smooth surface and brightens a rough one at grazing angles. |
| `haylen_multiple_scattering(vec3 f0, vec2 sky_share)` | `vec3` | The scale of the specular reflection that gives back the light that a rough surface loses between its microfacets, from the scale and the bias of the reflection of a sky of one radiance. |

```glsl
@include haylen/3d/brdf3d.glsl

@fs glossy_fs
@include_block haylen_brdf3d
in vec3 normal;
in vec3 to_light;
in vec3 to_eye;
layout(location=0) out vec4 frag_color;

void main() {
    vec3 n = normalize(normal);
    vec3 l = normalize(to_light);
    vec3 v = normalize(to_eye);
    vec3 h = normalize(l + v);
    float n_dot_l = max(dot(n, l), 0.0);
    float n_dot_v = max(dot(n, v), 1e-4);
    float alpha = 0.3 * 0.3;
    vec3 fresnel = haylen_fresnel_schlick(vec3(0.04), vec3(1.0), dot(v, h));
    float specular = haylen_distribution_ggx(dot(n, h), alpha) * haylen_visibility_smith(n_dot_l, n_dot_v, alpha);
    vec3 light = (vec3(0.8, 0.2, 0.1) * haylen_diffuse_burley(n_dot_l, n_dot_v, dot(l, h), 0.3) + fresnel * specular) * n_dot_l;
    frag_color = vec4(light, 1.0);
}
@end
```

The file `haylen/3d/halves3d.glsl` holds the block `haylen_halves3d` with `vec2 haylen_nearest_halves(vec2 values)`, the half floats nearest to two numbers, for a program that keeps a number in two half floats of an image, the nearest one and what it misses. Take it instead of `unpackHalf2x16(packHalf2x16(values))`, which some drivers of Vulkan and OpenGL answer with the values themselves.

The file `haylen/3d/distance3d.glsl` holds the fields of signed distances of 3D, shapes that no mesh holds, given at each point by their distance in meters to their surface, negative inside them. The block `haylen_distance3d` holds the distances of the common shapes around the origin, `haylen_sdf_sphere`, `haylen_sdf_box`, `haylen_sdf_round_box`, `haylen_sdf_capsule`, `haylen_sdf_cylinder`, `haylen_sdf_torus` and `haylen_sdf_plane`, and the ways to join two fields, `haylen_sdf_union`, `haylen_sdf_subtract`, `haylen_sdf_intersect` and `haylen_sdf_smooth_union`, whose seam fills over a distance in meters. The block `haylen_march3d` marches a ray through the field that the source defines as `float haylen_distance(vec3 point)` before it pastes the block: `haylen_march(vec3 origin, vec3 direction, float max_distance)` returns a `HaylenMarch` with `hit`, the `point` where the ray stopped and the `distance` it went, and `haylen_distance_normal(vec3 point, float step_size)` the normal of the field at a point, so a [surface shader that writes its depth](../3d/surfaces.md#shapes-that-a-ray-marches-through) draws the field inside a simple mesh.

The file `haylen/3d/output3d.glsl` holds the output of a 3D view, which every tone mapping of 3D builds on, those of the engine and those of apps, as the [post-processing guide](../3d/post-processing.md#tone-mappings-of-an-app) explains. A tone mapping declares its program with the vertex stage `haylen_output3d_vs`, pastes `haylen_output3d_fragment` into its fragment stage, defines `vec3 haylen_tone_map(vec3 light)` and pastes `haylen_output3d_main` after it. Besides the functions of `haylen/3d/tone3d.glsl`, the fragment block declares these names:

| Name | Kind | Meaning |
| --- | --- | --- |
| `tone_settings` | `vec4` | The `toneSettings` of the post chain of the camera. |
| `look_slope`, `look_power` | `vec4` | The look of AgX of the post chain of the camera, as `haylen_agx` takes it. |
| `grade_blue.a` | `float` | The `whitePoint` of the post chain of the camera. |
| `haylen_to_output(vec3 light)`, `haylen_from_output(vec3 light)` | `vec3` | Light moved from the primaries of sRGB to those of the output color space of the camera, and back. |
| `haylen_encode_srgb(vec3 linear)` | `vec3` | Linear colors encoded with the curve of sRGB. |

The file `haylen/3d/post3d.glsl` holds the library of the post materials of 3D, as the [post-processing guide](../3d/post-processing.md#post-materials) explains. A post material declares its program with the vertex stage `haylen_post3d_vs`, pastes `haylen_post3d_fragment` into its fragment stage, declares its own uniform blocks from binding 2 and its own textures from binding 5, defines `vec4 haylen_post(HaylenPost p)` and pastes `haylen_post3d_main` after it. The blocks `haylen_post3d_depth`, `haylen_post3d_normals` and `haylen_post3d_motion` declare the images of the G-buffer of the view at bindings 2, 3 and 4 with the functions that the [post-processing guide](../3d/post-processing.md#the-g-buffer-in-post-materials) lists. An antialiasing of an app is written the same way on the library `haylen/3d/antialiasing3d.glsl`, which adds the jitter and the history of the view, as the [rendering guide](../3d/rendering.md#an-antialiasing-of-an-app) explains, and an effect of the screen of an app on the library `haylen/3d/effect3d.glsl`, which adds the noise, the turn of the camera and the light of the frame before, as the [post-processing guide](../3d/post-processing.md#effects-of-an-app) explains. The fragment block declares:

| Name | Kind | Meaning |
| --- | --- | --- |
| `HaylenPost` | struct | What the material reads of a pixel: `uv`, its place on the image from 0 at the top-left corner to 1, `pixel`, its place in pixels, `size`, the size of the image in pixels, and `color`, the color of the image there. |
| `haylen_post_image_pixel(vec2 pixel)` | `vec2` | The place of a pixel of the last pass, such as `p.pixel`, in the whole image in pixels, so a pattern joins across the tiles of a capture. |
| `haylen_post_image_place` | `vec4` | The left and top edges of the view in the whole image that it draws a part of, as a tile of a capture does, and the size of that image, in pixels. |
| `haylen_post_points()` | `float` | The pixels of the view in a point of the screen, so a pattern keeps its size on screens of any density. |
| `haylen_post_read(vec2 place)` | `vec4` | The color of the image that the pass reads at a place from 0 to 1, filtered between its pixels, such as to read the pixels around the one the material draws: the image of the view in the first pass and the image of the pass before in every later one. |
| `haylen_post_read_light(vec2 place)` | `vec4` | The color of the image of the view at a place from 0 to 1, as the material received it, which the last pass of a glow adds its light to. |
| `haylen_post_size` | `vec4` | The size of the image that the pass draws in pixels in its first two numbers and 1 over it in its last two. |
| `haylen_post_view_info` | `vec4` | The depth that the depth image holds where no surface drew in its first number, the exposure that the light holds in its second, the pixels of the view in a point of the screen in its third and 1 in its fourth where the light is compressed as `x / (1 + x)`. |
| `haylen_post_view_size` | `vec4` | The size of the G-buffer of the view in pixels in its first two numbers, which `haylen/3d/view3d.glsl` reads with the rows `haylen_post_view_projection`, `haylen_post_view_offsets` and `haylen_post_view_depth`. |
| `haylen_eye` | `int` | The eye of the pixel in a view of two eyes, 0 or 1, whose rows of the view the names above read, and 0 in a view of one eye. |

The file `haylen/screen.glsl` holds the vertex stage `screen_vs` of the programs that cover the viewport with one triangle, with its body in the block `haylen_screen_vertex`, which `haylen_output3d_vs` pastes in. It hands the fragment stage `uv`, from 0 at the top-left corner of the viewport to 1 at the bottom-right one. The block `haylen_screen_corner` holds the same triangle as the function `haylen_screen_place()`, for a vertex stage that hands the fragment stage more than `uv`.

The file `haylen/3d/stereo3d.glsl` holds what the passes of the effects of a 3D view of two eyes share, which draw both eyes at once in a pass of two views into images that are arrays of two layers, the first eye in the first layer. A source declares its programs with the vertex stage `stereo3d_vs` and the feature `stereo` in its variants, and pastes `haylen_stereo3d` into its fragment stage. With `stereo`, `haylen_layer_texture` and `haylen_layer_sampler` declare and read an array, `haylen_layer_point` and `haylen_layer_texel` turn a point or a texel into the one of the layer of the eye of the pixel, and `haylen_eye` is that eye, which picks the values of the eye from the arrays of a uniform block. Without it they read plain images and the eye is 0, so one code draws both kinds of view.

The file `haylen/particles2d.glsl` holds the particles of 2D that an emitter on the GPU keeps, for the compute programs of the modules of plugins, as the [particles guide](../2d/particles.md#modules-on-the-gpu) explains. The block `particles2d_record` declares the struct `Particle2D` of a particle, and the block `particles2d_module`, which a compute stage of 128 invocations pastes in, declares the particles of the emitter with `particles2d_load(uint index)` and `particles2d_store(uint index, Particle2D particle)`, their count with `particles2d_count()`, the seconds of the update with `particles2d_delta_seconds()` and the center of the forces of the emitter with `particles2d_center()`. The block `particles2d_options` declares the options of the module, which `particles2d_option(int index)` returns as a `vec4`.

The file `haylen/3d/particlekernel3d.glsl` holds the same for the particles of 3D, as the [particles guide of 3D](../3d/particles.md#modules-on-the-gpu) explains, with the blocks `particles3d_record`, `particles3d_module` and `particles3d_options`, the struct `Particle3D` and the functions `particles3d_load`, `particles3d_store`, `particles3d_count`, `particles3d_delta_seconds`, `particles3d_center` and `particles3d_option`.

### Noise in shaders

The file `haylen/noise.glsl` holds the noises of procedural textures, for a pattern that a shader computes instead of reading, such as clouds that move or rust that grows. A program of 2D or 3D pastes them into any stage with `@include_block haylen_noise`. They hash whole cells with integers, so a pattern looks the same on every graphics API, and they are the noises that [`procedural3d.texturePattern`](../lua-api/procedural3d.md#procedural3dtexturepatternoptions) computes on the CPU. The numbers agree closely but not to the bit, since a GPU rounds in its own way.

| Name | Kind | Meaning |
| --- | --- | --- |
| `haylen_noise2d(vec2 point, ivec2 period, int seed)` | `float` | Soft noise of about -1 to 1, which is 0 at every whole coordinate. |
| `haylen_noise3d(vec3 point, ivec3 period, int seed)` | `float` | The same noise in space, such as for a pattern through a solid, or with the time as the third number. |
| `haylen_fractal2d(vec2 point, ivec2 period, int octaves, float gain, int seed)` | `float` | Octaves of that noise, each with twice the detail and `gain` times the strength of the one before it, at about -1 to 1. |
| `haylen_fractal3d(vec3 point, ivec3 period, int octaves, float gain, int seed)` | `float` | The same octaves in space. |
| `haylen_cells2d(vec2 point, ivec2 period, float jitter, int seed)` | `vec3` | Cells around scattered points: the distance to the nearest point, the distance to the second nearest one and a number from 0 to 1 that tells the cell apart. |
| `haylen_cells3d(vec3 point, ivec3 period, float jitter, int seed)` | `vec3` | The same cells in space. |

A `period` of whole numbers repeats the noise after that many cells on each axis, so a point that runs over as many cells across a texture shows no seam, and a period of 0 never repeats. Each `seed` gives another noise. The `jitter` moves the points from the middle of their cells, from 0 for a grid to 1. Every octave costs as much as one noise for each pixel, so a pattern that never moves is cheaper as a texture.

```glsl
// The file `content/shaders/clouds.glsl`, which lets clouds drift over a sprite.
@include haylen/material.glsl
@include haylen/noise.glsl

@fs clouds_fs
@include_block haylen_fragment
@include_block haylen_noise
layout(binding=1) uniform clouds_params {
    float time;
};

void main() {
    float cover = haylen_fractal3d(vec3(uv * 4.0, time * 0.1), ivec3(4, 4, 0), 5, 0.5, 7);
    vec4 base = haylen_base(uv);
    haylen_output(vec4(mix(base.rgb, vec3(1.0), smoothstep(0.0, 0.4, cover)), base.a));
}
@end

@program clouds haylen_vs clouds_fs
```

## Sprite data

Each sprite of a [sprite batch](../lua-api/graphics2d.md#batches-of-several-textures) carries four numbers of its own, its `data`. A material reads them as `haylen_data` in the `batch` programs. So sprites that share one material and one draw call still sway, glow or tint on their own, instead of each one taking a draw call with its own uniform values. The other programs read zeros, so the same source shades every kind of draw. A batch draws with the `batch` programs when it has several textures, or data and a material.

```glsl
// The file `content/shaders/sway.glsl`.
@include haylen/material.glsl

@fs sway_fs
@include_block haylen_fragment
layout(binding=1) uniform sway_params {
    float time;
};

void main() {
    float height = (uv.y - haylen_source.y) / max(haylen_source.w - haylen_source.y, 0.0001);
    float bend = sin(time * 2.0 + haylen_data.x) * haylen_data.y * (1.0 - height);
    vec4 base = haylen_base(uv + vec2(bend * (haylen_source.z - haylen_source.x), 0.0));
    haylen_output(vec4(base.rgb * (1.0 + haylen_data.z), base.a));
}
@end

@program sway haylen_vs sway_fs
```

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local scene = require('haylen.scene')

local sway = graphics2d.newMaterial(assets.shader('shaders/sway.shader'))
local grass = graphics2d.newSpriteBatch(assets.texture('meadow/grass.png'))
for index = 1, 400 do
    grass:add({x = math.random(0, 1920), y = math.random(0, 1080), pivotY = 1, data = {math.random() * 6.28, 0.08, math.random() * 0.2}})
end

scene.push({
    render = function(self)
        sway:set('time', haylen.elapsed())
        graphics2d.beginScreen()
        grass:draw({material = sway})
    end,
})
```

## Uniforms and textures

A material fills the uniform blocks and textures that the fragment shader declares, by these rules:

- Uniform blocks take the bindings 1 to 5. Binding 0 holds the view projection of the vertex shader and whether the blend of the draw needs premultiplied colors, binding 6 holds the edges of the [fade](../2d/graphics.md#fades) of the draw, which `haylen_output` applies, and binding 7 holds the lighting of lit canvases. The renderer fills them with the layout of the shader library it was built with. So a shader compiled with another version of the library raises `The shader "<name>" was compiled with another version of the shader library. Run the app with "haylen app run", which compiles its shaders again.` when a draw first uses it.
- Members are `float`, `vec2`, `vec3`, `vec4`, `int`, `ivec2`, `ivec3`, `ivec4` and `mat4`, and arrays of any of them. The std140 rules give every element of an array a whole vector of 16 bytes, so an array of `float` takes 16 bytes an element. The engine places the numbers that a material sets for an array at those strides.
- Textures take the bindings from 1 to 24, next to `sprite_texture` at 0, with samplers of their own from binding 1 up or with `sprite_sampler`. The bindings 25 to 31 hold the textures of a batch after its first, in the `batch` programs.
- A texture is a `texture2D`, a `texture2DArray`, a `textureCube`, a `textureCubeArray` or a `texture3D`, and a material takes for it a texture of the [kind](../lua-api/graphics.md#kinds-of-textures) `'flat'`, `'array'`, `'cube'`, `'cubeArray'` or `'volume'`. A shader that samples a `textureCubeArray` draws only on a device whose `graphics.capabilities()` has `cubeArrays`. A `texture2DMS` reads the samples of a multisampled image one by one, which only renderers that draw through the programs of a shader bind, so a material refuses a shader that declares one.
- The sampler of a texture binding is the one the texture was created with, so a texture loaded with `filter = 'linear'` samples smoothly.
- A texture that a material leaves unset draws as white, through a white texture of the kind that the shader declares.
- A sampler that the shader declares but never pairs with a texture, such as `sprite_sampler` in a shader that only computes its colors, takes the sampler of the texture at its own binding, so a material that never samples draws like any other.

The method `material:set(name, value)` takes the value that fits the type, as the [`Material2D` reference](../lua-api/graphics2d.md#materialsetname-value) lists. A draw copies the values of its material when it is made. The properties `shader.uniforms` and `shader.textures` list what a shader offers.

```glsl
// The file `content/shaders/palette.glsl`.
@include haylen/material.glsl

@fs palette_fs
@include_block haylen_fragment
layout(binding=1) uniform palette_params {
    vec4 colors[4];
    mat4 warp;
};
layout(binding=2) uniform palette_steps {
    int steps;
};
layout(binding=1) uniform texture2D noise_texture;

void main() {
    vec4 base = haylen_base((warp * vec4(uv, 0.0, 1.0)).xy);
    float grain = texture(sampler2D(noise_texture, sprite_sampler), uv * 4.0).r;
    float level = floor(dot(base.rgb, vec3(0.3, 0.59, 0.11)) * float(steps) + grain * 0.5);
    haylen_output(vec4(colors[int(clamp(level, 0.0, 3.0))].rgb, base.a));
}
@end

@program palette haylen_vs palette_fs
```

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local m = require('haylen.math')
local scene = require('haylen.scene')

local palette = graphics2d.newMaterial(assets.shader('shaders/palette.shader'), {
    colors = {0.1, 0.1, 0.2, 1, 0.3, 0.3, 0.5, 1, 0.6, 0.6, 0.8, 1, 0.9, 0.9, 1, 1},
    warp = m.transform2dFromRotation(0.1),
    steps = 4,
    noise_texture = graphics.newTexture(2, 2, {pixels = string.rep('\255\0\0\255\0\0\0\255', 2), wrap = 'repeat'}),
})
local camera = graphics2d.newCamera()

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera)
        graphics2d.drawCircle(0, 0, 120, '#FFFFFFFF', {material = palette})
    end,
})
```

### Properties for inspectors

A `@property` tag of the source describes a uniform or a texture of the shader for the tools that show the values of a material, such as an inspector or an editor: `color` marks a `vec3` or `vec4` as a color, `range=<min>,<max>` gives the smallest and largest value of a number, `options=<a>,<b>,...` names the values of an `int` from 0 up, `unit=<text>` gives the unit of a number and `group=<text>` the group a property shows in, with a text that holds spaces in double quotes. A texture takes only `group`. The compiler checks every tag against the declarations of the stage and stores the properties in the package, and the engine reads them with the rest of the index, so a tool never reads the source. The property `shader.properties` lists them in Lua, and `graphics::Shader::getProperties` and `findProperty` in C++. The [language guide](https://github.com/haylen-org/haylen-shader-compiler/blob/main/docs/language.md#properties) lists every rule.

```glsl
@fs glow_fs
@include_block haylen_fragment
@property glow_color color group="Rim light"
@property glow_strength range=0,8 unit=x group="Rim light"
@property glow_mode options=off,add,multiply
layout(binding=1) uniform glow_params {
    vec4 glow_color;
    float glow_strength;
    int glow_mode;
};

void main() {
    vec4 base = haylen_base(uv);
    vec3 glow = glow_color.rgb * glow_strength;
    vec3 glowing = glow_mode == 1 ? base.rgb + glow : base.rgb * glow;
    haylen_output(vec4(glow_mode == 0 ? base.rgb : glowing, base.a));
}
@end
```

```lua
local assets = require('haylen.assets')

local shader = assets.shader('shaders/glow.shader')
for _, property in ipairs(shader.properties) do
    print(property.name, property.color, property.range and property.range.max, property.unit, property.group)
end
```

## Post-processing

The engine already offers bloom, blur, chromatic aberration, pixelation, distortion, a color lookup texture, the vignette and the other adjustments of `postProcess` without a shader, as the [rendering guide](../2d/graphics.md#post-processing) explains. Materials add the passes it lacks.

The `materials` of the `postProcess` of a world or render target canvas run after the composite and the other adjustments, in order. Each one draws the image of the step before over the whole canvas, as `sprite_texture`, with `uv` from 0 at the top-left corner to 1 at the bottom-right one. The last one draws into the destination of the canvas. The sprite program of the material runs these passes, so a post-processing shader reads the image with `haylen_texture(uv)` and writes it with `haylen_output`.

```glsl
// The file `content/shaders/scanlines.glsl`.
@include haylen/material.glsl

@fs scanlines_fs
@include_block haylen_fragment
layout(binding=1) uniform scanlines_params {
    float strength;
    float lines;
    float spread;
};

void main() {
    vec2 offset = (uv - 0.5) * spread;
    vec3 split = vec3(haylen_texture(uv + offset).r, haylen_texture(uv).g, haylen_texture(uv - offset).b);
    float line = 1.0 - strength * step(0.5, fract(uv.y * lines));
    haylen_output(vec4(split * line, 1.0));
}
@end

@program scanlines haylen_vs scanlines_fs
```

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local screen = graphics2d.newMaterial(assets.shader('shaders/scanlines.shader'), {strength = 0.35, lines = 180, spread = 0.02})
local camera = graphics2d.newCamera()

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera, {clear = '#FF203040', postProcess = {vignetteStrength = 0.4, materials = {screen}}})
        graphics2d.drawRect({-200, -100, 400, 200}, '#FF3A7D44')
    end,
})
```

## Game shaders

The test project keeps a library of forty-five material shaders of games under `samples/tests/content/shaders/library/`. Each one is an ordinary source that an app copies into its own `content/shaders/` together with `common.glsl`, and the tooling compiles it when the app runs. The file `common.glsl` holds the hashes, noise and helpers they share. Among them, `library_glow` spreads the coverage of a shape like the bloom of a bright light, for the glows of neon, plasma and teleports.

| Category | Shaders | Drawn on |
| --- | --- | --- |
| Neon and energy | Neon glow, neon trail, laser beam, plasma bolt, electric arc, energy shield, charge fill, neon sign, teleport | Bullets with a transparent margin for their glow, a trail for the neon trail, a straight beam that sweeps for the laser and the lightning, a square for the shield, and sprites. |
| Elements | Fire, water ripple, lava, frozen, poison, burn away | Rectangles of the white texture for fire and lava, a picture, and sprites. |
| Status and looks | Stone, gold, shine sweep, ghost, invisibility, silhouette, damage blink, drop shadow, inner glow, rim light, spectrum, gradient map | Sprites. |
| Styles | Posterize, sepia, night vision, thermal, X-ray, dither, halftone, sketch, emboss, color split, glitch, VHS | Pictures. |
| Motion and deformation | Flag wave, jelly, swirl, shockwave, heat haze, melt | Pictures and sprites. |

These shaders follow a few rules that help any shader of an app:

- They measure the draw through `haylen_source`, as a share from 0 to 1 of its source rectangle on each axis. So they shade a region of an atlas like a whole texture.
- A stroke draws as a mesh. With the default `textureMode` of `'stretch'`, its texture coordinates go from 0 to 1 along its length and from 0 to 1 across its width. The trail shaders read these.
- The shaders that reach past the pixels of a sprite, such as the glows, outlines and drop shadow, draw inside its quad. So the image needs a transparent margin as wide as what they draw.
- The ones that read the pixels around them take a `texel` uniform, the size of a pixel of the texture. The app sets it from the width and height of the texture.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')

local hero = assets.texture('sprites/hero.png', {filter = 'linear'})
local glow = graphics2d.newMaterial(assets.shader('shaders/inner-glow.shader'), {texel = {1 / hero.width, 1 / hero.height}})
```

## The .shader file

A `.shader` file is a Haylen shader package: a binary file that `haylen-shaderc` writes and nothing else edits, in version 18 of the [package format](https://github.com/haylen-org/haylen-shader-compiler/blob/main/docs/format.md). A header comes first, then an index compressed with zstd that holds the features of the variants, the [properties](#properties-for-inspectors) of its uniforms and textures, the features that the `@variants` lines of the source take with the vertex colors and tangents that its code [reads without them](../3d/surfaces.md#variants), the features that a [material graph](../3d/material-graphs.md#the-features-of-a-graph) names, each reflection and each interface of a target once, and each uniform block, storage buffer and list of parts that the reflections share once too, with the members of each uniform block that a stage reads once the compiler left out the code that changes no output, and every program with its key, its reflection, its interfaces and where its code lies, and then the code of every stage for every target, each once, in chunks of at most 16 stages of one target ordered by the features of the variants that use them, each compressed with zstd on its own. The chunks of a large target compress with a dictionary that zstd trained from the code of the target, which holds the pieces that its variants repeat once instead of once in every chunk. The package that the content tool writes for an app keeps the dictionary of a target while the code that it keeps for that target spans more than one chunk and holds at least ten times the bytes of the dictionary, since a dictionary pays for its own bytes from four to seven times that.

The engine reads the header and the index of the file by range on a worker thread and leaves the chunks of code in the file. It keeps the index as it decompressed it and reads every name in place, so opening a package copies no name and allocates a few blocks for each reflection, interface and program, which `ShaderTest.OpensAPackageOfTheEngineWithAFewAllocationsForEachItem` checks on the package of water. The first time a draw uses a program, the queue of preparations reads the chunks of its stages for the shader language of the GPU device by range and decodes them, with the dictionary of their target the first time a chunk of that target needs it, and the engine creates the program on the frame thread from them. It then lets the decoded code go, and a package keeps the dictionary and the chunks used last, the chunks within the bound `ShaderPackage::kMaxKeptBytes`, so the programs made one after the other share them and the memory of the code stays small however many variants a package holds. Once `graphics::Device::kCodeKeepDelay` passed without a new program, two seconds of frames, the package lets go of them too, so an app that made its programs holds no decoded code. It creates the pipelines for each blend mode and kind of target the same way. Once the file is read, the frame thread hands the sources of that language of every program to the GPU device. On Metal the device starts compiling them on its queue of preparations, as [load time](#load-time) explains.

The shaders of the engine are packages of the same format. The engine compiles them when it builds with the shader languages of the graphics APIs of the build, embeds the packages of 2D and the one package that only the check of the surface shaders of 3D reads, and installs the packages of 3D with its SDK, of which every app carries the variants that its [features of 3D](../3d/rendering.md#features-of-3d) keep. The import cache of an app holds its shaders with all nine targets, so one package runs on every platform and a Debug build carries it as it is, except a program with a [requirement](#requirements), which carries the targets that have it. Every program of the engine fits what OpenGL ES 3.0 and WebGL2 guarantee every device, so it links on the smallest of them: at most 12 uniform blocks of at most 16,384 bytes in each stage, 16 textures in each stage and 32 in all, and 16 vertex attributes. The language keeps every uniform in a block, so no stage holds loose uniforms. On the devices whose programs read storage buffers, a stage binds at most 4 of them, 16 textures and 16 samplers, and only the compute programs that the engine runs on larger devices bind more. A program binds everything that its stages declare, also what they never read, so a block of the library that a stage does not need stays out of it. The test `ShaderTest.EveryProgramOfTheEngineFitsTheSmallestDeviceOfItsTarget` checks the reflection of every program against those limits.

An app carries only the code that its devices read. The content tool writes the packages of 3D of every build with the languages of the platform alone, which the [slice of the SDK](../reference/haylen-sdk-json.md) names in `shaderLanguages`, such as `msl-ios` for an iPhone or `spirv`, `glsl300es` and `glsl310es` for Android, and a Release build trims the shaders of the app and its plugins the same way. A chunk holds the code of one language, so the chunks that stay go over as they are and a trimmed package is never larger than the whole one. The variants that the features of an app leave out are the one case that compresses again, and only for the chunks that hold their code beside the code of a variant that stays. The release of an app with a [content server](../content/content.md) keeps the shaders of its content whole, since its shards serve every kind of device of the platform. The verification of a Release build fails when a package holds code in a language that no device of the target reads.

Reading the file also checks it, so a damaged or hand-edited file fails at once instead of when a draw uses it. The file must follow these rules:

- It is a version 18 package, whose index, dictionaries and chunks lie inside the file and decompress to the sizes they declare, whose every chunk names a dictionary that the file holds or none, and whose every program names a reflection and interfaces that the file holds.
- Every program is a render program of a vertex and a fragment stage, which the engine draws with.
- Every program names only the requirements `subgroups`, `multiview` and `tileread`, and holds the code of the targets that have its requirements, as [requirements](#requirements) explain.
- Every uniform block is read by the vertex stage, the fragment stage or both.
- Every attribute, uniform block, texture and sampler fits the binding slots of every GPU device, and no two uniform blocks, textures or samplers of a program share a slot. Every binding number is in range.
- Every uniform block takes a multiple of 16 bytes, and every uniform of a block fits inside it.
- Every storage buffer holds whole words before its array and in each record of its array, takes a slot from 0 to 7 that no other storage buffer of its program takes, and appears only in the code of the languages that read storage buffers, each of which binds it.
- Every stage names a source of the file, and every pair names a texture and a sampler that its program declares.
- A program writes one to four colors.
- Every property gives its flags only the color and the range, and a range two finite numbers, the smaller first.
- The names of stages, texture types, sample types, sampler types and targets are ones the compiler writes.
- The GLSL targets name every uniform block of the program, which they read as a uniform block of the `std140` layout.
- Every program reads each block of the material with the slot and size that the file gives it.

A file that breaks a rule of the format, such as a slot out of range or a uniform that does not fit in its block, or that is no shader package, raises `The shader file "<path>" is damaged or was made by another version of the Haylen shader compiler. Run the app with "haylen app run", which compiles its shaders again.`, from `assets.shader` or from the hot reload, which keeps the last good shader.

Two errors come when a draw first uses a program. A program without code for the language of the GPU device raises `The shader program "<name>/<program>" has no code for the graphics API that this device draws with. Run the app with "haylen app run", which compiles its shaders again.`. A program that the driver of the GPU rejects raises an error that names it and gives the reason of the driver, such as `The fragment stage of the program "<name>/<program>" did not compile: <reason>` on OpenGL.

```lua
local assets = require('haylen.assets')
local async = require('async')

async.spawn(function()
    local shader, failure = assets.loadAsync('shaders/ripple.shader'):await()
    print(shader and shader.name or failure)
end)
```

## Load time

A shader costs time in three steps:

1. Reading its `.shader` file.
2. Compiling the program for the shader language of the GPU device.
3. Making a pipeline for each blend mode and kind of target it draws with.

Reading a file of the shader samples took about 2 ms in a Release build, 7 ms for the first one, on a worker thread when the shader loads asynchronously. On Metal, the debug log names every program with the milliseconds it took, such as `The Metal device made the program "ripple/ripple" in 0.10 ms.`, once `log.setLevel('debug')` shows debug lines. These are the costs measured with the seven materials of the shader samples on an Apple M5 Pro:

| Graphics API | Compiling a program the first time | Compiling it again | Making a pipeline |
| --- | --- | --- | --- |
| Metal (macOS, iOS, tvOS) | 220 ms, 110 ms per stage, which the system keeps in its compiler cache across runs | 0.1 ms | 5 to 8 ms the first time, 43 ms for the very first pipeline of the process |
| WebGPU (Chrome) | Under 0.1 ms on the frame thread, since the browser compiles in its GPU process | Under 0.1 ms | Under 0.6 ms |
| WebGL2 (Chrome on Metal) | 15 to 60 ms, compiled and linked on the frame thread when the program is made | The same | None, since WebGL2 links the program with its state |

Metal compiles the source of a program when the program is made, and seven programs made one after another wait 2.3 seconds in all. So the engine starts compiling every source of the language of the GPU device as soon as a `.shader` file is loaded. A worker reads the file, and the frame thread, which owns the preparations of the graphics device, hands its programs to the queue of preparations when the asset reaches the app. The queue hands each source to the compiler service of Metal. The service compiles the sources side by side and calls back with each library, which the device keeps, so no thread of the engine waits for a compile. The renderer prepares its own programs the same way when it starts, and makes each one the first time a draw needs it. A program made while its source still compiles waits only for what is left, and one whose source has not started yet compiles on the frame thread at once instead of waiting for its turn. The compile overlaps whatever the app does until its first draw, such as the rest of its loading.

The programs of the renderer itself never compile on Apple platforms. The Apple build of the engine precompiles their Metal code with the Metal toolchain of Xcode into Metal libraries, for the kind of device and the minimum system version of the build, and the Metal device loads each library in place. A library matches its source by the SHA-256 of the source, so a source that changed never loads an older library. These are the costs of the 34 Metal sources of the renderer on an Apple M5 Pro while the compiler cache of Metal is empty, as it is when an app first opens after it is installed. The launches of Haylen Island give the median of five:

| Measure | Compiled from source | Precompiled library |
| --- | --- | --- |
| Making the 34 libraries one after another on macOS | 5.5 to 6.1 s | 0.24 ms |
| Making them side by side on macOS | 0.89 to 1.0 s | Under 1 ms |
| Making them side by side in the iOS simulator | 2.4 to 2.8 s | Under 1 ms |
| First frame of Haylen Island on macOS | 656 ms | 489 ms |
| Time its first frames wait for programs | 72 ms | 0.1 ms |
| First frame that draws with every program | 1691 ms | 1542 ms |
| First frame when the cache holds the earlier runs | 184 ms | 186 ms |

Metal still turns each library into the code of the GPU when the renderer makes a pipeline, and caches that code too, so on the Mac a first launch keeps about 300 ms more than later ones. The cores of the Mac compile side by side and hide most of the cost of the sources. A device with fewer and slower cores, such as the A10X of the first Apple TV 4K or an older iPhone, compiles each source several times slower, which the libraries take out of its first launch. The libraries add about 290 KB to each Apple slice of the engine.

The build of an app for an Apple platform gives the `.shader` files of the app and its plugins such libraries too, in Debug and in Release. A library belongs to one kind of device, so the build keeps the packages with their libraries in the folder of its product, `device-shaders/` of `build/apps/<app>-<hash>/<product>/`, and the import cache, which every target of the app shares, keeps them without. Three kinds of shaders still reach the device as source, which it compiles on its queue of preparations as the paragraphs above explain:

- A shader that you edit while the app runs in development, which the development server pushes.
- A shader of a content update, since one publication serves every kind of Apple device.
- A shader package whose source the tooling does not have, such as one of a closed plugin. The build names each of them.

A scene that loads its shaders in its `load` hook, with `assets.load`, `assets.loadAsync` or a [preload group](../lua-api/assets.md#preload-groups), lets them compile while it loads and its transition plays. On WebGL2 a program compiles when the first draw needs it, 15 to 60 ms each in Chrome and 224 ms for the 13 shaders of the test project. So a scene with many materials draws them once while it loads, such as behind its transition, to compile them before it shows.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')

local level = {}

function level:load(context)
    -- The shaders compile on the task pool while the scene loads and its transition plays.
    self.ripple = graphics2d.newMaterial(assets.loadAsync('shaders/ripple.shader'):await())
    self.sway = graphics2d.newMaterial(assets.loadAsync('shaders/sway.shader'):await())
end

return level
```

## C++

In C++, `assets::Manager::load<graphics::Shader>("shader", path)` loads a `graphics::Shader` (`engine/include/haylen/graphics/Shader.hpp`). A `graphics2d::Material2D` (`engine/include/haylen/2d/graphics/Material2D.hpp`) sets its values and goes into the `material` of a `graphics2d::DrawOrder2D` or the `materials` of a `graphics2d::PostProcess2D`:

```cpp
#include "haylen/2d/graphics/Material2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"

class RippleScene final : public haylen::core::Scene {
  public:
    explicit RippleScene(haylen::core::Engine& engine) : ripple(engine.getAssets().load<haylen::graphics::Shader>("shader", "shaders/ripple.shader")) {
        ripple.set("strength", 0.01F);
        ripple.set("tint", haylen::math::Color{0.75F, 0.88F, 1.0F, 1.0F});
    }

    void render(haylen::core::Engine& engine) override {
        haylen::graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        ripple.set("time", static_cast<float>(engine.getClock().getElapsed()));
        renderer.beginWorld(camera, {.postProcess = haylen::graphics2d::PostProcess2D{.materials = {ripple}}});
        renderer.drawRect({-100.0F, -100.0F, 200.0F, 200.0F}, haylen::math::Color::white(), {.material = ripple});
    }

  private:
    haylen::graphics2d::Material2D ripple;
    haylen::graphics2d::Camera2D camera;
};
```
