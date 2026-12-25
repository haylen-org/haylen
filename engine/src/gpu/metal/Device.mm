#include "gpu/metal/Device.hpp"

#import <CoreVideo/CoreVideo.h>
#import <Metal/Metal.h>
#import <QuartzCore/CABase.h>
#import <QuartzCore/CAMetalLayer.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <format>
#include <limits>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "gpu/BufferRules.hpp"
#include "gpu/FrameCapture.hpp"
#include "gpu/FrameConversion.hpp"
#include "gpu/FrameHold.hpp"
#include "gpu/FrameRules.hpp"
#include "gpu/HandleTable.hpp"
#include "gpu/ImageInfo.hpp"
#include "gpu/ImageRules.hpp"
#include "gpu/MappedReadback.hpp"
#include "gpu/PassRules.hpp"
#include "gpu/PipelineRules.hpp"
#include "gpu/PipelineTally.hpp"
#include "gpu/ProgramSlots.hpp"
#include "gpu/QueryResults.hpp"
#include "gpu/RecordedBundles.hpp"
#include "gpu/RetireQueue.hpp"
#include "gpu/SamplerRules.hpp"
#include "gpu/SparseTiles.hpp"
#include "gpu/SurfaceRules.hpp"
#include "gpu/WindowSamples.hpp"
#include "gpu/metal/Capturer.hpp"
#include "gpu/metal/EncoderState.hpp"
#include "gpu/metal/Formats.hpp"
#import "gpu/metal/HaylenFrameHold.h"
#include "gpu/metal/LibraryCache.hpp"
#include "gpu/metal/PassCounters.hpp"
#include "gpu/metal/Staging.hpp"
#include "gpu/metal/Swapchain.hpp"
#include "gpu/metal/UploadMemory.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/gpu/ContractError.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::gpu::metal {

// The Metal objects of the device and the state of the frame and the pass that record.
struct Device::Native {
    // Uniform blocks take the buffer indices from 0 of each stage and storage buffers the ones after the blocks of their stage, so vertex buffers take the ones after the most of both.
    static constexpr NSUInteger kFirstVertexBuffer = kMaxBlocks + kMaxStorageBuffers;

    // The vertex buffer index where the programs of several views read the first view and the count of views, which the shader compiler gives them.
    static constexpr NSUInteger kViewMaskBuffer = 24;

    // Every region of a stream buffer starts at a multiple of this many bytes, which every Metal GPU accepts as the offset of a vertex buffer and `kUniformBufferAlignment` asks of a uniform buffer.
    static constexpr std::size_t kRegionAlignment = 256;

    // The bytes of a write into a dynamic buffer start in the upload arena at a multiple of this many bytes, which blits between buffers ask of their offsets on macOS.
    static constexpr std::size_t kCopyAlignment = 4;

    static constexpr std::size_t kUploadChunkSize = 256 * 1024;

    // The entries of the texture argument table of the Apple2 and Apple3 families.
    static constexpr int kApple2TextureBindings = 31;

    // The id of a debug group pushed into the command buffer, and of one pushed while a pass that records nothing was open.
    static constexpr std::uint32_t kCommandBufferGroup = 0;
    static constexpr std::uint32_t kClosedGroup = UINT32_MAX;

    struct BufferEntry {
        id<MTLBuffer> buffer = nil;
        std::byte* contents = nullptr;
        std::size_t region = 0;
        BufferRules::Description description{};
    };

    // An image that was destroyed while its tiles held memory, which the next binding of the pool takes back.
    struct LeavingImage {
        id<MTLTexture> texture = nil;
        SparseTiles tiles;
    };

    // A sparse heap with how many of its tiles its images hold, which Metal does not tell and past which it leaves a tile without memory in silence. The images hold on to it once the pool itself is destroyed.
    struct TilePoolEntry {
        id<MTLHeap> heap = nil;
        int tiles = 0;
        int bound = 0;
        std::size_t images = 0;
        std::vector<LeavingImage> leaving;
    };

    // An array view of the layers that a pass of several views draws into from a layer of a mip level.
    struct LayeredView {
        int mipLevel = 0;
        int layer = 0;
        id<MTLTexture> texture = nil;
    };

    // An image or a view, whose texture is a texture view of Metal. An image keeps the ids of its views, which go with it, the array views through which the passes of several views draw into its layers, and a storage image of several mip levels a texture view of each level, which a storage image slot writes. An image of an owner outside the device draws into its slice `layer`, with the rate map of its foveation where its owner gives one.
    struct ImageEntry {
        id<MTLTexture> texture = nil;
        ImageRules::Description description{};
        std::vector<std::uint64_t> views;
        int layer = 0;
        id<MTLRasterizationRateMap> rateMap = nil;
        NSArray<id<MTLTexture>>* levels = nil;
        std::vector<LayeredView> layered{};
        HaylenFrameHold* frame = nil;
        id<MTLTexture> chroma = nil;
        std::optional<SparseTiles> tiles{};
        std::shared_ptr<TilePoolEntry> pool{};
    };

    struct BlockSlot {
        bool used = false;
        Stages stages{};
        std::uint32_t size = 0;
        NSUInteger binding = 0;
    };

    struct ResourceSlot {
        std::size_t slot = 0;
        Stage stage = Stage::Fragment;
        NSUInteger binding = 0;
    };

    struct StorageSlot {
        std::size_t slot = 0;
        Stage stage = Stage::Vertex;
        std::uint32_t minimum = 0;
        NSUInteger binding = 0;
    };

    // A stream frame of a program by the slot of its texture, with the texture index of its chroma and the slot of its conversion block, which the device binds for the image at that slot.
    struct FrameSlot {
        std::size_t texture = 0;
        Stage stage = Stage::Fragment;
        NSUInteger chroma = 0;
        std::size_t conversion = 0;
    };

    // Where the stages of a program read what the bindings name, and the size of the workgroups of a compute program, which its pipelines share and keep past its end.
    struct ProgramBindings {
        MTLSize workgroup = MTLSizeMake(1, 1, 1);
        std::array<BlockSlot, kMaxBlocks> blocks{};
        std::vector<StorageSlot> storageBuffers;
        std::vector<ResourceSlot> textures;
        std::vector<ResourceSlot> samplers;
        std::vector<ResourceSlot> storageImages;
        std::vector<FrameSlot> frames;
    };

    // A render program with the functions of its vertex and fragment stages, or a compute program with the function of its compute stage.
    struct ProgramEntry {
        id<MTLLibrary> vertexLibrary = nil;
        id<MTLLibrary> fragmentLibrary = nil;
        id<MTLLibrary> computeLibrary = nil;
        id<MTLFunction> vertex = nil;
        id<MTLFunction> fragment = nil;
        id<MTLFunction> compute = nil;
        std::shared_ptr<const ProgramBindings> bindings;
        ProgramSlots::Description slots{};
    };

    struct SamplerEntry {
        id<MTLSamplerState> state = nil;
        SamplerRules::Description description{};
    };

    struct PipelineEntry {
        id<MTLRenderPipelineState> state = nil;
        id<MTLComputePipelineState> computeState = nil;
        id<MTLDepthStencilState> depthStencil = nil;
        std::shared_ptr<const ProgramBindings> program;
        MTLPrimitiveType primitive = MTLPrimitiveTypeTriangle;
        MTLIndexType indexType = MTLIndexTypeUInt16;
        NSUInteger indexSize = 0;
        MTLCullMode cull = MTLCullModeNone;
        MTLWinding winding = MTLWindingCounterClockwise;
        float depthBias = 0.0F;
        float depthBiasSlope = 0.0F;
        std::size_t buffers = 0;
        PipelineRules::Description description{};
        PipelineState progress = PipelineState::Ready;
    };

    // The occlusion queries of a set, whose answers the GPU writes into a buffer of each frame in flight.
    struct QuerySetEntry {
        QueryResults results;
        std::array<id<MTLBuffer>, kFramesInFlight> answers{};
    };

    // A pipeline that Metal finished compiling on its own threads, with its state or the reason it failed.
    struct CompiledPipeline {
        std::uint64_t pipeline = 0;
        id<MTLRenderPipelineState> state = nil;
        id<MTLComputePipelineState> computeState = nil;
        std::string label;
        std::string error{};
    };

    // The pipelines that the threads of Metal finished, which the frame thread lands at the start of a pass and at the end of a frame, and which outlive a device whose compilations still run.
    struct Compilations {
        std::mutex mutex;
        std::vector<CompiledPipeline> finished;
    };

    // What draws need from the pipeline that the pass applied, copied so objects made during the pass never move it.
    struct Applied {
        std::shared_ptr<const ProgramBindings> program;
        MTLPrimitiveType primitive = MTLPrimitiveTypeTriangle;
        MTLIndexType indexType = MTLIndexTypeUInt16;
        NSUInteger indexSize = 0;
        std::size_t buffers = 0;
        int views = 1;
    };

    // What the completion handlers of the command buffers report to the frame thread, which outlives a device whose last frames still run.
    struct Signals {
        dispatch_semaphore_t semaphore = dispatch_semaphore_create(kFramesInFlight);
        std::atomic<std::uint64_t> completed = 0;
        std::atomic<double> inputAge = 0.0;
        std::atomic<bool> lost = false;

        // Whether the GPU failed the last frame of each slot, whose samples and answers then tell nothing.
        std::array<std::atomic<bool>, kFramesInFlight> failed{};
        std::mutex mutex;
        std::vector<std::string> errors;
        std::optional<GpuFrameTime> gpuTime;
    };

    // The number of the first frame, since the count of the frames that the GPU finished is 0 before any.
    static constexpr std::uint64_t kFirstFrame = 1;

    Native(id<MTLDevice> metal, int askedSamples, bool extendedRange, bool displayP3, bool debug);

    [[nodiscard]] static Capabilities describe(id<MTLDevice> metal);

    // The samples of a window that asks for a count, which every color format of the swapchains and their depth take alike.
    [[nodiscard]] int chooseSamples(int asked);
    [[nodiscard]] static bool hasTileMemory(id<MTLDevice> metal);
    [[nodiscard]] static NSString* toText(std::string_view text);
    [[nodiscard]] static OSType toPixelBufferFormat(const ExternalFrame& frame) noexcept;

    // The pixel formats of Core Video of each format of `FrameFormat`, in the video range and in the full range.
    static constexpr std::array<std::array<OSType, 2>, 4> kPixelBufferFormats{{
        {kCVPixelFormatType_32RGBA, kCVPixelFormatType_32RGBA},
        {kCVPixelFormatType_32BGRA, kCVPixelFormatType_32BGRA},
        {kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange, kCVPixelFormatType_420YpCbCr8BiPlanarFullRange},
        {kCVPixelFormatType_420YpCbCr10BiPlanarVideoRange, kCVPixelFormatType_420YpCbCr10BiPlanarFullRange},
    }};
    [[nodiscard]] static std::string describeError(id<MTLCommandBuffer> commands);
    [[nodiscard]] static bool isLostError(NSInteger code) noexcept;
    static void complete(Signals& state, id<MTLCommandBuffer> commands, std::uint64_t frame);
    static void reportFailure(Signals& state, id<MTLCommandBuffer> commands, std::string_view work);
    static void receivePipeline(Compilations& landing, CompiledPipeline compiled, NSError* error);

    [[nodiscard]] static NSArray<id<MTLTexture>>* makeLevels(id<MTLTexture> texture);
    [[nodiscard]] id<MTLTexture> getLayeredView(ImageEntry& image, int mipLevel, int layer);

    [[nodiscard]] BufferEntry& requireBuffer(Buffer buffer);
    [[nodiscard]] const BufferRules::Description* findBuffer(Buffer buffer) const noexcept;
    [[nodiscard]] const SamplerRules::Description* findSampler(Sampler sampler) const noexcept;
    [[nodiscard]] const ImageRules::Description* findImage(Image image) const noexcept;
    [[nodiscard]] Swapchain* findSwapchain(int surface) noexcept;
    [[nodiscard]] Swapchain& requireSwapchain(int surface);

    // The number of the last committed frame of a slot, or 0 for a slot that no frame used yet.
    [[nodiscard]] std::uint64_t getLastFrame(std::size_t slot) const noexcept;
    [[nodiscard]] std::unique_ptr<Swapchain>& requireAddedSurface(int surface);
    [[nodiscard]] ImageEntry& requireImage(Image image);
    [[nodiscard]] id<MTLRasterizationRateMap> findRateMap(const PassDesc& desc);
    [[nodiscard]] ProgramEntry& requireProgram(Program program);
    [[nodiscard]] id<MTLBlitCommandEncoder> getTransferBlit();
    [[nodiscard]] id<MTLDepthStencilState> getDepthStencilState(const DepthStencil& desc, bool depth, bool stencil);
    [[nodiscard]] NSUInteger getRegionOffset(const BufferEntry& entry) const noexcept;
    void upload(id<MTLBuffer> target, std::span<const std::byte> data);
    void bindUniformBuffers(const ProgramBindings& program, const Bindings& bound);
    void bindFrames(const ProgramBindings& program, const Bindings& bound);
    void bindBlock(const BlockSlot& block, id<MTLBuffer> buffer, NSUInteger offset);
    [[nodiscard]] MTLTextureDescriptor* describeImage(const ImageDesc& desc) const;
    void releaseLibraries(const ProgramEntry& entry);
    [[nodiscard]] static id<MTLFunction> loadFunction(id<MTLLibrary> library, std::string_view name, std::uint64_t constants, std::string& failure);
    void loadRenderStages(ProgramEntry& entry, const ProgramDesc& desc);
    void loadComputeStage(ProgramEntry& entry, const ProgramDesc& desc);
    [[nodiscard]] id<MTLRenderPipelineState> makePipelineState(MTLRenderPipelineDescriptor* described, std::string_view label);
    void compilePipeline(MTLRenderPipelineDescriptor* described, std::uint64_t pipeline, std::string_view label);
    void compileComputePipeline(id<MTLFunction> function, MTLSize threads, std::uint64_t pipeline, std::string_view label);
    void landPipelines();

    // The sentence that refuses a kernel whose registers leave fewer threads to a threadgroup than its workgroups hold, which cannot run on the GPU, or an empty text.
    [[nodiscard]] static std::string checkWorkgroup(id<MTLComputePipelineState> state, MTLSize threads, std::string_view label);
    [[nodiscard]] static std::string describeFailure(NSError* error);

    [[nodiscard]] id<MTLHeap> makeTileHeap(int tiles) const;
    [[nodiscard]] static TileLayout readLayout(id<MTLTexture> texture, MTLSize tile);
    [[nodiscard]] MTLSize getTileSize(PixelFormat format) const;
    void mapTile(id<MTLResourceStateCommandEncoder> mapping, id<MTLTexture> texture, int mipLevel, int x, int y, bool bound) const;
    void takeBack(id<MTLResourceStateCommandEncoder> mapping, TilePoolEntry& pool);
    void retireImage(ImageEntry& entry) noexcept;
    void letGo(std::shared_ptr<TilePoolEntry>& pool) noexcept;
    void releaseRetired(std::uint64_t completed);
    void collectQueries(bool failed);
    [[nodiscard]] CVMetalTextureCacheRef getTextureCache();
    static void copyLevel(id<MTLBlitCommandEncoder> blit, id<MTLBuffer> source, NSUInteger offset, const ImageEntry& image, int level);

    id<MTLDevice> device = nil;
    id<MTLCommandQueue> queue = nil;
    Capabilities capabilities;
    bool labels = false;
    bool unifiedMemory = false;
    std::size_t uniformAlignment = 256;

    // The texture indices that a stage binds, all the slots of the contract except on the A8 to A10X of the Apple TVs before the second Apple TV 4K, which bind 31. The simulator binds them on the GPU of the Mac.
    int textureBindings = static_cast<int>(kMaxTextures);
    std::shared_ptr<Signals> signals = std::make_shared<Signals>();
    // The Metal objects that the device let go of, which wait for the frames that may use them, since the command buffers of the device do not retain what they reference.
    RetireQueue<id> retired;
    WindowSamples windowSamples;
    Swapchain swapchain;

    // The cache of Core Video that makes the textures over the pixel buffers of the frames of plugins, made at the first frame and flushed as the retired objects go.
    id textureCache = nil;

    // The swapchains of the surfaces beyond the window, at their numbers less one, with an empty place for a surface that went away.
    std::vector<std::unique_ptr<Swapchain>> surfaces;
    LibraryCache libraries;
    UploadMemory uploadMemory;
    UploadMemory::Arena uploads;
    // The slots whose chunks a trim releases once the frame in flight that reads them finished.
    std::array<bool, kFramesInFlight> trims{};

    HandleTable<BufferEntry> buffers{"buffer"};
    HandleTable<ImageEntry> images{"image"};
    HandleTable<SamplerEntry> samplers{"sampler"};
    HandleTable<ProgramEntry> programs{"program"};
    HandleTable<PipelineEntry> pipelines{"pipeline"};
    HandleTable<QuerySetEntry> querySets{"set of queries"};
    HandleTable<std::shared_ptr<TilePoolEntry>> tilePools{"tile pool"};

    // The heap whose textures tell the layouts of sparse images, which hold no memory.
    id<MTLHeap> layoutHeap = nil;
    std::shared_ptr<Compilations> compilations = std::make_shared<Compilations>();
    // The pipelines that the last landing took, whose storage the next landing reuses.
    std::vector<CompiledPipeline> landing;
    PipelineTally tally;
    std::unordered_map<std::uint64_t, id<MTLDepthStencilState>> depthStencilStates;

    MTLCommandBufferDescriptor* commandsDesc = nil;
    MTLRenderPassDescriptor* passDesc = nil;
    MTLComputePassDescriptor* computeDesc = nil;

    // The frame that records, or the next one between frames.
    std::uint64_t frameNumber = kFirstFrame;
    std::size_t frameSlot = 0;
    bool frameOpen = false;

    // Whether the frame that records presents in the transaction of Core Animation with the changes of the window.
    bool withWindow = false;

    // Whether the wait for the display claimed the slot of the next frame, whether a frame presented since the last wait, and the host time in seconds when the last wait returned, when the next frame reads its input.
    bool slotClaimed = false;
    bool presentedSinceWait = false;
    CFTimeInterval inputTime = 0.0;
    id<MTLCommandBuffer> commands = nil;
    id<MTLCommandBuffer> transfer = nil;
    id<MTLBlitCommandEncoder> transferBlit = nil;
    std::vector<UploadMemory::Arena::Allocation> staged;

    // The order of the calls of the frame, and the pass that records. A swapchain pass that ended keeps its encoder open while nothing else records, so a swapchain pass that keeps what it drew continues in it.
    FrameRules rules;
    RecordedBundles bundles;
    EncoderState encoder;
    bool swapchainPass = false;
    bool swapchainPending = false;
    int pendingSurface = 0;
    std::uint32_t passSerial = 0;
    Applied applied;
    Bindings bindings;
    bool bindingsApplied = false;

    // The encoder of the compute pass that records, with what the program of the compute pipeline it applied last binds.
    id<MTLComputeCommandEncoder> computeEncoder = nil;
    std::shared_ptr<const ProgramBindings> computeProgram;

    id<MTLBuffer> indexBuffer = nil;
    NSUInteger indexOffset = 0;
    std::vector<std::uint32_t> debugGroups;

    FrameCapture capture;
    std::unique_ptr<PassCounters> passCounters;
};

Device::Native::Native(id<MTLDevice> metal, int askedSamples, bool extendedRange, bool displayP3, bool debug) : device(metal), capabilities(describe(metal)), labels(debug), unifiedMemory(metal.hasUnifiedMemory), swapchain(metal, retired, frameNumber, chooseSamples(askedSamples), hasTileMemory(metal), extendedRange, displayP3), libraries(metal), uploadMemory(metal), uploads(uploadMemory, kUploadChunkSize, kFramesInFlight), capture(Capturer::find(metal), Capturer::kMissing), passCounters(PassCounters::make(metal, kFramesInFlight)) {
#if !TARGET_OS_SIMULATOR
    if ([metal supportsFamily:MTLGPUFamilyApple1]) {
        uniformAlignment = 16;
    }

    if ([metal supportsFamily:MTLGPUFamilyApple1] && ![metal supportsFamily:MTLGPUFamilyApple4]) {
        textureBindings = kApple2TextureBindings;
    }
#endif

    queue = [metal newCommandQueue];
    if (queue == nil) {
        throw std::runtime_error(std::format("The GPU \"{}\" gave no command queue to Metal.", metal.name.UTF8String));
    }

    queue.label = @"haylen-queue";

    staged.reserve(16);
    debugGroups.reserve(16);

    // The device keeps every object a frame uses alive until the frame finished, so command buffers skip retaining them.
    commandsDesc = [MTLCommandBufferDescriptor new];
    commandsDesc.retainedReferences = NO;
    if (debug) {
        commandsDesc.errorOptions = MTLCommandBufferErrorOptionEncoderExecutionStatus;
    }

    passDesc = [MTLRenderPassDescriptor new];
    computeDesc = [MTLComputePassDescriptor new];
    computeDesc.dispatchType = MTLDispatchTypeSerial;
}

int Device::Native::chooseSamples(int asked) {
    return windowSamples.choose(asked, WindowSamples::getCounts(capabilities, PixelFormat::Bgra8, PixelFormat::Depth32FloatStencil8));
}

// Every Metal GPU samples and draws into every uncompressed format of the contract, with `Depth24Stencil8` as `Depth32FloatStencil8`, and blends into its color formats, except Apple GPUs before the A14 and M1, which blend into no format of 32 bit floats. A blit generates the mip levels of every color format that the GPU draws into and filters. Every Metal GPU makes texture views of ranges of levels and slices, also as 2D arrays of the faces of cubes, while cube arrays need the A11 and later or a Mac, which the families Apple4 and Mac2 hold. The sizes and the samples follow the feature set tables of Metal: volumes of 2048 pixels on a side, cubes as large as flat images, and the sample counts the GPU takes for every format, except that a format of 32 bit floats resolves only on a GPU that filters it. Apple GPUs sample the ETC2, EAC and ASTC formats, with the HDR profile of ASTC from the A13 and M1 on, and the GPUs that report it sample the BC formats, which every Mac and the iPads of the M1 on do. Shaders write the uncompressed color formats as storage images, and the sRGB one only on Apple GPUs. Shaders of every Metal GPU read and write buffers, the GPUs from the A9 on draw with indirect arguments, and a uniform block reads any range of a buffer, so it holds as many bytes as the largest buffer. A GPU outside the Apple families is the GPU of an Intel Mac, which takes images of 16384 pixels, draws with indirect arguments and blends, filters and resolves every format. The tables give the MSAA depth resolve, with the first sample, the smallest or the largest of each pixel, to the families Apple3 and Mac2, which covers every depth format without stencil, and transient images take the memoryless storage of the GPUs with tile memory.
gpu::Device::Capabilities Device::Native::describe(id<MTLDevice> metal) {
    Capabilities made;
    const bool apple = [metal supportsFamily:MTLGPUFamilyApple1];
    made.maxImageSize = [metal supportsFamily:MTLGPUFamilyApple3] || !apple ? 16384 : 8192;
    made.maxArrayLayers = 2048;
    made.maxVolumeSize = 2048;
    made.maxCubeSize = made.maxImageSize;
    made.cubeArrays = [metal supportsFamily:MTLGPUFamilyApple4] || !apple;
    made.depthLayers = true;
    made.imageViews = true;
    made.multisampledTextures = true;
    made.memorylessAttachments = hasTileMemory(metal);
#if !TARGET_OS_OSX && !TARGET_OS_MACCATALYST
    made.mobileGpu = true;
#endif
    if ([metal supportsFamily:MTLGPUFamilyApple3] || !apple) {
        for (const auto& [name, mode] : core::EnumNames<DepthResolve>::kNames) {
            made.depthResolves |= static_cast<std::uint8_t>(1U << static_cast<unsigned>(mode));
        }
    }

    std::uint8_t counts = 1;
    for (const int samples : {2, 4, 8}) {
        if ([metal supportsTextureSampleCount:static_cast<NSUInteger>(samples)]) {
            counts |= static_cast<std::uint8_t>(samples);
        }
    }

    made.independentBlend = true;
    made.gpuTiming = true;
    made.passTiming = PassCounters::isSupported(metal);
    made.occlusionQueries = true;
    made.maxAnisotropy = 16;
    made.borderColors = [metal supportsFamily:MTLGPUFamilyApple7] || !apple;
    made.maxBufferSize = static_cast<std::size_t>(metal.maxBufferLength);
    made.maxVertexStorageBuffers = static_cast<int>(kMaxStorageBuffers);
    made.maxFragmentStorageBuffers = static_cast<int>(kMaxStorageBuffers);
    made.maxStorageBufferSize = made.maxBufferSize;
    made.indirectBuffers = [metal supportsFamily:MTLGPUFamilyApple3] || !apple;
    made.indirectFirstInstance = made.indirectBuffers;

    // Every Metal GPU runs compute kernels, reads the storage textures it writes in one 32-bit channel from the read and write textures of tier 1 on, and runs as many threadgroups as a dispatch names.
    const MTLSize threads = metal.maxThreadsPerThreadgroup;
    made.compute = true;
    made.maxComputeStorageBuffers = static_cast<int>(kMaxStorageBuffers);
    made.maxStorageImages = static_cast<int>(kMaxStorageImages);
    made.readableStorageImages = metal.readWriteTextureSupport != MTLReadWriteTextureTierNone;
    made.maxWorkgroupSize = {static_cast<int>(threads.width), static_cast<int>(threads.height), static_cast<int>(threads.depth)};
    made.maxWorkgroupInvocations = static_cast<int>(threads.width);
    made.maxWorkgroupCount = std::numeric_limits<int>::max();
    made.maxUniformBlockSize = static_cast<std::size_t>(metal.maxBufferLength);

    // The reductions and scans of SIMD groups that the subgroup functions become run on the GPUs of the families Apple 7 and Mac 2.
    made.subgroups = [metal supportsFamily:MTLGPUFamilyApple7] || [metal supportsFamily:MTLGPUFamilyMac2];

    // The views of a pass draw as instances that write the layer of their view, which needs layered rendering, of the families Apple 5 and Mac 2.
    made.multiview = [metal supportsFamily:MTLGPUFamilyApple5] || [metal supportsFamily:MTLGPUFamilyMac2];

    // The textures of other owners are those of the compositor of visionOS, whose foveation is a rate map of one layer, and the frames of plugins come in pixel buffers over IOSurfaces or in IOSurfaces.
    made.externalImages = true;
    made.frameImports = static_cast<std::uint8_t>((1U << static_cast<unsigned>(FrameKind::PixelBuffer)) | (1U << static_cast<unsigned>(FrameKind::IoSurface)));
    made.frameFormats = 0x0F;
    made.foveatedImages = [metal supportsRasterizationRateMapWithLayerCount:1];

    bool bc = false;
    if (@available(macOS 11.0, iOS 16.4, tvOS 16.4, *)) {
        bc = metal.supportsBCTextureCompression;
    }

    const bool astcHdr = [metal supportsFamily:MTLGPUFamilyApple6];
    made.sparseImages = [metal supportsFamily:MTLGPUFamilyApple6];
    const bool floats = [metal supportsFamily:MTLGPUFamilyApple7] || !apple;
    const bool floatFiltering = metal.supports32BitFloatFiltering;
    for (std::size_t index = 0; index < made.formats.size(); ++index) {
        const auto format = static_cast<PixelFormat>(index);
        FormatSupport& support = made.formats[index];
        if (ImageInfo::isCompressed(format)) {
            const ImageInfo::Compression compression = ImageInfo::getCompression(format);
            support.sample = compression == ImageInfo::Compression::Bc ? bc : apple && (compression != ImageInfo::Compression::AstcHdr || astcHdr);
            support.filter = support.sample;
            support.blockCopies = support.sample;
            support.sparse = made.sparseImages && support.sample;
            continue;
        }

        const bool wide = format == PixelFormat::R32Float || format == PixelFormat::Rg32Float || format == PixelFormat::Rgba32Float;
        const bool depth = ImageInfo::isDepth(format);
        support.sample = true;
        support.render = true;
        support.blend = !depth && (!wide || floats);
        support.filter = !depth && (!wide || floatFiltering);
        support.storage = !depth && (format != PixelFormat::Rgba8Srgb || apple);
        support.mipmaps = support.filter;
        support.compareFilter = depth;
        support.sparse = made.sparseImages && !depth;
        support.sampleCounts = !wide || floatFiltering || !apple ? counts : std::uint8_t{1};
        support.sampledCounts = depth ? std::uint8_t{0} : static_cast<std::uint8_t>(support.sampleCounts & ~1U);
    }

    return made;
}

// The simulator runs on the GPU of the Mac without the memoryless storage of Apple GPUs.
#if TARGET_OS_SIMULATOR
bool Device::Native::hasTileMemory(id<MTLDevice>) {
    return false;
}
#else
bool Device::Native::hasTileMemory(id<MTLDevice> metal) {
    return [metal supportsFamily:MTLGPUFamilyApple1];
}
#endif

NSString* Device::Native::toText(std::string_view text) {
    return [[NSString alloc] initWithBytes:text.data() length:text.size() encoding:NSUTF8StringEncoding];
}

std::string Device::Native::describeError(id<MTLCommandBuffer> commands) {
    NSError* error = commands.error;
    std::string message = error == nil ? "The GPU gave no reason." : error.localizedDescription.UTF8String;
    NSArray* encoders = error.userInfo[MTLCommandBufferEncoderInfoErrorKey];
    for (id<MTLCommandBufferEncoderInfo> info in encoders) {
        if (info.errorState == MTLCommandEncoderErrorStateFaulted) {
            message += std::format(" The pass \"{}\" faulted.", info.label.UTF8String);
        }
    }

    return message;
}

// Only an Intel Mac can lose its GPU itself, such as an external GPU that was unplugged, so only builds that run on macOS before 27 check it, while every system can revoke the access of the app to the GPU or fail inside its driver.
bool Device::Native::isLostError(NSInteger code) noexcept {
#if TARGET_OS_OSX && __MAC_OS_X_VERSION_MIN_REQUIRED < 270000
    if (code == MTLCommandBufferErrorDeviceRemoved) {
        return true;
    }
#endif
    return code == MTLCommandBufferErrorAccessRevoked || code == MTLCommandBufferErrorInternal;
}

// Runs on a thread of Metal once the GPU finished the frame. Command buffers of one queue finish in the order they were committed.
void Device::Native::complete(Signals& state, id<MTLCommandBuffer> commands, std::uint64_t frame) {
    state.failed[static_cast<std::size_t>(frame % kFramesInFlight)].store(commands.status != MTLCommandBufferStatusCompleted, std::memory_order_relaxed);
    if (commands.status == MTLCommandBufferStatusCompleted) {
        const double seconds = commands.GPUEndTime - commands.GPUStartTime;
        if (seconds > 0.0) {
            const std::scoped_lock lock(state.mutex);
            state.gpuTime = {.seconds = seconds, .frame = frame};
        }
    } else if (commands.status == MTLCommandBufferStatusError) {
        reportFailure(state, commands, "a frame");
    }

    std::uint64_t known = state.completed.load(std::memory_order_relaxed);
    while (known < frame && !state.completed.compare_exchange_weak(known, frame, std::memory_order_release)) {}
    dispatch_semaphore_signal(state.semaphore);
}

void Device::Native::reportFailure(Signals& state, id<MTLCommandBuffer> commands, std::string_view work) {
    const NSInteger code = commands.error.code;
    std::string message = code == MTLCommandBufferErrorNotPermitted ? std::format("The system refused the GPU work of {}, which happens while the app is in the background.", work) : std::format("The GPU failed {}. {}", work, describeError(commands));
    if (isLostError(code) && !state.lost.exchange(true)) {
        message += " The GPU stopped working, so the app goes on with a new device.";
    }

    const std::scoped_lock lock(state.mutex);
    state.errors.push_back(std::move(message));
}

std::uint64_t Device::Native::getLastFrame(std::size_t slot) const noexcept {
    for (std::uint64_t frame = frameNumber; frame-- > kFirstFrame;) {
        if (static_cast<std::size_t>(frame % kFramesInFlight) == slot) {
            return frame;
        }
    }

    return 0;
}

const BufferRules::Description* Device::Native::findBuffer(Buffer buffer) const noexcept {
    const BufferEntry* entry = buffers.find(buffer.id);
    return entry == nullptr ? nullptr : &entry->description;
}

const SamplerRules::Description* Device::Native::findSampler(Sampler sampler) const noexcept {
    const SamplerEntry* entry = samplers.find(sampler.id);
    return entry == nullptr ? nullptr : &entry->description;
}

// A texture view of each mip level of a storage image, in the format of the image, which Metal makes without the usage of format views.
NSArray<id<MTLTexture>>* Device::Native::makeLevels(id<MTLTexture> texture) {
    NSMutableArray<id<MTLTexture>>* made = [NSMutableArray arrayWithCapacity:texture.mipmapLevelCount];
    const NSUInteger slices = texture.textureType == MTLTextureType2DArray ? texture.arrayLength : 1;
    for (NSUInteger level = 0; level < texture.mipmapLevelCount; ++level) {
        id<MTLTexture> view = [texture newTextureViewWithPixelFormat:texture.pixelFormat textureType:texture.textureType levels:NSMakeRange(level, 1) slices:NSMakeRange(0, slices)];
        if (view == nil) {
            throw std::runtime_error(std::format("The GPU has no memory for a view of the mip level {} of a storage image.", level));
        }

        [made addObject:view];
    }

    return made;
}

// The pass of several views draws into an array view of its layers, from the first slice of the view, so the layer that a vertex stage writes picks the view.
id<MTLTexture> Device::Native::getLayeredView(ImageEntry& image, int mipLevel, int layer) {
    const auto found = std::ranges::find_if(image.layered, [mipLevel, layer](const LayeredView& view) { return view.mipLevel == mipLevel && view.layer == layer; });
    if (found != image.layered.end()) {
        return found->texture;
    }

    const NSRange levels = NSMakeRange(static_cast<NSUInteger>(mipLevel), 1);
    const NSRange slices = NSMakeRange(static_cast<NSUInteger>(image.layer + layer), static_cast<NSUInteger>(kMultiviewViews));
    id<MTLTexture> view = [image.texture newTextureViewWithPixelFormat:image.texture.pixelFormat textureType:MTLTextureType2DArray levels:levels slices:slices];
    if (view == nil) {
        throw std::runtime_error(std::format("The GPU has no memory for a view of the layers {} to {} of an image.", layer, layer + kMultiviewViews - 1));
    }

    RetireQueue<id>::Hold room = retired.hold();
    image.layered.push_back({.mipLevel = mipLevel, .layer = layer, .texture = view});
    room.keep();
    return view;
}

const ImageRules::Description* Device::Native::findImage(Image image) const noexcept {
    const ImageEntry* entry = images.find(image.id);
    return entry == nullptr ? nullptr : &entry->description;
}

// The surface 0 is the window, and the others are the surfaces that `addSurface` made.
Swapchain* Device::Native::findSwapchain(int surface) noexcept {
    if (surface == 0) {
        return &swapchain;
    }

    if (surface < 1 || static_cast<std::size_t>(surface) > surfaces.size()) {
        return nullptr;
    }

    return surfaces[static_cast<std::size_t>(surface - 1)].get();
}

Swapchain& Device::Native::requireSwapchain(int surface) {
    if (surface == 0) {
        return swapchain;
    }

    return *requireAddedSurface(surface);
}

std::unique_ptr<Swapchain>& Device::Native::requireAddedSurface(int surface) {
    std::unique_ptr<Swapchain>* found = surface >= 1 && static_cast<std::size_t>(surface) <= surfaces.size() ? &surfaces[static_cast<std::size_t>(surface - 1)] : nullptr;
    return SurfaceRules::require(found != nullptr && *found != nullptr ? found : nullptr);
}

Device::Native::BufferEntry& Device::Native::requireBuffer(Buffer buffer) {
    return buffers.get(buffer.id);
}

Device::Native::ImageEntry& Device::Native::requireImage(Image image) {
    return images.get(image.id);
}

// A pass shades at the rates of the foveation of the image it draws into, whose rate map covers every attachment of the pass.
id<MTLRasterizationRateMap> Device::Native::findRateMap(const PassDesc& desc) {
    if (!desc.colors.empty()) {
        return requireImage(desc.colors.front().image).rateMap;
    }

    return desc.depthStencil ? requireImage(desc.depthStencil->image).rateMap : nil;
}

Device::Native::ProgramEntry& Device::Native::requireProgram(Program program) {
    return programs.get(program.id);
}

// Objects made with contents copy them through a command buffer of their own, which retains what it reads and runs before the frame that uses them.
id<MTLBlitCommandEncoder> Device::Native::getTransferBlit() {
    if (transferBlit == nil) {
        @autoreleasepool {
            transfer = [queue commandBuffer];
            transfer.label = @"haylen-transfers";
            transferBlit = [transfer blitCommandEncoder];
        }
    }

    return transferBlit;
}

// Pipelines with the same depth and stencil tests share one state object, so switching between them sends Metal nothing.
id<MTLDepthStencilState> Device::Native::getDepthStencilState(const DepthStencil& desc, bool depth, bool stencil) {
    // clang-format off
    const auto packFace = [](const StencilFace& face) {
        return static_cast<std::uint64_t>(face.compare) | (static_cast<std::uint64_t>(face.fail) << 3U) | (static_cast<std::uint64_t>(face.depthFail) << 6U) | (static_cast<std::uint64_t>(face.pass) << 9U);
    };
    // clang-format on
    const bool tested = stencil && desc.stencilEnabled;
    std::uint64_t key = depth ? static_cast<std::uint64_t>(desc.depthCompare) | (static_cast<std::uint64_t>(desc.depthWrite) << 3U) : static_cast<std::uint64_t>(CompareFunction::Always);
    if (tested) {
        key |= (1ULL << 4U) | (packFace(desc.stencilFront) << 5U) | (packFace(desc.stencilBack) << 17U) | (static_cast<std::uint64_t>(desc.stencilReadMask) << 29U) | (static_cast<std::uint64_t>(desc.stencilWriteMask) << 37U);
    }

    if (const auto found = depthStencilStates.find(key); found != depthStencilStates.end()) {
        return found->second;
    }

    MTLDepthStencilDescriptor* made = [MTLDepthStencilDescriptor new];
    made.depthCompareFunction = depth ? Formats::toCompareFunction(desc.depthCompare) : MTLCompareFunctionAlways;
    made.depthWriteEnabled = depth && desc.depthWrite;
    if (tested) {
        // clang-format off
        const auto makeFace = [&desc](const StencilFace& face) {
            MTLStencilDescriptor* described = [MTLStencilDescriptor new];
            described.stencilCompareFunction = Formats::toCompareFunction(face.compare);
            described.stencilFailureOperation = Formats::toStencilOperation(face.fail);
            described.depthFailureOperation = Formats::toStencilOperation(face.depthFail);
            described.depthStencilPassOperation = Formats::toStencilOperation(face.pass);
            described.readMask = desc.stencilReadMask;
            described.writeMask = desc.stencilWriteMask;
            return described;
        };
        // clang-format on
        made.frontFaceStencil = makeFace(desc.stencilFront);
        made.backFaceStencil = makeFace(desc.stencilBack);
    }

    id<MTLDepthStencilState> state = [device newDepthStencilStateWithDescriptor:made];
    if (state == nil) {
        throw std::runtime_error("Metal could not make the depth and stencil state of a pipeline.");
    }

    depthStencilStates.emplace(key, state);
    return state;
}

NSUInteger Device::Native::getRegionOffset(const BufferEntry& entry) const noexcept {
    return entry.description.update == BufferUpdate::Stream ? frameSlot * entry.region : 0;
}

// The bytes go into a staging buffer of their own, which the transfer command buffer retains until it copied them before the frame, in whole words, as long as the buffer they fill.
void Device::Native::upload(id<MTLBuffer> target, std::span<const std::byte> data) {
    id<MTLBuffer> staging = [device newBufferWithLength:target.length options:MTLResourceStorageModeShared];
    if (staging == nil) {
        throw std::runtime_error(std::format("The GPU has no memory to stage the {} bytes of a buffer.", data.size()));
    }

    std::memcpy(staging.contents, data.data(), data.size());
    [getTransferBlit() copyFromBuffer:staging sourceOffset:0 toBuffer:target destinationOffset:0 size:target.length];
}

// A uniform block reads the uniform buffer that the bindings name at its slot, from the region of the frame for a stream buffer.
void Device::Native::bindUniformBuffers(const ProgramBindings& program, const Bindings& bound) {
    for (std::size_t slot = 0; slot < kMaxBlocks; ++slot) {
        const BlockSlot& block = program.blocks[slot];
        const BufferRange& range = bound.uniformBuffers[slot];
        if (block.used && range.buffer.isValid()) {
            const BufferEntry& buffer = requireBuffer(range.buffer);
            bindBlock(block, buffer.buffer, getRegionOffset(buffer) + range.offset);
        }
    }
}

// The chroma of a frame of video, or the one plane of any other image, and the conversion of the image reach the slots of each stream frame, so the program samples the frame in colors.
void Device::Native::bindFrames(const ProgramBindings& program, const Bindings& bound) {
    for (const FrameSlot& frame : program.frames) {
        const ImageEntry& image = requireImage(bound.textures[frame.texture]);
        encoder.setTexture(frame.stage, image.chroma != nil ? image.chroma : image.texture, frame.chroma);

        const BlockSlot& block = program.blocks[frame.conversion];
        const FrameConversion::Block conversion = FrameConversion::make(image.description);
        const std::span<const std::byte> bytes(conversion.data(), block.size);
        if (block.stages.vertex) {
            encoder.setBytes(Stage::Vertex, bytes, block.binding);
        }
        if (block.stages.fragment) {
            encoder.setBytes(Stage::Fragment, bytes, block.binding);
        }
    }
}

// A block that both stages read takes one buffer index in both.
void Device::Native::bindBlock(const BlockSlot& block, id<MTLBuffer> buffer, NSUInteger offset) {
    if (block.stages.vertex) {
        encoder.setBuffer(Stage::Vertex, buffer, offset, block.binding);
    }
    if (block.stages.fragment) {
        encoder.setBuffer(Stage::Fragment, buffer, offset, block.binding);
    }
}

MTLTextureDescriptor* Device::Native::describeImage(const ImageDesc& desc) const {
    MTLTextureDescriptor* made = [MTLTextureDescriptor new];
    made.textureType = Formats::toTextureType(desc.type, desc.sampleCount > 1);
    switch (desc.type) {
    case TextureType::Flat:
    case TextureType::Cube:
        break;
    case TextureType::Array:
        made.arrayLength = static_cast<NSUInteger>(desc.layers);
        break;
    case TextureType::Volume:
        made.depth = static_cast<NSUInteger>(desc.layers);
        break;
    case TextureType::CubeArray:
        made.arrayLength = static_cast<NSUInteger>(desc.layers / 6);
        break;
    }

    made.pixelFormat = Formats::toPixelFormat(desc.format);
    made.width = static_cast<NSUInteger>(desc.width);
    made.height = static_cast<NSUInteger>(desc.height);
    made.mipmapLevelCount = static_cast<NSUInteger>(desc.mipLevels);
    made.sampleCount = static_cast<NSUInteger>(desc.sampleCount);
    made.storageMode = MTLStorageModePrivate;
    made.usage = desc.kind == ImageKind::RenderTarget || desc.kind == ImageKind::DepthStencil ? MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget : MTLTextureUsageShaderRead;
    if (desc.kind == ImageKind::Storage) {
        made.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
    }

    // Nothing samples a transient image, which lives in the memory of the tiles of its pass on a GPU that has it.
    if (desc.transient) {
        made.storageMode = capabilities.memorylessAttachments ? MTLStorageModeMemoryless : MTLStorageModePrivate;
        made.usage = MTLTextureUsageRenderTarget;
    }

    return made;
}

// Dropping the last reference releases a Metal object.
void Device::Native::releaseRetired(std::uint64_t completed) {
    retired.release(completed, [](__strong id& object) { object = nil; });
    if (textureCache != nil) {
        CVMetalTextureCacheFlush((__bridge CVMetalTextureCacheRef)textureCache, 0);
    }
}

// The GPU finished the last frame of the slot, so its answers lie in shared memory, unless the GPU failed that frame. A GPU writes nothing for a query without draws, so every answer goes back to zero for the next frame of the slot.
void Device::Native::collectQueries(bool failed) {
    // clang-format off
    querySets.forEach([this, failed](QuerySetEntry& entry) {
        auto* answers = static_cast<std::uint64_t*>(entry.answers[frameSlot].contents);
        entry.results.collect(frameSlot, [answers, failed](std::uint32_t index) {
            const std::uint64_t answer = std::exchange(answers[index], 0);
            return failed ? std::nullopt : std::optional(answer != 0);
        });
    });
    // clang-format on
}

CVMetalTextureCacheRef Device::Native::getTextureCache() {
    if (textureCache == nil) {
        CVMetalTextureCacheRef made = nullptr;
        if (CVMetalTextureCacheCreate(kCFAllocatorDefault, nil, device, nil, &made) != kCVReturnSuccess || made == nullptr) {
            throw std::runtime_error("Core Video could not make the cache that shows pixel buffers as textures of Metal.");
        }

        textureCache = (__bridge_transfer id)made;
    }

    return (__bridge CVMetalTextureCacheRef)textureCache;
}

void Device::Native::releaseLibraries(const ProgramEntry& entry) {
    if (entry.vertexLibrary != nil) {
        libraries.release(entry.vertexLibrary);
    }

    if (entry.fragmentLibrary != nil) {
        libraries.release(entry.fragmentLibrary);
    }

    if (entry.computeLibrary != nil) {
        libraries.release(entry.computeLibrary);
    }
}

// A function that declares function constants takes the values of the program, so the programs that share a library each specialize its function, and the constants that the program leaves out keep the false that the code gives them. A function without constants is used as the library holds it.
id<MTLFunction> Device::Native::loadFunction(id<MTLLibrary> library, std::string_view name, std::uint64_t constants, std::string& failure) {
    id<MTLFunction> function = [library newFunctionWithName:toText(name)];
    if (function == nil || function.functionConstantsDictionary.count == 0) {
        return function;
    }

    MTLFunctionConstantValues* values = [[MTLFunctionConstantValues alloc] init];
    const BOOL enabled = YES;
    for (NSUInteger index = 0; index < std::numeric_limits<std::uint64_t>::digits; ++index) {
        if (((constants >> index) & 1U) != 0) {
            [values setConstantValue:&enabled type:MTLDataTypeBool atIndex:index];
        }
    }

    NSError* error = nil;
    id<MTLFunction> specialized = [library newFunctionWithName:toText(name) constantValues:values error:&error];
    if (specialized == nil) {
        failure = error == nil ? "It gave no reason." : error.localizedDescription.UTF8String;
    }

    return specialized;
}

// The functions of a render program come from the libraries of its vertex and fragment stages, which the cache shares between programs.
void Device::Native::loadRenderStages(ProgramEntry& entry, const ProgramDesc& desc) {
    std::string error;
    entry.vertexLibrary = libraries.acquire(desc.vertex.source, desc.vertex.bytecode, error);
    if (entry.vertexLibrary == nil) {
        throw std::runtime_error(std::format("The vertex stage of the program \"{}\" does not compile for Metal. {}", desc.label, error));
    }

    entry.fragmentLibrary = libraries.acquire(desc.fragment.source, desc.fragment.bytecode, error);
    if (entry.fragmentLibrary == nil) {
        releaseLibraries(entry);
        throw std::runtime_error(std::format("The fragment stage of the program \"{}\" does not compile for Metal. {}", desc.label, error));
    }

    std::string failure;
    @autoreleasepool {
        entry.vertex = loadFunction(entry.vertexLibrary, desc.vertex.entry, desc.constants, failure);
        entry.fragment = loadFunction(entry.fragmentLibrary, desc.fragment.entry, desc.constants, failure);
    }

    if (!failure.empty()) {
        releaseLibraries(entry);
        throw std::runtime_error(std::format("The program \"{}\" does not take the values of its constants on Metal. {}", desc.label, failure));
    }

    if (entry.vertex == nil || entry.fragment == nil) {
        releaseLibraries(entry);
        throw std::runtime_error(std::format("The program \"{}\" has no function \"{}\" for its vertex stage or \"{}\" for its fragment stage.", desc.label, desc.vertex.entry, desc.fragment.entry));
    }

    if (labels && !desc.label.empty()) {
        entry.vertex.label = Native::toText(desc.label);
        entry.fragment.label = entry.vertex.label;
    }
}

// The function of a compute program comes from the library of its compute stage.
void Device::Native::loadComputeStage(ProgramEntry& entry, const ProgramDesc& desc) {
    std::string error;
    entry.computeLibrary = libraries.acquire(desc.compute.source, desc.compute.bytecode, error);
    if (entry.computeLibrary == nil) {
        throw std::runtime_error(std::format("The compute stage of the program \"{}\" does not compile for Metal. {}", desc.label, error));
    }

    std::string failure;
    @autoreleasepool {
        entry.compute = loadFunction(entry.computeLibrary, desc.compute.entry, desc.constants, failure);
    }

    if (!failure.empty()) {
        releaseLibraries(entry);
        throw std::runtime_error(std::format("The program \"{}\" does not take the values of its constants on Metal. {}", desc.label, failure));
    }

    if (entry.compute == nil) {
        releaseLibraries(entry);
        throw std::runtime_error(std::format("The program \"{}\" has no function \"{}\" for its compute stage.", desc.label, desc.compute.entry));
    }

    if (labels && !desc.label.empty()) {
        entry.compute.label = toText(desc.label);
    }
}

// The reason of a failure leaves the pool of autoreleased objects before the throw, so no exception crosses the pool.
id<MTLRenderPipelineState> Device::Native::makePipelineState(MTLRenderPipelineDescriptor* described, std::string_view label) {
    id<MTLRenderPipelineState> state = nil;
    std::string failure;
    @autoreleasepool {
        NSError* error = nil;
        state = [device newRenderPipelineStateWithDescriptor:described error:&error];
        if (state == nil) {
            failure = describeFailure(error);
        }
    }

    if (state == nil) {
        throw std::runtime_error(std::format("Metal could not make the pipeline \"{}\". {}", label, failure));
    }

    return state;
}

// Metal compiles the pipeline on threads of its own and calls the handler there, which hands the state to the compilations that the frame thread lands, even once the device went.
void Device::Native::compilePipeline(MTLRenderPipelineDescriptor* described, std::uint64_t pipeline, std::string_view label) {
    std::shared_ptr<Compilations> held = compilations;
    CompiledPipeline compiled{.pipeline = pipeline, .label = std::string(label)};
    // clang-format off
    [device newRenderPipelineStateWithDescriptor:described completionHandler:^(id<MTLRenderPipelineState> state, NSError* error) {
        platform::BoundaryGuard::run("newRenderPipelineStateWithDescriptor", [&] {
            CompiledPipeline finished = compiled;
            finished.state = state;
            receivePipeline(*held, std::move(finished), error);
        });
    }];
    // clang-format on
}

void Device::Native::compileComputePipeline(id<MTLFunction> function, MTLSize threads, std::uint64_t pipeline, std::string_view label) {
    std::shared_ptr<Compilations> held = compilations;
    CompiledPipeline compiled{.pipeline = pipeline, .label = std::string(label)};
    // clang-format off
    [device newComputePipelineStateWithFunction:function completionHandler:^(id<MTLComputePipelineState> state, NSError* error) {
        platform::BoundaryGuard::run("newComputePipelineStateWithFunction", [&] {
            CompiledPipeline finished = compiled;
            if (state != nil) {
                finished.error = checkWorkgroup(state, threads, finished.label);
                finished.computeState = finished.error.empty() ? state : nil;
            }

            receivePipeline(*held, std::move(finished), error);
        });
    }];
    // clang-format on
}

std::string Device::Native::checkWorkgroup(id<MTLComputePipelineState> state, MTLSize threads, std::string_view label) {
    const NSUInteger invocations = threads.width * threads.height * threads.depth;
    if (invocations <= state.maxTotalThreadsPerThreadgroup) {
        return {};
    }

    return std::format("The compute pipeline \"{}\" runs {} invocations in a workgroup, and the GPU \"{}\" runs at most {} of its program. Give its compute stage smaller workgroups.", label, invocations, state.device.name.UTF8String, state.maxTotalThreadsPerThreadgroup);
}

std::string Device::Native::describeFailure(NSError* error) {
    return error == nil ? "It gave no reason." : error.localizedDescription.UTF8String;
}

void Device::Native::receivePipeline(Compilations& landing, CompiledPipeline compiled, NSError* error) {
    if (compiled.state == nil && compiled.computeState == nil && compiled.error.empty()) {
        compiled.error = std::format("Metal could not make the pipeline \"{}\". {}", compiled.label, describeFailure(error));
    }

    const std::lock_guard lock(landing.mutex);
    landing.finished.push_back(std::move(compiled));
}

// A pipeline destroyed while it compiled lets its state go with the landing, since no command buffer ever referenced it, and one that failed breaks the contract when a pass applies it.
void Device::Native::landPipelines() {
    {
        const std::lock_guard lock(compilations->mutex);
        landing.swap(compilations->finished);
    }

    for (const CompiledPipeline& compiled : landing) {
        PipelineEntry* entry = pipelines.find(compiled.pipeline);
        if (entry == nullptr) {
            continue;
        }

        entry->state = compiled.state;
        entry->computeState = compiled.computeState;
        entry->progress = compiled.error.empty() ? PipelineState::Ready : PipelineState::Failed;
        if (entry->progress == PipelineState::Failed) {
            core::Log::error("{}", compiled.error);
        } else {
            tally.record(false);
        }
    }

    landing.clear();
}

// The pixels of a level sit in rows of blocks, layer after layer from the offset, and a volume copies all its slices at once. The slices of a cube array in Metal are its layers, six faces for each cube.
void Device::Native::copyLevel(id<MTLBlitCommandEncoder> blit, id<MTLBuffer> source, NSUInteger offset, const ImageEntry& image, int level) {
    const ImageRules::Description& described = image.description;
    const ImageInfo::Extent extent = described.getLevelExtent(level);
    const auto width = static_cast<NSUInteger>(extent.width);
    const auto height = static_cast<NSUInteger>(extent.height);
    const NSUInteger rowBytes = ImageInfo::getRowBytes(described.format, extent.width);
    const NSUInteger layerBytes = ImageInfo::getRegionBytes(described.format, extent.width, extent.height);
    if (described.type == TextureType::Volume) {
        [blit copyFromBuffer:source sourceOffset:offset sourceBytesPerRow:rowBytes sourceBytesPerImage:layerBytes sourceSize:MTLSizeMake(width, height, static_cast<NSUInteger>(extent.depth)) toTexture:image.texture destinationSlice:0 destinationLevel:static_cast<NSUInteger>(level) destinationOrigin:MTLOriginMake(0, 0, 0)];
        return;
    }

    for (int layer = 0; layer < described.layers; ++layer) {
        [blit copyFromBuffer:source sourceOffset:offset + static_cast<NSUInteger>(layer) * layerBytes sourceBytesPerRow:rowBytes sourceBytesPerImage:layerBytes sourceSize:MTLSizeMake(width, height, 1) toTexture:image.texture destinationSlice:static_cast<NSUInteger>(layer) destinationLevel:static_cast<NSUInteger>(level) destinationOrigin:MTLOriginMake(0, 0, 0)];
    }
}

std::unique_ptr<gpu::Device> Device::create(const std::optional<Surface>& surface, const DeviceOptions& options) {
    if (surface && (surface->kind != SurfaceKind::MetalLayer || surface->layer == nullptr)) {
        throw std::runtime_error("The Metal device draws only into a surface that holds a \"CAMetalLayer\".");
    }

    // Metal loads its validation layer with the first device of the process when the environment asks for it.
    if (options.validation) {
        setenv("MTL_DEBUG_LAYER", "1", 0);
    }

    id<MTLDevice> metal = nil;
#if TARGET_OS_OSX || TARGET_OS_MACCATALYST
    if (surface) {
        metal = ((__bridge CAMetalLayer*)surface->layer).preferredDevice;
    }
#endif
    if (metal == nil) {
        metal = MTLCreateSystemDefaultDevice();
    }

    if (metal == nil) {
        throw std::runtime_error("This machine has no GPU that runs Metal.");
    }

    const int samples = surface ? surface->sampleCount : 1;
    std::unique_ptr<Device> device(new Device(std::make_unique<Native>(metal, samples, options.extendedRange, options.displayP3, options.validation)));
    if (surface) {
        device->attachSurface(*surface);
    }

    core::Log::info("The Metal device draws on the GPU \"{}\".", metal.name.UTF8String);
    return device;
}

Device::Device(std::unique_ptr<Native> state) : native(std::move(state)) {}

// A pass that the loss of the GPU cut short still ends its encoder, which Metal asks of every encoder before it goes. The frames that the GPU still runs signal the semaphore as they finish, and it goes back to its first count before it goes, as libdispatch requires.
Device::~Device() {
    if (native->encoder.get() != nil) {
        native->encoder.end();
    }

    if (native->computeEncoder != nil) {
        [native->computeEncoder endEncoding];
    }

    if (native->transferBlit != nil) {
        [native->transferBlit endEncoding];
        [native->transfer commit];
    }

    const int taken = native->frameOpen || native->slotClaimed ? 1 : 0;
    for (int frame = taken; frame < kFramesInFlight; ++frame) {
        dispatch_semaphore_wait(native->signals->semaphore, DISPATCH_TIME_FOREVER);
    }

    for (int frame = 0; frame < kFramesInFlight; ++frame) {
        dispatch_semaphore_signal(native->signals->semaphore);
    }

    reportErrors();
}

gpu::Language Device::getLanguage() const noexcept {
#if TARGET_OS_SIMULATOR
    return Language::MetalIosSimulator;
#elif TARGET_OS_OSX
    return Language::MetalMacos;
#else
    return Language::MetalIos;
#endif
}

gpu::Api Device::getApi() const noexcept {
    return Api::Metal;
}

const gpu::Device::Capabilities& Device::getCapabilities() const noexcept {
    return native->capabilities;
}

NativeHandles Device::getNativeHandles() const noexcept {
    return {.api = Api::Metal, .device = reinterpret_cast<std::uintptr_t>((__bridge void*)native->device), .queue = reinterpret_cast<std::uintptr_t>((__bridge void*)native->queue)};
}

std::string Device::getAdapterName() const {
    return native->device.name.UTF8String;
}

Device::NativeImage Device::getNativeImage(Image image) const {
    const id<MTLTexture> texture = native->images.get(image.id).texture;
    return {.handle = reinterpret_cast<std::uintptr_t>((__bridge void*)texture), .format = static_cast<std::uint32_t>(texture.pixelFormat)};
}

Device::NativeBuffer Device::getNativeBuffer(Buffer buffer) const {
    const Native::BufferEntry& entry = native->buffers.get(buffer.id);
    return {.handle = reinterpret_cast<std::uintptr_t>((__bridge void*)entry.buffer), .offset = native->getRegionOffset(entry)};
}

// Metal tracks the uses of the resources of the device between encoders, so a scope between passes records its own encoders after the encoder of a swapchain pass that waits ends, and its images and buffers keep no state.
Device::NativeScope Device::beginNativeScope(std::span<const NativeUse> uses) {
    if (isLost()) {
        return {};
    }

    native->rules.beginNativeScope(uses, [this](Image image) { return native->findImage(image); }, [this](Buffer buffer) { return native->findBuffer(buffer); });
    openFrame();
    const std::uint64_t commands = reinterpret_cast<std::uintptr_t>((__bridge void*)native->commands);
    if (!native->rules.isPassOpen()) {
        endPendingPass();
        return {.commands = commands};
    }

    const id<MTLRenderCommandEncoder> encoder = native->encoder.get();
    if (encoder == nil) {
        return {};
    }

    const id<MTLTexture> color = native->passDesc.colorAttachments[0].texture;
    const id<MTLTexture> depth = native->passDesc.depthAttachment.texture;
    const id<MTLTexture> first = color != nil ? color : depth;
    return {.commands = commands, .encoder = reinterpret_cast<std::uintptr_t>((__bridge void*)encoder), .colorFormat = static_cast<std::uint32_t>(color.pixelFormat), .depthFormat = static_cast<std::uint32_t>(depth.pixelFormat), .samples = static_cast<int>(first.sampleCount)};
}

void Device::endNativeScope(std::span<const NativeUse> left) {
    if (isLost()) {
        return;
    }

    native->rules.endNativeScope(left);
    if (native->rules.isPassOpen() && native->encoder.get() != nil) {
        native->encoder.restore();
        native->applied = {};
        native->bindingsApplied = false;
    }
}

std::optional<gpu::Device::GpuFrameTime> Device::getGpuFrameTime() const noexcept {
    const std::scoped_lock lock(native->signals->mutex);
    return native->signals->gpuTime;
}

std::optional<double> Device::getInputAge() const noexcept {
    const double seconds = native->signals->inputAge.load(std::memory_order_relaxed);
    return seconds > 0.0 ? std::optional<double>(seconds) : std::nullopt;
}

void Device::setPassTiming(bool enabled) {
    if (native->passCounters) {
        native->passCounters->setEnabled(enabled);
    }
}

std::span<const Device::PassTime> Device::getPassTimes() const noexcept {
    return native->passCounters ? native->passCounters->getTimes() : std::span<const PassTime>();
}

void Device::readPools(std::vector<Pool>& pools) const {
    pools.assign({
        {.name = "images", .used = native->images.size(), .size = native->images.capacity()},
        {.name = "buffers", .used = native->buffers.size(), .size = native->buffers.capacity()},
        {.name = "samplers", .used = native->samplers.size(), .size = native->samplers.capacity()},
        {.name = "programs", .used = native->programs.size(), .size = native->programs.capacity()},
        {.name = "pipelines", .used = native->pipelines.size(), .size = native->pipelines.capacity()},
        {.name = "querySets", .used = native->querySets.size(), .size = native->querySets.capacity()},
    });
}

bool Device::isLost() const noexcept {
    return native->signals->lost.load(std::memory_order_relaxed);
}

// Stream buffers hold a region for each frame in flight in shared memory, which the CPU writes while the GPU reads the regions of the frames before. Dynamic buffers live in the memory of the GPU, where the blits of the frames write them, and a buffer that a blit writes is as long as whole words, since macOS copies no part of one. Immutable buffers live in shared memory on GPUs that share the memory of the CPU, and in the memory of the GPU elsewhere. A Metal buffer serves every usage, so the usages only decide what the contract lets the buffer do.
gpu::Device::Buffer Device::makeBuffer(const BufferDesc& desc) {
    if (isLost()) {
        return {native->buffers.reserve()};
    }

    const BufferRules::Description description = BufferRules::check(desc, native->capabilities);
    const std::size_t size = description.size;

    Native::BufferEntry entry{.description = description};
    @autoreleasepool {
        if (description.update == BufferUpdate::Stream) {
            entry.region = (size + Native::kRegionAlignment - 1U) & ~(Native::kRegionAlignment - 1U);
            entry.buffer = [native->device newBufferWithLength:entry.region * kFramesInFlight options:MTLResourceStorageModeShared];
            entry.contents = entry.buffer == nil ? nullptr : static_cast<std::byte*>(entry.buffer.contents);
            for (std::size_t frame = 0; entry.contents != nullptr && !desc.data.empty() && frame < kFramesInFlight; ++frame) {
                std::memcpy(entry.contents + frame * entry.region, desc.data.data(), size);
            }
        } else if (description.update == BufferUpdate::Immutable && native->unifiedMemory) {
            entry.buffer = [native->device newBufferWithBytes:desc.data.data() length:size options:MTLResourceStorageModeShared];
        } else {
            entry.buffer = [native->device newBufferWithLength:(size + Native::kCopyAlignment - 1U) & ~(Native::kCopyAlignment - 1U) options:MTLResourceStorageModePrivate];
            if (entry.buffer != nil && !desc.data.empty()) {
                native->upload(entry.buffer, desc.data);
            }
        }
    }

    if (entry.buffer == nil) {
        throw std::runtime_error(std::format("The GPU has no memory for the buffer \"{}\" of {} bytes.", desc.label, size));
    }

    if (native->labels && !desc.label.empty()) {
        entry.buffer.label = Native::toText(desc.label);
    }

    RetireQueue<id>::Hold room = native->retired.hold();
    const Buffer made{native->buffers.add(std::move(entry), desc.kept.id)};
    room.keep();
    return made;
}

gpu::Device::Image Device::makeImage(const ImageDesc& desc) {
    if (isLost()) {
        return {native->images.reserve()};
    }

    Native::ImageEntry entry{.texture = nil, .description = ImageRules::check(desc, native->capabilities), .views = {}};
    @autoreleasepool {
        MTLTextureDescriptor* described = native->describeImage(desc);
        if (desc.kind == ImageKind::Sparse) {
            entry.pool = native->tilePools.get(desc.tilePool.id);
            entry.texture = [entry.pool->heap newTextureWithDescriptor:described];
        } else {
            entry.texture = [native->device newTextureWithDescriptor:described];
        }
    }

    if (entry.texture == nil) {
        throw std::runtime_error(std::format("The GPU has no memory for the image \"{}\" of {}x{} pixels.", desc.label, desc.width, desc.height));
    }

    if (native->labels && !desc.label.empty()) {
        entry.texture.label = Native::toText(desc.label);
    }

    if (desc.kind == ImageKind::Storage && desc.mipLevels > 1) {
        entry.levels = Native::makeLevels(entry.texture);
    }

    // The room of the images that leave holds every image of the pool, so none asks for memory as it goes.
    if (entry.pool != nullptr) {
        entry.tiles.emplace(entry.description, Native::readLayout(entry.texture, native->getTileSize(desc.format)));
        entry.pool->leaving.reserve(entry.pool->leaving.size() + entry.pool->images + 1);
        ++entry.pool->images;
    }

    RetireQueue<id>::Hold room = native->retired.hold(entry.levels == nil ? 1 : 2);
    const Image image{native->images.add(std::move(entry), desc.kept.id)};
    room.keep();
    if (desc.kind == ImageKind::Texture) {
        try {
            uploadLevels(image, desc.levels);
        } catch (...) {
            destroy(image);
            throw;
        }
    }

    return image;
}

// The pixels go into a staging buffer of their own, which the transfer command buffer retains until it copied them. The rules of the image checked the size of every level.
void Device::uploadLevels(Image image, std::span<const std::span<const std::byte>> levels) {
    const Native::ImageEntry& entry = native->requireImage(image);
    std::vector<std::size_t> offsets(levels.size());
    std::size_t total = 0;
    for (std::size_t level = 0; level < levels.size(); ++level) {
        offsets[level] = total;
        total += (levels[level].size() + 15U) & ~std::size_t{15U};
    }

    @autoreleasepool {
        id<MTLBuffer> staging = [native->device newBufferWithLength:total options:MTLResourceStorageModeShared];
        if (staging == nil) {
            throw std::runtime_error(std::format("The GPU has no memory to stage the {} bytes of a texture.", total));
        }

        auto* contents = static_cast<std::byte*>(staging.contents);
        const id<MTLBlitCommandEncoder> blit = native->getTransferBlit();
        for (std::size_t level = 0; level < levels.size(); ++level) {
            std::memcpy(contents + offsets[level], levels[level].data(), levels[level].size());
            Native::copyLevel(blit, staging, offsets[level], entry, static_cast<int>(level));
        }
    }
}

// The device keeps a reference to the texture of the owner, which stays the owner's, and draws into its slice. A texture without foveation has the size of the image, and one with foveation the size that its rate map gives for the size of the image.
gpu::Device::Image Device::importImage(const ExternalImage& desc) {
    if (isLost()) {
        return {native->images.reserve()};
    }

    Native::ImageEntry entry{.texture = (__bridge id<MTLTexture>)reinterpret_cast<void*>(static_cast<std::uintptr_t>(desc.handle)), .description = ImageRules::checkExternal(desc, native->capabilities), .views = {}, .layer = desc.layer, .rateMap = nil};
    const bool cube = desc.kind == ExternalImage::Kind::Cube;
    ImageRules::NativeTexture owned{.width = static_cast<int>(entry.texture.width), .height = static_cast<int>(entry.texture.height), .layers = static_cast<int>(entry.texture.arrayLength * (cube ? 6U : 1U)), .sameFormat = entry.texture.pixelFormat == Formats::toPixelFormat(desc.format)};
    if (desc.foveation != 0) {
        entry.rateMap = (__bridge id<MTLRasterizationRateMap>)reinterpret_cast<void*>(static_cast<std::uintptr_t>(desc.foveation));
        const MTLSize screen = entry.rateMap.screenSize;
        const MTLSize shaded = [entry.rateMap physicalSizeForLayer:0];
        owned.screenWidth = static_cast<int>(screen.width);
        owned.screenHeight = static_cast<int>(screen.height);
        owned.shadedWidth = static_cast<int>(shaded.width);
        owned.shadedHeight = static_cast<int>(shaded.height);
    }

    ImageRules::checkNative(desc, owned);

    if (native->labels && !desc.label.empty() && entry.texture.label == nil) {
        entry.texture.label = Native::toText(desc.label);
    }

    RetireQueue<id>::Hold room = native->retired.hold();
    const Image image{native->images.add(std::move(entry), desc.kept.id)};
    room.keep();
    return image;
}

// Core Video makes a texture over each plane of the IOSurface of the pixel buffer, which holds the buffer while the device keeps the textures, so the GPU samples the pixels of the producer without a copy. An IOSurface of a producer reaches Core Video through a pixel buffer over it, which the frame keeps with its textures. Video keeps its luma and its chroma in two textures, which the programs that sample a frame convert.
gpu::Device::Image Device::importFrame(ExternalFrame&& desc) {
    FrameHold hold(std::move(desc.release));
    if (isLost()) {
        return {native->images.reserve()};
    }

    const ImageRules::Description description = ImageRules::checkFrame(desc, native->capabilities);
    NSMutableArray* planes = [NSMutableArray arrayWithCapacity:3];
    auto* buffer = static_cast<CVPixelBufferRef>(reinterpret_cast<void*>(static_cast<std::uintptr_t>(desc.handle)));
    if (desc.kind == FrameKind::IoSurface) {
        auto* surface = static_cast<IOSurfaceRef>(reinterpret_cast<void*>(static_cast<std::uintptr_t>(desc.handle)));
        CVPixelBufferRef wrapped = nullptr;
        const CVReturn result = CVPixelBufferCreateWithIOSurface(kCFAllocatorDefault, surface, nil, &wrapped);
        if (result != kCVReturnSuccess || wrapped == nullptr) {
            ImageRules::refuseFrame();
        }

        [planes addObject:(__bridge_transfer id)wrapped];
        buffer = wrapped;
    }

    const bool sized = std::cmp_equal(CVPixelBufferGetWidth(buffer), desc.width) && std::cmp_equal(CVPixelBufferGetHeight(buffer), desc.height);
    if (CVPixelBufferGetIOSurface(buffer) == nullptr || !sized || CVPixelBufferGetPixelFormatType(buffer) != Native::toPixelBufferFormat(desc)) {
        ImageRules::refuseFrame();
    }

    const bool video = ExternalFrame::isVideo(desc.format);
    const bool deep = desc.format == FrameFormat::P010;
    const std::array<MTLPixelFormat, 2> formats = video ? std::array{deep ? MTLPixelFormatR16Unorm : MTLPixelFormatR8Unorm, deep ? MTLPixelFormatRG16Unorm : MTLPixelFormatRG8Unorm} : std::array{Formats::toPixelFormat(description.format), MTLPixelFormatInvalid};
    CVMetalTextureCacheRef cache = native->getTextureCache();
    const NSUInteger first = planes.count;
    for (std::size_t plane = 0; plane < (video ? 2U : 1U); ++plane) {
        const std::size_t width = plane == 0 ? static_cast<std::size_t>(desc.width) : static_cast<std::size_t>(desc.width / 2);
        const std::size_t height = plane == 0 ? static_cast<std::size_t>(desc.height) : static_cast<std::size_t>(desc.height / 2);
        CVMetalTextureRef made = nullptr;
        const CVReturn result = CVMetalTextureCacheCreateTextureFromImage(kCFAllocatorDefault, cache, buffer, nil, formats[plane], width, height, plane, &made);
        if (result != kCVReturnSuccess || made == nullptr) {
            throw std::runtime_error(std::format("Metal could not show a pixel buffer of {} by {} pixels as a texture, and Core Video answered {}.", desc.width, desc.height, result));
        }

        [planes addObject:(__bridge_transfer id)made];
    }

    Native::ImageEntry entry{.texture = CVMetalTextureGetTexture((__bridge CVMetalTextureRef)planes[first]), .description = description, .views = {}};
    entry.chroma = video ? CVMetalTextureGetTexture((__bridge CVMetalTextureRef)planes[first + 1]) : nil;
    entry.frame = [[HaylenFrameHold alloc] initWithTextures:planes hold:std::move(hold)];
    if (native->labels && !desc.label.empty()) {
        entry.texture.label = Native::toText(desc.label);
    }

    RetireQueue<id>::Hold room = native->retired.hold(2);
    const std::uint64_t image = native->images.add(std::move(entry), desc.kept.id);
    room.keep();
    return {image};
}

// The pixel buffers of video name their range in their format, and their matrix in an attachment that the programs read from the frame.
OSType Device::Native::toPixelBufferFormat(const ExternalFrame& frame) noexcept {
    const std::size_t range = frame.range == ColorRange::Full ? 1U : 0U;
    return kPixelBufferFormats[static_cast<std::size_t>(frame.format)][range];
}

// A view is a texture view of Metal of the same pixel format, which changes the type of a cube or a cube array to a 2D array of its faces without a usage of its own. Metal counts the faces of cubes as slices, as the contract counts layers, and a volume as one slice.
gpu::Device::Image Device::makeView(const ViewDesc& desc) {
    if (isLost()) {
        return {native->images.reserve()};
    }

    Native::ImageEntry& image = native->requireImage(desc.image);
    Native::ImageEntry entry{.texture = nil, .description = ImageRules::checkView(image.description, desc, native->capabilities), .views = {}};
    const NSRange levels = NSMakeRange(static_cast<NSUInteger>(desc.baseMipLevel), static_cast<NSUInteger>(desc.mipLevels));
    const NSRange slices = desc.type == TextureType::Volume ? NSMakeRange(0, 1) : NSMakeRange(static_cast<NSUInteger>(desc.baseLayer), static_cast<NSUInteger>(desc.layers));
    @autoreleasepool {
        entry.texture = [image.texture newTextureViewWithPixelFormat:image.texture.pixelFormat textureType:Formats::toTextureType(desc.type, false) levels:levels slices:slices];
    }

    if (entry.texture == nil) {
        throw std::runtime_error(std::format("Metal could not make the view \"{}\" of an image.", desc.label));
    }

    if (native->labels && !desc.label.empty()) {
        entry.texture.label = Native::toText(desc.label);
    }

    // The records of the table never move, so the image keeps its place while the view takes one, and its list holds room for the view first.
    image.views.reserve(image.views.size() + 1);
    RetireQueue<id>::Hold room = native->retired.hold();
    const std::uint64_t view = native->images.add(std::move(entry), desc.kept.id);
    room.keep();
    image.views.push_back(view);
    return {view};
}

// Metal places the tail of an image itself and tells its place only of a texture, so the device makes one without memory.
gpu::Device::TileLayout Device::getTileLayout(const ImageDesc& desc) const {
    if (isLost() || desc.type != TextureType::Flat || !native->capabilities.getFormat(desc.format).sparse) {
        return {};
    }

    if (native->layoutHeap == nil) {
        native->layoutHeap = native->makeTileHeap(1);
    }

    @autoreleasepool {
        const id<MTLTexture> texture = [native->layoutHeap newTextureWithDescriptor:native->describeImage(desc)];
        return texture == nil ? TileLayout{} : Native::readLayout(texture, native->getTileSize(desc.format));
    }
}

gpu::Device::TilePool Device::makeTilePool(const TilePoolDesc& desc) {
    if (isLost()) {
        return {native->tilePools.reserve()};
    }

    SparseTiles::checkPool(desc, native->capabilities);
    auto pool = std::make_shared<Native::TilePoolEntry>(Native::TilePoolEntry{.heap = native->makeTileHeap(desc.tiles), .tiles = desc.tiles, .leaving = {}});
    if (pool->heap == nil) {
        throw std::runtime_error(std::format("The GPU has no memory for the {} tiles of \"{}\".", desc.tiles, desc.label));
    }

    if (native->labels && !desc.label.empty()) {
        pool->heap.label = Native::toText(desc.label);
    }

    RetireQueue<id>::Hold room = native->retired.hold();
    const TilePool made{native->tilePools.add(std::move(pool), desc.kept.id)};
    room.keep();
    return made;
}

void Device::destroy(TilePool pool) noexcept {
    if (std::optional<std::shared_ptr<Native::TilePoolEntry>> entry = native->tilePools.remove(pool.id)) {
        native->letGo(*entry);
    }
}

// The heap follows the hazards of its textures, so a tile that moves from one image to another waits for the draws that read it.
id<MTLHeap> Device::Native::makeTileHeap(int tiles) const {
    @autoreleasepool {
        MTLHeapDescriptor* described = [MTLHeapDescriptor new];
        described.type = MTLHeapTypeSparse;
        described.storageMode = MTLStorageModePrivate;
        described.hazardTrackingMode = MTLHazardTrackingModeTracked;
        described.sparsePageSize = MTLSparsePageSize64;
        described.size = static_cast<NSUInteger>(tiles) * kTileBytes;
        return [device newHeapWithDescriptor:described];
    }
}

MTLSize Device::Native::getTileSize(PixelFormat format) const {
    return [device sparseTileSizeWithTextureType:MTLTextureType2D pixelFormat:Formats::toPixelFormat(format) sampleCount:1 sparsePageSize:MTLSparsePageSize64];
}

gpu::Device::TileLayout Device::Native::readLayout(id<MTLTexture> texture, MTLSize tile) {
    const NSUInteger levels = texture.mipmapLevelCount;
    const NSUInteger tail = std::min(texture.firstMipmapInTail, levels);
    const int tiles = tail < levels ? static_cast<int>((texture.tailSizeInBytes + kTileBytes - 1) / kTileBytes) : 0;
    return {.tileWidth = static_cast<int>(tile.width), .tileHeight = static_cast<int>(tile.height), .tailLevel = static_cast<int>(tail), .tailTiles = tiles};
}

void Device::Native::mapTile(id<MTLResourceStateCommandEncoder> mapping, id<MTLTexture> texture, int mipLevel, int x, int y, bool bound) const {
    const MTLSparseTextureMappingMode mode = bound ? MTLSparseTextureMappingModeMap : MTLSparseTextureMappingModeUnmap;
    const MTLRegion region = MTLRegionMake2D(static_cast<NSUInteger>(x), static_cast<NSUInteger>(y), 1, 1);
    [mapping updateTextureMapping:texture mode:mode region:region mipLevel:static_cast<NSUInteger>(mipLevel) slice:0];
}

// The tiles of the images that were destroyed go back to the heap before others take them, since their textures live until the frames in flight finished.
void Device::Native::takeBack(id<MTLResourceStateCommandEncoder> mapping, TilePoolEntry& pool) {
    for (LeavingImage& image : pool.leaving) {
        image.tiles.visitBound([&](int mipLevel, int x, int y) { mapTile(mapping, image.texture, mipLevel, x, y, false); });
        retired.retire(image.texture, frameNumber);
    }

    pool.leaving.clear();
}

void Device::Native::retireImage(ImageEntry& entry) noexcept {
    --entry.pool->images;
    if (entry.tiles->getBoundCount() == 0) {
        retired.retire(entry.texture, frameNumber);
    } else {
        entry.pool->bound -= entry.tiles->getBoundCount();
        entry.pool->leaving.push_back({.texture = entry.texture, .tiles = std::move(*entry.tiles)});
    }

    letGo(entry.pool);
}

// The last one to hold a pool lets go of its heap and of the images whose tiles nothing takes any more.
void Device::Native::letGo(std::shared_ptr<TilePoolEntry>& pool) noexcept {
    if (pool.use_count() == 1) {
        for (const LeavingImage& image : pool->leaving) {
            retired.retire(image.texture, frameNumber);
        }

        retired.retire(pool->heap, frameNumber);
    }

    pool.reset();
}

gpu::Device::QuerySet Device::makeQuerySet(const QuerySetDesc& desc) {
    if (isLost()) {
        return {native->querySets.reserve()};
    }

    QueryResults::check(desc, native->capabilities);
    Native::QuerySetEntry entry{.results = QueryResults(desc.count, kFramesInFlight)};
    for (id<MTLBuffer> __strong& answers : entry.answers) {
        answers = [native->device newBufferWithLength:static_cast<NSUInteger>(desc.count) * sizeof(std::uint64_t) options:MTLResourceStorageModeShared];
        if (answers == nil) {
            throw std::runtime_error(std::format("The GPU has no memory for the set \"{}\" of {} occlusion queries.", desc.label, desc.count));
        }

        if (native->labels && !desc.label.empty()) {
            answers.label = Native::toText(desc.label);
        }
    }

    RetireQueue<id>::Hold room = native->retired.hold(entry.answers.size());
    const QuerySet made{native->querySets.add(std::move(entry), desc.kept.id)};
    room.keep();
    return made;
}

std::optional<bool> Device::getOcclusionResult(QuerySet queries, int index) const {
    if (isLost()) {
        return std::nullopt;
    }

    return native->querySets.get(queries.id).results.getResult(index);
}

gpu::Device::Sampler Device::makeSampler(const SamplerDesc& desc) {
    if (isLost()) {
        return {native->samplers.reserve()};
    }

    const SamplerRules::Description description = SamplerRules::check(desc, native->capabilities);
    id<MTLSamplerState> sampler = nil;
    @autoreleasepool {
        MTLSamplerDescriptor* made = [MTLSamplerDescriptor new];
        made.minFilter = Formats::toFilter(desc.minification);
        made.magFilter = Formats::toFilter(desc.magnification);
        made.mipFilter = Formats::toMipFilter(desc.mipmap);
        made.sAddressMode = Formats::toAddressMode(desc.wrapU);
        made.tAddressMode = Formats::toAddressMode(desc.wrapV);
        made.rAddressMode = Formats::toAddressMode(desc.wrapW);
        made.lodMinClamp = desc.minLod;
        made.lodMaxClamp = desc.maxLod;
        made.maxAnisotropy = static_cast<NSUInteger>(desc.maxAnisotropy);
        made.borderColor = Formats::toBorderColor(desc.borderColor);
        if (desc.compare) {
            made.compareFunction = Formats::toCompareFunction(*desc.compare);
        }

        if (native->labels && !desc.label.empty()) {
            made.label = Native::toText(desc.label);
        }

        sampler = [native->device newSamplerStateWithDescriptor:made];
    }

    if (sampler == nil) {
        throw std::runtime_error(std::format("Metal could not make the sampler \"{}\".", desc.label));
    }

    RetireQueue<id>::Hold room = native->retired.hold();
    const Sampler made{native->samplers.add({.state = sampler, .description = description}, desc.kept.id)};
    room.keep();
    return made;
}

// The stages come from the library cache, where a program that `prepareProgram` announced finds its libraries made or in the making on the queue of preparations. The bytecode of a stage is the Metal library that its package holds next to its source.
gpu::Device::Program Device::makeProgram(const ProgramDesc& desc) {
    if (isLost()) {
        return {native->programs.reserve()};
    }

    const ProgramSlots::Description slots = ProgramSlots::check(desc, native->capabilities, getLanguage());
    const int firstVertexBuffer = static_cast<int>(Native::kFirstVertexBuffer);
    ProgramSlots::checkRegisters(desc, {.blocks = {.end = firstVertexBuffer}, .storageBuffers = {.end = firstVertexBuffer}, .storageImages = {.end = static_cast<int>(EncoderState::kTextureSlots)}, .textures = {.end = static_cast<int>(EncoderState::kTextureSlots)}, .samplers = {.end = static_cast<int>(EncoderState::kSamplerSlots)}});

    const auto bindings = std::make_shared<Native::ProgramBindings>();
    const std::array<int, 3>& size = desc.workgroupSize;
    bindings->workgroup = MTLSizeMake(static_cast<NSUInteger>(size[0]), static_cast<NSUInteger>(size[1]), static_cast<NSUInteger>(size[2]));
    for (const BlockBinding& block : desc.blocks) {
        bindings->blocks[static_cast<std::size_t>(block.slot)] = {.used = true, .stages = block.stages, .size = block.size, .binding = static_cast<NSUInteger>(block.binding)};
    }

    for (const StorageBinding& storage : desc.storageBuffers) {
        bindings->storageBuffers.push_back({.slot = static_cast<std::size_t>(storage.slot), .stage = storage.stage, .minimum = BufferRules::getStorageMinimum(storage), .binding = static_cast<NSUInteger>(storage.binding)});
    }

    for (const TextureBinding& texture : desc.textures) {
        if (texture.binding >= native->textureBindings) {
            throw std::runtime_error(std::format("The program \"{}\" binds a texture at index {}, and the GPU \"{}\" binds textures up to index {}.", desc.label, texture.binding, native->device.name.UTF8String, native->textureBindings - 1));
        }

        if ((slots.chromaTextures & (1U << static_cast<unsigned>(texture.slot))) == 0) {
            bindings->textures.push_back({.slot = static_cast<std::size_t>(texture.slot), .stage = texture.stage, .binding = static_cast<NSUInteger>(texture.binding)});
        }
    }

    for (const FrameBinding& frame : desc.frames) {
        const auto chroma = std::ranges::find(desc.textures, frame.planes->chroma, &TextureBinding::slot);
        bindings->frames.push_back({.texture = static_cast<std::size_t>(frame.texture), .stage = frame.stage, .chroma = static_cast<NSUInteger>(chroma->binding), .conversion = static_cast<std::size_t>(frame.planes->conversion)});
    }

    for (const SamplerBinding& sampler : desc.samplers) {
        bindings->samplers.push_back({.slot = static_cast<std::size_t>(sampler.slot), .stage = sampler.stage, .binding = static_cast<NSUInteger>(sampler.binding)});
    }

    for (const StorageImageBinding& image : desc.storageImages) {
        if (image.binding >= native->textureBindings) {
            throw std::runtime_error(std::format("The program \"{}\" binds a storage image at index {}, and the GPU \"{}\" binds textures up to index {}.", desc.label, image.binding, native->device.name.UTF8String, native->textureBindings - 1));
        }

        bindings->storageImages.push_back({.slot = static_cast<std::size_t>(image.slot), .stage = Stage::Compute, .binding = static_cast<NSUInteger>(image.binding)});
    }

    Native::ProgramEntry entry{.bindings = bindings, .slots = slots};
    const auto started = std::chrono::steady_clock::now();
    if (desc.isCompute()) {
        native->loadComputeStage(entry, desc);
    } else {
        native->loadRenderStages(entry, desc);
    }

    core::Log::debug("The Metal device made the program \"{}\" in {:.2f} ms.", desc.label, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count());
    return {native->programs.add(std::move(entry), desc.kept.id)};
}

gpu::Device::Preparation Device::prepareProgram(const ProgramDesc& desc, core::SerialQueue& preparations) {
    if (isLost()) {
        return {};
    }

    std::vector<std::function<bool()>> stages;
    for (const StageCode* stage : {&desc.vertex, &desc.fragment, &desc.compute}) {
        if (!stage->source.empty()) {
            stages.push_back(native->libraries.prepare(stage->source, stage->bytecode, preparations));
        }
    }

    // clang-format off
    return Preparation([stages = std::move(stages)] {
        return std::ranges::all_of(stages, [](const std::function<bool()>& ended) { return ended(); });
    });
    // clang-format on
}

gpu::Device::Pipeline Device::makePipeline(const PipelineDesc& desc) {
    if (isLost()) {
        return {native->pipelines.reserve()};
    }

    const Native::ProgramEntry& program = native->requireProgram(desc.program);
    const PipelineRules::Description description = PipelineRules::check(desc, program.slots, native->capabilities);

    const bool depth = desc.swapchain || desc.depthStencil.format.has_value();
    const bool stencil = desc.swapchain || (desc.depthStencil.format && ImageInfo::hasStencil(*desc.depthStencil.format));
    Native::PipelineEntry entry{.program = program.bindings, .primitive = Formats::toPrimitiveType(desc.primitive), .cull = Formats::toCullMode(desc.cullMode), .winding = Formats::toWinding(desc.frontFace), .depthBias = desc.depthStencil.depthBias, .depthBiasSlope = desc.depthStencil.depthBiasSlope, .buffers = desc.buffers.size(), .description = description};
    if (desc.indexType != IndexType::None) {
        entry.indexType = desc.indexType == IndexType::Uint32 ? MTLIndexTypeUInt32 : MTLIndexTypeUInt16;
        entry.indexSize = desc.indexType == IndexType::Uint32 ? 4 : 2;
    }

    MTLRenderPipelineDescriptor* made = [MTLRenderPipelineDescriptor new];
    @autoreleasepool {
        made.vertexFunction = program.vertex;
        made.fragmentFunction = program.fragment;
        made.inputPrimitiveTopology = Formats::toTopologyClass(desc.primitive);
        made.rasterSampleCount = static_cast<NSUInteger>(desc.swapchain ? native->swapchain.getSampleCount() : desc.sampleCount);
        made.alphaToCoverageEnabled = desc.alphaToCoverage;

        MTLVertexDescriptor* vertices = [MTLVertexDescriptor vertexDescriptor];
        for (const VertexAttribute& attribute : desc.attributes) {
            MTLVertexAttributeDescriptor* described = vertices.attributes[static_cast<NSUInteger>(attribute.location)];
            described.format = Formats::toVertexFormat(attribute.format);
            described.offset = static_cast<NSUInteger>(attribute.offset);
            described.bufferIndex = Native::kFirstVertexBuffer + static_cast<NSUInteger>(attribute.buffer);
        }

        // Metal refuses the layout of a buffer that no attribute reads, such as the one with the normals of a mesh in a pass that draws its positions alone.
        for (std::size_t index = 0; index < desc.buffers.size(); ++index) {
            const bool used = std::ranges::any_of(desc.attributes, [index](const VertexAttribute& attribute) { return static_cast<std::size_t>(attribute.buffer) == index; });
            if (!used) {
                continue;
            }

            MTLVertexBufferLayoutDescriptor* layout = vertices.layouts[Native::kFirstVertexBuffer + index];
            layout.stride = static_cast<NSUInteger>(desc.buffers[index].stride);
            layout.stepFunction = desc.buffers[index].perInstance ? MTLVertexStepFunctionPerInstance : MTLVertexStepFunctionPerVertex;
            layout.stepRate = desc.buffers[index].perInstance ? static_cast<NSUInteger>(program.slots.views) : 1;
        }

        made.vertexDescriptor = vertices;

        const std::size_t targets = desc.swapchain ? 1U : desc.colors.size();
        for (std::size_t index = 0; index < targets; ++index) {
            const ColorTarget color = index < desc.colors.size() ? desc.colors[index] : ColorTarget{};
            MTLRenderPipelineColorAttachmentDescriptor* target = made.colorAttachments[index];
            target.pixelFormat = desc.swapchain ? native->swapchain.getColorFormat() : Formats::toPixelFormat(color.format);
            target.writeMask = Formats::toColorWriteMask(color.writeMask);
            target.blendingEnabled = color.blend.enabled;
            target.sourceRGBBlendFactor = Formats::toBlendFactor(color.blend.sourceColor);
            target.destinationRGBBlendFactor = Formats::toBlendFactor(color.blend.destinationColor);
            target.rgbBlendOperation = Formats::toBlendOperation(color.blend.colorOperation);
            target.sourceAlphaBlendFactor = Formats::toBlendFactor(color.blend.sourceAlpha);
            target.destinationAlphaBlendFactor = Formats::toBlendFactor(color.blend.destinationAlpha);
            target.alphaBlendOperation = Formats::toBlendOperation(color.blend.alphaOperation);
        }

        const MTLPixelFormat depthFormat = desc.swapchain ? Swapchain::kDepthFormat : (depth ? Formats::toPixelFormat(*desc.depthStencil.format) : MTLPixelFormatInvalid);
        made.depthAttachmentPixelFormat = depthFormat;
        made.stencilAttachmentPixelFormat = stencil ? depthFormat : MTLPixelFormatInvalid;
        if (native->labels && !desc.label.empty()) {
            made.label = Native::toText(desc.label);
        }
    }

    const bool background = desc.compileQueue != nullptr;
    entry.progress = background ? PipelineState::Compiling : PipelineState::Ready;
    if (!background) {
        entry.state = native->makePipelineState(made, desc.label);
        native->tally.record(false);
    }

    entry.depthStencil = native->getDepthStencilState(desc.depthStencil, depth, stencil);
    RetireQueue<id>::Hold room = native->retired.hold();
    const Pipeline pipeline{native->pipelines.add(std::move(entry), desc.kept.id)};
    room.keep();
    if (background) {
        native->compilePipeline(made, pipeline.id, desc.label);
    }

    return pipeline;
}

gpu::Device::Pipeline Device::makeComputePipeline(const ComputePipelineDesc& desc) {
    if (isLost()) {
        return {native->pipelines.reserve()};
    }

    const Native::ProgramEntry& program = native->requireProgram(desc.program);
    Native::PipelineEntry entry{.program = program.bindings, .description = PipelineRules::checkCompute(program.slots)};
    RetireQueue<id>::Hold room = native->retired.hold();
    if (desc.compileQueue != nullptr) {
        entry.progress = PipelineState::Compiling;
        id<MTLFunction> function = program.compute;
        const MTLSize workgroup = program.bindings->workgroup;
        const Pipeline pipeline{native->pipelines.add(std::move(entry), desc.kept.id)};
        room.keep();
        native->compileComputePipeline(function, workgroup, pipeline.id, desc.label);
        return pipeline;
    }

    std::string failure;
    @autoreleasepool {
        NSError* error = nil;
        entry.computeState = [native->device newComputePipelineStateWithFunction:program.compute error:&error];
        if (entry.computeState == nil) {
            failure = Native::describeFailure(error);
        }
    }

    if (entry.computeState == nil) {
        throw std::runtime_error(std::format("Metal could not make the compute pipeline \"{}\". {}", desc.label, failure));
    }

    native->tally.record(false);
    const std::string refusal = Native::checkWorkgroup(entry.computeState, program.bindings->workgroup, desc.label);
    if (!refusal.empty()) {
        throw std::runtime_error(refusal);
    }

    const Pipeline pipeline{native->pipelines.add(std::move(entry), desc.kept.id)};
    room.keep();
    return pipeline;
}

// A lost device makes empty pipelines, which compile nothing.
gpu::Device::PipelineState Device::getPipelineState(Pipeline pipeline) const {
    if (isLost()) {
        return PipelineState::Ready;
    }

    return native->pipelines.get(pipeline.id).progress;
}

// Metal answers a pipeline that an earlier run compiled from its own cache without telling it from one that it compiles now, so each one counts as compiled.
gpu::Device::PipelineCounts Device::getPipelineCounts() const noexcept {
    return native->tally.getCounts();
}

// Metal keeps the compiled pipelines of every app between its runs in a cache of the system, and Apple advises against writing a `MTLBinaryArchive` while an app runs, so the device keeps none of its own.
void Device::keepPipelines(core::SerialQueue&) {}

void Device::continueHandles(std::uint32_t losses, std::size_t slots) noexcept {
    native->buffers.continueAfter(losses, slots);
    native->images.continueAfter(losses, slots);
    native->samplers.continueAfter(losses, slots);
    native->programs.continueAfter(losses, slots);
    native->pipelines.continueAfter(losses, slots);
    native->querySets.continueAfter(losses, slots);
    native->tilePools.continueAfter(losses, slots);
    native->bundles.continueAfter(losses, slots);
}

std::size_t Device::getLastSlot() const noexcept {
    return std::max({native->buffers.getLastSlot(), native->images.getLastSlot(), native->samplers.getLastSlot(), native->programs.getLastSlot(), native->pipelines.getLastSlot(), native->querySets.getLastSlot(), native->tilePools.getLastSlot(), native->bundles.getLastSlot()});
}

void Device::destroy(Buffer buffer) noexcept {
    if (std::optional<Native::BufferEntry> entry = native->buffers.remove(buffer.id)) {
        native->retired.retire(entry->buffer, native->frameNumber);
    }
}

// An image takes its views with it, and a view leaves the list of its image.
void Device::destroy(Image image) noexcept {
    std::optional<Native::ImageEntry> entry = native->images.remove(image.id);
    if (!entry) {
        return;
    }

    if (entry->tiles) {
        native->retireImage(*entry);
    } else {
        native->retired.retire(entry->texture, native->frameNumber);
    }

    if (entry->levels != nil) {
        native->retired.retire(entry->levels, native->frameNumber);
    }

    for (const Native::LayeredView& view : entry->layered) {
        native->retired.retire(view.texture, native->frameNumber);
    }

    if (entry->frame != nil) {
        native->retired.retire(entry->frame, native->frameNumber);
    }

    if (entry->description.isView()) {
        Native::ImageEntry* viewed = native->images.find(entry->description.viewed.id);
        if (viewed != nullptr) {
            std::erase(viewed->views, image.id);
        }

        return;
    }

    for (const std::uint64_t view : entry->views) {
        if (std::optional<Native::ImageEntry> removed = native->images.remove(view)) {
            native->retired.retire(removed->texture, native->frameNumber);
        }
    }
}

void Device::destroy(Sampler sampler) noexcept {
    if (std::optional<Native::SamplerEntry> entry = native->samplers.remove(sampler.id)) {
        native->retired.retire(entry->state, native->frameNumber);
    }
}

void Device::destroy(QuerySet queries) noexcept {
    if (std::optional<Native::QuerySetEntry> entry = native->querySets.remove(queries.id)) {
        for (const id<MTLBuffer>& answers : entry->answers) {
            native->retired.retire(answers, native->frameNumber);
        }
    }
}

// Pipelines hold the code and the bindings of their program, so its functions go at once and only the libraries leave the cache.
void Device::destroy(Program program) noexcept {
    if (std::optional<Native::ProgramEntry> entry = native->programs.remove(program.id)) {
        native->releaseLibraries(*entry);
    }
}

void Device::destroy(Pipeline pipeline) noexcept {
    native->rules.destroy(pipeline);
    if (std::optional<Native::PipelineEntry> entry = native->pipelines.remove(pipeline.id)) {
        const id state = entry->computeState != nil ? id(entry->computeState) : id(entry->state);
        native->retired.retire(state, native->frameNumber);
    }
}

void Device::destroy(Bundle bundle) noexcept {
    native->bundles.destroy(bundle);
}

// A stream buffer takes the bytes in the region of the frame at once. A dynamic buffer takes them through the upload arena of the frame and a blit between the passes around the write.
void Device::writeBuffer(Buffer buffer, std::size_t offset, std::span<const std::byte> data) {
    if (isLost()) {
        return;
    }

    native->rules.requireNoPass(ContractError::Rule::BufferWrite);
    const Native::BufferEntry& entry = native->requireBuffer(buffer);
    BufferRules::checkWrite(entry.description, offset, data.size());
    native->rules.writeBuffer(buffer, entry.description.update);

    if (entry.description.update == BufferUpdate::Stream) {
        openFrame();
        std::memcpy(entry.contents + native->getRegionOffset(entry) + offset, data.data(), data.size());
        return;
    }

    if (data.empty()) {
        return;
    }

    prepareCopy();
    const UploadMemory::Arena::Allocation staged = native->uploads.allocate(data.size(), Native::kCopyAlignment);
    std::memcpy(staged.data, data.data(), data.size());
    @autoreleasepool {
        const id<MTLBlitCommandEncoder> blit = [native->commands blitCommandEncoder];
        [blit copyFromBuffer:staged.memory->buffer sourceOffset:staged.offset toBuffer:entry.buffer destinationOffset:offset size:data.size()];
        [blit endEncoding];
    }
}

void Device::copyBuffer(Buffer source, std::size_t sourceOffset, Buffer destination, std::size_t destinationOffset, std::size_t size) {
    if (isLost()) {
        return;
    }

    native->rules.requireNoPass(ContractError::Rule::BufferWrite);
    const Native::BufferEntry& from = native->requireBuffer(source);
    const Native::BufferEntry& to = native->requireBuffer(destination);
    BufferRules::checkCopy(source, from.description, sourceOffset, destination, to.description, destinationOffset, size);
    native->rules.copyBuffer(destination);

    prepareCopy();
    @autoreleasepool {
        const id<MTLBlitCommandEncoder> blit = [native->commands blitCommandEncoder];
        [blit copyFromBuffer:from.buffer sourceOffset:sourceOffset toBuffer:to.buffer destinationOffset:destinationOffset size:size];
        [blit endEncoding];
    }
}

// The blit copies the rows of blocks from the buffer into the level of the slice, whose size in pixels Metal rounds up to whole blocks itself.
void Device::copyBlocks(Buffer source, std::size_t offset, Image destination, int mipLevel, int layer) {
    if (isLost()) {
        return;
    }

    native->rules.requireNoPass(ContractError::Rule::ImageWrite);
    const Native::BufferEntry& from = native->requireBuffer(source);
    const Native::ImageEntry& image = native->requireImage(destination);
    ImageRules::checkBlocks(from.description, offset, image.description, mipLevel, layer, native->capabilities);
    native->rules.copyBlocks();

    const ImageInfo::Extent level = image.description.getLevelExtent(mipLevel);
    const NSUInteger rowBytes = ImageInfo::getBlockRowPitch(image.description.format, level.width);
    const NSUInteger levelBytes = ImageInfo::getBlockCopyBytes(image.description.format, level.width, level.height);
    const MTLSize size = MTLSizeMake(static_cast<NSUInteger>(level.width), static_cast<NSUInteger>(level.height), 1);
    prepareCopy();
    @autoreleasepool {
        const id<MTLBlitCommandEncoder> blit = [native->commands blitCommandEncoder];
        [blit copyFromBuffer:from.buffer sourceOffset:offset sourceBytesPerRow:rowBytes sourceBytesPerImage:levelBytes sourceSize:size toTexture:image.texture destinationSlice:static_cast<NSUInteger>(layer) destinationLevel:static_cast<NSUInteger>(mipLevel) destinationOrigin:MTLOriginMake(0, 0, 0)];
        [blit endEncoding];
    }
}

// The mappings run in the command buffer of the frame, so the frames before it read the tiles that they were recorded with. A binding that breaks the contract keeps the ones before it.
void Device::bindTiles(std::span<const TileBinding> bindings) {
    if (isLost()) {
        return;
    }

    native->rules.bindTiles();
    if (bindings.empty()) {
        return;
    }

    openFrame();
    @autoreleasepool {
        const id<MTLResourceStateCommandEncoder> encoder = [native->commands resourceStateCommandEncoder];
        try {
            for (const TileBinding& binding : bindings) {
                Native::ImageEntry& image = native->images.get(binding.image.id);
                if (!image.tiles) {
                    SparseTiles::refuse();
                }

                Native::TilePoolEntry& pool = *image.pool;
                const int taken = image.tiles->change(binding, pool.tiles - pool.bound);
                native->takeBack(encoder, pool);
                native->mapTile(encoder, image.texture, binding.mipLevel, binding.x, binding.y, binding.bound);
                pool.bound += taken;
            }
        } catch (...) {
            [encoder endEncoding];
            throw;
        }

        [encoder endEncoding];
    }
}

// Every image goes into the upload arena of the frame before the blit copies any of them, and the blit runs before the first pass and the first mip generation of the frame. A layer of a volume is a slice of Metal at the depth of its origin, and every other layer a slice of the texture.
void Device::writeImages(std::span<const ImageWrite> writes) {
    if (isLost()) {
        return;
    }

    native->rules.writeImages();
    openFrame();

    for (const ImageWrite& write : writes) {
        const Native::ImageEntry& image = native->requireImage(write.image);
        ImageRules::checkWrite(image.description, write);
        if (image.tiles) {
            image.tiles->checkWrite(write);
        }
    }

    native->rules.checkDistinctWrites(writes, [this](Image image) -> const ImageRules::Description& { return native->requireImage(image).description; });
    if (writes.empty()) {
        return;
    }

    native->staged.clear();
    for (const ImageWrite& write : writes) {
        const UploadMemory::Arena::Allocation staged = native->uploads.allocate(write.pixels.size(), 16);
        std::memcpy(staged.data, write.pixels.data(), write.pixels.size());
        native->staged.push_back(staged);
    }

    @autoreleasepool {
        const id<MTLBlitCommandEncoder> blit = [native->commands blitCommandEncoder];
        for (std::size_t index = 0; index < writes.size(); ++index) {
            const ImageWrite& write = writes[index];
            const Native::ImageEntry& image = native->requireImage(write.image);
            const bool volume = image.description.type == TextureType::Volume;
            const Region& region = write.region;
            const NSUInteger rowBytes = ImageInfo::getRowBytes(image.description.format, region.width);
            const MTLSize size = MTLSizeMake(static_cast<NSUInteger>(region.width), static_cast<NSUInteger>(region.height), 1);
            const MTLOrigin origin = MTLOriginMake(static_cast<NSUInteger>(region.x), static_cast<NSUInteger>(region.y), volume ? static_cast<NSUInteger>(write.layer) : 0);
            const NSUInteger slice = volume ? 0 : static_cast<NSUInteger>(write.layer);
            [blit copyFromBuffer:native->staged[index].memory->buffer sourceOffset:native->staged[index].offset sourceBytesPerRow:rowBytes sourceBytesPerImage:rowBytes * size.height sourceSize:size toTexture:image.texture destinationSlice:slice destinationLevel:static_cast<NSUInteger>(write.mipLevel) destinationOrigin:origin];
        }

        [blit endEncoding];
    }
}

// A blit fills every smaller level of every slice from the first level, after the passes and copies before it and before the passes after it.
void Device::generateMipmaps(Image image) {
    if (isLost()) {
        return;
    }

    native->rules.requireNoPass(ContractError::Rule::Mipmaps);
    const Native::ImageEntry& entry = native->requireImage(image);
    ImageRules::checkMipmaps(entry.description, native->capabilities);
    native->rules.generateMipmaps();

    prepareCopy();
    @autoreleasepool {
        const id<MTLBlitCommandEncoder> blit = [native->commands blitCommandEncoder];
        [blit generateMipmapsForTexture:entry.texture];
        [blit endEncoding];
    }
}

// The pass passes its rules before the swapchain pass that waits ends, so a refused pass leaves the device as it was, and a pass whose recording fails closes again, so it leaves no pass open.
void Device::beginPass(const PassDesc& desc) {
    if (isLost()) {
        return;
    }

    const Swapchain* chain = native->findSwapchain(desc.surface);
    const std::optional<int> samples = chain != nullptr ? std::optional<int>(chain->getSampleCount()) : std::nullopt;
    const PassRules::Extent extent = native->rules.beginPass(desc, native->capabilities, samples, [this](Image image) { return native->findImage(image); });
    openFrame();
    native->landPipelines();

    ++native->passSerial;
    native->applied = {};
    native->bindingsApplied = false;

    try {
        if (desc.colors.empty() && !desc.depthStencil) {
            beginSwapchainPass(desc);
        } else {
            beginOffscreenPass(desc, extent);
        }
    } catch (...) {
        native->rules.abandonPass();
        throw;
    }
}

// A pass that keeps what the swapchain pass before it drew continues in its encoder, so the color, the depth and the stencil stay in tile memory. Otherwise the multisampled color and the depth and stencil start cleared, since no pass stores them.
void Device::beginSwapchainPass(const PassDesc& desc) {
    Swapchain& chain = native->requireSwapchain(desc.surface);
    native->swapchainPass = true;
    if (native->swapchainPending && native->pendingSurface == desc.surface && desc.load == Load::Keep) {
        native->swapchainPending = false;
        native->encoder.resetViewport();
        return;
    }

    endPendingPass();
    native->pendingSurface = desc.surface;

    if (!chain.acquire()) {
        return;
    }

    MTLRenderPassDescriptor* pass = native->passDesc;
    pass.renderTargetArrayLength = 0;
    pass.visibilityResultBuffer = nil;
    const id<MTLTexture> drawable = chain.getDrawable().texture;
    const id<MTLTexture> multisample = chain.getMultisampleTexture();
    const MTLLoadAction colorLoad = desc.load == Load::Keep && multisample != nil ? MTLLoadActionClear : Formats::toLoadAction(desc.load);

    for (NSUInteger index = 1; index < kMaxColorTargets; ++index) {
        pass.colorAttachments[index].texture = nil;
    }

    MTLRenderPassColorAttachmentDescriptor* color = pass.colorAttachments[0];
    color.texture = multisample != nil ? multisample : drawable;
    color.resolveTexture = multisample != nil ? drawable : nil;
    color.level = 0;
    pass.rasterizationRateMap = nil;
    color.slice = 0;
    color.depthPlane = 0;
    color.resolveLevel = 0;
    color.resolveSlice = 0;
    color.resolveDepthPlane = 0;
    color.loadAction = colorLoad;
    color.storeAction = multisample != nil ? MTLStoreActionMultisampleResolve : MTLStoreActionStore;
    color.clearColor = Formats::toClearColor(desc.clear);

    const MTLLoadAction depthLoad = desc.load == Load::Keep ? MTLLoadActionClear : Formats::toLoadAction(desc.load);
    pass.depthAttachment.texture = chain.getDepthTexture();
    pass.depthAttachment.level = 0;
    pass.depthAttachment.slice = 0;
    pass.depthAttachment.loadAction = depthLoad;
    pass.depthAttachment.storeAction = MTLStoreActionDontCare;
    pass.depthAttachment.clearDepth = desc.clearDepth;
    pass.depthAttachment.resolveTexture = nil;
    pass.stencilAttachment.texture = chain.getDepthTexture();
    pass.stencilAttachment.level = 0;
    pass.stencilAttachment.slice = 0;
    pass.stencilAttachment.loadAction = depthLoad;
    pass.stencilAttachment.storeAction = MTLStoreActionDontCare;
    pass.stencilAttachment.clearStencil = desc.clearStencil;

    measurePass(desc.label);
    @autoreleasepool {
        native->encoder.begin([native->commands renderCommandEncoderWithDescriptor:pass], static_cast<int>(drawable.width), static_cast<int>(drawable.height));
    }

    if (native->labels && !desc.label.empty()) {
        native->encoder.get().label = Native::toText(desc.label);
    }
}

void Device::beginOffscreenPass(const PassDesc& desc, const PassRules::Extent& extent) {
    native->swapchainPass = false;
    endPendingPass();

    MTLRenderPassDescriptor* pass = native->passDesc;
    const bool layered = extent.views != 1;
    pass.renderTargetArrayLength = layered ? static_cast<NSUInteger>(extent.views) : 0;
    pass.visibilityResultBuffer = desc.queries.isValid() ? native->querySets.get(desc.queries.id).answers[native->frameSlot] : nil;
    for (std::size_t index = 0; index < kMaxColorTargets; ++index) {
        MTLRenderPassColorAttachmentDescriptor* color = pass.colorAttachments[index];
        color.texture = nil;
        color.resolveTexture = nil;

        if (index >= desc.colors.size()) {
            continue;
        }

        const ColorAttachment& attachment = desc.colors[index];
        Native::ImageEntry& image = native->requireImage(attachment.image);
        const bool volume = image.description.type == TextureType::Volume;
        color.texture = layered ? native->getLayeredView(image, attachment.mipLevel, attachment.layer) : image.texture;
        color.level = layered ? 0 : static_cast<NSUInteger>(attachment.mipLevel);
        color.slice = volume || layered ? 0 : static_cast<NSUInteger>(image.layer + attachment.layer);
        color.depthPlane = volume ? static_cast<NSUInteger>(attachment.layer) : 0;
        color.loadAction = Formats::toLoadAction(attachment.load);
        color.clearColor = Formats::toClearColor(attachment.clear);
        color.storeAction = attachment.store == Store::Store ? MTLStoreActionStore : MTLStoreActionDontCare;
        if (attachment.resolve.isValid()) {
            color.resolveTexture = native->requireImage(attachment.resolve).texture;
            color.resolveLevel = static_cast<NSUInteger>(attachment.resolveMipLevel);
            color.resolveSlice = static_cast<NSUInteger>(attachment.resolveLayer);
            color.resolveDepthPlane = 0;
            color.storeAction = attachment.store == Store::Store ? MTLStoreActionStoreAndMultisampleResolve : MTLStoreActionMultisampleResolve;
        }
    }

    pass.depthAttachment.texture = nil;
    pass.depthAttachment.resolveTexture = nil;
    pass.stencilAttachment.texture = nil;
    if (desc.depthStencil) {
        const DepthStencilAttachment& attachment = *desc.depthStencil;
        Native::ImageEntry& image = native->requireImage(attachment.image);
        const auto level = layered ? NSUInteger{0} : static_cast<NSUInteger>(attachment.mipLevel);
        const auto slice = layered ? NSUInteger{0} : static_cast<NSUInteger>(image.layer + attachment.layer);
        const id<MTLTexture> texture = layered ? native->getLayeredView(image, attachment.mipLevel, attachment.layer) : image.texture;
        pass.depthAttachment.texture = texture;
        pass.depthAttachment.level = level;
        pass.depthAttachment.slice = slice;
        pass.depthAttachment.loadAction = Formats::toLoadAction(attachment.depthLoad);
        pass.depthAttachment.storeAction = attachment.depthStore == Store::Store ? MTLStoreActionStore : MTLStoreActionDontCare;
        pass.depthAttachment.clearDepth = attachment.clearDepth;
        if (attachment.resolve.isValid()) {
            pass.depthAttachment.resolveTexture = native->requireImage(attachment.resolve).texture;
            pass.depthAttachment.resolveLevel = static_cast<NSUInteger>(attachment.resolveMipLevel);
            pass.depthAttachment.resolveSlice = static_cast<NSUInteger>(attachment.resolveLayer);
            pass.depthAttachment.resolveDepthPlane = 0;
            pass.depthAttachment.depthResolveFilter = Formats::toDepthResolveFilter(attachment.resolveMode);
            pass.depthAttachment.storeAction = attachment.depthStore == Store::Store ? MTLStoreActionStoreAndMultisampleResolve : MTLStoreActionMultisampleResolve;
        }

        if (ImageInfo::hasStencil(image.description.format)) {
            pass.stencilAttachment.texture = texture;
            pass.stencilAttachment.level = level;
            pass.stencilAttachment.slice = slice;
            pass.stencilAttachment.loadAction = Formats::toLoadAction(attachment.stencilLoad);
            pass.stencilAttachment.storeAction = attachment.stencilStore == Store::Store ? MTLStoreActionStore : MTLStoreActionDontCare;
            pass.stencilAttachment.clearStencil = attachment.clearStencil;
        }
    }

    pass.rasterizationRateMap = native->findRateMap(desc);
    measurePass(desc.label);
    @autoreleasepool {
        native->encoder.begin([native->commands renderCommandEncoderWithDescriptor:pass], extent.width, extent.height);
    }

    if (native->labels && !desc.label.empty()) {
        native->encoder.get().label = Native::toText(desc.label);
    }
}

void Device::applyViewport(const math::Rect2D& pixels) {
    if (isLost()) {
        return;
    }

    native->rules.applyRectangle(pixels);

    if (native->encoder.get() != nil) {
        native->encoder.setViewport(pixels);
    }
}

void Device::applyScissor(const math::Rect2D& pixels) {
    if (isLost()) {
        return;
    }

    native->rules.applyRectangle(pixels);

    if (native->encoder.get() != nil) {
        native->encoder.setScissor(pixels);
    }
}

void Device::applyPipeline(Pipeline pipeline) {
    if (isLost()) {
        return;
    }

    native->rules.requirePass();
    const Native::PipelineEntry& entry = native->pipelines.get(pipeline.id);
    PipelineRules::requireReady(entry.progress);
    native->rules.applyPipeline(pipeline, entry.description);
    if (native->bundles.record(pipeline)) {
        return;
    }

    const int views = entry.description.program.views;
    native->applied = {.program = entry.program, .primitive = entry.primitive, .indexType = entry.indexType, .indexSize = entry.indexSize, .buffers = entry.buffers, .views = views};
    native->bindingsApplied = false;
    if (native->encoder.get() == nil) {
        return;
    }

    native->encoder.setPipeline(entry.state);
    native->encoder.setDepthStencil(entry.depthStencil);
    native->encoder.setRasterizer(entry.cull, entry.winding, entry.depthBias, entry.depthBiasSlope);

    // A program of several views draws every instance once for each view from the first one.
    if (views != 1) {
        const std::array<std::uint32_t, 2> viewMask{0, static_cast<std::uint32_t>(views)};
        native->encoder.setBytes(Stage::Vertex, std::as_bytes(std::span(viewMask)), Native::kViewMaskBuffer);
    }
}

// Bindings equal to the ones the pass applied last with the same pipeline change nothing, and the others reach Metal only where they differ from what the encoder holds.
void Device::applyBindings(const Bindings& bindings) {
    if (isLost()) {
        return;
    }

    native->rules.applyBindings(bindings, native->capabilities, [this](Buffer buffer) { return native->findBuffer(buffer); }, [this](Image image) { return native->findImage(image); }, [this](Sampler sampler) { return native->findSampler(sampler); });
    if (native->bundles.record(bindings)) {
        return;
    }

    if (native->encoder.get() == nil || (native->bindingsApplied && bindings == native->bindings)) {
        return;
    }

    for (std::size_t index = 0; index < native->applied.buffers; ++index) {
        const Native::BufferEntry& buffer = native->requireBuffer(bindings.vertexBuffers[index]);
        native->encoder.setBuffer(Stage::Vertex, buffer.buffer, native->getRegionOffset(buffer) + static_cast<NSUInteger>(bindings.vertexOffsets[index]), Native::kFirstVertexBuffer + index);
    }

    if (native->applied.indexSize != 0) {
        const Native::BufferEntry& buffer = native->requireBuffer(bindings.indexBuffer);
        native->indexBuffer = buffer.buffer;
        native->indexOffset = native->getRegionOffset(buffer) + static_cast<NSUInteger>(bindings.indexOffset);
    }

    const Native::ProgramBindings& program = *native->applied.program;
    native->bindUniformBuffers(program, bindings);
    for (const Native::StorageSlot& storage : program.storageBuffers) {
        const Native::BufferEntry& buffer = native->requireBuffer(bindings.storageBuffers[storage.slot]);
        native->encoder.setBuffer(storage.stage, buffer.buffer, native->getRegionOffset(buffer), storage.binding);
    }

    for (const Native::ResourceSlot& texture : program.textures) {
        native->encoder.setTexture(texture.stage, native->requireImage(bindings.textures[texture.slot]).texture, texture.binding);
    }

    for (const Native::ResourceSlot& sampler : program.samplers) {
        native->encoder.setSampler(sampler.stage, native->samplers.get(bindings.samplers[sampler.slot].id).state, sampler.binding);
    }

    native->bindFrames(program, bindings);
    native->bindings = bindings;
    native->bindingsApplied = true;
}

void Device::applyUniforms(int slot, std::span<const std::byte> data) {
    if (isLost()) {
        return;
    }

    native->rules.applyUniforms(slot, data.size());
    if (native->encoder.get() == nil) {
        return;
    }

    const Native::BlockSlot& block = native->applied.program->blocks[static_cast<std::size_t>(slot)];

    if (data.size() <= EncoderState::kMaxBytes) {
        if (block.stages.vertex) {
            native->encoder.setBytes(Stage::Vertex, data, block.binding);
        }
        if (block.stages.fragment) {
            native->encoder.setBytes(Stage::Fragment, data, block.binding);
        }
        return;
    }

    const UploadMemory::Arena::Allocation uploaded = native->uploads.allocate(data.size(), native->uniformAlignment);
    std::memcpy(uploaded.data, data.data(), data.size());
    native->bindBlock(block, uploaded.memory->buffer, uploaded.offset);
}

void Device::applyStencilReference(std::uint8_t value) {
    if (isLost()) {
        return;
    }

    native->rules.applyPassState();

    if (native->encoder.get() != nil) {
        native->encoder.setStencilReference(value);
    }
}

void Device::applyBlendColor(math::Color value) {
    if (isLost()) {
        return;
    }

    native->rules.applyPassState();

    if (native->encoder.get() != nil) {
        native->encoder.setBlendColor(value);
    }
}

void Device::draw(int first, int count, int instances) {
    if (isLost()) {
        return;
    }

    native->rules.draw(first, count, instances);
    if (native->bundles.record(RecordedBundles::Draw{.first = first, .count = count, .instances = instances})) {
        return;
    }

    const id<MTLRenderCommandEncoder> encoder = native->encoder.get();
    if (encoder == nil || count == 0 || instances == 0) {
        return;
    }

    const Native::Applied& applied = native->applied;
    const auto drawn = static_cast<NSUInteger>(instances) * static_cast<NSUInteger>(applied.views);
    if (applied.indexSize == 0) {
        [encoder drawPrimitives:applied.primitive vertexStart:static_cast<NSUInteger>(first) vertexCount:static_cast<NSUInteger>(count) instanceCount:drawn];
        return;
    }

    [encoder drawIndexedPrimitives:applied.primitive indexCount:static_cast<NSUInteger>(count) indexType:applied.indexType indexBuffer:native->indexBuffer indexBufferOffset:native->indexOffset + static_cast<NSUInteger>(first) * applied.indexSize instanceCount:drawn];
}

// Metal reads one record of arguments for each draw, in the layout of `MTLDrawPrimitivesIndirectArguments` and `MTLDrawIndexedPrimitivesIndirectArguments`, so the records run one command each.
void Device::drawIndirect(const IndirectDraws& indirect) {
    if (isLost()) {
        return;
    }

    const Native::BufferEntry& arguments = native->requireBuffer(indirect.arguments);
    const BufferRules::Description* count = indirect.countBuffer.isValid() ? &native->requireBuffer(indirect.countBuffer).description : nullptr;
    native->rules.drawIndirect(indirect, arguments.description, count, native->capabilities);
    if (native->bundles.record(indirect)) {
        return;
    }

    const id<MTLRenderCommandEncoder> encoder = native->encoder.get();
    if (encoder == nil) {
        return;
    }

    const Native::Applied& applied = native->applied;
    const std::size_t stride = BufferRules::getDrawStride(indirect, applied.indexSize != 0);
    for (int record = 0; record < indirect.count; ++record) {
        const NSUInteger offset = static_cast<NSUInteger>(indirect.offset + (static_cast<std::size_t>(record) * stride));
        if (applied.indexSize == 0) {
            [encoder drawPrimitives:applied.primitive indirectBuffer:arguments.buffer indirectBufferOffset:offset];
            continue;
        }

        [encoder drawIndexedPrimitives:applied.primitive indexType:applied.indexType indexBuffer:native->indexBuffer indexBufferOffset:native->indexOffset indirectBuffer:arguments.buffer indirectBufferOffset:offset];
    }
}

void Device::endPass() {
    if (isLost()) {
        return;
    }

    native->rules.endPass();
    if (native->encoder.get() == nil) {
        return;
    }

    if (native->swapchainPass) {
        native->swapchainPending = true;
        return;
    }

    native->encoder.end();
}

void Device::beginOcclusionQuery(int index) {
    if (isLost()) {
        return;
    }

    // clang-format off
    const FrameRules::OcclusionQuery query = native->rules.beginOcclusionQuery(index, [this](QuerySet queries) {
        Native::QuerySetEntry* entry = native->querySets.find(queries.id);
        return entry == nullptr ? nullptr : &entry->results;
    });
    // clang-format on
    [native->encoder.get() setVisibilityResultMode:MTLVisibilityResultModeBoolean offset:static_cast<NSUInteger>(index) * sizeof(std::uint64_t)];
    native->querySets.get(query.queries.id).results.run(native->frameSlot, index);
}

void Device::endOcclusionQuery() {
    if (isLost()) {
        return;
    }

    static_cast<void>(native->rules.endOcclusionQuery());
    [native->encoder.get() setVisibilityResultMode:MTLVisibilityResultModeDisabled offset:0];
}

void Device::beginBundle(const BundleDesc& desc) {
    if (isLost()) {
        return;
    }

    native->rules.beginBundle(desc, native->capabilities);
    native->bundles.begin(desc.label);
}

gpu::Device::Bundle Device::endBundle() {
    if (isLost()) {
        return {};
    }

    const PipelineRules::Targets targets = native->rules.endBundle();
    return native->bundles.end(targets);
}

void Device::runBundle(Bundle bundle) {
    if (isLost()) {
        return;
    }

    const RecordedBundles::Bundle& recorded = native->bundles.get(bundle);
    native->rules.runBundle(recorded.targets, [this, &recorded] { RecordedBundles::replay(*this, recorded); });
}

// A compute pass of its own encoder, whose dispatches run one after another, so each one sees what the ones before it wrote, and Metal orders the passes after it behind its writes, since the resources of the device track their hazards.
void Device::beginComputePass(std::string_view label) {
    if (isLost()) {
        return;
    }

    native->rules.beginComputePass(label, native->capabilities);
    openFrame();
    endPendingPass();
    ++native->passSerial;
    native->computeProgram.reset();
    if (native->passCounters) {
        native->passCounters->measure(native->computeDesc, native->frameSlot, label);
    }

    @autoreleasepool {
        native->computeEncoder = [native->commands computeCommandEncoderWithDescriptor:native->computeDesc];
    }

    if (native->labels && !label.empty()) {
        native->computeEncoder.label = Native::toText(label);
    }
}

void Device::applyComputePipeline(Pipeline pipeline) {
    if (isLost()) {
        return;
    }

    const Native::PipelineEntry& entry = native->pipelines.get(pipeline.id);
    PipelineRules::requireReady(entry.progress);
    native->rules.applyComputePipeline(pipeline, entry.description);
    native->computeProgram = entry.program;
    [native->computeEncoder setComputePipelineState:entry.computeState];
}

void Device::applyComputeBindings(const ComputeBindings& bindings) {
    if (isLost()) {
        return;
    }

    native->rules.applyComputeBindings(bindings, native->capabilities, [this](Buffer buffer) { return native->findBuffer(buffer); }, [this](Image image) { return native->findImage(image); }, [this](Sampler sampler) { return native->findSampler(sampler); });

    const id<MTLComputeCommandEncoder> encoder = native->computeEncoder;
    const Native::ProgramBindings& program = *native->computeProgram;
    for (std::size_t slot = 0; slot < kMaxBlocks; ++slot) {
        const Native::BlockSlot& block = program.blocks[slot];
        if (block.used) {
            const BufferRange& range = bindings.uniformBuffers[slot];
            const Native::BufferEntry& buffer = native->requireBuffer(range.buffer);
            [encoder setBuffer:buffer.buffer offset:native->getRegionOffset(buffer) + range.offset atIndex:block.binding];
        }
    }

    for (const Native::StorageSlot& storage : program.storageBuffers) {
        const Native::BufferEntry& buffer = native->requireBuffer(bindings.storageBuffers[storage.slot]);
        [encoder setBuffer:buffer.buffer offset:native->getRegionOffset(buffer) atIndex:storage.binding];
    }

    for (const Native::ResourceSlot& texture : program.textures) {
        [encoder setTexture:native->requireImage(bindings.textures[texture.slot]).texture atIndex:texture.binding];
    }

    for (const Native::ResourceSlot& image : program.storageImages) {
        const StorageImage& storage = bindings.storageImages[image.slot];
        const Native::ImageEntry& entry = native->requireImage(storage.image);
        const id<MTLTexture> level = entry.levels == nil ? entry.texture : entry.levels[static_cast<NSUInteger>(storage.mipLevel)];
        [encoder setTexture:level atIndex:image.binding];
    }

    for (const Native::ResourceSlot& sampler : program.samplers) {
        [encoder setSamplerState:native->samplers.get(bindings.samplers[sampler.slot].id).state atIndex:sampler.binding];
    }
}

void Device::dispatch(int x, int y, int z) {
    if (isLost()) {
        return;
    }

    native->rules.dispatch(x, y, z, native->capabilities);
    if (x == 0 || y == 0 || z == 0) {
        return;
    }

    [native->computeEncoder dispatchThreadgroups:MTLSizeMake(static_cast<NSUInteger>(x), static_cast<NSUInteger>(y), static_cast<NSUInteger>(z)) threadsPerThreadgroup:native->computeProgram->workgroup];
}

void Device::dispatchIndirect(Buffer buffer, std::size_t offset) {
    if (isLost()) {
        return;
    }

    const Native::BufferEntry& entry = native->requireBuffer(buffer);
    native->rules.dispatchIndirect(buffer, entry.description, offset);
    [native->computeEncoder dispatchThreadgroupsWithIndirectBuffer:entry.buffer indirectBufferOffset:native->getRegionOffset(entry) + offset threadsPerThreadgroup:native->computeProgram->workgroup];
}

void Device::endComputePass() {
    if (isLost()) {
        return;
    }

    native->rules.endComputePass();
    [native->computeEncoder endEncoding];
    native->computeEncoder = nil;
}

void Device::pushDebugGroup(std::string_view name) {
    if (isLost()) {
        return;
    }

    native->rules.pushDebugGroup(name);
    if (!native->labels) {
        return;
    }

    NSString* text = Native::toText(name);
    if (native->computeEncoder != nil) {
        [native->computeEncoder pushDebugGroup:text];
        native->debugGroups.push_back(native->passSerial);
        return;
    }

    if (native->rules.isPassOpen()) {
        if (native->encoder.get() == nil) {
            native->debugGroups.push_back(Native::kClosedGroup);
            return;
        }

        [native->encoder.get() pushDebugGroup:text];
        native->debugGroups.push_back(native->passSerial);
        return;
    }

    openFrame();
    endPendingPass();
    [native->commands pushDebugGroup:text];
    native->debugGroups.push_back(Native::kCommandBufferGroup);
}

// The rules close every group in the pass or between the passes it was pushed in, and a group of a pass that records nothing pops nothing.
void Device::popDebugGroup() {
    if (isLost()) {
        return;
    }

    native->rules.popDebugGroup();
    if (!native->labels) {
        return;
    }

    const std::uint32_t owner = native->debugGroups.back();
    native->debugGroups.pop_back();

    if (owner == Native::kCommandBufferGroup) {
        endPendingPass();
        [native->commands popDebugGroup];
        return;
    }

    if (owner != native->passSerial) {
        return;
    }

    if (native->computeEncoder != nil) {
        [native->computeEncoder popDebugGroup];
    } else if (native->encoder.get() != nil) {
        [native->encoder.get() popDebugGroup];
    }
}

// A frame starts once the GPU finished the frame that used its slot before, whose upload chunks and dynamic regions it then reuses, and the objects that waited for finished frames go.
void Device::openFrame() {
    if (native->frameOpen) {
        return;
    }

    if (!std::exchange(native->slotClaimed, false)) {
        dispatch_semaphore_wait(native->signals->semaphore, DISPATCH_TIME_FOREVER);
    }

    native->releaseRetired(native->signals->completed.load(std::memory_order_acquire));
    reportErrors();

    native->frameSlot = static_cast<std::size_t>(native->frameNumber % kFramesInFlight);
    if (std::exchange(native->trims[native->frameSlot], false)) {
        native->uploads.trim(native->frameSlot);
    }

    native->uploads.begin(native->frameSlot);
    const bool failed = native->signals->failed[native->frameSlot].load(std::memory_order_relaxed);
    native->collectQueries(failed);
    if (native->passCounters) {
        native->passCounters->beginFrame(native->frameSlot, native->frameNumber, failed);
    }

    @autoreleasepool {
        native->commands = [native->queue commandBufferWithDescriptor:native->commandsDesc];
    }

    if (native->labels) {
        native->commands.label = @"haylen-frame";
    }

    native->frameOpen = true;
}

void Device::measurePass(std::string_view label) {
    if (native->passCounters) {
        native->passCounters->measure(native->passDesc, native->frameSlot, label);
    }
}

void Device::endPendingPass() {
    if (native->swapchainPending) {
        native->swapchainPending = false;
        native->encoder.end();
    }
}

// A copy between passes ends the swapchain encoder that waits for a pass that keeps its contents, and Metal orders the blit after the passes before it and before the passes after it.
void Device::prepareCopy() {
    openFrame();
    endPendingPass();
}

// A copy that the GPU failed leaves its buffers and textures without their contents, so the log tells of it as it tells of a frame that failed.
void Device::submitTransfers() {
    if (native->transferBlit == nil) {
        return;
    }

    [native->transferBlit endEncoding];
    const std::shared_ptr<Native::Signals> signals = native->signals;
    // clang-format off
    [native->transfer addCompletedHandler:^(id<MTLCommandBuffer> commands) {
        platform::BoundaryGuard::run("addCompletedHandler", [&] {
            if (commands.status == MTLCommandBufferStatusError) {
                Native::reportFailure(*signals, commands, "the copy of new buffers and textures");
            }
        });
    }];
    // clang-format on
    [native->transfer commit];
    native->transferBlit = nil;
    native->transfer = nil;
}

void Device::reportErrors() {
    Native::Signals& signals = *native->signals;
    const std::scoped_lock lock(signals.mutex);
    for (const std::string& error : signals.errors) {
        core::Log::error("{}", error);
    }

    signals.errors.clear();
}

// The copies of objects made with contents run before the frame, which presents its drawable once the GPU drew it.
// A lost device ends its frame wherever it stood and records nothing.
void Device::commit() {
    const bool presentsWithWindow = std::exchange(native->withWindow, false);
    if (isLost()) {
        native->rules.abandonFrame();
        return;
    }

    native->rules.commit();
    native->landPipelines();

    submitTransfers();

    if (!native->frameOpen) {
        return;
    }

    endPendingPass();

    // The drawable of the window tells when the display showed it, a time of the same clock as the moment the frame read its input, and a drawable that the display never showed has no time. The drawables of the simulators tell nothing of it.
#if TARGET_OS_SIMULATOR
    native->inputTime = 0.0;
#else
    const CFTimeInterval input = std::exchange(native->inputTime, 0.0);
    const std::shared_ptr<Native::Signals> shown = native->signals;
    if (native->swapchain.isDrawn() && input > 0.0) {
        // clang-format off
        [native->swapchain.getDrawable() addPresentedHandler:^(id<MTLDrawable> drawable) {
            if (drawable.presentedTime > 0.0) {
                shown->inputAge.store(drawable.presentedTime - input, std::memory_order_relaxed);
            }
        }];
        // clang-format on
    }
#endif

    bool presented = native->swapchain.present(native->commands, presentsWithWindow);
    for (const std::unique_ptr<Swapchain>& chain : native->surfaces) {
        if (chain != nullptr) {
            presented = chain->present(native->commands, presentsWithWindow) || presented;
        }
    }

    native->presentedSinceWait = presented || native->presentedSinceWait;

    const std::shared_ptr<Native::Signals> signals = native->signals;
    const std::uint64_t frame = native->frameNumber;
    @autoreleasepool {
        [native->commands addCompletedHandler:^(id<MTLCommandBuffer> commands) { platform::BoundaryGuard::run("addCompletedHandler", [&] { Native::complete(*signals, commands, frame); }); }];
        [native->commands commit];

        // Core Animation takes a drawable into its transaction once the GPU scheduled the commands that draw it, which takes far less than drawing them.
        if (presentsWithWindow && presented) {
            [native->commands waitUntilScheduled];
            native->swapchain.presentScheduled();
            for (const std::unique_ptr<Swapchain>& chain : native->surfaces) {
                if (chain != nullptr) {
                    chain->presentScheduled();
                }
            }
        }
    }

    native->commands = nil;
    native->frameOpen = false;
    ++native->frameNumber;
}

// The platform moves the views of the window on the main thread, the frame thread of Apple platforms, inside the transaction of Core Animation that the drawables of the frame join.
void Device::presentWithWindow() {
    native->withWindow = true;
}

bool Device::paceWindow(int framesPerSecond, std::function<void()> due) {
    native->rules.requireNoPass();

    if (!due) {
        return native->swapchain.pace(framesPerSecond, {});
    }

    Native* const state = native.get();
    // clang-format off
    return native->swapchain.pace(framesPerSecond, [state, offered = std::move(due)] {
        state->inputTime = CACurrentMediaTime();
        offered();
    });
    // clang-format on
}

// A frame whose drawables wait to be shown keeps the next frame from taking a drawable until the display took the frame before, so the drawables come here, before the input of the next frame, instead of in its first swapchain pass. A layer that gives no drawable in time leaves the swapchain pass to ask again.
void Device::waitForDisplay() {
    native->rules.requireNoPass();

    // A frame that a readback or an upload between frames already opened holds its slot.
    if (!native->slotClaimed && !native->frameOpen) {
        dispatch_semaphore_wait(native->signals->semaphore, DISPATCH_TIME_FOREVER);
        native->slotClaimed = true;
    }

    if (std::exchange(native->presentedSinceWait, false)) {
        native->swapchain.prepare();
        for (const std::unique_ptr<Swapchain>& chain : native->surfaces) {
            if (chain != nullptr) {
                chain->prepare();
            }
        }
    }

    native->inputTime = CACurrentMediaTime();
}

// The device waits for its frames in flight on its semaphore as it opens a frame.
bool Device::canTakeFrame() const noexcept {
    return true;
}

// The objects that wait for frames go once the GPU finished those frames, and all of them once every committed frame finished between frames, since no command buffer records them then.
void Device::trim() {
    native->rules.requireNoPass();

    const std::uint64_t completed = native->signals->completed.load(std::memory_order_acquire);
    const bool idle = !native->frameOpen && completed + 1 >= native->frameNumber;
    native->releaseRetired(idle ? native->frameNumber : completed);

    for (std::size_t slot = 0; slot < kFramesInFlight; ++slot) {
        const bool reading = (native->frameOpen && slot == native->frameSlot) || native->getLastFrame(slot) > completed;
        if (reading) {
            native->trims[slot] = true;
            continue;
        }

        native->uploads.trim(slot);
    }
}

std::size_t Device::getSpareBytes() const noexcept {
    return native->uploads.getSpareBytes();
}

void Device::resizeSurface(const Surface::Size& size) {
    native->rules.requireNoPass();
    native->swapchain.resize(size);
}

void Device::setVsync(bool value) {
    native->rules.requireNoPass();
    native->swapchain.setVsync(value);
    for (const std::unique_ptr<Swapchain>& surface : native->surfaces) {
        if (surface != nullptr) {
            surface->setVsync(value);
        }
    }
}

void Device::detachSurface() {
    native->rules.releaseSurface(0);
    native->swapchain.detach();
}

void Device::attachSurface(const Surface& surface) {
    native->rules.requireNoPass();
    const int samples = native->chooseSamples(surface.sampleCount);
    if (samples != native->swapchain.getSampleCount()) {
        throw std::runtime_error(std::format("The window comes back with {} samples, and the swapchain of this device draws with {}.", samples, native->swapchain.getSampleCount()));
    }

    native->swapchain.attach(surface);
}

int Device::addSurface(const Surface& surface) {
    native->rules.requireNoPass();
    auto chain = std::make_unique<Swapchain>(native->device, native->retired, native->frameNumber, native->swapchain.getSampleCount(), native->swapchain.isMemoryless(), native->swapchain.isExtended(), native->swapchain.showsDisplayP3());
    chain->attach(surface);
    const auto free = std::ranges::find_if(native->surfaces, [](const std::unique_ptr<Swapchain>& slot) { return slot == nullptr; });
    if (free != native->surfaces.end()) {
        *free = std::move(chain);
        return static_cast<int>(free - native->surfaces.begin()) + 1;
    }

    native->surfaces.push_back(std::move(chain));
    return static_cast<int>(native->surfaces.size());
}

void Device::resizeSurface(int surface, const Surface::Size& size) {
    native->rules.requireNoPass();
    native->requireSwapchain(surface).resize(size);
}

void Device::removeSurface(int surface) {
    native->rules.releaseSurface(surface);
    native->requireAddedSurface(surface).reset();
}

std::unique_ptr<gpu::Device::Readback> Device::readImage(Image image, int width, int height, ReadbackLayout layout) {
    if (isLost()) {
        return MappedReadback::lostImage();
    }

    const Native::ImageEntry& entry = native->requireImage(image);
    native->rules.readImage(image, entry.description);
    ImageRules::checkReadback(entry.description, width, height);
    const PixelFormat format = entry.description.format;
    const std::size_t rowBytes = ImageInfo::getRowBytes(format, width);
    auto staging = std::make_unique<Staging>(native->queue, rowBytes * static_cast<std::size_t>(height), rowBytes);
    const MTLSize size = MTLSizeMake(static_cast<NSUInteger>(width), static_cast<NSUInteger>(height), 1);
    [staging->getBlit() copyFromTexture:entry.texture sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0) sourceSize:size toBuffer:staging->getBuffer() destinationOffset:0 destinationBytesPerRow:rowBytes destinationBytesPerImage:rowBytes * static_cast<NSUInteger>(height)];
    staging->submit();
    return std::make_unique<MappedReadback>(std::move(staging), MappedReadback::Pixels{.format = format, .layout = layout, .width = width, .height = height});
}

// A stream buffer is never a copy source, so the buffer holds its bytes from its start. The bytes that a buffer was made with reach it before the copy reads them.
std::unique_ptr<gpu::Device::Readback> Device::readBuffer(Buffer buffer, std::size_t offset, std::size_t size) {
    if (isLost()) {
        return MappedReadback::lostBuffer();
    }

    const Native::BufferEntry& entry = native->requireBuffer(buffer);
    native->rules.readBuffer(buffer, entry.description);
    BufferRules::checkRead(entry.description, offset, size);
    submitTransfers();
    auto staging = std::make_unique<Staging>(native->queue, size, size);
    [staging->getBlit() copyFromBuffer:entry.buffer sourceOffset:offset toBuffer:staging->getBuffer() destinationOffset:0 size:size];
    staging->submit();
    return std::make_unique<MappedReadback>(std::move(staging), size);
}

gpu::Device::CaptureSupport Device::getCaptureSupport() const {
    return native->capture.getSupport();
}

gpu::Device::DynamicRange Device::getDynamicRange() const {
    return {.extended = native->swapchain.isExtended()};
}

gpu::Device::Gamut Device::getGamut() const {
    return {.displayP3 = native->swapchain.showsDisplayP3()};
}

void Device::beginCapture(const std::filesystem::path& path) {
    native->capture.begin(native->rules, path);
}

std::filesystem::path Device::endCapture() {
    return native->capture.end(native->rules);
}

} // namespace haylen::gpu::metal
