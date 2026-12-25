#pragma once

#include <webgpu/webgpu.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#include "gpu/BufferRules.hpp"
#include "gpu/FrameCapture.hpp"
#include "gpu/FrameHold.hpp"
#include "gpu/FrameRules.hpp"
#include "gpu/HandleTable.hpp"
#include "gpu/ImageInfo.hpp"
#include "gpu/ImageRules.hpp"
#include "gpu/PassRules.hpp"
#include "gpu/PipelineRules.hpp"
#include "gpu/PipelineTally.hpp"
#include "gpu/ProgramSlots.hpp"
#include "gpu/RecordedBundles.hpp"
#include "gpu/RetireQueue.hpp"
#include "gpu/SamplerRules.hpp"
#include "gpu/WindowSamples.hpp"
#include "gpu/webgpu/BindGroupCache.hpp"
#include "gpu/webgpu/Connection.hpp"
#include "gpu/webgpu/DrawEncoder.hpp"
#include "gpu/webgpu/GpuTimer.hpp"
#include "gpu/webgpu/MipmapGenerator.hpp"
#include "gpu/webgpu/OcclusionQueries.hpp"
#include "gpu/webgpu/StageConstants.hpp"
#include "gpu/webgpu/Swapchain.hpp"
#include "gpu/webgpu/UploadRing.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/Devices.hpp"
#include "haylen/gpu/Surface.hpp"

namespace haylen::gpu::webgpu {

// The device of WebGPU, which draws through the WebGPU C API of the browser into the canvas of the page. The uniform blocks of a program live in bind group 0 with dynamic offsets into the uniform ring or into the uniform buffers that the bindings name, and its textures and samplers in bind group 1, whose groups the device keeps by what they hold. Queue writes carry images and the contents of stream buffers to the GPU in the order of the frames, the writes into dynamic buffers and the copies between buffers are copies of the command encoder of the frame between its passes, and WebGPU frees a destroyed object only once the GPU finished the frames that use it, so the device hands what is destroyed to WebGPU once the frame that may still record it is submitted. The views of images are texture views of WebGPU, which WebGPU tracks by subresource, so a pass samples mip levels and layers of an image that it does not draw into, and the device generates mip levels with the draws of `MipmapGenerator`, since WebGPU has no generation of its own.
class Device final : public gpu::Device {
  public:
    // Creates the device on the connection that `Devices::prepare` made ready, drawing into the canvas of the surface, or offscreen when there is none. Throws `std::runtime_error` with the reason when WebGPU cannot start, so the platform tries the next graphics API. The adapter followed the options when `Devices::prepare` requested it, and WebGPU validates every call and the device labels every object in every build.
    [[nodiscard]] static std::unique_ptr<gpu::Device> create(const std::optional<Surface>& surface, const DeviceOptions& options);

    // Requests the adapter and the device that the options ask for, which the browser hands over in a later turn of the event loop, and returns whether `create` can run now.
    [[nodiscard]] static bool prepare(const DeviceOptions& options);

    Device(std::unique_ptr<Connection> owned, const std::optional<Surface>& surface, bool extended, bool wideGamut);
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

    // WebGPU tells a page nothing of when the browser shows a frame, so the device knows no age of the input.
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
    [[nodiscard]] TileLayout getTileLayout(const ImageDesc& desc) const override;
    [[nodiscard]] TilePool makeTilePool(const TilePoolDesc& desc) override;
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
    void destroy(TilePool pool) noexcept override;

    void writeBuffer(Buffer buffer, std::size_t offset, std::span<const std::byte> data) override;
    void copyBuffer(Buffer source, std::size_t sourceOffset, Buffer destination, std::size_t destinationOffset, std::size_t size) override;
    void copyBlocks(Buffer source, std::size_t offset, Image destination, int mipLevel, int layer) override;
    void bindTiles(std::span<const TileBinding> bindings) override;
    void writeImages(std::span<const ImageWrite> writes) override;
    void generateMipmaps(Image image) override;

    void beginPass(const PassDesc& desc) override;

    [[nodiscard]] int getPassTurns() const noexcept override {
        return 0;
    }

    void applyViewport(const math::Rect2D& pixels) override;
    void applyScissor(const math::Rect2D& pixels) override;
    void applyPipeline(Pipeline pipeline) override;
    void applyBindings(const Bindings& value) override;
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

    // The animation frames of the browser pace the page, which the platform plays the frames at.
    [[nodiscard]] bool paceWindow(int framesPerSecond, std::function<void()> due) override;

    // Releases the chunks of the uniform ring and of the uploads that the last frame did not reach, with the bind groups of the uniform ring. The browser holds every other upload and frees each object that the device releases, so the rings are all that the device keeps for later.
    void trim() override;
    void resizeSurface(const Surface::Size& size) override;
    void setVsync(bool value) override;
    void detachSurface() override;
    void attachSurface(const Surface& surface) override;
    [[nodiscard]] int addSurface(const Surface& surface) override;
    void resizeSurface(int surface, const Surface::Size& size) override;
    void removeSurface(int surface) override;

    [[nodiscard]] std::unique_ptr<Readback> readImage(Image image, int width, int height, ReadbackLayout layout) override;
    [[nodiscard]] std::unique_ptr<Readback> readBuffer(Buffer buffer, std::size_t offset, std::size_t size) override;

    [[nodiscard]] CaptureSupport getCaptureSupport() const override;
    [[nodiscard]] DynamicRange getDynamicRange() const override;
    [[nodiscard]] Gamut getGamut() const override;
    void beginCapture(const std::filesystem::path& path) override;
    [[nodiscard]] std::filesystem::path endCapture() override;

  private:
    // The alignment of the rows of a copy from a texture into a buffer.
    static constexpr std::size_t kReadbackRowAlignment = 256;

    // WebGPU copies between buffers from offsets that are multiples of this many bytes.
    static constexpr std::uint32_t kCopyAlignment = 4;

    // The frames that the GPU may still run when the platform plays the next one, as on the other devices.
    static constexpr std::uint64_t kFramesInFlight = 2;

    static constexpr std::string_view kMissingCaptureTool = "Browsers give a page no capture tool for WebGPU, so the engine cannot capture its frames. Capture them on a desktop, where RenderDoc captures Vulkan and Direct3D and Metal captures its own.";

    struct BufferRecord {
        WGPUBuffer buffer = nullptr;
        BufferRules::Description description{};
    };

    // The texture of an image, the view that draws sample it through, the views that passes draw into it through, by mip level and layer, the views of each mip level of a storage image that dispatches write through, made when one first binds it, the views made of it, which go with it, and the sources of its smaller mip levels once it generated them. A view has no texture of its own and samples through its view alone.
    struct ImageRecord {
        WGPUTexture texture = nullptr;
        WGPUTextureView sampled = nullptr;
        std::vector<std::pair<std::uint32_t, WGPUTextureView>> attachments{};
        std::vector<WGPUTextureView> storageViews{};
        std::vector<std::uint64_t> views{};
        std::vector<MipmapGenerator::Source> mipmapSources{};
        ImageRules::Description description{};
        // The external texture of a frame of a producer, with the release of the frame, which runs once the frame that last sampled it is submitted.
        WGPUExternalTexture external = nullptr;
        FrameHold frame{};
    };

    struct SamplerRecord {
        WGPUSampler sampler = nullptr;
        SamplerRules::Description description{};
    };

    // The buffer that each block of a group of bind group 0 reads, in the order of the blocks of its layout: a uniform buffer by its id, or the chunk of the uniform ring where the id is zero. A group whose blocks all read uniform buffers names the first chunk, since it reads none.
    struct BlockGroupKey {
        std::uint32_t chunk = 0;
        std::array<std::uint64_t, kMaxBlocks> buffers{};

        friend auto operator<=>(const BlockGroupKey&, const BlockGroupKey&) = default;
    };

    // The uniform blocks that the programs of one layout of bind group 0 hold, by binding number and size, with the bind groups of the buffers they read.
    struct BlockLayout {
        WGPUBindGroupLayout layout = nullptr;
        std::vector<std::pair<std::uint32_t, std::uint32_t>> blocks;
        std::map<BlockGroupKey, WGPUBindGroup> groups;
    };

    // A shader module made from one source text, which the programs that run it share, with the ids of the overrides it declares as bits.
    struct ShaderModule {
        WGPUShaderModule module = nullptr;
        std::uint64_t overrides = 0;
        int programs = 0;
    };

    // A program keeps its uniform blocks in the order of their binding numbers, which is the order of their dynamic offsets. A render program runs a vertex and a fragment module, and a compute program a compute module alone.
    struct ProgramRecord {
        const std::string* vertexSource = nullptr;
        const std::string* fragmentSource = nullptr;
        const std::string* computeSource = nullptr;
        WGPUShaderModule vertex = nullptr;
        WGPUShaderModule fragment = nullptr;
        WGPUShaderModule compute = nullptr;
        std::string vertexEntry;
        std::string fragmentEntry;
        std::string computeEntry;
        BlockLayout* blocks = nullptr;
        WGPUBindGroupLayout images = nullptr;
        WGPUPipelineLayout layout = nullptr;
        std::array<int, kMaxBlocks> blockSlots{};
        std::uint32_t blockCount = 0;
        std::vector<StorageBinding> storageBuffers;
        std::vector<StorageImageBinding> storageImages;
        std::vector<TextureBinding> textures;
        std::vector<SamplerBinding> samplers;
        // The specialization constants of the program that the module of each stage declares, which its pipelines set to true.
        std::uint64_t vertexConstants = 0;
        std::uint64_t fragmentConstants = 0;
        std::uint64_t computeConstants = 0;
        ProgramSlots::Description slots{};
        // The pipelines made from the program that live.
        int pipelines = 0;
        bool destroyed = false;
    };

    // What a pipeline of the swapchain is made from, kept so that a surface of another format or sample count makes it again.
    struct SwapchainPipeline {
        Program program;
        std::vector<VertexBufferLayout> buffers;
        std::vector<VertexAttribute> attributes;
        Primitive primitive = Primitive::Triangles;
        IndexType indexType = IndexType::None;
        std::vector<ColorTarget> colors;
        DepthStencil depthStencil;
        CullMode cullMode = CullMode::None;
        FrontFace frontFace = FrontFace::CounterClockwise;
        bool alphaToCoverage = false;
        std::string label;

        [[nodiscard]] static SwapchainPipeline from(const PipelineDesc& desc);
        [[nodiscard]] PipelineDesc describe() const noexcept;
    };

    // A render pipeline, or a compute pipeline, which a compute pass alone applies.
    struct PipelineRecord {
        WGPURenderPipeline pipeline = nullptr;
        WGPUComputePipeline computePipeline = nullptr;
        std::uint64_t program = 0;
        WGPUIndexFormat indexFormat = WGPUIndexFormat_Undefined;
        PipelineRules::Description description{};
        std::optional<SwapchainPipeline> swapchain{};
        PipelineState progress = PipelineState::Ready;
    };

    // The descriptor of a render pipeline with the states it points at, which stays in place while WebGPU reads it.
    struct PipelineDescriptor {
        std::array<std::vector<WGPUVertexAttribute>, kMaxVertexBuffers> attributes;
        std::array<WGPUVertexBufferLayout, kMaxVertexBuffers> layouts{};
        std::array<WGPUBlendState, kMaxColorTargets> blends{};
        std::array<WGPUColorTargetState, kMaxColorTargets> targets{};
        WGPUDepthStencilState depthStencil = WGPU_DEPTH_STENCIL_STATE_INIT;
        StageConstants vertexConstants;
        StageConstants fragmentConstants;
        WGPUFragmentState fragment = WGPU_FRAGMENT_STATE_INIT;
        WGPURenderPipelineDescriptor descriptor = WGPU_RENDER_PIPELINE_DESCRIPTOR_INIT;

        PipelineDescriptor() = default;
        PipelineDescriptor(const PipelineDescriptor&) = delete;
        PipelineDescriptor& operator=(const PipelineDescriptor&) = delete;
    };

    // A pipeline that the browser compiled in the background, or the error of its compilation, which waits for the next pass or the end of the frame of its device to reach its record. The one of a dispatch holds its compute pipeline alone.
    struct CompiledPipeline {
        std::uint64_t id = 0;
        WGPURenderPipeline pipeline = nullptr;
        WGPUComputePipeline computePipeline = nullptr;
        bool compiled = false;
        std::string error{};
    };

    // What the callback of a compilation needs, which outlives its device: where the pipeline lands while the device lives, and its record there.
    struct Compilation {
        std::weak_ptr<std::vector<CompiledPipeline>> landing;
        std::uint64_t id = 0;

        // Hands the pipeline to the device, or answers `false` once the device went away.
        [[nodiscard]] bool land(CompiledPipeline made, WGPUCreatePipelineAsyncStatus status, WGPUStringView message) const;
    };

    // The bytes of the uniform block at a bind slot in the uniform ring, which a slot the frame did not fill leaves empty.
    struct UniformBlock {
        std::uint32_t chunk = 0;
        std::uint32_t offset = 0;
        std::uint32_t size = 0;
    };

    // An object that WebGPU destroys or forgets once the frame that may still record it is submitted.
    struct Retired {
        enum class Kind : std::uint8_t {
            Buffer,
            Texture,
            TextureView,
            Sampler,
            Pipeline,
            ComputePipeline,
            ShaderModule,
            Bundle,
            ExternalTexture,
        };

        Kind kind = Kind::Buffer;
        void* handle = nullptr;
    };

    // What the pass encoder holds, so that state it already holds is never sent again.
    struct BoundState {
        WGPURenderPipeline pipeline = nullptr;
        std::array<WGPUBuffer, kMaxVertexBuffers> vertexBuffers{};
        std::array<int, kMaxVertexBuffers> vertexOffsets{};
        WGPUBuffer indexBuffer = nullptr;
        int indexOffset = 0;
        WGPUIndexFormat indexFormat = WGPUIndexFormat_Undefined;
        WGPUBindGroup blockGroup = nullptr;
        std::array<std::uint32_t, kMaxBlocks> blockOffsets{};
        WGPUBindGroup imageGroup = nullptr;
    };

    // The render bundle of a bundle with the samples of the canvases that it was encoded for, which a bundle of the swapchain draws with.
    struct EncodedBundle {
        WGPURenderBundle bundle = nullptr;
        int samples = 1;
    };

    // The rules of each call of a bundle, which a pass that runs the bundle checks.
    struct BundleChecks {
        Device& device;

        void operator()(Pipeline pipeline) const;
        void operator()(const Bindings& value) const;
        void operator()(const RecordedBundles::Draw& draw) const;
        void operator()(const IndirectDraws& indirect) const;
    };

    // The commands of each call of a bundle, which its render bundle encoder records.
    struct BundleCommands {
        Device& device;

        void operator()(Pipeline pipeline) const;
        void operator()(const Bindings& value) const;
        void operator()(const RecordedBundles::Draw& draw) const;
        void operator()(const IndirectDraws& indirect) const;
    };

    [[nodiscard]] static Capabilities describeCapabilities(const Connection& connection);
    [[nodiscard]] static bool hasCompression(const Connection& connection, ImageInfo::Compression compression) noexcept;
    [[nodiscard]] static std::uint64_t alignTo(std::uint64_t value, std::uint64_t alignment) noexcept;

    void writeLevel(WGPUTexture texture, int level, int width, int height, int depth, PixelFormat format, std::span<const std::byte> pixels);
    [[nodiscard]] WGPUTextureView getAttachmentView(ImageRecord& image, int mipLevel, int layer);
    [[nodiscard]] WGPUShaderModule acquireModule(std::string_view source, std::string_view label, const std::string*& key);
    void releaseModule(const std::string* key) noexcept;
    [[nodiscard]] BlockLayout& getBlockLayout(std::span<const BlockBinding> blocks);
    [[nodiscard]] WGPUBindGroupLayout getImageLayout(const ProgramDesc& desc);
    [[nodiscard]] static std::uint32_t getFrameTextures(const ProgramDesc& desc) noexcept;
    [[nodiscard]] WGPUShaderModule takeModule(std::string_view source, std::string_view label, const std::string*& key);
    void releaseProgramModule(WGPUShaderModule module, const std::string* key) noexcept;
    void releaseProgram(std::uint64_t program) noexcept;
    void forgetProgramUse(std::uint64_t program) noexcept;
    [[nodiscard]] WGPUTextureView getStorageView(ImageRecord& image, int mipLevel);
    [[nodiscard]] const BufferRules::Description* findBuffer(Buffer buffer) const noexcept;
    [[nodiscard]] const SamplerRules::Description* findSampler(Sampler sampler) const noexcept;
    [[nodiscard]] WGPUPipelineLayout getPipelineLayout(WGPUBindGroupLayout blocks, WGPUBindGroupLayout images);
    [[nodiscard]] WGPUBindGroup getBlockGroup(BlockLayout& layout, const BlockGroupKey& key);
    template <typename Matches> void releaseBlockGroups(Matches&& matches) noexcept;
    [[nodiscard]] WGPUBindGroup makeImageGroup(const ProgramRecord& program, const BindGroupCache::Key& key);
    void describePipeline(const PipelineDesc& desc, PipelineDescriptor& described) const;
    [[nodiscard]] WGPURenderPipeline createPipeline(const PipelineDesc& desc);
    void compilePipeline(const PipelineDesc& desc, std::uint64_t id);
    static void receivePipeline(WGPUCreatePipelineAsyncStatus status, WGPURenderPipeline pipeline, WGPUStringView message, void* first, void* second);
    static void receiveComputePipeline(WGPUCreatePipelineAsyncStatus status, WGPUComputePipeline pipeline, WGPUStringView message, void* first, void* second);
    void landPipelines();
    void rebuildSwapchainPipelines();

    void openEncoder();
    void writeStream(const BufferRecord& record, std::size_t offset, std::span<const std::byte> data);
    void writeDynamic(const BufferRecord& record, std::size_t offset, std::span<const std::byte> data);
    void beginSwapchainPass(const PassDesc& desc);
    [[nodiscard]] Swapchain& requireSwapchain(int surface);
    [[nodiscard]] std::unique_ptr<Swapchain>& requireAddedSurface(int surface);
    void beginOffscreenPass(const PassDesc& desc, const PassRules::Extent& extent);
    [[nodiscard]] const ImageRules::Description* findImage(Image image) const noexcept;
    void carryUniforms() noexcept;
    [[nodiscard]] static std::uint32_t getBufferBlocks(const ProgramRecord& program, const Bindings& value) noexcept;
    void checkPipeline(Pipeline pipeline);
    void encodePipeline(Pipeline pipeline);
    void checkBindings(const Bindings& value);
    void encodeBindings(const Bindings& value);
    void encodeDraw(int first, int count, int instances);
    void checkDrawIndirect(const IndirectDraws& indirect);
    void encodeDrawIndirect(const IndirectDraws& indirect);
    void checkBundle(const RecordedBundles::Bundle& recorded);
    [[nodiscard]] WGPURenderBundle encodeBundle(const RecordedBundles::Bundle& recorded);
    void bindBlocks(const ProgramRecord& program);
    void bindImages(const ProgramRecord& program);
    void bindIndexBuffer(WGPUIndexFormat format);
    void retire(Retired::Kind kind, void* handle) noexcept;
    void releaseRetired() noexcept;
    static void destroyRetired(const Retired& object) noexcept;
    void countFinishedWork();
    static void receiveFinishedWork(WGPUQueueWorkDoneStatus status, WGPUStringView message, void* first, void* second);
    void releaseImage(ImageRecord& image) noexcept;

    std::unique_ptr<Connection> connection;
    WGPUDevice device;
    WGPUQueue queue;
    Capabilities capabilities;
    std::unique_ptr<Swapchain> swapchain;

    // The canvases beyond the window, at their surface numbers less one, with an empty place for a surface that went away.
    std::vector<std::unique_ptr<Swapchain>> surfaces;
    // The format of every canvas, half floats for a device of extended range and otherwise the one that the browser prefers for the whole page, and the samples of the canvas of the window, which every canvas draws with.
    const bool extendedRange;
    const bool displayP3;
    const PixelFormat swapchainFormat;
    WindowSamples windowSamples;
    int swapchainSamples = 1;
    UploadRing uniformRing;
    UploadRing uploads;
    std::unique_ptr<GpuTimer> timer;
    std::uint64_t submittedFrames = 0;
    const std::uintptr_t generation = ++lastGeneration;

    // The page runs one WebGPU device of the engine at a time, and the callbacks of the queue count the frames whose work it finished for the device of their generation alone, since a callback may run after its device went away.
    static std::uintptr_t lastGeneration;
    static std::uintptr_t countedGeneration;
    static std::uint64_t finishedFrames;
    BindGroupCache imageGroups;
    MipmapGenerator mipmaps;

    HandleTable<BufferRecord> buffers{"buffer"};
    HandleTable<ImageRecord> images{"image"};
    HandleTable<SamplerRecord> samplers{"sampler"};
    HandleTable<ProgramRecord> programs{"program"};
    HandleTable<PipelineRecord> pipelines{"pipeline"};
    HandleTable<std::unique_ptr<OcclusionQueries>> querySets{"query set"};
    // The sets that a destroy took out while the frame records, which go once its commands are submitted, with room kept for every set.
    std::vector<std::unique_ptr<OcclusionQueries>> endedQueries;
    PipelineTally tally;
    // The pipelines that the browser compiled in the background since the last pass, which their callbacks reach only while the device lives.
    std::shared_ptr<std::vector<CompiledPipeline>> compiledPipelines = std::make_shared<std::vector<CompiledPipeline>>();
    std::unordered_map<std::string, ShaderModule> modules;
    std::map<std::vector<std::uint64_t>, std::unique_ptr<BlockLayout>> blockLayouts;
    std::map<std::vector<std::uint64_t>, WGPUBindGroupLayout> imageLayouts;
    std::map<std::pair<WGPUBindGroupLayout, WGPUBindGroupLayout>, WGPUPipelineLayout> pipelineLayouts;
    // The objects that wait for the submit of their frame, with room for every handle that the device made and a destroy retires later.
    RetireQueue<Retired> retired;

    // The releases of the frames of producers whose images went, which run once the commands of the frame that last sampled them are submitted, with room kept for every frame that an image holds.
    std::vector<FrameHold> endedFrames;
    std::size_t heldFrames = 0;
    std::vector<std::byte> padded;

    // The order of the calls of the frame, the captures that a page never takes, the encoder of the pass that records, which a swapchain pass of a frame without a canvas to draw into leaves empty, and the encoder that its draws or the draws of a bundle record into.
    FrameRules rules;
    FrameCapture capture{nullptr, kMissingCaptureTool};
    WGPUCommandEncoder encoder = nullptr;
    WGPURenderPassEncoder pass = nullptr;
    DrawEncoder draws;

    // The calls of the bundles, which every pass that runs one checks, and the render bundles that WebGPU encoded from them.
    RecordedBundles bundles;
    std::unordered_map<std::uint64_t, EncodedBundle> renderBundles;
    WGPUComputePassEncoder computePass = nullptr;
    int passWidth = 0;
    int passHeight = 0;
    // The formats and the samples of the pass that is open, which a native scope inside it hands over.
    NativeScope nativePass{};
    std::uint64_t currentPipeline = 0;
    Bindings bindings;
    std::array<UniformBlock, kMaxBlocks> uniforms{};
    // The blocks that the uniform buffers of the bindings feed, by bind slot, while the others read what `applyUniforms` gave them.
    std::uint32_t bufferBlocks = 0;
    bool blocksDirty = true;
    bool imagesDirty = true;
    BoundState bound;
    std::uint64_t frame = 0;
};

} // namespace haylen::gpu::webgpu
