#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Failure.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/debug/StatsSource.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FramePass.hpp"
#include "haylen/graphics/PipelineWaits.hpp"
#include "haylen/graphics/PresenterClient.hpp"
#include "haylen/graphics/RenderGraph.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::core {
class FailureList;
class JobSystem;
} // namespace haylen::core

namespace haylen::graphics {

class FrameSource;
class FrameTarget;
class GpuAlgorithms;
class ScreenCanvas;
class TextureSimulation;

// Composes each frame of the engine from the entries of its renderers, such as the canvases of 2D and the views of 3D, which every renderer records as a `FrameSource`. It orders the entries of every source, sends them to the screen or to the captures that the app opens, uploads the textures of the frame once, runs the render graph that the passes of each entry, the captures and the screen join, shows the outputs on other displays, hands their images to the listeners of `outputDrawn`, presents the frame through its presenter and reads back the screen that the app asked for. It reports its own counters and those of every source as the counters of the rendering of the last frame. Every method runs on the frame thread.
class FrameComposer final : public debug::StatsSource {
  public:
    // The passes and draw calls that the composer itself made in the last frame: captures, the swapchain pass, the screen image and the outputs.
    struct Stats {
        std::size_t passes = 0;
        std::size_t drawCalls = 0;
        std::size_t uploadedBytes = 0;
    };

    // A pass that the last frame ran through the composer, in the order of the GPU, for the tools that show the frame: its label, the debug groups around it from the outermost, joined with slashes, whether it computes, the swapchain it drew into when it names no image, its views, and what it began and ended each of its images with.
    struct PassInfo {
        struct Attachment {
            gpu::Device::Load load = gpu::Device::Load::Clear;
            gpu::Device::Store store = gpu::Device::Store::Store;
            bool resolves = false;
        };

        std::string label;
        std::string group;
        bool compute = false;
        std::optional<int> surface;
        int views = 1;
        std::array<Attachment, gpu::Device::kMaxColorTargets> colors{};
        std::size_t colorCount = 0;
        std::optional<Attachment> depth;
    };

    // The image of an output that the frame drew, with the surface that shows it and its size in pixels.
    struct OutputImage {
        int surface = 0;
        gpu::Device::Image image{};
        math::Vec2 size;
    };

    // A pass that draws one triangle over a whole image of the device with a pipeline and what it reads, such as a step of a simulation. The pass keeps nothing of what the image held. The owner keeps the image and the images of the bindings that no texture holds.
    struct ImagePass {
        // The bytes of a uniform block of the pipeline and its slot, which the composer copies.
        struct Block {
            int slot = 0;
            std::span<const std::byte> bytes;
        };

        gpu::Device::Image image{};
        int width = 0;
        int height = 0;
        gpu::Device::Pipeline pipeline{};
        gpu::Device::Bindings bindings{};
        std::string_view label{};
        std::shared_ptr<const void> owner{};
    };

    // A composer of an app that nobody sees, as on a dedicated server, reads no screen.
    FrameComposer(Device& device, core::JobSystem& jobs, bool unseen = false);
    ~FrameComposer();

    FrameComposer(const FrameComposer&) = delete;
    FrameComposer& operator=(const FrameComposer&) = delete;

    // Sources take part in the frames that begin while they are added, in the order they were added. A source removed while the frame renders, such as a source of a plugin whose owner ended inside a call of the frame, gets no call and none of its passes draws from then on.
    void addSource(FrameSource& source);
    void removeSource(FrameSource& source) noexcept;

    // Lets go of the images that the passes of the last frame left unused, which wait for a later frame, as a low memory warning of the system asks between frames.
    void releaseSpareImages();

    // The canvas that the parts of the engine without a dimension draw on, such as the error screen, which a renderer gives the composer. Throws `std::logic_error` while none is given.
    void setScreenCanvas(ScreenCanvas* value) noexcept;
    [[nodiscard]] ScreenCanvas& getScreenCanvas() const;

    void beginFrame(const Viewport& viewport, math::Color clearColor);
    [[nodiscard]] const Viewport& getViewport() const noexcept;
    [[nodiscard]] math::Color getClearColor() const noexcept;
    [[nodiscard]] Device& getDevice() const noexcept;

    // Adds an entry of the source to the frame, after the entries before it, and returns its destination: 0 for the screen or the capture it goes to, counted from 1. An entry without an order renders only passes of its own, such as a canvas of a render target, and reaches no destination. Throws `std::logic_error` once the frame renders.
    std::size_t addEntry(FrameSource& source, std::size_t entry, std::optional<int> order);

    // The destination that an entry with an order reaches when it is added now: 0 for the screen, or the capture that is open, counted from 1.
    [[nodiscard]] std::size_t getCurrentDestination() const noexcept;

    // Whether an entry that is added now shows on the screen: straight on it, or through the image that covers it in a frame that reads the screen back, so a view goes on as the same view while the app takes a picture.
    [[nodiscard]] bool reachesScreen() const noexcept;

    // Sends the entries that begin until the capture ends into the target instead of the screen, cleared to the color first. A capture can begin inside another one, which takes the entries back once it ends, and a capture left open ends with the frame. A capture that is drawn again in every frame that shows it, such as the scenes of a transition, may show what still sharpens, such as the first picture of a glyph, which a capture that keeps its image never does.
    void beginCapture(const RenderTarget& target, math::Color clear = math::Color::transparent(), bool everyFrame = false);
    void endCapture();
    [[nodiscard]] bool isCapturing() const noexcept;

    // Whether what draws now reaches an image that lasts longer than its frame, a capture that is not drawn again in every frame or a read of the screen.
    [[nodiscard]] bool isKeepingImage() const noexcept;

    // The target of a destination that `addEntry` returned, counted from 1.
    [[nodiscard]] const RenderTarget& getCaptureTarget(std::size_t destination) const;

    // Shows a render target in the swapchain of a surface beyond the window, such as an output on another display, once the frame drew, as large as it fits with bars of the clear color around it. A transparent surface takes the premultiplied colors of the target with their alpha, such as an overlay that the platform stacks over a native view, and any other keeps alpha 1.
    void present(const RenderTarget& target, int surface, math::Vec2 size, math::Color clear, bool transparent);

    // Whether nobody sees the app, as `core::Engine::isUnseen` tells, so nothing may wait for a frame that draws.
    [[nodiscard]] bool isUnseen() const noexcept;

    // The failure of what needs a picture of an app that nobody sees, with the code `unsupported`.
    [[nodiscard]] static core::Failure makeUnseenFailure();

    // Lets go of what an update drew outside the stages that draw, which a frame that draws would show and an app that nobody sees never does.
    void dropDraws();

    // Reads the visible area of the next frame back as an image, once the GPU finished it. The end of the owner drops the call, and an app that nobody sees fails it at once.
    void readScreen(Device::ReadCallback done, core::Lifetime owner = {});
    [[nodiscard]] bool isReadingScreen() const noexcept;

    // Drops the reads of the screen that have not answered, such as when the app stops.
    void cancelScreenReads() noexcept;

    // The render graph of the frame, which holds every pass of its entries, its captures and its screen. A source adds passes inside the calls that the composer makes to it, up to its `upload`, which run before the passes of the entries, so an entry reads the images that they drew, and then the passes of each entry as the composer asks. The composer drops the functions of those passes when the source leaves. Code outside a source that adds a pass while the app draws keeps what the functions of the pass use until the frame ended. The graph of the frame that drew last stays until the next frame begins drawing.
    [[nodiscard]] RenderGraph& getRenderGraph() noexcept;
    [[nodiscard]] const RenderGraph& getRenderGraph() const noexcept;

    // The pixels of a texture that the frame writes along with the dynamic textures, such as a shadow atlas, which stay valid until the frame ends.
    void addImageWrite(const gpu::Device::ImageWrite& write);

    // Queues a write of a plugin into a dynamic image, whose region and pixels fit the image, for the next frame of the GPU, which `submitWork` submits when the frame draws nothing. The composer copies the pixels, and a later write keeps the pixels where two reach the same ones. Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` once the frame wrote its images, and `std::runtime_error` once the queue that waits in the background is full.
    void queueImageWrite(const gpu::Device::ImageWrite& write);

    // Drops the queued writes into an image that goes.
    void dropImageWrites(gpu::Device::Image image) noexcept;

    // Whether the frame that renders wrote its images, before which it takes no pass and no mip levels and after which it takes no write into an image.
    [[nodiscard]] bool hasWrittenImages() const noexcept;

    // Adds the step that makes the mip levels of a render target from what the version of its image holds, for a target whose texture keeps them.
    void addMipmaps(const RenderTarget& target, RenderGraph::Resource drawn);

    // Begins and ends a pass inside a step of the render graph, which keeps the count of the passes of the frame and ends a pass left open when the frame fails. Throws `std::logic_error` for a pass, a bundle, an occlusion query or a native scope that is still open.
    void beginPass(const gpu::Device::PassDesc& desc);
    void endPass();
    [[nodiscard]] bool isPassOpen() const noexcept;

    // The draws that the passes of the frame left out while their pipelines compile. A pass that names a queue in its pipeline asks `leavesOut` before it applies it, and draws nothing when the answer is true.
    [[nodiscard]] PipelineWaits& getPipelineWaits() noexcept;

    // The passes of the last frame that rendered, or those so far of the frame that renders, whose storage the next frame reuses.
    [[nodiscard]] std::span<const PassInfo> getPasses() const noexcept;

    // Runs a dispatch of a compute program in the next frame of the GPU, which `submitWork` submits when the frame draws nothing, in the order of the calls, once the textures and buffers that the frame writes reached the GPU and before the passes of its entries, which see what it wrote. The composer keeps the program and the resources of the dispatch until the frame ends. Throws what `ComputeProgram::check` throws, and `std::logic_error` once the frame renders.
    void dispatch(const ComputeProgram& program, const ComputeProgram::Dispatch& dispatch);

    // The algorithms that sort, sum and count the numbers of storage buffers with dispatches of the frame.
    [[nodiscard]] GpuAlgorithms& getAlgorithms() noexcept;

    // Draws a pass over an image in the next frame of the GPU, which `submitWork` submits when the frame draws nothing, in the order of the calls, once the textures and buffers that the frame writes reached the GPU and before its dispatches and the passes of its entries, which see what it drew. The composer keeps the owner of the pass and the textures until the frame ends, and the label stays valid until then. A frame that fails before them still draws them, those of a frame that is dropped wait for the next one, and a lost GPU device takes them with it. Throws `std::logic_error` once the frame renders.
    void addImagePass(ImagePass pass, std::span<const ImagePass::Block> blocks, std::span<const Texture> textures);

    // Takes the simulation further in every frame until it is ready, which a simulation asks for while a program of it compiles or its steps wait for one.
    void followSimulation(const TextureSimulation& simulation);

    // Whether simulations still wait for their programs, for which an app that redraws on change draws its next frame.
    [[nodiscard]] bool isFollowingSimulations() const noexcept;

    // Runs the steps of the followed simulations that waited for programs that compiled, once in every frame before the app draws it, and tells whether steps still wait, so the frame is not complete. Throws the failure of a program that does not compile, whose simulation it follows no further.
    [[nodiscard]] bool advanceSimulations();

    // Begins and ends a compute pass inside a step of the render graph, which ends a compute pass left open when the frame fails.
    void beginComputePass(std::string_view label);
    void endComputePass();
    [[nodiscard]] bool isComputePassOpen() const noexcept;

    // Begins and ends a bundle of draws or an occlusion query of the open pass, which end with a frame that fails while they are open. The caller of `endBundle` owns the bundle.
    void beginBundle(const gpu::Device::BundleDesc& desc);
    [[nodiscard]] gpu::Device::Bundle endBundle();
    void beginOcclusionQuery(int index);
    void endOcclusionQuery();

    // Names the passes and draws until the matching pop in the captures and traces of GPU debuggers, such as the steps of a view of 3D, and the name stays valid until then. A group pushed inside a pass closes in it, and a group pushed between passes reaches the device with the next pass that begins, so a group around no pass never shows. A swapchain pass that keeps what the pass before it drew follows it with no group pushed or popped between them. A group left open when the frame fails closes with it. Throws `std::logic_error` for a pop without a group and for a pop of a group pushed inside a pass when no pass is open or between passes when one is.
    void pushDebugGroup(std::string_view name);
    void popDebugGroup();

    // How many debug groups are open.
    [[nodiscard]] std::size_t getDebugGroupDepth() const noexcept;

    // Sets whether the frames draw the window, which a window in the background does not, while the outputs of displays that still show the app, such as a car display, still draw. A frame without the window opens no pass of its swapchain.
    void setWindowShown(bool value) noexcept;

    // Marks the frame as one that cuts shapes out of the window, such as the native views that a web page with WebGL2 places under the canvas of the window, which the erase blend of the 2D renderer takes out of what lies over them. Such a frame writes the alpha of the window as a transparent window does, while an opaque window still clears it to 1, and the mark lasts until the frame ends.
    void cutWindow() noexcept;

    // The presenter that the frames go through, which starts as the presenter of the engine whose object `getPresenterObject` returns, and which an engine replaces with the presenter that the plugins of the app wrap around it.
    [[nodiscard]] HaylenObject getPresenterObject() noexcept;
    void setPresenter(PresenterClient value) noexcept;
    [[nodiscard]] PresenterClient getPresenter() const noexcept;

    // The number of the frame that presents next, which the markers of the frame and the presenter name.
    void setFrameNumber(std::uint64_t value) noexcept;

    // What the presenter of the engine does with a frame: it draws the image of the screen into the swapchain of the window, where the needs of the presenter had the screen drawn into an image, and submits and presents the frame. Throws `core::ContractError` for a frame that is not the one that presents.
    void presentFrame(const PresenterClient::Frame& frame);

    // Draws an image that the frame handed the presenter into the swapchain of a surface, as large as it fits, and submits and presents it as a frame of its own before the frame goes on. Throws `core::ContractError` for an image that the frame did not hand over and for a surface that the frame shows nothing on.
    void presentImage(std::uint64_t image, int surface);

    // Joins the frames of this composer to those of another one on the same GPU device, such as the frames of an embedded app to those of the app around it. The end of a frame then only prepares it, and the other composer renders it in its own frame, once the images of both reached the GPU in the one call that a frame has for them and before its own passes, which sample what this one drew. It calls the function for that, which calls `renderFrame` and handles its failures, and lives longer than the frames that join it.
    void joinFrames(FrameComposer& composer, std::function<void()> render);

    // Whether the frame ended and waits for the composer it joins to render it, until which nothing that the frame draws may change.
    [[nodiscard]] bool isWaiting() const noexcept;

    // Whether the last frame that began committed all that its sources recorded, which a frame that failed on the way did not. A source reads it in its `endFrame` before it counts what it planned for the frame as done.
    [[nodiscard]] bool hasCommittedFrame() const noexcept;

    // Renders the frame that ended, whose images the GPU has. Throws what `endFrame` throws.
    void renderFrame();

    // Drops the frame that waits, such as when its app stops before the frame around it rendered.
    void dropFrame() noexcept;

    // Runs the queued work, the passes over images, the dispatches and the writes that the app asked for since the last frame, with the reads of buffers and textures and the compressions that wait, in a frame of the GPU that draws no entry and presents nothing, for an update whose frame does not draw. A composer that joins another one leaves its work to the next frame of that one. Does nothing while no work waits. Throws what a pass or a dispatch throws, once the others ran.
    void submitWork();

    // Drops the queued work, such as when the GPU device was lost with what it would have changed.
    void dropWork() noexcept;

    // Sets whether the queued work waits because the app is in the background of a system that suspends apps, which runs no work on the GPU there. The queue then takes work up to a bound, and a call past it throws `std::runtime_error`.
    void holdWork(bool value) noexcept;
    [[nodiscard]] bool isHoldingWork() const noexcept;

    // How many frames of the GPU took the queued work, which tells what writes the values of each dispatch when it starts over.
    [[nodiscard]] std::uint64_t getSubmission() const noexcept;

    // Renders the frame and presents it through the presenter, or leaves it to the composer that `joinFrames` names. A transparent window composes the alpha of the frame with the desktop, and every other frame keeps alpha 1 whatever it draws. A failure inside a pass ends it and the frame before it goes on, and every source drops what it recorded either way, while the queued work of the frame still runs, each part of it once.
    void endFrame(bool transparent);

    // Hands the GPU capture of the frame to its tool, reads the screen back for the reads that the frame answers and runs the reads of the device that finished.
    void processReads();

    [[nodiscard]] const Stats& getStats() const noexcept;
    void reportStats(debug::Counters& counters) const override;

    // Hears the image of every output in every frame once the frame drew it and before it reaches its surface, between the passes of the frame, so a listener records its own commands through a native scope of the device, such as a copy of the image into an encoder of video.
    core::Signal<const OutputImage&> outputDrawn;

  private:
    struct State;

    // Calls the function with every source that the frame had as the call began and that is still added, so a source that a call adds or removes never changes the sources that the call goes through.
    template <typename Visit> void visitSources(Visit visit);

    void prepareFrame();
    void writeImages();
    void gatherWrites(std::vector<gpu::Device::ImageWrite>& writes);
    void finishUploads();
    void renderWork();
    void runWork();
    void finishFailedWork(core::FailureList& failures);
    void runImagePasses();
    void runDispatches();
    void buildGraph();
    void addCapture(std::size_t index);
    void addScreen(bool transparent);
    void addWindow(const RenderGraph::Resource* screen);
    [[nodiscard]] FramePass makeWindowPass() const noexcept;
    void copyScreen(const FramePass& pass);
    void copyRead(const FramePass& pass);
    void drawImageInto(const RenderTarget& image, int surface, math::Vec2 size, math::Color clear, bool transparent, std::string_view label);
    [[nodiscard]] const RenderTarget* findHandedImage(std::uint64_t image) const noexcept;
    [[nodiscard]] gpu::Device::PixelFormat getScreenFormat() const noexcept;
    void keepSpareImages(math::Vec2 size);
    void present();
    void renderPresentations();

    // Clears a destination in a pass of its own, which the passes of its entries join.
    [[nodiscard]] FrameTarget& addTarget(std::string_view name, RenderGraph::Resource image, const FramePass& pass, math::Color clear);
    [[nodiscard]] FrameTarget& addImageTarget(std::string_view name, const RenderTarget& image, bool transparent, math::Color clear, std::size_t destination);
    void compositeEntries(FrameTarget& target);

    // Has the source of the entry add its passes through the function.
    template <typename Add> void addSourcePasses(std::size_t entry, Add add);
    void copy(const RenderTarget& image, const math::Rect2D& area, const FramePass& pass, bool over, Texture::Filter filter);
    [[nodiscard]] gpu::Device::Pipeline getCopyPipeline(const FramePass& pass, bool over);
    void pushPendingGroups();
    [[nodiscard]] PassInfo& recordPass(std::string_view label);
    void requireClosed() const;
    void requireNoPass() const;
    [[noreturn]] static void refuseOpen(std::string_view open);
    void closeFailedPasses();

    // Ends the frame inside the handler of the exception that failed it, and throws that exception again.
    void closeFailedFrame();
    void finishWork() noexcept;
    void dropJoined() noexcept;
    void finishFrame() noexcept;
    void endSources() noexcept;
    [[nodiscard]] bool hasWork() const noexcept;

    std::unique_ptr<State> state;
};

} // namespace haylen::graphics
