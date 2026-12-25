# 🖌️ Rendering

This guide covers what every renderer of Haylen draws through: the GPU device of each graphics API, the composition of each frame from the entries of every renderer with its captures, the canvas of the screen that the parts of the engine without a dimension draw on, the pixel density of the window, textures with their filters, mipmaps and compressed formats, the external textures that producers fill from any thread, render targets, reading pixels back and the pools of GPU objects. The renderer of 2D, with its canvases, cameras, batching and effects, has the [2D graphics guide](../2d/graphics.md), and the [`haylen.graphics` reference](../lua-api/graphics.md) lists every function of textures and render targets.

## The GPU device

The engine never talks to a graphics library directly. It draws through `gpu::Device` (`engine/include/haylen/gpu/Device.hpp`), the render hardware interface of Haylen, with buffers, images, samplers, programs, pipelines, passes and draws. A device of each graphics API implements it, and a build carries the device of every graphics API of its platform. The renderer, the Lua API and apps look the same on every device. The [RHI guide](rhi.md) describes the contract, the capabilities of each API, the order in which the window tries them and the status of every device, and the pages of [Metal](metal.md), [Direct3D](direct3d.md), [Vulkan](vulkan.md), [OpenGL](opengl.md) and [WebGPU](webgpu.md) describe each device.

The class `graphics::Device` (`engine/src/graphics/Device.cpp`) owns the GPU device that the host creates. It creates textures, single-channel alpha textures for font atlases and render targets on it. Every method runs on the frame thread. An [embedded app](../platform/embedded-apps.md) makes a `graphics::Device` of its own over the GPU device of the app around it, which draws its frames into a texture of that app, as the [architecture guide](../core/architecture.md#resource-ownership) explains.

Two layers check the GPU calls. With validation on, which debug builds and the tests turn on, each device turns on the validation of its graphics API and sends its messages to the log. The null device of the headless platform checks every call against the contract of the GPU device in every build. The null device also reports the texture limits of desktop GPUs, 16384 pixels for 2D textures, so headless runs load full-size art like real devices.

The function `graphics.apiName()`, `graphics::Device::getApiName()` in C++, names the graphics API the device draws through, such as `'metal'`, `'vulkan'` or `'webGpu'`, with the names of `core::EnumNames<gpu::Api>`. The headless platform of the tests reports `'none'`, and the device of a [port](../platform/ports.md) reports `'port'`. Render targets keep their top row first on every graphics API, as textures do, so the texture of a render target samples upright and `gl_FragCoord` counts its rows from the top in every pass into a render target.

```lua
local graphics = require('haylen.graphics')
local log = require('haylen.log')

log.info('This device draws through ' .. graphics.apiName() .. '.')
```

## The canvas of the screen

The parts of the engine that know no dimension, such as the error screen, the update screen of the content, the compact statistics and the progress of the hold that leaves an app, draw on the screen through `graphics::ScreenCanvas` of `haylen/graphics/ScreenCanvas.hpp`, which `Engine::getScreenCanvas()` returns. A plugin draws on the screen the same way. The method `begin` opens a canvas of the screen at an `order`, and the draws after it go there: rectangles and their outlines, lines, panels with rounded corners and a border, text, whole images and clips, in the design units of the visible area that `getBounds` returns. The method `drawProgress` draws a progress bar as a pill over its track, as the update screen and the hold do. The 2D renderer draws it through `graphics2d::ScreenCanvas2D`, as screen canvases of its own.

```cpp
#include "haylen/core/Engine.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/graphics/ScreenCanvas.hpp"

class Banner final : public haylen::core::Plugin {
  public:
    void define(haylen::core::PluginDefinition& definition) override {
        definition.setId("app.banner");
        definition.hook<&Banner::drawOverlay>(haylen::core::Stages::kOverlay);
    }

    void drawOverlay(haylen::core::Engine& engine, const StageContext&) {
        haylen::graphics::ScreenCanvas& canvas = engine.getScreenCanvas();
        canvas.begin({.order = 100});
        const haylen::math::Rect2D bounds = canvas.getBounds();
        canvas.drawPanel({.bounds = {bounds.x + 16.0F, bounds.y + 16.0F, 240.0F, 48.0F}, .radius = 12.0F, .color = haylen::math::Color::fromHex(0x161925E6U)});
    }
};
```

## Frame composition

The engine composes every frame through `graphics::FrameComposer`, which `Engine::getFrameComposer()` returns. A renderer, such as the 2D renderer of `graphics2d::Graphics2DPlugin`, the 3D renderer of `graphics3d::Graphics3DPlugin` or a renderer of a plugin, is a `graphics::FrameSource` that the composer holds. Each renderer records entries, such as the canvases of 2D and the views of 3D, and adds each one to the composer as it begins, to the destination that `FrameComposer::getCurrentDestination` names. The composer then puts the entries of every renderer in one order, so a HUD of one renderer draws over the world of another by the order of its entries.

A frame goes through these steps:

1. `FrameComposer::beginFrame` takes the viewport and the clear color of the frame and begins the frame of every source.
2. The scenes and the plugins draw. Each entry that begins reaches the screen, or the capture that is open, with the order it gives, and an entry without an order, such as a canvas of a render target, reaches only its own target.
3. `FrameComposer::endFrame` asks every source to prepare: it makes the render targets of its passes and hands the composer the pixels of the textures that the frame writes. The composer uploads the textures of the frame once, with those of the [frames that joined it](#frames-that-join-another-frame), and the sources write their buffers.
4. The steps of [simulations in textures](shaders.md#simulations-in-textures) run in the order of their calls, and then the [dispatches](shaders.md#compute-programs) of compute programs in theirs. This queued work also runs in a frame that fails in any of these steps, each part of it once, since nothing queues it again.
5. The composer adds the passes of the frame to its [render graph](#the-render-graph). Every entry adds the passes of its own in the order the entries began, and each capture adds its passes as soon as the entries before its end did.
6. The screen comes last. Each entry of the screen adds the passes that draw it by its order and then in the order it began. When an entry reads what lies under it, such as glass, the screen draws into an image of its own first, which the pass of the window then copies.
7. The graph compiles and runs the passes. Entries that draw into one destination after each other share one pass of the device.
8. The composer draws the outputs on other displays, commits the frame and reads the screen back for the reads that the app asked for.

A capture sends the entries that begin while it is open into a render target instead of the screen. The functions `graphics.beginCapture(target, {clear = color, everyFrame = false})` and `graphics.endCapture()`, `FrameComposer::beginCapture(target, clear, everyFrame)` and `endCapture()` in C++, take the entries of every renderer. The visible area covers the whole target, so a target with the pixel size of the viewport holds the frame as the screen would show it. A capture can begin inside another one, which takes the entries back once it ends, and a capture left open ends with the frame. A capture that the app draws again in every frame says so with `everyFrame`, and any other one takes the [exact glyphs](text.md#new-glyphs) of its text at once, since its image may stay. The engine renders the scenes of a transition inside captures of their own images this way.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')
local viewport = require('haylen.viewport')

local pixels = viewport.pixelRect()
local frame = graphics.newRenderTarget(math.floor(pixels.width), math.floor(pixels.height))

scene.push({
    render = function(self)
        graphics.beginCapture(frame)
        graphics2d.beginScreen()
        graphics2d.drawText(nil, 'Captured', 60, 60, {size = 64})
        graphics.endCapture()

        graphics2d.beginScreen()
        graphics2d.draw(frame.texture, 960, 540, {width = 960, height = 540, rotation = 0.1, blend = 'premultiplied'})
    end,
})
```

A renderer of a plugin joins the frame as the built-in renderers do. It implements `graphics::FrameSource`, adds itself with `FrameComposer::addSource` when its plugin starts and removes itself when the plugin stops. It adds the passes of an entry to the render graph of the frame in `addOffscreenPasses`, and in `addCompositePasses` the passes that draw the entry over its destination, a `graphics::FrameTarget`. The method `FrameTarget::addPass` adds such a pass, and `FrameTarget::getPass` tells its kind, its format, its samples and its bounds. An entry that samples what lies under it reads the version that `FrameTarget::getImage` returns. The functions of the passes run after every source added its passes. A renderer that opens its passes itself does it in a step of the graph, with `FrameComposer::beginPass` and `endPass`, so a frame that fails inside a pass still ends cleanly. The composer counts the passes and draw calls it makes itself in `FrameComposer::getStats`. Every frame source is a `debug::StatsSource`, whose `reportStats` adds the counters of its last frame to a `debug::Counters` by name and label, such as `drawCalls` and `meshes`. The composer reports its own counters and then those of every source, so the counters of one name add up. The statistics of the debug tools, `debug.stats().rendering` and the statistics of the web page show them.

The passes of a frame stand in debug groups, which the [GPU captures](../tools/developer-tools.md#gpu-captures) show as a tree, so a capture shows the frame by its parts. The composer puts the passes of the screen in the group `haylen-screen` and those of each capture in `haylen-capture`, the 2D renderer the offscreen passes of each canvas in `haylen-canvas2d` and the 3D renderer the passes of each view in `haylen-view3d`, with a group for each of its steps, as the [3D rendering guide](../3d/rendering.md#the-frame-in-a-gpu-capture) lists. A renderer names a part of its passes with `RenderGraph::pushGroup` and `popGroup`, and the parts of what one pass or step draws with `FrameComposer::pushDebugGroup` and `popDebugGroup`. A group pushed between passes reaches the GPU device with the next pass that begins, so a step that draws nothing in a frame leaves no empty group, and a group pushed inside a pass closes in that pass. A frame that fails closes the groups that it left open, and a frame that ends with a group open fails with a sentence that names it.

```cpp
#include "haylen/core/Engine.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/debug/Counters.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/FrameSource.hpp"
#include "haylen/graphics/FrameTarget.hpp"
#include "haylen/graphics/RenderGraph.hpp"

// Records one entry each frame, which draws over the canvases of order 0 and below.
class Overlay final : public haylen::graphics::FrameSource, public haylen::core::Plugin {
  public:
    void define(haylen::core::PluginDefinition& definition) override {
        definition.setId("app.overlay");
    }
    void start(haylen::core::Engine& engine) override {
        engine.getFrameComposer().addSource(*this);
    }
    void stop(haylen::core::Engine& engine) override {
        engine.getFrameComposer().removeSource(*this);
    }
    void beginFrame(haylen::graphics::FrameComposer& composer) override {
        static_cast<void>(composer.addEntry(*this, 0, 1));
    }
    void closeEntry() override {}
    void prepare(haylen::graphics::FrameComposer& composer) override {}
    void upload(haylen::graphics::FrameComposer& composer) override {}
    [[nodiscard]] bool readsScreen() const override {
        return false;
    }
    void addOffscreenPasses(haylen::graphics::FrameComposer& composer, std::size_t entry) override {}
    void addCompositePasses(haylen::graphics::FrameComposer& composer, std::size_t entry, haylen::graphics::FrameTarget& target) override {
        target.addPass("overlay", [this, &target](const haylen::graphics::RenderGraph& graph) {
            // Apply the pipeline for the format and the samples of target.getPass(), the bindings and the uniforms, and draw.
        });
    }
    void endFrame() noexcept override {}
    void reportStats(haylen::debug::Counters& counters) const override {
        counters.add("drawCalls", "Draw calls", 1);
    }
};
```

### Frame sources of plugins of any language

A plugin of any language that calls C joins the frame through the service `haylen.graphics.FrameSources` of the [plugin contract](../tools/contract.md), which the built-in plugin `haylen.graphics` provides. The plugin implements the interface `haylen.graphics.FrameSource`, whose functions hand it the steps of the frame, and adds it with `add` under an owner, whose end removes it. While the app draws a frame, the plugin adds its entries with `addEntry`, which takes the order of the entry among the canvases of 2D and the views of 3D of its destination and returns that destination, or with `addOffscreenEntry` for an entry that renders only passes of its own. The composer then hands each entry back to `renderOffscreen`, in a step of the render graph between the passes, and to `composite`, inside the pass of its destination, its kind, its samples and its bounds. A frame that renders takes no more entries, so `addEntry` fails with `invalid` from inside a call of the frame. A source that leaves while the frame renders, such as one whose owner ends inside its own `composite`, gets no other call and draws none of its other entries, and the engine destroys what it kept of the source at the start of the next frame. The counts that `getStats` returns add up with the counters `passes` and `drawCalls` of the composer and the renderers of the engine. A source draws with the graphics API itself through the native scopes of the service `haylen.gpu.NativeInterop`: in `composite` a scope inside the pass of its destination hands it the commands, the target, the formats and the samples of that pass, and in `renderOffscreen` a scope between passes moves the images it uses into the states it asks for, as [native scopes](rhi.md#native-scopes) describes.

```cpp
#include "haylen/graphics/FrameSourceProvider.hpp"
#include "haylen/graphics/FrameSourcesClient.hpp"

// Adds one entry over the canvases of order 0 in every frame that the app draws.
class Overlay final : public haylen::graphics::FrameSourceProvider {
  public:
    Overlay(haylen::graphics::FrameSourcesClient value, HaylenOwner owner) : sources(value), handle(sources.add(getClient(), owner)) {}

    // The app calls it while it draws, such as from a hook of the stage "haylen.stage.render".
    void draw() {
        static_cast<void>(sources.addEntry(handle, 0, 1));
    }

    void composite(std::uint64_t entry, const haylen::graphics::FrameSourceClient::Pass& pass) override {
        ++drawCalls;
    }
    [[nodiscard]] haylen::graphics::FrameSourceClient::Stats getStats() noexcept override {
        return {.drawCalls = drawCalls};
    }

  private:
    haylen::graphics::FrameSourcesClient sources;
    HaylenHandle handle = 0;
    std::uint64_t drawCalls = 0;
};
```

### Taps of outputs

The composer hands the image of every output of every frame, such as what a car display or a second screen shows, to the listeners of `FrameComposer::outputDrawn` once the frame drew it and before it reaches its surface. A listener hears the surface of the display, the image and its size between the passes of the frame, so it records its own commands through a native scope of the device, such as a copy of the image into an encoder of video that streams it. A plugin of any language that calls C adds a tap through the service `haylen.graphics.OutputTaps` of the [plugin contract](../tools/contract.md) under an owner, whose end removes it, and its `tap` receives the image as an id of `haylen.gpu.NativeInterop`.

```cpp
#include "haylen/graphics/OutputTapProvider.hpp"
#include "haylen/graphics/OutputTapsClient.hpp"

class Streamer final : public haylen::graphics::OutputTapProvider {
  public:
    void tap(const haylen::graphics::OutputTapClient::Image& image) override {
        frames.push_back(image.image);
    }

    std::vector<std::uint64_t> frames;
};

Streamer streamer;
const auto taps = engine.getClient<haylen::graphics::OutputTapsClient>();
const HaylenHandle tap = taps.add(streamer.getClient(), owner);
```

### Presenters

The presenter, the service `haylen.graphics.Presenter` of the plugin contract, brings each frame of the app onto the swapchains of its surfaces. Every engine provides one, and the composer calls it for every frame that draws:

- `getNeeds` tells, as every frame begins, whether the presenter takes the image of the screen and how many spare images of its size and format the composer keeps for it.
- `mark` hears the moments of each frame by its number: the start and the end of the simulation, the moment the frame reads its input, the start and the end of the submit of the render and the start and the end of the present.
- `beforeInputSample` runs once a frame ended and before the platform reads the input of the next frame. The presenter of the engine waits there for the displays through `gpu::Device::waitForDisplay`, as [frame pacing](rhi.md#frame-pacing) describes.
- `present` submits the passes of the frame and presents the swapchain of every surface the frame drew into. When the needs ask for the image of the screen, the screen draws into that image instead of the swapchain of the window, and `present` hands it over with the spare images as ids of `haylen.gpu.NativeInterop`, so the presenter of the engine draws it into the swapchain itself.
- `presentImage` presents one of those images as a frame of its own on a surface before the frame of the app, where surface 0 is the window and every other surface is an output that the frame drew. An image that the frame did not hand over fails with `stale`, and a call outside `present` or onto a surface that shows nothing fails with `invalid`.

A plugin wraps the presenter to stand between the frames of the app and the display, such as the frame generation of a GPU vendor, which draws the frames between two frames of the app into the spare images through a native scope of the device and presents each one with `presentImage`, or its latency reduction, which hands the markers to its middleware and waits in `beforeInputSample` for as long as keeps the GPU from queuing frames:

```cpp
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/graphics/PresenterClient.hpp"
#include "haylen/graphics/PresenterProvider.hpp"

class FrameGeneration final : public haylen::core::Plugin, public haylen::graphics::PresenterProvider {
  public:
    void define(haylen::core::PluginDefinition& definition) override {
        definition.setId("my-studio.frame-generation");
        definition.wrap(haylen::graphics::PresenterClient::kName, getObject(), inner);
    }

    haylen::graphics::PresenterClient::Needs getNeeds() noexcept override {
        return {.screenImage = true, .spareImages = 1};
    }

    void mark(haylen::graphics::PresenterClient::FrameMarker marker, std::uint64_t frame) noexcept override {
        haylen::graphics::PresenterClient(inner).mark(marker, frame);
    }

    void beforeInputSample(std::uint64_t frame) override {
        haylen::graphics::PresenterClient(inner).beforeInputSample(frame);
    }

    // Presents the frame that it generates between the last frame and this one, then the frame of the app.
    void present(const haylen::graphics::PresenterClient::Frame& frame) override {
        const haylen::graphics::PresenterClient presenter(inner);
        if (frame.screen != 0) {
            generate(frame.screen, frame.spares[0]);
            presenter.presentImage(frame.spares[0], 0);
        }

        presenter.present(frame);
    }

    void presentImage(std::uint64_t image, std::int32_t surface) override {
        haylen::graphics::PresenterClient(inner).presentImage(image, surface);
    }

  private:
    void generate(std::uint64_t screen, std::uint64_t target);

    HaylenObject inner{};
};
```

### Frames that join another frame

A GPU device takes the images of a frame once, before its first pass. So when two composers draw through one device in the same frame, as the engine of an [embedded app](../platform/embedded-apps.md) and the engine of the app around it do, the frame of one joins the frame of the other. `FrameComposer::joinFrames` names the composer to join. From then on `endFrame` only prepares the frame, which waits, and `isWaiting` tells it. The outer composer hands the GPU device the images of both frames in one call, renders every frame that joined it and then its own passes, which sample what the joined frames drew. `EmbeddedRuntime` sets this up, so an app or a renderer never calls it.

```cpp
#include "haylen/graphics/FrameComposer.hpp"

class PreviewFrames final {
  public:
    static void join(haylen::graphics::FrameComposer& preview, haylen::graphics::FrameComposer& app) {
        preview.joinFrames(app, [&preview] { preview.renderFrame(); });
    }
};
```

## The render graph

The render graph, `graphics::RenderGraph`, describes passes by what they read and draw, which 2D, 3D and XR share. The composer holds the graph of each frame, `FrameComposer::getRenderGraph()`, which holds every pass of the frame. The passes that a renderer adds inside the calls of the composer, up to its `upload`, come first, then the passes of the entries, the captures and the screen, as [frame composition](#frame-composition) lists. The composer drops the functions of the passes of a renderer that leaves, while other code that adds a pass keeps what its functions use until the frame ended. The 2D renderer adds a pass for each step of its canvases, such as the scene, the lights, each size of a blur, the post-processing and what lies behind glass, so canvases that render one after another share the images of those steps. The 3D renderer renders each view in one step.

- An image of the graph is either made for the frame with `createImage`, which holds nothing until a pass draws into it, or imported with `importImage`, an image of the device that outlives the frame, such as a render target of the app. The function `importTarget` imports the first color of a `RenderTarget` with its samples, and `importSwapchain` the swapchain of a window, which passes draw into and none samples.
- A pass that `addPass` adds samples images with `read` and draws into up to four colors with `writeColor` and a depth with `writeDepth`. Each write returns a new version of its image, which a later pass names to read what that write drew, so passes may be added in any order.
- A step that `addStep` adds runs between two passes of the device, in the place where it was added, and is never dropped. It suits work with passes of its own, such as those of a renderer that decides them as it draws.
- The functions `pushGroup` and `popGroup` put the passes between them into a debug group. Only passes of one group share a pass of the device.
- Compiling orders the passes by what they read, keeping the order they were added in wherever it can, and drops every pass whose images reach no imported image. It refuses a cycle with the passes on its path, a pass that reads an image before any pass draws it and a pass that samples an image it draws into, each with a sentence that names them. A pass that asks for an image it reads no version of, which another image may have taken the memory of, fails as it runs with such a sentence.
- Images whose lives do not overlap share one image of the device, so a frame takes less memory. An image that lives inside one pass of the device and that nothing samples takes an image that keeps nothing past its pass, which a tile GPU holds in its tiles alone. The images stay between frames for the next graph that needs their size and format, and go once they waited for a while.
- Each pass begins with the load it asks for and ends by storing only a version that a later pass reads or the last version of an imported image, so a tile GPU writes nothing else back to memory.
- Passes that draw into the same images without clearing them and sample none of them run one after another in one pass of the device, each in a debug group of its name.
- A graph that repeats the one before it builds, compiles and runs without allocating.

```cpp
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/RenderGraph.hpp"

// Draws a scene into an image of the frame and blurs it into an image of the app.
class Blur final {
  public:
    static void addPasses(haylen::graphics::FrameComposer& composer, haylen::gpu::Device::Image output) {
        using RenderGraph = haylen::graphics::RenderGraph;
        RenderGraph& graph = composer.getRenderGraph();
        const RenderGraph::Resource target = graph.importImage("output", output, {.width = 512, .height = 512});
        const RenderGraph::Resource scene = graph.createImage("scene", {.width = 512, .height = 512});

        const RenderGraph::Pass draw = graph.addPass("scene", [](const RenderGraph& compiled) {
            // Draw the scene into the attachments of the pass.
        });
        const RenderGraph::Resource drawn = graph.writeColor(draw, scene);

        const RenderGraph::Pass blur = graph.addPass("blur", [drawn](const RenderGraph& compiled) {
            // Bind the image that compiled.getImage(drawn) returns and draw the blur.
        });
        graph.read(blur, drawn);
        static_cast<void>(graph.writeColor(blur, target));
    }
};
```

The function [`graphics.renderGraph()`](../lua-api/graphics.md#graphicsrendergraph) returns the description of the graph that compiled last, its passes and steps with the passes of the device they run in and its images with the images of the device they take, which `RenderGraph::getDescription` gives in C++. The root `frame` of the [inspector](../lua-api/debug.md#the-frame-in-the-inspector) shows the same graph while the app runs, next to every pass of the device that the last frame drew, which `FrameComposer::getPasses` returns in C++.

## Pixel density

A dense display draws many framebuffer pixels in each window point: 2 on a Retina Mac, 3 on many phones, and 2 or more on a 4K monitor. Every pixel costs fill rate, so a weak GPU, a phone that runs hot or a page in a browser may spend most of its frame filling pixels that the eye hardly tells apart. The cap of the pixel density, `window.maxPixelDensity` of `haylen.json` or [`window.setMaxPixelDensity`](../lua-api/window.md#windowsetmaxpixeldensitycap), limits the framebuffer pixels in each point. On a denser display the framebuffer shrinks to the cap and is stretched over the window with a linear filter, so the window keeps its size and every size in points and design units stays the same.

The cap trades sharpness for fill rate. Curves keep their fade of one pixel, which is now a pixel of the smaller framebuffer, so edges look softer once stretched, and text and art lose the detail that the display could show. A cap of `2` is hard to tell from the full density on most phones and fills less than half the pixels of a screen of 3 pixels in each point. A cap of `1` draws one pixel in each point, as on a display of standard density.

Each platform stretches the framebuffer where the system can, at no cost to the app:

| Platform and device | Who stretches the framebuffer |
| --- | --- |
| Apple platforms with Metal | The `CAMetalLayer` of the window, whose drawable takes the size of the framebuffer. |
| Windows with Direct3D 12 or 11 | The swapchain of DXGI, whose buffers take the size of the framebuffer, and DirectComposition for a transparent window. |
| Android with Vulkan or OpenGL ES | The native window, whose buffers take the size of the framebuffer. |
| Windows and Linux with Vulkan or OpenGL, and the web with WebGPU or WebGL2 | The GPU device, since the swapchain or the canvas keeps the size of the window. The frame draws into an image of the size of the framebuffer, which the device copies over the window at the end of the frame, a cost of one pass over the pixels of the window. |

The [RHI guide](rhi.md#surfaces) explains how a surface hands the device both sizes. Outputs on other displays always draw every pixel of their display, and captures, render targets and readbacks keep the sizes they ask for.

## Textures and atlases

The `filter` of a texture says how a draw reads it at another size than its own:

| Filter | What it does | Use it for |
| --- | --- | --- |
| `nearest`, the default | Reads the closest pixel. At a scale that is no whole number, some pixels of the art draw wider than others, and a turned draw shows steps. | Pixel art at whole scales. |
| `linear` | Blends the pixels around the point. | Art painted in high definition, photos and text. |
| `pixelArt` | Keeps every pixel of the art in one flat color and blends two of them only along their border, within one pixel of the screen. So all of them look of one size, with smooth borders. | Pixel art that scales, zooms or turns freely. |

The filter `pixelArt` works in every 2D draw of a texture, such as sprites, batches, tile maps, nine-slices, particles and the pictures of the UI, and in the lookups `haylen_texture` and `haylen_texture_grad` of a material. The normal map and the part mask of a sprite follow the filter of its texture, each by its own pixels, so a map with more pixels than the sprite keeps all of its detail. It costs a few instructions in each pixel and no extra lookup. A texture drawn smaller than its size draws as with `linear`, and so does one on a mesh of 3D, both without anisotropic filtering. The outer edge of a sprite follows its quad, so art that turns keeps a border of one clear pixel around it. The test `SPR-025` of the test project shows the three filters side by side.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local knight = assets.texture('images/knight.png', {filter = 'pixelArt'})

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.draw(knight, 400, 300, {width = 210, height = 210, rotation = 0.3})
    end,
})
```

A texture made with the `linear` or the `pixelArt` filter samples the pixels around each point. So the color of the transparent pixels next to what shows bleeds into its edges, often as a dark or bright fringe. To stop this, every image for such a texture is bled when it decodes on the worker pool. The transparent pixels around what shows take the color of the nearest pixel that shows. This reaches up to `graphics::Image::kBleedReach` pixels and keeps their alpha at zero.

The texture option `mipmaps` keeps smaller copies of the image, down to one pixel, made when it decodes. A texture drawn smaller than its size samples those copies instead of skipping pixels. The copies average each block of pixels by alpha, so transparent pixels never darken them. A texture with the `linear` or the `pixelArt` filter keeps them by default, because art painted in high definition is often drawn far below its size, such as a character sheet of 256 pixel cells drawn 50 pixels tall, a ship on a map or the thin end of a textured ribbon. Without the smaller copies, each pixel of the screen picks one texel of the full image, so edges turn jagged, thin lines break into dots and fine detail shimmers as it moves. The copies take a third more memory than the image and upload with it. A texture loaded with `assets.texture` makes them on the worker that decodes it, so they cost the frame nothing, while a texture made from an `Image` with `graphics.newTexture` makes them when it is made. A texture with mipmaps and the `linear` filter also filters anisotropically: a pixel that covers many texels along one side and few along the other takes up to the most samples that the device has along the longer side, 16 on almost every GPU, and reads the level of detail of the shorter one. So a texture drawn much smaller in one direction than the other, such as the middle of a nine-slice squeezed into a narrow button, keeps the detail of its other direction, where one sample would blur it to the level of the longer side. A driver whose anisotropic filtering is broken filters without it, as the [driver issues](rhi.md#driver-issues) list. Pixel art keeps the `nearest` filter and no mipmaps by default, so its pixels stay hard. The options `minFilter` and `mipFilter` split the filter in three where one is not enough: `filter` samples the texture drawn larger than its size, `minFilter` the texture drawn smaller and `mipFilter` the step between two mipmaps, so `{filter = 'nearest', minFilter = 'linear'}` keeps the hard pixels of pixel art close to the camera of a 3D scene and stops its shimmer far away. The option `mipmaps = false` turns them off for a linear texture that never draws smaller than its size, such as a background drawn at its own size. A [render target](#render-targets) and a texture that changes in place keep them only with `mipmaps = true`, which the GPU generates from the new pixels after each pass or update.

An image file can come from anywhere, such as a picture that a person uploads or an avatar that the app downloads, so the engine treats its bytes as hostile. Every image that the engine reads goes through the decoders of `graphics::ImageDecoders`: the `texture`, `image` and `colorLut` asset types, the images of Tiled maps, of particles and of glTF files, `graphics.decodeImage` and `graphics.newTexture`. The decoders read the size in the header of the file before a pixel is decoded. They refuse a side longer than `Image::kMaxSide`, 16384 pixels, or than the smaller side the caller names, which is the option `maxSize` of `graphics.decodeImage` in Lua. A file of a few bytes that declares a huge image therefore fails at once, without taking the memory of one. The decoder of the engine, `graphics::Image::decode`, reads PNG, JPEG, WebP, TGA, BMP and GIF files and caps every buffer it allocates at what an image of the declared size needs, so a compressed stream that inflates past its image fails instead of growing a buffer until memory runs out, and the image keeps the pixels the decoder wrote, without a copy. A second decoder of the engine reads the linear light of Radiance `.hdr` files, which only a texture keeps. Fuzzers feed the decoders and the SVG reader with generated input, as the [testing guide](../tools/testing.md#fuzzing) describes.

WebP images decode through the decoder of libwebp on every platform, the web included, lossy, lossless and with alpha, with the same checks of their size before a pixel is allocated. Animated WebP images are not decoded: one fails with a sentence that says to save it as a still image or to play its frames as a sprite sheet, since an image of the engine holds one frame. AVIF images are not read either, and one fails with a sentence that names its format and says to save it as a PNG, JPEG or WebP image.

```lua
local async = require('async')
local graphics = require('haylen.graphics')
local http = require('http')

async.spawn(function()
    local response, reason = http.client.get('https://example.com/avatar.png'):await()
    if not response then
        print(reason)
        return
    end
    local avatar, failure = graphics.decodeImageAsync(response.body, {maxSize = 512}):await()
    print(avatar and avatar.width or failure)
end)
```

Modest phones of AWS Device Farm measure what the textures of the engine cost there, the PNG and JPEG files that apps ship. Two sets load as textures with the `linear` filter and their mipmaps: the 51 PNG images of Haylen Island, 6.6 MB in the package with 13.0 million pixels and 69.3 MB of texture memory as RGBA8 with mipmaps, and the 12 JPEG photos of Haylen Photos, 3.4 MB with 7.1 million pixels and 37.7 MB. An app loads every image of a set at once with `assets.loadAsync`, as a scene loads its art, three times, and the time of a set runs from the first request until every texture is ready. The first load reads cold files and the later ones read files that the system keeps in memory. Reading and decoding alone, every file of a set at once through `assets.bytesAsync` and `graphics.decodeImageAsync`, shows how much of the load is the work of the worker threads, and the rest is the mipmaps and the uploads within the upload budget of each frame. The longest frame tells how much a load holds up the frames, which the upload budget bounds.

| Phone | GPU and API | PNG load, first and then | PNG read and decode | JPEG load, first and then | JPEG read and decode | Longest frame |
| --- | --- | --- | --- | --- | --- | --- |
| Google Pixel 3a, Android 10 | Qualcomm Adreno 615, Vulkan | 411 ms, 304 ms | 37 ms and 96 ms | 203 ms, 236 ms | 35 ms and 98 ms | 24 to 123 ms |
| Samsung Galaxy A14 5G, Android 13 | ARM Mali-G57 MC2, Vulkan | 472 ms, 243 ms | 46 ms and 121 ms | 178 ms, 169 ms | 23 ms and 63 ms | 16 to 220 ms |
| Samsung Galaxy Tab A7 Lite, Android 13 | Imagination PowerVR GE8320, OpenGL ES | 1,149 ms, 771 ms | 117 ms and 152 ms | 469 ms, 392 ms | 36 ms and 88 ms | 38 to 211 ms |

The texture memory comes from the graphics memory of the process that `dumpsys meminfo` reports while the textures live and after they are gone. On the Tab A7 Lite it grows by 73.2 MB for the PNG set and by 38.2 MB for the JPEG set, close to the 69.3 MB and 37.7 MB of RGBA8 with mipmaps, and it falls back once the textures are released. On the Galaxy A14 5G the Vulkan device keeps the memory blocks it allocated for the first set, so the graphics memory of the process grows by 202 MB with the first load and stays there for every later load of either set. The Adreno driver of the Pixel 3a reports no graphics memory of Vulkan to `dumpsys`.

Separate textures split batches, as the [render benchmark](../2d/graphics.md#render-benchmark) shows. The class `animation2d::AtlasBuilder2D`, `animation2d.newAtlasBuilder` in Lua, packs images, areas of images and the frames of whole atlases with their animations into one texture while the app runs:

- It trims transparent borders and remembers where each frame sat.
- Frames that show the same pixels share one place.
- It places the frames tallest first on a skyline, at the lowest place that fits. It tries every power of two width up to the largest size and keeps the one with the smallest square.
- It repeats the edges of each frame into its padding and bleeds the result.

Packing is plain work on `graphics::Image` values, so `builder:buildAsync` runs it on the task pool and only makes the texture on the frame thread. The method `atlas:subset(prefix)` hands each packed atlas back under its own names. Haylen Island packs its characters, props and effects this way when its menu loads. On an M5 Pro, a frame of 2,535 sprites goes from 136 draw calls with 121 texture switches to 44 draw calls with 30. Those remain for the map, the water, the particles and the interface. The frame time moved within the noise of the machine, between 2 and 8 milliseconds of CPU in both cases. The frame thread of that frame spends little on draw calls.

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local async = require('async')

async.spawn(function()
    local builder = animation2d.newAtlasBuilder()
    builder:add('hero', assets.loadAsync('characters/hero.png', 'image'):await())
    builder:add('chest', assets.loadAsync('props/chest.png', 'image'):await())
    local atlas = builder:buildAsync({filter = 'linear'}):await()
    print(atlas.texture.width, atlas.texture.height)
end)
```

### Image formats of plugins

A plugin adds an image format, such as JPEG XL, or reads a format of the engine in its own way, with a decoder. The decoders find the decoder of a file by its first bytes, never by its name, and a decoder that a plugin adds answers before the decoders of the engine, the one added last first, until its owner ends. A C++ plugin implements `haylen::graphics::ImageDecoder` of `haylen/graphics/ImageDecoder.hpp`:

- The method `getExtensions` names the extensions of the files of the format, such as `.jxl`.
- The method `recognizes` reads the first bytes of a file and tells whether the file belongs to the format.
- The method `measure` reads the size that the header declares and what the pixels hold, `ImageDecoder::Pixels::Rgba8` for colors of sRGB with straight alpha or `RgbaFloat` for the linear light of an image of high dynamic range, which only a texture keeps.
- The method `decode` decodes the pixels of that size, which the decoders call only once the size passed the largest side of the caller, and which they check against the size before the pixels reach a texture or an image. Worker threads call it, so a decoder keeps no state of a file.

The decoders are the service `haylen.graphics.ImageFormats` in C++, whose method `add` adds a decoder with an owner. The method `assets::Manager::addExtensions` makes the files of its extensions load as `texture` when a load names no type, which [`assets.addExtensions`](../lua-api/assets.md#assetsaddextensionstype-extensions-options) does from Lua.

```cpp
#include <memory>

#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/ImageDecoders.hpp"

void JpegXlPlugin::start(haylen::core::Engine& engine) {
    engine.getService<haylen::graphics::ImageDecoders>().add(std::make_shared<JpegXlDecoder>(), getLifetime());
    engine.getAssets().addExtensions("texture", {".jxl"}, getLifetime());
}
```

A plugin of any language reaches the same decoders through the registry `haylen.graphics.ImageDecoders` of the [plugin contract](../tools/contract.md), whose interface `ImageDecoder` lists its extensions, recognizes a file, measures it and decodes it into a view of exactly the bytes of its pixels. The registry also measures and decodes any file through every decoder, so a plugin reads the images of the engine too.

## External textures

An external texture, `graphics::ExternalTexture`, shows the frames that a producer outside the renderer makes while the app runs, such as a video, the video stream of a plugin or a camera. The producer pushes each frame from any thread as RGBA8 rows with a timestamp. The texture keeps only the newest frame and hands the producer back the storage of an older one, so a producer that fills the frame it got back allocates nothing once the sizes settle. The graphics plugin provides `graphics::ExternalTextures`, where the owner of a texture adds it with a `core::Lifetime`. At the start of every frame the plugin uploads the newest frame of every texture that holds a new one, once however many owners hold it, and asks for the frame while a texture waits. A frame of another size replaces the image under the same texture, so a sprite or a material that holds it keeps showing the current frame. In Lua, [`handle:videoStream(name)`](../lua-api/platform.md#handlevideostreamname) returns the [`ExternalTexture`](../lua-api/graphics.md#externaltexture) of a video stream.

```cpp
auto preview = std::make_shared<graphics::ExternalTexture>(0, 0);
core::Connection entry = engine.getService<graphics::ExternalTextures>().add(preview, getLifetime());

graphics::ExternalTexture::Frame frame{.pixels = std::vector<std::uint8_t>(640 * 480 * 4), .width = 640, .height = 480, .timestamp = 0.5};
preview->push(frame);
```

## Compressed textures

A block compressed texture holds blocks of pixels, such as 4 by 4 pixels in 16 bytes, which the GPU decodes as it samples them. So it takes a quarter of the memory of RGBA8 or less, and each frame reads less memory. Each family of GPUs reads its own formats: desktop GPUs read BC, mobile GPUs read ETC2 and ASTC, Apple GPUs read ETC2 and ASTC and, on every Mac and on the iPads of the M1 on, BC, and browsers offer each family only where the GPU under them has it. The function [`graphics.formatSupport`](../lua-api/graphics.md#graphicsformatsupportformat) tells which formats this device samples, and the [RHI guide](rhi.md#pixel-formats) lists them for each graphics API.

The art of the sample Haylen Island shows what they bring. Its 51 images hold 13 million pixels, which take 69 MB of texture memory as RGBA8 with mipmaps and about 17 MB as ASTC 4x4 or BC7.

The call `graphics.newTexture(width, height, {format = 'bc7', levels = {...}})` makes a texture from the blocks of each mip level as they are, the largest level first. The width and the height hold whole blocks, and a level smaller than a block takes one whole block. A device that lacks the format refuses the texture with a sentence that names the format and the graphics API. The engine never decodes the blocks on the CPU in its place, since that would take the memory and the time that the format saves and would hide that the app shipped a format its target cannot read. So an app ships each texture in a format of every target it runs on, such as BC7 for desktops and ASTC for phones, and picks the one that `graphics.formatSupport` reports. A compressed texture holds no pixels that the CPU reads, so the atlas builder and the mipmaps that average by alpha work on uncompressed images, and a compressed texture brings its mipmaps as levels.

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')

local format = graphics.formatSupport('astc4x4').sample and 'astc4x4' or 'bc7'
local blocks = assets.bytes('textures/stone-' .. format .. '.bin')
local stone = graphics.newTexture(256, 256, {format = format, levels = {blocks}, filter = 'linear'})
print(stone.format, stone.width)
```

### Textures of Basis Universal

A KTX2 file of Basis Universal holds one texture that every device reads: the transcoder of Basis Universal turns it into a compressed format of the GPU while it loads on the worker pool, so an app ships one file instead of one for each family of GPUs. The asset `texture`, `graphics.newTexture` with the bytes of the file and the `KHR_texture_basisu` images of glTF models read it, with its mip levels, the layers of an array and the faces of a cube. Its encodings of low dynamic range are ETC1S, small and of modest quality, and UASTC, larger and close to BC7, and its encodings of high dynamic range are UASTC HDR 4x4, ASTC HDR 6x6 and UASTC HDR 6x6, for skies and light maps. A file of XUASTC or XUBC7 fails with a sentence that names the encodings that Haylen transcodes.

Each texture takes the first format that the device samples, in this order:

| Encoding | Formats |
| --- | --- |
| ETC1S or UASTC without alpha | `astc4x4`, `bc7`, `etc2Rgb8`, `bc1`, then `rgba8` |
| ETC1S or UASTC with alpha | `astc4x4`, `bc7`, `etc2Rgba8`, `bc3`, then `rgba8` |
| UASTC HDR 4x4 | `astc4x4Hdr`, `bc6hUfloat`, then `rgba16Float` |
| ASTC HDR 6x6 or UASTC HDR 6x6 | `astc6x6Hdr`, `bc6hUfloat`, then `rgba16Float` |

The colors of a file that names the color space of sRGB reach the shaders as those of a PNG image do, encoded with the curve of sRGB, so a sprite draws the same colors from either file. The base color and emissive images of a glTF model take the sRGB variant of their format, such as `bc7Srgb`, whose colors the sampler turns into linear light for the 3D renderer. A device that samples none of the compressed formats takes the pixels uncompressed, as the last format of its row, which keeps the texture working at four or eight times the memory, and the log reports each such texture with the memory it takes. UASTC HDR 4x4 and ASTC HDR 6x6 are formats of ASTC HDR themselves, so a device that samples ASTC HDR reads their files as they are, and any other device transcodes them.

The GPU generates no mipmaps of a compressed format. So a file of one level draws with that level alone, also with `mipmaps = true`, and it shimmers where it is drawn much smaller than its size. Keep every mip level in the file, as `haylen-model texture --mipmaps` writes it.

```lua
local assets = require('haylen.assets')

-- The same file loads as ASTC on a phone, as BC7 on a desktop and as RGBA8 where neither exists.
local crate = assets.texture('textures/crate.ktx2', {filter = 'linear'})
print(crate.format, crate.width)
```

In C++, `graphics::TextureImage::decode` takes the `gpu::Device::Capabilities` of the device that the texture is for, which `graphics::Device::getGpu().getCapabilities()` gives, and transcodes for it. Its last argument, `Sampling::Encoded` by default or `Sampling::Decoded`, tells whether the sampler decodes the colors of sRGB of a KTX2 file. Light of high dynamic range that a program decoded itself, such as the faces of an image-based light that a file stores in its own encoding, becomes a texture through `graphics::TextureImage::fromLight`, which keeps four linear floats for each pixel as half floats with mipmaps that average the light.

```cpp
std::vector<float> light(16 * 16 * 4, 2.0F);
const graphics::TextureImage image = graphics::TextureImage::fromLight(16, 16, std::move(light), {.filter = graphics::Texture::Filter::Linear, .colorSpace = graphics::Texture::ColorSpace::Linear});
const graphics::Texture texture = device.createTexture(image, {.filter = graphics::Texture::Filter::Linear});
```

### Encoding textures

A PNG image is small on disk and takes 4 bytes of memory on the GPU for each pixel. An encoded texture stays compressed on the GPU and takes 1 byte or less. The profiles of the section `textures` of `haylen.json` name the images to encode, and every build of the app encodes them for its platform:

```json
{
  "textures": {
    "profiles": {
      "backgrounds": {"formats": {"ios": ["astc", "none"], "windows": ["bc", "none"]}, "mipmaps": true, "maxSize": 2048},
      "normals": {"normalMap": true, "mipmaps": true}
    },
    "rules": [
      {"match": "backgrounds/icons/**"},
      {"match": "backgrounds/**", "profile": "backgrounds"},
      {"match": "**/*-normal.png", "profile": "normals"}
    ]
  }
}
```

A rule gives the images whose asset paths match its pattern a profile, and the first rule that matches an image decides. The pattern reads as in the [delivery settings](../content/content.md#delivery). The suffix of a file matches in any case, so `*.png` also takes `Panel.PNG`. A rule without a profile keeps its images as they are, such as the icons above. An image that no rule matches reaches the package as it is too, and the build names a rule that fits no file of the app. An image that holds the light of a model, which a `.gltf` file names beside it as [baked light](../3d/lightmaps.md#what-lightmaps-cost) in the extension `HAYLEN_lightmap` or as a face of an [image-based light](../3d/models.md#image-based-light-of-gltf) in `EXT_lights_image_based`, stays as it is whatever rule matches it, also when another material reads it as an ordinary texture, and the build says so. So does an image whose pixels the engine reads as a `.gltf` file loads: the map of a [layer of a material](../3d/models.md#images), such as a clearcoat or a sheen, the image of a texture with a video and an image that a procedural graph reads.

The texture keeps the path of its image, since the engine tells a texture by its first bytes. So the app loads `backgrounds/harbor.png` on every platform, in development and in a release, and no code changes when a profile does. Only an OpenEXR image changes its suffix to `.ktx2`, as the [environment guide](../3d/environment.md#openexr-images) explains.

```lua
local assets = require('haylen.assets')

-- The package of iOS holds ASTC blocks at this path, and the one of Windows BC7.
local harbor = assets.texture('backgrounds/harbor.png', {filter = 'linear'})
print(harbor.format) -- astc4x4 or bc7
```

Some images stay out of the profiles:

- An image that the app decodes itself, with the asset type `image` or `graphics.decodeImage`, since the pixels of a texture stay on the GPU. The load fails with a sentence that says so.
- An image of Display P3, since a texture of blocks keeps no wider colors than sRGB.
- The logo of the splash screen, which the tooling leaves out by itself, since the platforms show it before the engine starts.

A texture brings the mip levels of its profile alone. A PNG image that loads with the filter `linear` gets its mip levels as it decodes, so give the profile of such images `mipmaps`. A texture of blocks that holds one level draws with that level alone, whatever the option `mipmaps` of its load says, since a GPU makes no levels of blocks.

The formats of a profile are lists by the name of the platform. The build takes the first format of the list that holds the image, and a platform that the profile does not name takes `uastc`, then `none`:

| Format | Image of 8 bits for each channel | Image of high dynamic range |
| --- | --- | --- |
| `uastc` | UASTC of Basis Universal, which every device transcodes | UASTC HDR 4x4 of Basis Universal |
| `etc1s` | ETC1S of Basis Universal, the smallest file | Holds none |
| `astc` | ASTC in blocks of 4 by 4, 6 by 6 or 8 by 8 pixels | ASTC HDR in the same blocks |
| `bc` | BC7 | BC6H without sign, whose light below 0 keeps 0 |
| `none` | 8 bits for each channel | Half floats of linear light |

A format of blocks holds only an image whose sides are whole blocks, multiples of 4 pixels, since a GPU takes no other size. An image of another size takes the next format of the list, and a list without `none` stops the build with a sentence that names the image. A device reads `astc` and `bc` only where its GPU has them: phones, tablets and Macs with Apple silicon read ASTC, and the GPUs of desktops read BC. The formats of Basis Universal load everywhere, so they fit the web, whose one site runs on every device.

The images inside glTF models take a profile through the key `textures` of a profile of `models`, as [preparing a model](../3d/models.md#images) explains.

The textures lie in the folder `prepared/<platform>/` of the build folder of the app, and the folder of the app keeps the images alone. An image encodes again only when it, its profile or the model tool changed, and platforms with the same formats share one encoding. The development server encodes an image again as soon as it is saved.

The model tool `haylen-model` of the desktop SDK does the encoding, and its command `texture` tries a profile on one image. It reads PNG, JPEG, WebP, TGA, BMP and GIF images of 8 bits for each channel and OpenEXR and Radiance images of high dynamic range. Its option `--formats` takes the formats in the order that it tries them, and it writes plain values without the option.

The option `--quality`, from 0 to 1 and 0.5 by default, trades the size of the file or the time of the search for how close the texture stays to the image. For ASTC it also picks the blocks: 4 by 4 pixels from 0.5, 6 by 6 from 0.25 and 8 by 8 below, while a normal map always keeps 4 by 4. The option `--mipmaps` adds every mip level down to one pixel, whose colors weigh by their alpha, so the transparent pixels around a sprite never darken its edge, and `--max-size` halves a larger image until its longest side fits. The option `--color-space` tells whether the pixels of an image of 8 bits are `srgb`, the default, or `linear`, such as a mask or a roughness map. The mip levels average the light of an image of sRGB and the values of a linear one, so a black and a white pixel average to the gray that looks half as bright. The option `--normal-map` keeps the directions of a normal map, whose values are linear, at a length of 1 in every level. Every level of a format other than Basis Universal is supercompressed with Zstandard, and Basis Universal supercompresses its own. A texture whose first level takes 4 MB or more keeps each level in frames of 64 rows of blocks with a table of their places after them, in the seekable format of Zstandard, so a part of a large level loads without the rest. A reader of KTX2 that decompresses every frame of a level, up to the size that the level index names, reads such a file as any other one, while a reader that takes the size of the level from its first frame reads only the first 64 rows. Every reader of Haylen takes the level index, and a table that disagrees with it or with the frames refuses the file.

```sh
haylen-model texture --input content/stone.png --output build/stone.ktx2 --formats astc,none --quality 0.6 --mipmaps --max-size 2048
haylen-model texture --input content/stone-normal.png --output build/stone-normal.ktx2 --formats bc --mipmaps --normal-map
```

### Compressing textures while the app runs

The build cannot encode a texture that the app makes, such as a painting of the person, a terrain that was edited or a sky that a probe captured. The function [`graphics.compressTextureAsync`](../lua-api/graphics.md#graphicscompresstextureasynctexture-options), `graphics::Device::compressTexture` in C++, compresses such a texture on the GPU while the app plays on, and hands over a new texture. Colors take a quarter of the memory of RGBA8 or less, light an eighth of the memory of half floats, and one or two channels of bytes half.

```lua
local async = require('async')
local graphics = require('haylen.graphics')

local painting = graphics.newRenderTarget(1024, 1024, {filter = 'linear'})
local shown = painting.texture

async.spawn(function()
    -- A device that compresses no textures keeps the painting as it is.
    if graphics.compressionSupport(painting.texture).state == 'supported' then
        shown = graphics.compressTextureAsync(painting.texture):await()
        painting = nil
    end
end)
```

```cpp
const graphics::TextureCompression options{.alpha = false};
if (device.getCompressionSupport(terrain, options).format) {
    device.compressTexture(terrain, options, [this](core::Result<graphics::Texture> texture) {
        if (texture.isOk()) {
            ground = std::move(texture).getValue();
        }
    }, getLifetime());
}
```

The GPU copies the pixels in the frame that asks, so the source may change or go right after. Compute programs then encode at most the blocks of 512 by 512 pixels in each frame, so a texture of 2048 by 2048 pixels takes 16 frames and holds none of them up. The first compression in a format also compiles its program, in the background, and the blocks wait until it is ready while the frames go on.

Every mip level, every layer of an array and every face of a cube compresses. The sides of the texture are multiples of 4, the pixels of a block, and a volume has no compressed form. Without the option `format`, each texture takes the first format of its row that the device has:

| Texture | Formats |
| --- | --- |
| Colors, such as `rgba8`, with alpha | `bc7`, `astc4x4`, `etc2Rgba8`, `bc3` |
| Colors with `alpha = false` | `bc7`, `astc4x4`, `etc2Rgb8`, `bc1` |
| Light, such as `rgba16Float` | `bc6hUfloat`, which keeps no alpha and no light below 0 |
| One channel, such as `r8` | `bc4`, `eacR11` |
| Two channels, such as `rg8` | `bc5`, `eacRg11` |

The blocks look about as close to the picture as those of the fastest search of a build, and a build has the time to search for closer ones. So art that ships with the app still belongs in the [profiles of the build](#encoding-textures). The formats of ETC2 blur hard edges between two strong colors the most.

A device without compute programs, such as WebGL2, compresses nothing, and Direct3D 11 takes no blocks of `bc6hUfloat` and `bc7`, as the [RHI guide](rhi.md#blocks-from-a-buffer) lists. The engine never hands over the uncompressed texture in place of a compressed one, so the app asks `graphics.compressionSupport` first and samples its texture as it is where the answer is `'unsupported'`.

The option `target` takes a texture that a compression made before and puts the new blocks in it, all in one frame, so everything that draws with the texture shows the new pixels at once and nothing changes its reference. Only the GPU holds the blocks. After the system lost the GPU, the compressed texture comes back empty, and [`graphicsRestored`](rhi.md#the-app-goes-on) names it, so the app draws its source again and compresses it into the same `target`.

## Streaming

A game holds far more detail than one frame shows. The option `stream = true` of an asset keeps the detail in the package until a frame needs it, for two kinds of resources:

- The mip levels of a texture, as [the next section](#streaming-the-levels-of-a-texture) explains.
- The levels of detail of the meshes of a model, as [streaming a model](../3d/models.md#streaming-a-model) explains.

Both share one budget of memory and follow the same rules:

- **The budget holds.** The levels take 256 MB at most, which `graphics.setStreaming` changes and no moment exceeds: the new level and the one that it replaces both count until the old one is gone. The smallest levels always stay, whatever the budget.
- **The frames decide.** When they need more than the budget, what no frame drew for the longest time goes back to its smallest levels first, then what is on the screen gives up the levels that it no longer shows, and then the largest ones draw one level softer or simpler, which the log says once with the memory that the frame needs. What is on the screen keeps its levels when the frames have room for them again before the smaller ones arrived, so one crowded frame blurs nothing. The function `graphics.streaming()` returns the numbers to tune the budget by.
- **A warning of low memory shrinks it.** A warning of the system lets go of the levels that the last frame did not draw, and a critical one takes everything back to its smallest levels at once. For 30 seconds after either, the levels take at most half of the memory that they held before it, so the largest ones on the screen draw softer until the system has room again.
- **A read that fails comes back.** The detail of an app whose content [downloads](../content/content.md) may leave the device while it plays. The levels on the screen stay, the content manager brings the missing part again, and the level arrives once it is there. A file that is damaged stops asking and logs an error once, and what it holds keeps drawing.

In C++ a plugin of a renderer streams a resource of its own, such as the tiles of a terrain, with a `graphics::StreamedResource`, which tells its levels and their sizes and loads one on a worker, and which `graphics::Device::addStreamedResource` adds to the same budget.

### Streaming the levels of a texture

A texture of 4096 by 4096 pixels takes about 22 MB in a compressed format, and most of that memory holds its largest mip level, which shows only while the texture covers thousands of pixels of the screen. The option `stream = true` of the asset types `texture` and `model3d` loads such a texture by its mip levels: the asset is ready as soon as its small levels are, the ones of at most 64 pixels along each side, and the larger levels arrive while the app draws it, read from the package by their ranges and decoded on the workers. A game with hundreds of large textures starts sooner that way and holds only the levels that its frames show.

```lua
local assets = require('haylen.assets')
local graphics = require('haylen.graphics')

graphics.setStreaming({budget = 384})
local wall = assets.texture('textures/wall.ktx2', {filter = 'linear', wrap = 'repeat', stream = true})
local city = assets.load('models/city.glb', nil, {stream = true})
```

The size, the options and the handle of a streamed texture are those of the whole file from the start, so a material, a sprite or a view of 3D takes it like any texture. It draws the levels it has, from a smaller level to a larger one, so it is never empty or wrong, only softer for a moment. `texture.loadedLevel` tells the largest level that it holds, `0` for the whole texture.

What a texture needs comes from the frames:

- A surface of 3D asks for the level with about one texel for each pixel where its instance is nearest to the camera, by the size of one repeat of its texture coordinates, which [`mesh:repeatSize`](../lua-api/graphics3d.md#meshrepeatsizematerial-set) tells, the transform of the texture and the scale of the instance.
- The sky of an environment asks for the levels that its reflection cube shows, bakes again as they arrive and then lets go of them.
- 2D, the UI, the shaders of the app, the backgrounds of cameras and the map textures of materials ask for every level.
- A renderer or a script that knows the size better asks with `graphics::Device::requestLevels` or [`texture:requestLevels`](../lua-api/graphics.md#texturerequestlevelspixels), in every frame that draws the texture. The largest request of a frame counts.

Only a KTX2 file with its mip levels streams, such as the ones that the [profiles of textures](#encoding-textures) write with `mipmaps`, as a file of its own or inside a GLB file. A PNG image, a KTX2 file of one level or a texture of at most 64 pixels loads whole with the option, so an app may set it for all of its textures. A streamed texture has no views, since its image changes with its levels, takes neither `minLod` nor `maxLod`, and reads back only the levels that it holds.

```cpp
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Device.hpp"

void Walls::drawWall(core::Engine& engine, const graphics::Texture& wall, float pixels) {
    engine.getGraphics().requestLevels(wall, pixels);
}
```

### Loading only the parts of a texture

A large texture, such as the ground of a level, shows sharp in one place and small everywhere else. A renderer that knows which part of the texture a surface shows asks with `graphics::Device::requestTiles`, by the rectangle of the texture coordinates of the surface and the pixels that the whole width of the texture covers, in every frame that draws it. On a GPU with [sparse images](rhi.md#sparse-images) the texture then loads only the tiles of 64 KB of that part, so the memory follows the pixels of the screen and not the size of the texture. The option `stream` is the same, and everything that asks for levels keeps the image of the levels.

- A texture loads by parts when its KTX2 file is flat, in a format that the GPU samples as it is, and holds 64 tiles or more in its first level, which are 4 MB. The [profiles of textures](#encoding-textures) write such files in frames that hand out their parts. Any other texture, and every texture on a GPU without sparse images, takes the call as `requestLevels`.
- `TextureResource::getTiles` gives the sparse image once its small levels are there, with the table of the finest level that is there for each place. The program raises the level of its lookup to the one in the table, so a tile on its way shows softer and never empty.
- The tiles of all textures share one pool of half of the streaming budget, which counts as `pageBytes` of [`graphics.streaming()`](../lua-api/graphics.md#graphicsstreaming). A full pool first takes back the tiles that no frame asked for the longest. When the frames show more than the pool holds, the smaller levels stay and the nearest surfaces draw softer, and the log says so once.

## Render targets

A render target, `graphics::RenderTarget`, is an image on the GPU that passes draw into and draws sample later, which `graphics.newRenderTarget` makes and `graphics::Device::createRenderTarget` in C++. Besides the filter and wrap of its textures, its options name its attachments, `graphics::RenderTarget::Options` in C++:

- Up to four colors, each in a pixel format that the device draws into and filters, such as `rgba16Float` for light brighter than white. Each color has its texture, and the first one is `target.texture`.
- An optional depth, with or without stencil, where the views of 3D that draw into the target write the depth of their opaque surfaces. With `depthTexture` the target keeps it as a texture that a material reads through a texture of the sample type `depth`, such as the depth of a scene for fog or soft particles.
- Several samples for each pixel, which give smooth edges to everything the target draws. Each pass draws into the samples and resolves them into the textures of one sample when it ends. A kept depth of several samples resolves by `depthResolve`: the depth of the first sample, the nearest of them or the farthest of them, as the device offers.
- `mipmaps`, for a target of one color that shows smaller than it is or from the side, such as a GUI on a wall of a 3D world. The GPU makes the smaller copies again after each canvas and capture that draws into the target.
- `memoryless`, which keeps the samples and a depth without a texture only inside each pass. Phones and Apple silicon Macs draw a pass in tiles of fast memory on the chip, so on them such attachments take no memory at all, and the samples of a target of 1920 by 1080 pixels at four samples save about 33 MB. Elsewhere they are ordinary images that each pass clears.

A canvas draws into the first color of its target, into its samples when it has several, and leaves its other colors and its depth as they are, since the draws of 2D write one color and test no depth. So the first color takes a format that the device blends into. The pipelines of the renderer take the format and the sample count of the pass they draw in, and the renderer makes them the first time a pass of that layout needs them. A glass reads what its canvas drew before it, so it never draws into a memoryless target of several samples, whose samples a pass loses as it ends.

```lua
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local counts = graphics.formatSupport('rgba8').sampleCounts
local map = graphics.newRenderTarget(256, 256, {filter = 'linear', samples = counts[#counts], memoryless = true})
local camera = graphics2d.newCamera()
camera.x = 128
camera.y = 128

scene.push({
    render = function(self)
        graphics2d.beginTarget(map, camera, {clear = '#FF10202A'})
        graphics2d.drawCircle(128, 128, 90, '#FFFFD040')

        graphics2d.beginScreen()
        graphics2d.draw(map.texture, 20, 20, {pivotX = 0, pivotY = 0})
    end,
})
```

The [RHI guide](rhi.md#attachments) explains how each graphics API resolves depth and keeps attachments in its tiles.

## Reading pixels back

The function `graphics.readTargetAsync`, `graphics::Device::readTarget` in C++, copies the pixels of a render target to the CPU without making the frame thread wait for the GPU. The copy starts in `Device::processReads`, which the engine calls after it submits each frame, so it reads the target as that frame rendered it. The GPU device copies the image with `readImage`.

Each device copies the image through its graphics API:

- Metal blits the texture into a shared buffer, on a command buffer of its own, whose status tells when the copy finished.
- Direct3D 12 and Vulkan copy into a buffer that the CPU reads, behind a fence that the next frames test without waiting.
- Direct3D 11 copies into a staging texture of the dimension of the render target, a volume of one slice for a volume, and maps it with `D3D11_MAP_FLAG_DO_NOT_WAIT`.
- OpenGL, OpenGL ES 3 and WebGL2 read into a pixel buffer behind a fence, which the next frames test without waiting.
- WebGPU copies into a buffer whose mapping calls back.

Each later frame asks the copies whether they finished. A finished copy goes to the task pool, which turns its premultiplied colors into straight ones and puts its top row first.

The function `graphics.readTargetLightAsync`, `graphics::Device::readTargetLight` in C++, reads the light of a render target the same way, as four floats a pixel that keep each channel as the format stores it. A target of `Rgba16Float` therefore hands over colors brighter than white, negative values and values that are not numbers as the frame drew them, which a test compares with a reference of the light before tone mapping. The task pool only puts the top row first, and the colors stay as they are.

A texture that is no render target reads back through `texture:readAsync` and `texture:readLightAsync`, `graphics::Device::readTexture` and `graphics::Device::readTextureLight` in C++, which take the mip level and the layer to read. The graphics APIs copy render targets alone the same way everywhere, and the bytes of a compressed texture are blocks and no pixels. So at the end of the frame the engine draws the layer into a render target of 8 bits a channel, pixel for pixel, and reads that target back. The light of a format that holds more than 8 bits draws into four such targets, one for the four bytes of the float of each channel. So the floats arrive exactly on every graphics API, WebGL2 included. The colors of a format of sRGB, which the GPU decodes as it samples them, go back to their curve. The programs of these draws compile the first time an app reads a texture, so an app that reads none pays nothing for them.

The files of textures build on these reads. The method [`texture:writeAsync`](../lua-api/graphics.md#texturewriteasyncpath-options) writes a PNG, a JPEG, an OpenEXR or a KTX2 file into the user storage, and `texture:encodeAsync` returns its bytes. In C++, `graphics::TextureWriter::encode` hands the bytes to a callback. PNG suits a picture that people look at, JPEG a photo to share in a small file, OpenEXR the light of a 3D view that another program edits, and KTX2 a texture that the engine loads again, such as a cube that the app drew once. The task pool encodes the file. The reads of a KTX2 file hold a bounded number of bytes at once, so the layers of a large texture follow over several frames.

```cpp
const auto written = [](const core::Result<void>& result) {
    if (!result.isOk()) {
        core::Log::write(core::Log::Level::Error, result.getFailure().message);
    }
};

graphics::TextureWriter::encode(engine.getGraphics(), engine.getJobs(), target.getTexture(), graphics::TextureWriter::Format::Exr, {}, [&engine, written](core::Result<std::vector<std::uint8_t>> file) {
    if (!file.isOk()) {
        core::Log::write(core::Log::Level::Error, file.getFailure().message);
        return;
    }

    engine.getStorage().writeAsync("shots/light.exr", std::move(file).getValue(), written);
}, getLifetime());
```

The function `graphics.captureScreenAsync`, `core::Engine::captureScreen` in C++, renders the next frame into an image with the pixel size of the viewport. It draws that image over the screen and reads it back the same way. So a capture holds everything the screen shows. A native screen that hides the app does not hold a capture up: the engine draws the halted app once for it. An app in the background draws nothing, so its capture waits until the app comes back.

```lua
local async = require('async')
local graphics = require('haylen.graphics')

async.spawn(function()
    local shot = graphics.captureScreenAsync():await()
    print(shot.width, shot.height)
end)
```

## Textures of plugins of any language

A plugin of any language that calls C makes images on the GPU through three services of the [plugin contract](../tools/contract.md), which the built-in plugin `haylen.graphics` provides:

| Service | What it does |
| --- | --- |
| `haylen.graphics.Textures` | Makes textures from pixels, from the bytes of an image file or as a view of another texture, changes their pixels and shows buffers of the platform in them. |
| `haylen.graphics.RenderTargets` | Makes images that passes draw into and that draws sample later, with up to four colors and a depth. |
| `haylen.graphics.Readbacks` | Copies the pixels of a texture or a render target back to the CPU without holding a frame up. |

They cover what `graphics::Texture` and `graphics::RenderTarget` cover in C++: flat textures, arrays, cubes and volumes, every format of the engine, the filters, the wraps and the mip levels, and the samples and the depth of a target. The [reference](../reference/contract.md) lists every field.

This class of an engine part keeps a map of heat. It sends only the tiles that changed and reads the whole map back when the plugin asks for it:

```cpp
#include <cstdint>
#include <functional>
#include <span>
#include <utility>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/gpu/PixelFormat.hpp"
#include "haylen/graphics/ReadbacksClient.hpp"
#include "haylen/graphics/TexturesClient.hpp"

// A map of 64 by 64 pixels, whose tiles of 8 by 8 pixels change one by one.
class HeatMap final {
  public:
    static constexpr std::uint32_t kSide = 64;
    static constexpr std::uint32_t kTile = 8;

    HeatMap(haylen::graphics::TexturesClient value, HaylenOwner owner) : textures(value) {
        handle = textures.create(owner, {
            .width = kSide,
            .height = kSide,
            .format = haylen::gpu::PixelFormat::Rgba8,
            .usage = haylen::graphics::TexturesClient::Usage::Dynamic,
            .settings = {.filter = haylen::graphics::TexturesClient::Filter::Linear, .quietLoss = true},
            .label = "Heat map",
        });
    }

    // The pixels hold one tile, row after row from the top.
    void setTile(std::uint32_t column, std::uint32_t row, std::span<const std::uint32_t, kTile * kTile> pixels) {
        textures.update(handle, {.x = column * kTile, .y = row * kTile, .width = kTile, .height = kTile, .pixels = std::as_bytes(pixels)});
    }

    // The callback runs in a later frame, and the pixels it receives live only while it runs.
    void read(haylen::graphics::ReadbacksClient readbacks, HaylenOwner owner, std::function<void(const haylen::graphics::ReadbacksClient::Pixels&)> receive) {
        readbacks.readTexture(handle, {}, owner, haylen::core::ContractCallback::make<haylen::graphics::ReadbacksClient::Pixels>(std::move(receive)));
    }

    // Asks after every event "GraphicsRestored" whether the tiles have to be sent again.
    [[nodiscard]] bool isEmptied() const {
        return textures.describe(handle).emptied;
    }

    // Hands the map to scripts, such as in the event of the plugin that says that it changed.
    [[nodiscard]] HaylenInstance getInstance() const {
        return textures.getInstance(handle);
    }

  private:
    haylen::graphics::TexturesClient textures;
    HaylenHandle handle = 0;
};
```

A few rules hold for all of them:

- **Handles.** A texture and a target live until `release` or the end of their owner. A call with a handle that ended fails with `stale` and a sentence. What still draws the texture, such as a sprite of the app, keeps the image itself, so nothing on the screen breaks.
- **Scripts.** The method `getInstance` answers the texture as an object of the registered type `Texture`. An event, a result of a method or a field of a module hands it to Lua, where it is a texture of [`haylen.graphics`](../lua-api/graphics.md) that 2D, 3D and the UI draw. The method `fromInstance` goes the other way. The object that a script hands over is valid only during the call, so a plugin that keeps the texture takes its handle there.
- **Updates.** Several updates of one frame reach the GPU together, each pixel once, so a plugin sends small regions as they change.
- **A lost device.** When another GPU device replaces a [lost one](rhi.md#the-app-goes-on), every handle stays valid. A fixed texture comes back with its pixels, while a dynamic texture, a storage texture and a render target come back empty. A plugin listens to the event `GraphicsRestored` through `haylen.core.Events`, whose type `find` of `haylen.core.Types` answers, and fills what `describe` reports as `emptied`. The field `quietLoss` keeps its objects out of the lists that the app hears of.
- **GPU images.** The method `getGpuImage` answers the id of the image behind a handle, which [native scopes](rhi.md#native-scopes) and the passes of a plugin take. The id changes when the texture gets another image, so a plugin asks for it in the frame that uses it.

A device may lack something that a texture asks for. The call then fails with `unsupported` and a sentence that names what is missing, so a plugin takes another format or goes on without it:

| What the device lacks | The sentence |
| --- | --- |
| A format | `The graphics API "webGl2" of this device samples no texture of the format "bc7". Make the texture in a format that the device samples, as its format support tells.` |
| A filter of a format | `The graphics API "webGl2" of this device samples the format "rgba32Float" only without filtering. Give the texture the filter "nearest", also for "minFilter" and "mipFilter", or make it in a format that the device filters, as its format support tells.` |
| Mipmaps of a format | `The graphics API "webGl2" of this device generates no mipmaps of the format "rgba32Float", so a texture of it brings each of its levels.` |
| Layers or slices | `A texture of the kind "array" has from 1 to 256 layers on this device, not 300.` |
| Arrays of cubes | `The graphics API "webGl2" of this device has no textures of the kind "cubeArray". Check "cubeArrays" of "graphics.capabilities()" before making one.` |
| Views of textures | `The graphics API "webGl2" of this device makes no views of textures. Check "imageViews" of "graphics.capabilities()" before making one.` |
| Storage textures | `The graphics API "webGl2" of this device runs no compute programs, so it makes no storage textures. Check "compute" of "graphics.capabilities()" before making one.` |
| The wrap `border` | `The graphics API "webGl2" of this device reads no border color, so its textures take no wrap "border".` |
| A bias of the level of detail | `The graphics API "webGl2" of this device takes no bias of the level of detail.` |
| Samples of a target | `The graphics API "webGl2" of this device takes no 8 samples of the format "rgba16Float". Use one of the "sampleCounts" of its format support.` |
| A color format of a target | `The graphics API "webGl2" of this device draws into no color of the format "rgba16Float". Make the render target in a format whose "render" its format support holds.` |
| A resolve of the depth | `The graphics API "webGl2" of this device resolves no depth by "min". Name a "depthResolve" of the "depthResolves" of "graphics.capabilities()", or keep no depth texture.` |

The names in the sentences are those of the device and of the call. The page of [`haylen.graphics`](../lua-api/graphics.md) lists the capabilities and the format support.

A frame in a buffer of the platform, such as one of a camera, shows through `importImage`. Its answer is `shared` where the GPU reads the buffer itself, and `copied` on WebGL2, where the browser copies the pixels.

## GPU object pools

The GPU device keeps the objects of each kind in a pool, and `debug.stats().pools` shows how many objects each pool holds and the room it has. The pools of the real devices grow as the app makes objects, while the null device of the headless platform bounds them with the sizes of `engine/src/gpu/NullDevice.hpp`, so the tests catch objects that pile up:

| Pool | Size | Taken by |
| --- | --- | --- |
| `images` | 4096 | Every texture, render target and font atlas. The white, light and metaball textures of the renderer and its shadow atlas. The pages of the vector atlas, the targets of each canvas with lighting or post-processing, and the field of each metaball draw. |
| `buffers` | 4096 | Every static batch, including each baked region run of a Tiled layer, plus the quad of the renderer and its three streaming buffers. |
| `samplers` | 256 | One for each mix of filter, wrap and mipmaps that a texture uses, which every texture with the same mix shares. |
| `programs` | 512 | The programs of the renderer, each made the first time a draw needs it, plus every program of a custom shader that a draw has used, up to ten per shader: its sprite, batch, text, mesh and shape programs and their lit versions. |
| `pipelines` | 2048 | One for each program, blend mode and kind of target the renderer has drawn with, for its own programs and for the programs of every custom shader. |

Creating an object in a full pool throws. In Lua this raises an error, which shows the error screen unless the app catches it:

| Error | Cause |
| --- | --- |
| `The graphics device has no room for another texture. At most 4096 textures and render targets can exist at once.` | The image pool is full. |
| `The graphics device has no room for another buffer. At most 4096 baked sprite batches and draw buffers can exist at once.` | The buffer pool is full. |
| `The graphics device has no room for another sampler. At most 256 samplers can exist at once.` | The sampler pool is full. |
| `The graphics device has no room for another shader. At most 512 shader programs can exist at once.` | The shader pool is full. |
| `The graphics device has no room for another pipeline. At most 2048 pipelines can exist at once.` | The pipeline pool is full. |
| `Texture dimensions must be positive.` and `Texture dimensions exceed the device limit.` | A texture or render target size outside the limits of the device, which `graphics.maxTextureSize()` and `Device::getMaxTextureSize()` report. |

An object that the driver of the GPU refuses raises an error of the graphics API, which names the object and gives the reason, such as `The GPU has no memory for the image "<name>" of <width>x<height> pixels.` or `The fragment stage of the program "<name>" did not compile: <reason>` on OpenGL. The name of a program of a custom shader is the name of the shader and the program, such as `ripple/ripple_lit`.

A slot is freed when the last handle to its object goes away. The object is destroyed at the end of that frame, once no queued draw can use it. Lua handles go away when the garbage collector finalizes them. Assets loaded through a preload group stay alive until `assets.unloadGroup` releases the group, as the [assets reference](../lua-api/assets.md) explains.

```lua
local debug = require('haylen.debug')

for name, pool in pairs(debug.stats().pools) do
    print(name, pool.used, pool.size)
end
```
