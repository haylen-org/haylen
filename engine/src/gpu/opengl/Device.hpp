#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/BufferRules.hpp"
#include "gpu/DeviceRequestList.hpp"
#include "gpu/FrameCapture.hpp"
#include "gpu/FrameHold.hpp"
#include "gpu/FrameRules.hpp"
#include "gpu/HandleTable.hpp"
#include "gpu/ImageInfo.hpp"
#include "gpu/ImageRules.hpp"
#include "gpu/PassRules.hpp"
#include "gpu/PipelineRules.hpp"
#include "gpu/ProgramSlots.hpp"
#include "gpu/QueryResults.hpp"
#include "gpu/RecordedBundles.hpp"
#include "gpu/SamplerRules.hpp"
#include "gpu/WindowSamples.hpp"
#include "gpu/opengl/Context.hpp"
#include "gpu/opengl/Conversions.hpp"
#include "gpu/opengl/DebugOutput.hpp"
#include "gpu/opengl/DrawnClear.hpp"
#include "gpu/opengl/DrawnResolve.hpp"
#include "gpu/opengl/FramebufferCache.hpp"
#include "gpu/opengl/GpuTimer.hpp"
#include "gpu/opengl/HardwareBuffers.hpp"
#include "gpu/opengl/ScaledDrawable.hpp"
#include "gpu/opengl/ShaderProgram.hpp"
#include "gpu/opengl/UniformRing.hpp"
#include "gpu/opengl/UploadRing.hpp"
#include "gpu/opengl/VertexArray.hpp"
#include "gpu/opengl/WindowFrames.hpp"
#include "haylen/gpu/Devices.hpp"
#if defined(__EMSCRIPTEN__)
#include <emscripten/html5_webgl.h>
#else
#include "gpu/renderdoc/Capturer.hpp"
#endif
#include "haylen/gpu/Device.hpp"

namespace haylen::gpu::opengl {

// The device of OpenGL 4.3 core on Windows and Linux, OpenGL ES 3.0 on Android and WebGL2 on the web, one class that knows its flavour. It draws through the context the platform created with the window, which stays current on the frame thread, and keeps every object as long as that context lives. The surfaces beyond the window are other drawables of that same context, which the device makes current for the swapchain passes that draw into them and presents as a pass leaves them, so every object serves every surface. Its render targets keep their first row at the top, as the images it uploads do, while its swapchain keeps the bottom row of the window first, as the window system shows it. Each uniform block reads the range of a buffer bound to the binding point of its slot: a uniform buffer of the bindings, or the uniform ring of the frame, which holds the bytes that `applyUniforms` gives. OpenGL orders the writes into a buffer and the copies between buffers with the draws around them, so a dynamic or a stream buffer is one buffer whose writes and copies take their place among the draws of the frame, and a readback of a buffer copies its range into a buffer that the CPU reads behind a fence. Every image that is no multisampled renderbuffer is a texture of immutable storage, whose mip levels and layers take the writes of dynamic images through the pixel unpack buffer, whose levels `glGenerateMipmap` fills in their place among the draws, and whose views are textures of `glTextureView` that share its storage. OpenGL keeps an object that a queued command still uses until the GPU finished the command, so `destroy` deletes objects at once.
class Device final : public gpu::Device {
  public:
    static constexpr std::size_t kFramesInFlight = 3;

    // Makes the device of the flavour on the context of the surface, which must be a `SurfaceKind::Gl` surface, since OpenGL draws nowhere without the context of a window or of an offscreen drawable that the platform or a test made. Throws `std::runtime_error` when the context cannot run the flavour.
    [[nodiscard]] static std::unique_ptr<gpu::Device> create(Api flavour, const std::optional<Surface>& surface, const DeviceOptions& options);

    Device(Api flavour, const Surface& surface, const DeviceOptions& options);
    ~Device() override;

    [[nodiscard]] Language getLanguage() const noexcept override;
    [[nodiscard]] Api getApi() const noexcept override;
    [[nodiscard]] const Capabilities& getCapabilities() const noexcept override;
    [[nodiscard]] NativeHandles getNativeHandles() const noexcept override;
    [[nodiscard]] NativeImage getNativeImage(Image image) const override;
    [[nodiscard]] NativeBuffer getNativeBuffer(Buffer buffer) const override;
    [[nodiscard]] NativeScope beginNativeScope(std::span<const NativeUse> uses) override;
    void endNativeScope(std::span<const NativeUse> left) override;
    [[nodiscard]] std::string getAdapterName() const override;
    [[nodiscard]] std::optional<GpuFrameTime> getGpuFrameTime() const noexcept override;

    void setPassTiming(bool enabled) override;
    [[nodiscard]] std::span<const PassTime> getPassTimes() const noexcept override;

    // OpenGL, OpenGL ES and WebGL2 tell nothing of when a display shows a frame, so the device knows no age of the input.
    [[nodiscard]] std::optional<double> getInputAge() const noexcept override {
        return std::nullopt;
    }
    void readPools(std::vector<Pool>& pools) const override;
    [[nodiscard]] std::size_t getSpareBytes() const noexcept override;
    [[nodiscard]] bool isLost() const noexcept override;

    [[nodiscard]] Buffer makeBuffer(const BufferDesc& desc) override;
    [[nodiscard]] Image makeImage(const ImageDesc& desc) override;
    [[nodiscard]] Sampler makeSampler(const SamplerDesc& desc) override;
    [[nodiscard]] Program makeProgram(const ProgramDesc& desc) override;
    [[nodiscard]] Pipeline makePipeline(const PipelineDesc& desc) override;
    [[nodiscard]] Pipeline makeComputePipeline(const ComputePipelineDesc& desc) override;
    [[nodiscard]] Image makeView(const ViewDesc& desc) override;
    [[nodiscard]] Image importImage(const ExternalImage& desc) override;
    [[nodiscard]] Image importFrame(ExternalFrame&& desc) override;
    [[nodiscard]] Preparation prepareProgram(const ProgramDesc& desc, core::SerialQueue& preparations) override;

    [[nodiscard]] PipelineState getPipelineState(Pipeline pipeline) const override;
    [[nodiscard]] PipelineCounts getPipelineCounts() const noexcept override;
    void keepPipelines(core::SerialQueue& queue) override;
    [[nodiscard]] QuerySet makeQuerySet(const QuerySetDesc& desc) override;
    [[nodiscard]] std::optional<bool> getOcclusionResult(QuerySet queries, int index) const override;

    void continueHandles(std::uint32_t losses, std::size_t slots) noexcept override;
    [[nodiscard]] std::size_t getLastSlot() const noexcept override;
    void destroy(Buffer buffer) noexcept override;
    void destroy(Image image) noexcept override;
    void destroy(Sampler sampler) noexcept override;
    void destroy(Program program) noexcept override;
    void destroy(Pipeline pipeline) noexcept override;
    void destroy(Bundle bundle) noexcept override;
    void destroy(QuerySet queries) noexcept override;

    void writeBuffer(Buffer buffer, std::size_t offset, std::span<const std::byte> data) override;
    void copyBuffer(Buffer source, std::size_t sourceOffset, Buffer destination, std::size_t destinationOffset, std::size_t size) override;
    void copyBlocks(Buffer source, std::size_t offset, Image destination, int mipLevel, int layer) override;
    void writeImages(std::span<const ImageWrite> writes) override;
    void generateMipmaps(Image image) override;

    void beginPass(const PassDesc& desc) override;

    [[nodiscard]] int getPassTurns() const noexcept override {
        return 0;
    }

    void applyViewport(const math::Rect2D& pixels) override;
    void applyScissor(const math::Rect2D& pixels) override;
    void applyPipeline(Pipeline pipeline) override;
    void applyBindings(const Bindings& bindings) override;
    void applyUniforms(int slot, std::span<const std::byte> data) override;
    void applyStencilReference(std::uint8_t value) override;
    void applyBlendColor(math::Color value) override;
    void draw(int first, int count, int instances) override;
    void drawIndirect(const IndirectDraws& indirect) override;
    void endPass() override;
    void beginOcclusionQuery(int index) override;
    void endOcclusionQuery() override;
    void beginBundle(const BundleDesc& desc) override;
    [[nodiscard]] Bundle endBundle() override;
    void runBundle(Bundle bundle) override;

    void beginComputePass(std::string_view label) override;
    void applyComputePipeline(Pipeline pipeline) override;
    void applyComputeBindings(const ComputeBindings& bindings) override;
    void dispatch(int x, int y, int z) override;
    void dispatchIndirect(Buffer buffer, std::size_t offset) override;
    void endComputePass() override;

    void pushDebugGroup(std::string_view name) override;
    void popDebugGroup() override;

    void commit() override;
    void presentWithWindow() override;
    void waitForDisplay() override;
    [[nodiscard]] bool canTakeFrame() const noexcept override;

    // OpenGL has no clock of the display that calls the app, so the platform plays the frames itself.
    [[nodiscard]] bool paceWindow(int framesPerSecond, std::function<void()> due) override;

    // Makes the upload ring and the uniform ring as small as their last frames needed, which is all that the device keeps for later: OpenGL frees the memory of each object that the device deletes, and WebGL2 hands the writes into buffers and images to the browser without an upload ring.
    void trim() override;

    void resizeSurface(const Surface::Size& size) override;
    void setVsync(bool value) override;
    void detachSurface() override;
    void attachSurface(const Surface& surface) override;
    [[nodiscard]] int addSurface(const Surface& added) override;
    void resizeSurface(int number, const Surface::Size& size) override;
    void removeSurface(int number) override;

    [[nodiscard]] std::unique_ptr<Readback> readImage(Image image, int width, int height, PixelLayout layout) override;
    [[nodiscard]] std::unique_ptr<Readback> readBuffer(Buffer buffer, std::size_t offset, std::size_t size) override;

    [[nodiscard]] CaptureSupport getCaptureSupport() const override;
    [[nodiscard]] DynamicRange getDynamicRange() const override;
    [[nodiscard]] Gamut getGamut() const override;
    void beginCapture(const std::filesystem::path& path) override;
    [[nodiscard]] std::filesystem::path endCapture() override;

  private:
    static constexpr std::string_view kMissingWebCaptureTool = "Browsers give a page no capture tool for WebGL 2, so the engine cannot capture its frames. Capture them on a desktop, where RenderDoc captures OpenGL, Vulkan and Direct3D and Metal captures its own.";

    struct BufferRecord {
        Gl::Uint name = 0;
        BufferRules::Description description{};
        // The group of copies whose last one reads the buffer, which `Device::copies` counts.
        std::uint64_t copies = 0;
    };

    // An array view of the faces of a cube or a cube array that a pass of several views draws into from a face of a mip level, since a framebuffer attaches the views of an array texture alone, or of the later layers of an array on a driver that loses the first view there.
    struct LayeredView {
        int mipLevel = 0;
        int layer = 0;
        Gl::Uint name = 0;
    };

    // A multisampled image is a renderbuffer, whose target is `Gl::kRenderbuffer`, and the others are textures, with the format they are stored in. An image keeps the ids of its views, which go with it.
    // The name of a texture or a framebuffer of an owner outside the device, which the device never deletes, draws into the layer of its texture that the owner named.
    struct ImageRecord {
        Gl::Uint name = 0;
        Gl::Enum target = Gl::kTexture2d;
        Conversions::Pixel pixel;
        ImageRules::Description description;
        std::vector<std::uint64_t> views{};
        int layer = 0;
        std::vector<LayeredView> layered{};

        // The image of EGL of a frame of a buffer of the platform, which holds the buffer, and the release of the frame.
        void* frameImage = nullptr;
        FrameHold frameHold{};
    };

    struct SamplerRecord {
        Gl::Uint name = 0;
        SamplerRules::Description description{};
    };

    struct ProgramRecord {
        std::shared_ptr<ShaderProgram> shader;
        ProgramSlots::Description slots{};
    };

    // A compute pipeline keeps its program alone, without a vertex array.
    struct PipelineRecord {
        std::shared_ptr<ShaderProgram> shader;
        std::unique_ptr<VertexArray> vertexArray{};
        StateCache::Raster raster;
        Gl::Enum primitive = Gl::kTriangles;
        bool indexed = false;
        Gl::Enum indexType = Gl::kUnsignedShort;
        std::size_t indexSize = 2;
        PipelineRules::Description description{};
        PipelineState progress = PipelineState::Ready;
    };

    // A set of occlusion queries, with the names of its queries for each frame in flight one after the other.
    struct QuerySetRecord {
        QueryResults results;
        std::vector<Gl::Uint> names;

        [[nodiscard]] Gl::Uint getName(std::size_t slot, std::uint32_t index) const {
            return names[slot * static_cast<std::size_t>(results.getCount()) + index];
        }
    };

    // The pass that is open: the size of what it draws into, whether it keeps the bottom row first, as the swapchain and the images that an owner outside the device shows do, its framebuffer and what its attachments do when it ends. A pass into the swapchain of a frame without a surface records nothing.
    struct PassState {
        bool skipped = false;
        bool swapchain = false;
        bool upright = false;
        int width = 0;
        int height = 0;
        Gl::Uint framebuffer = 0;
        bool srgb = false;
        std::array<ColorAttachment, kMaxColorTargets> colors{};
        std::size_t colorCount = 0;
        std::optional<DepthStencilAttachment> depthStencil;
        bool stencil = false;
        bool grouped = false;
        int surface = 0;
        int views = 1;
    };

    // A drawable beyond the window that the context of the device draws into, with the size of its pixels and of its window, the framebuffer that it draws into while its window shows it larger, whether the frame drew into it and whether the frame presented it.
    struct Drawable {
        GlContext* context = nullptr;
        Surface::Size size;
        std::optional<Surface::Size> nextSize{};
        std::unique_ptr<ScaledDrawable> scaled{};
        bool drawn = false;
        bool presented = false;
    };

    [[nodiscard]] static std::shared_ptr<Context> makeContext(Api flavour, const Surface& surface, const DeviceOptions& options);
    void checkVersion(Api flavour, DeviceRequestList& requests) const;
    [[nodiscard]] static std::uintptr_t toAddress(const void* pointer) noexcept;
    [[nodiscard]] static std::size_t readUniformAlignment(const Gl& functions);
    static void copyPixels(std::byte* destination, std::span<const std::byte> source, bool swapsRedBlue) noexcept;
    [[nodiscard]] StateCache::Rectangle toWindow(const math::Rect2D& pixels) const noexcept;

    void applyDriverIssues();
    void readCapabilities();
    [[nodiscard]] bool hasComputeVersion() const noexcept;
    void readStorageBuffers();
    void readCompute();
    [[nodiscard]] bool isRenderable(const Conversions::Pixel& pixel) const noexcept;
    [[nodiscard]] bool isSampled(PixelFormat format) const noexcept;
    [[nodiscard]] bool isStorage(PixelFormat format) const noexcept;
    [[nodiscard]] std::uint8_t getSampleCounts(const Conversions::Pixel& pixel) const;
    [[nodiscard]] std::uint8_t getSampledCounts(const Conversions::Pixel& pixel) const;
    // Makes the name of a buffer that holds indices or other data.
    [[nodiscard]] Gl::Uint makeBufferName(bool indices);
    [[nodiscard]] Gl::Uint makeRenderbuffer(const ImageDesc& desc, const Conversions::Pixel& pixel);
    [[nodiscard]] Gl::Uint makeMultisampledTexture(const ImageDesc& desc, const Conversions::Pixel& pixel);
    [[nodiscard]] Image importPageFrame(const ExternalFrame& desc, const ImageRules::Description& description);
    [[nodiscard]] Gl::Uint makeTexture(const ImageDesc& desc, const Conversions::Pixel& pixel, Gl::Enum target);
    void uploadTexture(const ImageDesc& desc, const ImageRecord& record);
    [[nodiscard]] std::size_t checkImageWrites(std::span<const ImageWrite> writes);
    void uploadImagesFromMemory(std::span<const ImageWrite> writes);
    void uploadImagesThroughRing(std::span<const ImageWrite> writes, std::size_t total);
    void uploadLevel(const ImageRecord& record, int level, std::uintptr_t source);
    void uploadLayers(const ImageRecord& record, Gl::Enum target, int level, const ImageInfo::Extent& extent, std::uintptr_t source);
    void uploadRegion(const ImageRecord& record, const ImageWrite& write, std::uintptr_t source);
    void deleteImage(const ImageRecord& record) noexcept;
    [[nodiscard]] FramebufferCache::Attachment toAttachment(Image image, int mipLevel, int layer, int views);
    [[nodiscard]] Gl::Uint getLayeredView(ImageRecord& record, int mipLevel, int layer);
    [[nodiscard]] Gl::Uint getSingleFramebuffer(Image image, int mipLevel, int layer, std::string_view label);
    [[nodiscard]] StateCache::Raster toRaster(const PipelineDesc& desc) const;
    [[nodiscard]] Pipeline addPipeline(PipelineRecord record, bool background, Pipeline kept);
    void landPipelines();

    void beginFrame();
    void applySurfaceChanges();
    void applyVsync(bool value);
    void waitForFrame(std::size_t slot);
    void bindApplied();
    void selectShader(std::span<const Image> textures);
    void bindUniformBuffers(std::span<const BufferRange> ranges);
    void bindConversions(std::span<const Image> textures);
    void bindStorageBuffers(std::span<const Buffer> bound);
    void flushCopies(std::span<const Buffer> bound);
    void renewUniforms(const BufferRecord& written) noexcept;
    void packBlockRows(Buffer source, std::size_t offset, std::size_t rowPitch, std::size_t rowBytes, int rows);
    void bindStorageImages(std::span<const StorageImage> bound);
    void bindUnits(std::span<const Image> textures, std::span<const Sampler> bound);
    [[nodiscard]] const BufferRules::Description* findBuffer(Buffer buffer) const noexcept;
    [[nodiscard]] const SamplerRules::Description* findSampler(Sampler sampler) const noexcept;
    [[nodiscard]] Drawable* findDrawable(int number) noexcept;
    [[nodiscard]] Drawable& requireDrawable(int number);
    void makeDrawableCurrent(int number, GlContext& drawable);
    void scaleDrawable(std::unique_ptr<ScaledDrawable>& scaled, const Surface::Size& size);
    void presentDrawable(int number, GlContext& drawable, ScaledDrawable* scaled);
    void leaveDrawable(int next);
    void presentCurrentDrawable();
    void configureWindowFrames();
    void endFrames() noexcept;
    void collectQueries(std::size_t slot);
    [[nodiscard]] bool presentsWithWindow();
    [[nodiscard]] bool acquireWindowFrame();
    void endWindowFrame() noexcept;
    [[nodiscard]] const ImageRules::Description* findImage(Image image) const noexcept;
    [[nodiscard]] bool isShownByItsOwner(const ColorAttachment& color) const noexcept;
    void recordPass(const PassDesc& desc, const PassRules::Extent& extent);
    void applyPassDefaults();
    [[nodiscard]] NativeScope describeNativePass() const;
    void beginSwapchainPass(const PassDesc& desc);
    void beginOffscreenPass(const PassDesc& desc, const PassRules::Extent& extent);
    void keepLayersApart();
    void clearUnneededContents();
    void loadAttachments();
    void clearByDrawing();
    [[nodiscard]] bool isClearedByDrawing(const ColorAttachment& color);
    [[nodiscard]] bool isDepthStencilClearedByDrawing();
    [[nodiscard]] static bool isLayered(Gl::Enum target) noexcept;
    [[nodiscard]] bool isLayerDrawnInto(Gl::Enum target, int layer, int views) const noexcept;
    void resolveAttachments();
    void discardAttachments();
    void checkLost();
    void takeFailure();
    [[nodiscard]] bool queryContextLoss() const noexcept;

    std::shared_ptr<Context> context;
    Gl& gl;
    StateCache& state;
    Api api = Api::OpenGl;
    // The shader language of the programs, which reads storage buffers on a context whose stages read enough of them.
    Language language = Language::Glsl300es;
    GlContext* surfaceContext = nullptr;
    // Whether the options asked for the colors of Display P3, and the sentence of the context of the window that says why it does not show them, empty where it does.
    bool displayP3Asked = false;
    std::string displayP3Missing;
    Surface::Size surfaceSize;
    std::optional<Surface::Size> nextSurfaceSize;
    std::optional<bool> nextVsync;
    WindowSamples windowSamples;
    int surfaceSamples = 1;
    std::unique_ptr<ScaledDrawable> surfaceScaled;
    bool surfaceAttached = false;
    bool surfaceVsync = true;
    bool surfaceTransparent = false;

    // The frames of the window that present with its transactions, where the platform hands them, the buffer that the frame draws into, whether the frame asked for one and found none, and whether the frame moves native views.
    std::unique_ptr<WindowFrames> windowFrames;

    // The buffers of the platform that the video frames of producers arrive in, the releases of the frames that the device let go of with the index of the frame that read them last, which run once the GPU finished that frame, and how many frames of those buffers the images of the device hold.
    std::unique_ptr<HardwareBuffers> frameBuffers;
    std::vector<std::pair<std::size_t, FrameHold>> endedFrames;
    std::size_t heldFrames = 0;
    std::optional<std::uint32_t> windowFrame;
    bool windowFrameAsked = false;
    bool windowFrameMissing = false;
    bool withWindow = false;

    // The drawables of the surfaces beyond the window at their numbers less one, with an empty place for a surface that went away, and the surface whose drawable is current.
    std::vector<Drawable> drawables;
    int currentSurface = 0;
    std::string adapterName;
    Capabilities capabilities;
    bool noFloatFiltering = false;
    // Whether samplers filter anisotropically where the context can, which the driver issues turn off for a driver whose anisotropic filtering ignores the slopes of a lookup.
    bool anisotropic = true;
    // Whether a draw that writes no color keeps the depth that its fragment stage writes, which the driver issues turn off for a driver that skips that stage.
    bool colorlessFragmentDepth = true;
    bool depthReadsBesideComparisons = true;
    bool largeComputePrograms = true;
    // Whether each pass ends with a flush, which the driver issues ask of a driver that drops passes otherwise.
    bool flushEachPass = false;
    // Whether textures of 32-bit float depth take a stencil plane, which the driver issues ask of a driver whose lookups read 32-bit float depth in other places than its draws write it.
    bool floatDepthWithStencil = false;
    // Whether a pass draws depth into a layer after the first, which the driver issues forbid on a driver whose draws into such a layer land in another one.
    bool depthLayers = true;
    DebugOutput debug;
    GpuTimer timer;
    std::unique_ptr<UploadRing> ring;
    UniformRing uniformRing;
    FramebufferCache framebuffers;
    // Whether a pass clears its attachments at a later layer of an array, a cube array or a volume by drawing, which the driver issues ask of a driver whose clears reach only the first layer.
    bool laterLayersByDrawing = false;
    // Whether a pass resolves into such a layer by drawing, which the driver issues ask of a driver whose blits reach only the first layer.
    bool laterBlitsByDrawing = false;
    // Whether a dispatch that writes a buffer flushes the copies that read it first, which the driver issues ask of a driver that runs the dispatch before them, and the number of the group of copies since the last such flush.
    bool copiesFlushBeforeCompute = false;
    std::uint64_t copies = 1;
    // Whether a write to a uniform buffer binds its ranges again, which the driver issues ask of a driver whose dispatches keep the bytes from before the write.
    bool writtenUniformsBindAgain = false;
    // Whether a pass clears the attachments whose contents it does not need instead of invalidating them, which the driver issues ask of a driver that loses the pass after such an invalidate.
    bool unneededContentsClear = false;
    // Whether the compressed formats take blocks from a buffer, which the driver issues forbid on a driver that drops some of them.
    bool blockCopies = true;
    // Whether a pass clears a layer of an array, a cube array or a volume whose contents it does not need and keeps one that it would discard, which the driver issues ask of a driver whose invalidates lose every layer of the mip level.
    bool layersInvalidatedTogether = false;
    // Whether a pass of several views attaches the later layers of an array through a view that starts at its layer, which the driver issues ask of a driver that loses the first view there.
    bool firstViewsLost = false;
    Gl::Enum indexReadUsage = Gl::kStreamRead;
    // Whether a pass clears its multisampled attachments by drawing, which the driver issues ask of a driver whose clears reach only one sample.
    bool samplesClearedByDrawing = false;
    // The clear by drawing, which the device makes only for a driver whose issues ask for it.
    std::unique_ptr<DrawnClear> drawnClear;
    // The resolve by drawing into a later layer, which the device makes only for a driver whose issues ask for it.
    std::unique_ptr<DrawnResolve> drawnResolve;
    Gl::Uint uploadVertexArray = 0;
    // The rows of blocks of the last copy into a layer, one right after the other, which the first such copy makes.
    Gl::Uint packedBlocks = 0;

    HandleTable<BufferRecord> buffers{"buffer"};
    HandleTable<ImageRecord> images{"image"};
    HandleTable<SamplerRecord> samplers{"sampler"};
    HandleTable<ProgramRecord> programs{"program"};
    HandleTable<PipelineRecord> pipelines{"pipeline"};
    HandleTable<QuerySetRecord> querySets{"query set"};

    // The pipelines whose programs the driver still compiles, which the start of a pass asks after.
    std::vector<std::uint64_t> compilingPipelines;

    std::array<Gl::Sync, kFramesInFlight> frameFences{};
    std::size_t frameIndex = 0;
    bool frameStarted = false;
    bool drewSwapchain = false;
    bool presentedSwapchain = false;

    // Whether a frame presented a drawable since the platform last waited for the display.
    bool presentedSinceWait = false;
    FrameRules rules;
    RecordedBundles bundles;
    PassState pass;
#if defined(__EMSCRIPTEN__)
    FrameCapture capture{nullptr, kMissingWebCaptureTool};
    // The context that the device was made on, which it asks for its loss, since the end of another device of the page leaves no context current and Emscripten answers for none that it is lost.
    EMSCRIPTEN_WEBGL_CONTEXT_HANDLE canvasContext = emscripten_webgl_get_current_context();
#else
    // The captures of RenderDoc when RenderDoc launched the app, which names an OpenGL device by its context, so a capture covers every context of the app.
    FrameCapture capture{renderdoc::Capturer::find(nullptr), renderdoc::Capturer::kMissing};
#endif
    // The pipeline that the open pass or compute pass applied.
    PipelineRecord* applied = nullptr;
    // The program of the applied pipeline that reads the frames of the bindings, whose video lies in external textures.
    ShaderProgram* appliedShader = nullptr;
    int indexOffset = 0;

    // The texture and the sampler of each unit that the bindings of the applied pipeline name.
    struct DrawUnit {
        Gl::Enum target = Gl::kTexture2d;
        Gl::Uint texture = 0;
        Gl::Uint sampler = 0;
    };

    std::array<DrawUnit, StateCache::kMaxUnits> drawUnits{};
    std::size_t appliedUnits = 0;

    // The pixels of the textures and of the dynamic images whose red and blue the device swaps before it uploads them.
    std::vector<std::byte> staging;
};

} // namespace haylen::gpu::opengl
