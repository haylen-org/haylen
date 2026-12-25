#pragma once

#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>
#include <wrl/wrappers/corewrappers.h>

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
#include "gpu/ImageRules.hpp"
#include "gpu/PassRules.hpp"
#include "gpu/PipelineCompiles.hpp"
#include "gpu/PipelineRules.hpp"
#include "gpu/ProgramSlots.hpp"
#include "gpu/QueryResults.hpp"
#include "gpu/RecordedBundles.hpp"
#include "gpu/RetireQueue.hpp"
#include "gpu/SamplerRules.hpp"
#include "gpu/SparseTiles.hpp"
#include "gpu/TileSlots.hpp"
#include "gpu/WindowSamples.hpp"
#include "gpu/d3d12/BufferArena.hpp"
#include "gpu/d3d12/Capturer.hpp"
#include "gpu/d3d12/DescriptorHeap.hpp"
#include "gpu/d3d12/DescriptorRing.hpp"
#include "gpu/d3d12/ExtendedRangePass.hpp"
#include "gpu/d3d12/GpuTimer.hpp"
#include "gpu/d3d12/MipmapGenerator.hpp"
#include "gpu/d3d12/PipelineLibrary.hpp"
#include "gpu/d3d12/PipelineSource.hpp"
#include "gpu/d3d12/RootSignatures.hpp"
#include "gpu/d3d12/UploadMemory.hpp"
#include "gpu/direct3d/DebugMessages.hpp"
#include "gpu/direct3d/Formats.hpp"
#include "gpu/direct3d/Swapchain.hpp"
#include "gpu/renderdoc/Capturer.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/Devices.hpp"

namespace haylen::gpu::direct3d {
class CallFailure;
class ShaderCompiler;
} // namespace haylen::gpu::direct3d

namespace haylen::gpu::d3d12 {

// The device of Direct3D 12, on GPUs of feature level 11_0 and later. Each frame records a transfer list, which takes the data of new buffers and images, the writes of stream buffers and images and the copies out of render targets and buffers, and the list of its passes, which also takes the writes into dynamic buffers and the copies between buffers at their places between the passes, and the two lists run in that order. The GPU runs at most `kFramesInFlight` frames behind the CPU, and a fence tells when the memory, descriptors and objects of a frame can be used again or released. Uniforms are root constant buffer views into upload memory that stays mapped or into the uniform buffers of the bindings, textures and samplers are descriptor tables copied into rings of shader visible heaps, views of images are shader resource views of ranges of their subresources, and passes are render passes. A compute pass runs its dispatches through compute root signatures, whose arguments stand apart from those of the draws, moves the mip levels of storage images and the buffers that its dispatches write into the state of unordered access for the pass, and puts a barrier of unordered access before a dispatch only on the resources that an earlier dispatch of the pass wrote and that it writes too. Images rest in the state that shaders read, and passes, copies and the generation of mip levels move only the subresources they use out of it and back, so a pass samples the mip levels and layers of an image that it does not draw into. Validation turns on the debug layer and the breadcrumbs that say what the GPU ran when it was removed.
class Device final : public gpu::Device {
  public:
    static constexpr std::size_t kFramesInFlight = 2;

    // Starts the device on the first GPU that runs it, drawing into the surface or offscreen. Throws `std::runtime_error` saying why when no GPU of the machine runs it.
    [[nodiscard]] static std::unique_ptr<gpu::Device> create(const std::optional<Surface>& target, const DeviceOptions& options);

    Device(Microsoft::WRL::ComPtr<IDXGIFactory6> dxgiFactory, Microsoft::WRL::ComPtr<IDXGIAdapter1> card, const std::optional<Surface>& target, const DeviceOptions& options, DeviceRequestList& requests);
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
    [[nodiscard]] std::optional<double> getInputAge() const noexcept override;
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
    void keepPipelines(core::SerialQueue& writes) override;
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

    // DXGI paces the swapchains through their frame latency waitable objects, which the wait for the display waits on, so the platform plays the frames itself.
    [[nodiscard]] bool paceWindow(int framesPerSecond, std::function<void()> due) override;

    // Releases the objects that the GPU finished with, the upload chunks that the last frames left empty and the blocks of buffers that hold no buffer.
    void trim() override;
    void resizeSurface(const Surface::Size& size) override;
    void setVsync(bool value) override;
    void detachSurface() override;
    void attachSurface(const Surface& target) override;
    [[nodiscard]] int addSurface(const Surface& added) override;
    void resizeSurface(int number, const Surface::Size& size) override;
    void removeSurface(int number) override;

    [[nodiscard]] std::unique_ptr<Readback> readImage(Image image, int width, int height, ReadbackLayout layout) override;
    [[nodiscard]] std::unique_ptr<Readback> readBuffer(Buffer buffer, std::size_t offset, std::size_t size) override;

    [[nodiscard]] CaptureSupport getCaptureSupport() const override;
    [[nodiscard]] DynamicRange getDynamicRange() const override;
    [[nodiscard]] Gamut getGamut() const override;
    void beginCapture(const std::filesystem::path& path) override;
    [[nodiscard]] std::filesystem::path endCapture() override;

  private:
    static constexpr std::string_view kMissingCaptureTool = "Neither PIX nor RenderDoc is loaded into the app. Launch the app from PIX for a GPU capture, or from RenderDoc through its \"Launch Application\" panel or \"renderdoccmd capture\", which load them before the graphics API starts, and capture again.";

    static constexpr UINT kTextureHeapSize = 16 * 1024;
    static constexpr std::size_t kUploadChunkSize = std::size_t{4} << 20U;
    static constexpr UINT kUniformAlignment = D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT;
    static constexpr D3D12_RESOURCE_STATES kShaderResource = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
    // The tables of textures and of samplers of the vertex, the fragment and the compute stage, then the table of the storage images of compute programs.
    static constexpr std::size_t kStorageImageTable = RootSignatures::kStages * 2;
    static constexpr std::size_t kTables = kStorageImageTable + 1;
    // A pass moves each color attachment and the image it resolves into, or the layer of each view, and both planes of a depth stencil image for each view or the one plane of a depth image and the image it resolves into.
    static constexpr std::size_t kMaxPassBarriers = (kMaxColorTargets * 2) + (std::size_t{2} * kMultiviewViews);

    // Buffers rest in the common state, from which each list promotes them to what it does with them, and to which they return when the list ends. A buffer holds a range of a block of the arena at the offset of the range, or a resource of its own when it is large, the destination of copies, storage or dynamic. A buffer that the list of the passes writes, a dynamic buffer or the destination of copies, goes from the state that list gave it to the copy and on to the read states of its usages around each write, so the list keeps the state of the buffer for the frame that `stateFrame` numbers. The transfer list uploads into buffers and copies out of them, so it keeps a state for each resource, in the buffer for a resource of its own and in the arena for a block.
    struct BufferRecord {
        Microsoft::WRL::ComPtr<ID3D12Resource> resource{};
        BufferArena::Range range{};
        D3D12_GPU_VIRTUAL_ADDRESS address = 0;
        BufferRules::Description description{};
        D3D12_RESOURCE_STATES readState = D3D12_RESOURCE_STATE_COMMON;
        D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_COMMON;
        std::uint64_t stateFrame = 0;
        BufferArena::TransferState transfer{};
    };

    // The command signature of the indirect draws of a kind and a stride.
    struct DrawSignature {
        bool indexed = false;
        UINT stride = 0;
        Microsoft::WRL::ComPtr<ID3D12CommandSignature> signature{};
    };

    // A buffer that the bindings name, which the draws after them promote to the state.
    struct Promotion {
        std::uint64_t buffer = 0;
        D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_COMMON;
    };

    // A view of a mip level of an image that a pass draws into, over one layer or over a layer for each view of the pass.
    struct Attachment {
        int mipLevel = 0;
        int layer = 0;
        int layers = 1;
        D3D12_CPU_DESCRIPTOR_HANDLE handle{};
    };

    // The heap of a tile pool with the places of its tiles, which its images hold on to once the pool itself is destroyed.
    struct TilePoolRecord {
        Microsoft::WRL::ComPtr<ID3D12Heap> heap{};
        TileSlots slots;
    };

    // An image or a view of one, which shares the resource of its image and samples its range through a view of its own. An image keeps the ids of its views, which go with it, and the views of single mip levels that the generation of its mip levels samples, made the first time it generates them.
    struct ImageRecord {
        Microsoft::WRL::ComPtr<ID3D12Resource> resource{};
        D3D12_CPU_DESCRIPTOR_HANDLE view{};
        // The view of the chroma of a frame of video, whose view above reads its luma.
        D3D12_CPU_DESCRIPTOR_HANDLE chromaView{};
        std::vector<Attachment> attachments{};
        ImageRules::Description description{};
        std::vector<std::uint64_t> views{};
        std::vector<D3D12_CPU_DESCRIPTOR_HANDLE> levelViews{};
        // The unordered access views of each mip level of a storage image, which the first dispatch that writes a level makes and which go with the views of single mip levels.
        std::vector<D3D12_CPU_DESCRIPTOR_HANDLE> storageViews{};
        // The state that every subresource of the image rests in between the passes, copies and generations of mip levels that use it.
        D3D12_RESOURCE_STATES home = kShaderResource;
        // The layer of the texture of a runtime that the image draws into, and the layers of that texture.
        UINT externalLayer = 0;
        UINT externalLayers = 1;
        // The release of a video frame of a producer and the shared fence that the queue waited for before it read the frame.
        FrameHold frameHold{};
        Microsoft::WRL::ComPtr<ID3D12Fence> frameFence{};
        // The tiles of a sparse image, the pool that they come from and the place of each one that holds memory.
        std::optional<SparseTiles> tiles{};
        std::shared_ptr<TilePoolRecord> pool{};
        std::vector<UINT> slots{};
    };

    struct SamplerRecord {
        D3D12_CPU_DESCRIPTOR_HANDLE handle{};
        SamplerRules::Description description{};
    };

    // A stream frame of a program by the slot of its texture, with the texture slot of its chroma, which the table of its stage reads from the image of the frame, and the slot and the bytes of its conversion block.
    struct FrameSlot {
        int texture = 0;
        int chroma = 0;
        std::size_t conversion = 0;
        std::uint32_t size = 0;
    };

    struct ProgramRecord {
        RootSignatures::Layout layout{};
        std::vector<FrameSlot> frames{};
        ProgramSlots::Description slots{};
        PipelineKey key{};
        Microsoft::WRL::ComPtr<ID3DBlob> vertexCode{};
        Microsoft::WRL::ComPtr<ID3DBlob> fragmentCode{};
        Microsoft::WRL::ComPtr<ID3DBlob> computeCode{};
    };

    // A set of occlusion queries, whose heap holds the queries of each frame in flight one after the other, with the buffer that their answers resolve into, which stays mapped.
    struct QuerySetRecord {
        QueryResults results;
        Microsoft::WRL::ComPtr<ID3D12QueryHeap> heap;
        Microsoft::WRL::ComPtr<ID3D12Resource> readback;
        const std::uint64_t* mapped = nullptr;

        [[nodiscard]] UINT getQuery(std::size_t slot, std::uint32_t index) const noexcept {
            return static_cast<UINT>(slot) * static_cast<UINT>(results.getCount()) + index;
        }
    };

    struct OpenQuery {
        ID3D12QueryHeap* heap = nullptr;
        UINT index = 0;
    };

    // A pipeline that draws into the swapchain keeps what it was made from, so it is made again when the window takes another sample count.
    struct PipelineRecord {
        Microsoft::WRL::ComPtr<ID3D12PipelineState> state{};
        RootSignatures::Layout layout{};
        std::vector<FrameSlot> frames{};
        PipelineRules::Description description{};
        D3D12_PRIMITIVE_TOPOLOGY topology = D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
        std::array<UINT, kMaxVertexBuffers> strides{};
        DXGI_FORMAT indexFormat = DXGI_FORMAT_UNKNOWN;
        std::shared_ptr<PipelineSource> source{};
        PipelineState progress = PipelineState::Ready;
    };

    using Compiles = PipelineCompiles<std::uint64_t, Microsoft::WRL::ComPtr<ID3D12PipelineState>>;

    struct Frame {
        Microsoft::WRL::ComPtr<ID3D12CommandAllocator> commands;
        Microsoft::WRL::ComPtr<ID3D12CommandAllocator> transfers;
        std::uint64_t fence = 0;
    };

    // An object, a descriptor of a heap with the views of single mip levels and the unordered access views of the mip levels of an image in the same heap, the views of the attachments of an image or a range of the buffer arena, that the GPU may use until the fence passes the value of its frame. A destroyed object leaves exactly one entry, whose room the device holds from the moment the object was made.
    struct Garbage {
        Microsoft::WRL::ComPtr<IUnknown> object{};
        DescriptorHeap* heap = nullptr;
        D3D12_CPU_DESCRIPTOR_HANDLE handle{};
        std::vector<D3D12_CPU_DESCRIPTOR_HANDLE> levelViews{};
        DescriptorHeap* attachmentHeap = nullptr;
        std::vector<Attachment> attachments{};
        BufferArena::Range range{};
        FrameHold frame{};
        Microsoft::WRL::ComPtr<ID3D12Fence> frameFence{};
    };

    // The state that the list of the frame holds, so a call that would set what it holds already is skipped.
    struct ListState {
        std::uint64_t pipeline = 0;
        ID3D12PipelineState* state = nullptr;
        ID3D12RootSignature* signature = nullptr;
        ID3D12RootSignature* computeSignature = nullptr;
        D3D12_PRIMITIVE_TOPOLOGY topology = D3D_PRIMITIVE_TOPOLOGY_UNDEFINED;
        bool indexed = false;
        std::array<D3D12_VERTEX_BUFFER_VIEW, kMaxVertexBuffers> vertexBuffers{};
        UINT vertexBufferCount = 0;
        D3D12_INDEX_BUFFER_VIEW indexBuffer{};
        std::array<std::array<D3D12_CPU_DESCRIPTOR_HANDLE, DescriptorRing::kMaxTable>, kTables> tables{};
        std::array<UINT, kTables> tableCounts{};
        std::array<bool, kTables> tablesSet{};
        // The buffers of the last bindings that the list of the passes writes, which the next draw promotes, and whether a draw since them did.
        std::array<Promotion, kMaxVertexBuffers + 1 + kMaxBlocks> promotions{};
        UINT promotionCount = 0;
        bool promoted = false;
    };

    // The depth that a pass resolves once its render pass ended, from a subresource of its multisampled depth image into a subresource of an image of one sample, which rests in the state `home`. A pass that resolves no depth names no samples.
    struct DepthResolution {
        ID3D12Resource* samples = nullptr;
        UINT samplesSubresource = 0;
        ID3D12Resource* image = nullptr;
        UINT subresource = 0;
        D3D12_RESOURCE_STATES home = kShaderResource;
        DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;
        D3D12_RESOLVE_MODE mode = D3D12_RESOLVE_MODE_MIN;
    };

    // What the open pass does when it ends: the depth it resolves, the barriers that return its attachments to their states, and the storage that its render pass reads for the resolves.
    struct PassState {
        DepthResolution depthResolution{};
        std::array<D3D12_RESOURCE_BARRIER, kMaxPassBarriers> endBarriers{};
        UINT endBarrierCount = 0;
        std::array<D3D12_RENDER_PASS_ENDING_ACCESS_RESOLVE_SUBRESOURCE_PARAMETERS, kMaxColorTargets> resolves{};
        bool labeled = false;
        // The mip levels of storage images that the bindings of a compute pass moved into the state of unordered access, and the resources that those bindings write, each once.
        std::array<StorageImage, kMaxStorageImages> storageLevels{};
        UINT storageLevelCount = 0;
        std::array<ID3D12Resource*, kMaxStorageBuffers + kMaxStorageImages> unorderedAccesses{};
        UINT unorderedAccessCount = 0;
        // The size of the pass and what a native scope inside it hands over: the view of its first color, the formats it draws in and its samples.
        int width = 0;
        int height = 0;
        NativeScope native{};
        // The image of the shading rates of the pass, or none, and whether the draws that follow take its rates.
        ID3D12Resource* shadingRates = nullptr;
        bool coarseShading = false;
    };

    static void enableDebugLayers(bool validation);
    // The swapchain of a surface, the window or one that `addSurface` made, with the views of its buffers and attachments, which stay in their heaps while the surface lives, and the buffer that the frame draws into. The window keeps its place while it has no surface, and a surface makes its swapchain once it has pixels.
    struct SurfaceChain {
        std::optional<Surface> surface{};
        std::unique_ptr<direct3d::Swapchain> swapchain{};
        std::array<Microsoft::WRL::ComPtr<ID3D12Resource>, direct3d::Swapchain::kBufferCount> backBuffers{};
        std::array<D3D12_CPU_DESCRIPTOR_HANDLE, direct3d::Swapchain::kBufferCount> backBufferViews{};
        Microsoft::WRL::ComPtr<ID3D12Resource> multisampleColor{};
        D3D12_CPU_DESCRIPTOR_HANDLE multisampleView{};
        // The image that the passes of a swapchain of extended range draw into, which rests in the state of a render target and which `ExtendedRangePass` shows on the swapchain.
        Microsoft::WRL::ComPtr<ID3D12Resource> extendedColor{};
        D3D12_CPU_DESCRIPTOR_HANDLE extendedView{};
        D3D12_CPU_DESCRIPTOR_HANDLE extendedSource{};
        Microsoft::WRL::ComPtr<ID3D12Resource> depth{};
        D3D12_CPU_DESCRIPTOR_HANDLE depthView{};
        UINT backBufferIndex = 0;
        bool presentPending = false;
        bool presented = false;
    };

    void createDevice(bool validation, DeviceRequestList& requests);
    void readCapabilities();
    void readShaderModel();
    void openFrame();
    void resolveQueries();
    void collectQueries();
    void submit(ID3D12GraphicsCommandList& list);
    [[nodiscard]] ID3D12GraphicsCommandList4& getTransferList();
    void moveInTransfers(ID3D12GraphicsCommandList4& list, BufferRecord& record, D3D12_RESOURCE_STATES state) const noexcept;
    void waitFor(std::uint64_t value);
    void waitIdle();
    void release(std::uint64_t completedValue);
    void retire(Microsoft::WRL::ComPtr<IUnknown> object);
    void releaseGarbage(Garbage& entry);
    void loseDevice(HRESULT reason);
    void takeFailure(const direct3d::CallFailure& failure);
    void describeRemoval();
    void setHeaps();
    [[nodiscard]] int chooseSamples(int asked);
    void allocateChainViews(SurfaceChain& chain);
    void openChain(SurfaceChain& chain);
    [[nodiscard]] SurfaceChain* findChain(int number) const noexcept;
    [[nodiscard]] SurfaceChain& requireChain(int number) const;
    [[nodiscard]] SurfaceChain& requireAddedChain(int number) const;
    [[nodiscard]] bool prepareSwapchain(SurfaceChain& chain);
    void makeSwapchainTargets(SurfaceChain& chain);
    static void releaseSwapchainTargets(SurfaceChain& chain);
    void releaseChainViews(const SurfaceChain& chain);
    void rebuildSwapchainPipelines();
    void showExtendedRange(SurfaceChain& chain, ID3D12Resource& backBuffer);
    [[nodiscard]] const ImageRules::Description* findImage(Image image) const noexcept;
    void recordPass(const PassDesc& desc, const PassRules::Extent& extent);
    void beginSwapchainPass(const PassDesc& desc);
    void beginOffscreenPass(const PassDesc& desc, const PassRules::Extent& extent);
    void resolveDepth();
    void setViewportAndScissor(int width, int height);
    void moveNativeUses(std::span<const NativeUse> uses, bool leaving);
    void checkNativeStates(std::span<const NativeUse> uses);
    void restoreListState();
    void setCoarseShading(bool coarse);
    [[nodiscard]] static DXGI_FORMAT getImageFormat(const ImageRules::Description& description) noexcept;
    [[nodiscard]] D3D12_CPU_DESCRIPTOR_HANDLE getAttachment(ImageRecord& image, int mipLevel, int layer, int layers = 1);
    [[nodiscard]] D3D12_CPU_DESCRIPTOR_HANDLE makeTextureView(ID3D12Resource& resource, const ImageRules::Description& description);
    [[nodiscard]] D3D12_CPU_DESCRIPTOR_HANDLE makePlaneView(ID3D12Resource& resource, DXGI_FORMAT format, UINT plane);
    [[nodiscard]] bool samplesPlanes(DXGI_FORMAT format) const;
    [[nodiscard]] static std::vector<FrameSlot> readFrames(const ProgramDesc& desc);
    [[nodiscard]] static UINT getSubresource(const ImageRules::Description& description, int mipLevel, int layer, UINT plane = 0) noexcept;
    [[nodiscard]] static UINT getSubresource(const ImageRecord& image, int mipLevel, int layer, UINT plane = 0) noexcept;
    static void addTransition(std::array<D3D12_RESOURCE_BARRIER, kMaxPassBarriers>& barriers, UINT& count, ID3D12Resource* resource, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after, UINT subresource) noexcept;
    void stagePixels(const ImageRecord& image, std::span<const std::span<const std::byte>> levels);
    void stageRegion(const ImageRecord& image, const ImageWrite& write);
    [[nodiscard]] static D3D12_RESOURCE_DESC describeSparse(const ImageDesc& desc) noexcept;
    [[nodiscard]] TileLayout readTileLayout(ID3D12Resource& resource, const ImageDesc& desc) const;
    [[nodiscard]] Image makeSparseImage(const ImageDesc& desc, const ImageRules::Description& description);
    void bindTile(ImageRecord& record, const TileBinding& binding);
    void makeLevelViews(ImageRecord& image);
    void moveLevel(const ImageRecord& image, int mipLevel, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after);
    [[nodiscard]] D3D12_GPU_DESCRIPTOR_HANDLE writeTextureTable(D3D12_CPU_DESCRIPTOR_HANDLE view);
    [[nodiscard]] Microsoft::WRL::ComPtr<ID3D12Resource> makeBufferResource(D3D12_HEAP_TYPE heap, UINT64 size, D3D12_RESOURCE_STATES state, D3D12_RESOURCE_FLAGS flags, std::string_view label);
    [[nodiscard]] UploadMemory::Arena::Allocation stageBytes(std::span<const std::byte> data);
    [[nodiscard]] static bool isWrittenBetweenPasses(const BufferRules::Description& description) noexcept;
    [[nodiscard]] static D3D12_RESOURCE_STATES getReadState(const BufferUsage& usage) noexcept;
    [[nodiscard]] D3D12_RESOURCE_STATES getListState(const BufferRecord& record) const noexcept;
    void setListState(BufferRecord& record, D3D12_RESOURCE_STATES state) const noexcept;
    void notePromotion(const BufferRecord& record, std::uint64_t id, D3D12_RESOURCE_STATES state) noexcept;
    void promoteBound() noexcept;
    void promoteArguments(BufferRecord& record) noexcept;
    [[nodiscard]] ID3D12CommandSignature* getDrawSignature(bool indexed, UINT stride);
    void copyIntoBuffer(BufferRecord& record, std::size_t offset, ID3D12Resource& source, UINT64 sourceOffset, std::size_t size);
    void landPipelines();
    void bindStorageBuffers(const PipelineRecord& pipeline, const Bindings& bindings);
    void bindUniformBuffers(const PipelineRecord& pipeline, const Bindings& bindings);
    void writeBlock(const PipelineRecord& pipeline, std::size_t index, std::span<const std::byte> data);
    void applyConversions(const PipelineRecord& pipeline, std::span<const Image> textures);
    [[nodiscard]] D3D12_CPU_DESCRIPTOR_HANDLE getTextureView(std::span<const Image> textures, std::span<const FrameSlot> videoFrames, std::size_t slot) const;
    void bindComputeBuffers(const PipelineRecord& pipeline, const ComputeBindings& bindings);
    void readInCompute(BufferRecord& record, D3D12_RESOURCE_STATES state);
    void writeInCompute(BufferRecord& record, std::uint64_t id);
    void moveStorageLevels(const PipelineRecord& pipeline, const ComputeBindings& bindings);
    void returnStorageLevel(const StorageImage& level);
    [[nodiscard]] D3D12_CPU_DESCRIPTOR_HANDLE getStorageView(ImageRecord& image, int mipLevel);
    void orderDispatches();
    void addUnorderedAccess(ID3D12Resource* resource) noexcept;
    [[nodiscard]] DescriptorRing* applyTables(const RootSignatures::Layout& layout, std::span<const FrameSlot> videoFrames, std::span<const Image> textures, std::span<const Sampler> boundSamplers, std::span<const StorageImage> storageImages);
    [[nodiscard]] bool applyTable(std::size_t table, int parameter, std::span<const D3D12_CPU_DESCRIPTOR_HANDLE> handles);
    [[nodiscard]] static bool isComputeTable(std::size_t table) noexcept;
    [[nodiscard]] const BufferRules::Description* findBuffer(Buffer buffer) const noexcept;
    [[nodiscard]] const SamplerRules::Description* findSampler(Sampler sampler) const noexcept;
    void beginMarker(std::string_view name);
    void endMarker();
    void drainMessages();
    void captureFrames();
    static D3D12_RESOURCE_BARRIER makeTransition(ID3D12Resource* resource, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after, UINT subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES) noexcept;
    static void setName(ID3D12Object& object, std::string_view label);

    Microsoft::WRL::ComPtr<IDXGIFactory6> factory;
    Microsoft::WRL::ComPtr<IDXGIAdapter1> adapter;
    Microsoft::WRL::ComPtr<ID3D12Device> device;
    // The captures of PIX or RenderDoc when either one launched the app, which the device takes once it exists.
    FrameCapture capture{nullptr, kMissingCaptureTool};
    Microsoft::WRL::ComPtr<ID3D12CommandQueue> queue;
    Microsoft::WRL::ComPtr<ID3D12Fence> fence;
    Microsoft::WRL::ComPtr<ID3D12Fence> idleFence;
    Microsoft::WRL::Wrappers::Event fenceEvent;
    std::uint64_t fenceValue = 0;
    std::uint64_t idleValue = 0;
    Microsoft::WRL::ComPtr<ID3D12InfoQueue> infoQueue;
    std::unique_ptr<direct3d::DebugMessages> messages;
    std::unique_ptr<direct3d::ShaderCompiler> compiler;
    std::unique_ptr<PipelineLibrary> library;
    std::string adapterName;
    std::uint64_t adapterLuid = 0;
    Capabilities capabilities;
    // The DXIL of shader model 6.1 on a driver that runs it, and otherwise the HLSL of shader model 5.0.
    Language language = Language::Hlsl5;
    bool dred = false;
    // Whether the options asked for extended range, and whether the swapchains hold it, which the device settles when it is made from what the driver shows, with the format that their pipelines draw into.
    bool extendedRangeAsked = false;
    bool extendedRange = false;
    // Whether the options asked for the colors of Display P3, which only the swapchains of extended range show.
    bool displayP3Asked = false;
    DXGI_FORMAT swapchainColor = direct3d::Formats::kSwapchainColor;
    bool lost = false;

    std::unique_ptr<DescriptorHeap> textureViews;
    std::unique_ptr<DescriptorHeap> samplerViews;
    std::unique_ptr<DescriptorHeap> targetViews;
    std::unique_ptr<DescriptorHeap> depthViews;
    std::unique_ptr<DescriptorRing> textureTables;
    std::unique_ptr<DescriptorRing> samplerTables;
    std::unique_ptr<UploadMemory> uploadMemory;
    std::unique_ptr<UploadMemory::Arena> uploads;
    // The slots whose upload chunks a trim releases once the frame in flight that fills them finished.
    std::array<bool, kFramesInFlight> trims{};
    std::unique_ptr<BufferArena> bufferArena;
    std::unique_ptr<RootSignatures> rootSignatures;
    // The command signature of the indirect dispatches, which read three counts of workgroups.
    Microsoft::WRL::ComPtr<ID3D12CommandSignature> dispatchSignature;
    std::vector<DrawSignature> drawSignatures;
    std::unique_ptr<MipmapGenerator> mipmaps;
    std::unique_ptr<ExtendedRangePass> extendedPass;
    std::unique_ptr<GpuTimer> timer;

    HandleTable<BufferRecord> buffers{"buffer"};
    HandleTable<ImageRecord> images{"image"};
    HandleTable<SamplerRecord> samplers{"sampler"};
    HandleTable<ProgramRecord> programs{"program"};
    HandleTable<PipelineRecord> pipelines{"pipeline"};
    HandleTable<QuerySetRecord> querySets{"query set"};
    HandleTable<std::shared_ptr<TilePoolRecord>> tilePools{"tile pool"};

    // The pipelines that compile on the queues of the engines, by their handles.
    Compiles compiles;
    RetireQueue<Garbage> garbage;

    std::array<Frame, kFramesInFlight> frames;
    std::size_t frameIndex = 0;
    // The frame that records, counted from 1, whose list of passes holds the states that the buffers written between passes keep.
    std::uint64_t frameNumber = 1;
    bool frameOpen = false;
    Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList4> commands;
    Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList4> transfers;
    // The face of the command list that sets shading rates, none on a runtime older than Windows 10 version 1903.
    Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList5> shadingCommands;
    bool transfersOpen = false;

    // The swapchains of the surfaces at their numbers, the window at 0, with an empty place for a surface that went away, and the samples of the window, which the pipelines of the swapchain and every surface draw with.
    std::vector<std::unique_ptr<SurfaceChain>> chains;
    WindowSamples windowSamples;
    int pipelineSampleCount = 1;

    OpenQuery openQuery;
    ListState bound;
    FrameRules rules;
    RecordedBundles bundles;
    PassState pass;
    // A pass into the swapchain of a window without a drawable, such as a minimized one, records nothing.
    bool skipping = false;
    std::array<float, 4> blendColor{};
    UINT stencilReference = 0;
    // The barriers that move the uses of a native scope.
    std::vector<D3D12_RESOURCE_BARRIER> nativeBarriers;
    std::string markerText;
    // The footprints of the pixels that a copy stages and the barriers of the layers of a mip level that a generation draws into, which keep their storage, so writing the same images and generating their mip levels every frame allocates nothing.
    std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> footprints;
    std::vector<D3D12_RESOURCE_BARRIER> levelBarriers;
    // The buffers that the dispatches of the compute pass that is open write, which return to their read states when it ends, and the resources that its dispatches wrote while they stay in the state of unordered access, which keep their storage between passes.
    std::vector<std::uint64_t> computeWrites;
    std::vector<ID3D12Resource*> unorderedWrites;
};

} // namespace haylen::gpu::d3d12
