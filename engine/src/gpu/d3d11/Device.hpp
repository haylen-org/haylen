#pragma once

#include <d3d11_4.h>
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

#include "core/WideText.hpp"
#include "gpu/BufferRules.hpp"
#include "gpu/DeviceRequestList.hpp"
#include "gpu/FrameCapture.hpp"
#include "gpu/FrameHold.hpp"
#include "gpu/FrameRules.hpp"
#include "gpu/HandleTable.hpp"
#include "gpu/ImageRules.hpp"
#include "gpu/PassRules.hpp"
#include "gpu/PipelineRules.hpp"
#include "gpu/ProgramSlots.hpp"
#include "gpu/QueryResults.hpp"
#include "gpu/RecordedBundles.hpp"
#include "gpu/SamplerRules.hpp"
#include "gpu/WindowSamples.hpp"
#include "gpu/d3d11/BlockCopier.hpp"
#include "gpu/d3d11/GpuTimer.hpp"
#include "gpu/d3d11/UploadRing.hpp"
#include "gpu/direct3d/DebugMessages.hpp"
#include "gpu/direct3d/Formats.hpp"
#include "gpu/direct3d/ShaderRegisters.hpp"
#include "gpu/renderdoc/Capturer.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/Devices.hpp"

namespace haylen::gpu::direct3d {
class CallFailure;
class ShaderCompiler;
class Swapchain;
} // namespace haylen::gpu::direct3d

namespace haylen::gpu::d3d11 {

// The device of Direct3D 11, on GPUs of feature level 11_0 and later with the runtime of Direct3D 11.4 and a driver that has its fences, which binds parts of constant buffers to each draw. Uniforms go through a ring of one dynamic buffer and stream buffers take their data straight from the CPU, both mapped without waiting, while dynamic buffers keep their contents in GPU memory and take new bytes through copies from a ring of uploads, which the context orders with the passes, as it does the copies between buffers. Images take their pixels through the staging of the driver, views of images are shader resource views of ranges of their subresources, the driver generates mip levels through `GenerateMips`, readbacks copy into staging resources, and the context state it keeps skips every binding that would change nothing. The GPU runs at most `kFramesInFlight` frames behind the CPU, which a fence enforces, whose event the CPU sleeps on while it waits. Validation turns on the debug layer and moves its messages into the log.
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

    // The rings keep their size, and the copies of their buffers that the driver hands out as they start over belong to the driver, which `trim` asks to give them back, so the device itself holds no spare bytes.
    [[nodiscard]] std::size_t getSpareBytes() const noexcept override {
        return 0;
    }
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

    [[nodiscard]] PipelineState getPipelineState(Pipeline) const override {
        return PipelineState::Ready;
    }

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

    // Asks the driver, through `IDXGIDevice3::Trim`, to give back the memory it keeps for the device, such as the copies of dynamic buffers and the memory of released objects.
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
    static constexpr UINT kUniformRingSize = 4U << 20U;
    static constexpr UINT kUploadRingSize = 4U << 20U;
    static constexpr UINT kUniformAlignment = 256;
    static constexpr std::size_t kMinIndirectBufferSize = 3 * sizeof(UINT);
    static constexpr UINT kMaxBlockSize = D3D11_REQ_CONSTANT_BUFFER_ELEMENT_COUNT * 16;
    static_assert(kUniformRingSize >= kMaxBlocks * kMaxBlockSize, "The ring of uniforms holds every block of a pipeline at once.");

    // The stages that bind views and samplers: the vertex, the pixel and the compute stage.
    static constexpr std::size_t kStages = 3;

    // A stream buffer that the CPU maps remembers the frame that wrote it last, since the first write of a frame hands the GPU a fresh copy of it. A storage buffer is read through a raw view and, when it is dynamic, written by compute stages through a raw unordered access view.
    struct BufferRecord {
        Microsoft::WRL::ComPtr<ID3D11Buffer> buffer{};
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> storageView{};
        Microsoft::WRL::ComPtr<ID3D11UnorderedAccessView> writableView{};
        BufferRules::Description description{};
        bool mapped = false;
        std::uint64_t writtenFrame = 0;
    };

    // A view that a pass draws into, at a mip level and a layer of its image.
    struct Attachment {
        int mipLevel = 0;
        int layer = 0;
        Microsoft::WRL::ComPtr<ID3D11RenderTargetView> color{};
        Microsoft::WRL::ComPtr<ID3D11DepthStencilView> depth{};
    };

    // An image or a view of one, which shares the resource of its image and samples its range through a view of its own. An image keeps the ids of its views, which go with it, and a storage image the unordered access view of each mip level that a dispatch wrote, made when one first binds it.
    struct ImageRecord {
        Microsoft::WRL::ComPtr<ID3D11Resource> resource{};
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view{};
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> chromaView{};
        std::vector<Microsoft::WRL::ComPtr<ID3D11UnorderedAccessView>> storageViews{};
        std::vector<Attachment> attachments{};
        ImageRules::Description description{};
        std::vector<std::uint64_t> views{};
        // The release of a video frame of a producer and the shared fence that the context waited for before it read the frame.
        FrameHold frameHold{};
        Microsoft::WRL::ComPtr<ID3D11Fence> frameFence{};
    };

    // A video frame that the device let go of, which waits for the value of the fence of the frames that the GPU reaches once it no longer reads the frame.
    struct EndedFrame {
        std::uint64_t value = 0;
        FrameHold hold{};
        Microsoft::WRL::ComPtr<ID3D11Fence> fence{};
    };

    // Where a storage buffer, a storage image, a texture or a sampler of a program binds: its stage and its register.
    struct Register {
        int slot = 0;
        std::size_t stage = 0;
        UINT number = 0;
    };

    // Where a uniform block of a program binds: the stages that read it, its register, one number in both, and its bytes.
    struct BlockRegister {
        int slot = 0;
        Stages stages{};
        UINT number = 0;
        UINT size = 0;
    };

    // Where a stream frame of a program binds the chroma and the conversion of the image at the slot of its texture: the register of the texture of its chroma and the slot of its conversion block.
    struct FrameRegister {
        int texture = 0;
        Register chroma{};
        std::size_t conversion = 0;
    };

    struct SamplerRecord {
        Microsoft::WRL::ComPtr<ID3D11SamplerState> state{};
        SamplerRules::Description description{};
    };

    // A render program runs a vertex and a pixel shader, and a compute program a compute shader alone, which writes its writable storage buffers and its storage images through unordered access registers.
    struct ProgramRecord {
        Microsoft::WRL::ComPtr<ID3D11VertexShader> vertex{};
        Microsoft::WRL::ComPtr<ID3D11PixelShader> fragment{};
        Microsoft::WRL::ComPtr<ID3D11ComputeShader> compute{};
        Microsoft::WRL::ComPtr<ID3DBlob> vertexCode{};
        std::array<std::optional<BlockRegister>, kMaxBlocks> blocks{};
        std::vector<Register> storageBuffers{};
        std::vector<Register> writableBuffers{};
        std::vector<Register> storageImages{};
        std::vector<Register> textures{};
        std::vector<Register> samplers{};
        std::vector<FrameRegister> frames{};
        ProgramSlots::Description slots{};
    };

    // A set of occlusion queries, with the queries of each frame in flight one after the other.
    struct QuerySetRecord {
        QueryResults results;
        std::vector<Microsoft::WRL::ComPtr<ID3D11Query>> queries;

        [[nodiscard]] ID3D11Query* getQuery(std::size_t slot, std::uint32_t index) const {
            return queries[slot * static_cast<std::size_t>(results.getCount()) + index].Get();
        }
    };

    // A pipeline holds its program's shaders and registers itself, so it outlives a program destroyed before it.
    struct PipelineRecord {
        Microsoft::WRL::ComPtr<ID3D11VertexShader> vertex{};
        Microsoft::WRL::ComPtr<ID3D11PixelShader> fragment{};
        Microsoft::WRL::ComPtr<ID3D11ComputeShader> compute{};
        Microsoft::WRL::ComPtr<ID3D11InputLayout> layout{};
        Microsoft::WRL::ComPtr<ID3D11BlendState> blend{};
        Microsoft::WRL::ComPtr<ID3D11RasterizerState> rasterizer{};
        Microsoft::WRL::ComPtr<ID3D11DepthStencilState> depthStencil{};
        D3D11_PRIMITIVE_TOPOLOGY topology = D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
        std::array<UINT, kMaxVertexBuffers> strides{};
        DXGI_FORMAT indexFormat = DXGI_FORMAT_UNKNOWN;
        std::array<std::optional<BlockRegister>, kMaxBlocks> blocks{};
        std::vector<Register> storageBuffers{};
        std::vector<Register> writableBuffers{};
        std::vector<Register> storageImages{};
        std::vector<Register> textures{};
        std::vector<Register> samplers{};
        std::vector<FrameRegister> frames{};
        PipelineRules::Description description{};
    };

    // The state that the context holds, so a call that would set what it holds already is skipped. Bound objects stay alive in the context, so no other object takes the address of one of them while it is bound.
    struct ContextState {
        std::uint64_t pipeline = 0;
        ID3D11InputLayout* layout = nullptr;
        D3D11_PRIMITIVE_TOPOLOGY topology = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
        ID3D11VertexShader* vertex = nullptr;
        ID3D11PixelShader* fragment = nullptr;
        ID3D11BlendState* blend = nullptr;
        ID3D11RasterizerState* rasterizer = nullptr;
        ID3D11DepthStencilState* depthStencil = nullptr;
        std::array<ID3D11Buffer*, kMaxVertexBuffers> vertexBuffers{};
        std::array<UINT, kMaxVertexBuffers> vertexOffsets{};
        std::array<UINT, kMaxVertexBuffers> vertexStrides{};
        ID3D11Buffer* indexBuffer = nullptr;
        UINT indexOffset = 0;
        DXGI_FORMAT indexFormat = DXGI_FORMAT_UNKNOWN;
        bool indexed = false;
        ID3D11ComputeShader* compute = nullptr;
        std::array<std::array<ID3D11ShaderResourceView*, direct3d::ShaderRegisters::kShaderResources>, kStages> textures{};
        std::array<UINT, kStages> textureEnds{};
        std::array<std::array<ID3D11SamplerState*, kMaxSamplers>, kStages> samplers{};
        UINT unorderedEnd = 0;
    };

    // What the open pass does when it ends: the multisampled attachments it resolves and the attachments it discards.
    struct PassState {
        struct Resolve {
            ID3D11Resource* source = nullptr;
            UINT sourceSubresource = 0;
            ID3D11Resource* destination = nullptr;
            UINT destinationSubresource = 0;
            DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;
        };

        std::array<ID3D11RenderTargetView*, kMaxColorTargets> colors{};
        std::array<bool, kMaxColorTargets> discardColors{};
        std::array<Resolve, kMaxColorTargets> resolves{};
        UINT colorCount = 0;
        ID3D11DepthStencilView* depthStencil = nullptr;
        bool discardDepthStencil = false;
        bool labeled = false;
        int width = 0;
        int height = 0;
        int samples = 1;
    };

    // The swapchain of a surface, the window or one that `addSurface` made, with the views that its passes draw into and whether the frame drew into it. The window keeps its place while it has no surface, and a surface makes its swapchain once it has pixels.
    struct SurfaceChain {
        std::optional<Surface> surface{};
        std::unique_ptr<direct3d::Swapchain> swapchain{};
        Microsoft::WRL::ComPtr<ID3D11RenderTargetView> backBufferView{};
        // The image that the passes of a swapchain of extended range draw into, which the pass of `direct3d::ExtendedRange` shows on the swapchain.
        Microsoft::WRL::ComPtr<ID3D11Texture2D> extendedColor{};
        Microsoft::WRL::ComPtr<ID3D11RenderTargetView> extendedView{};
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> extendedSource{};
        Microsoft::WRL::ComPtr<ID3D11Texture2D> multisampleColor{};
        Microsoft::WRL::ComPtr<ID3D11RenderTargetView> multisampleView{};
        Microsoft::WRL::ComPtr<ID3D11DepthStencilView> depthView{};
        bool presentPending = false;
        bool presented = false;
    };

    void createDevice(bool validation, DeviceRequestList& requests);
    void readCapabilities();
    void openFrame();
    void collectQueries();
    void loseDevice(HRESULT reason);
    void takeFailure(const direct3d::CallFailure& failure);
    void makeExtendedRangePass();
    void showExtendedRange(SurfaceChain& chain);
    [[nodiscard]] SurfaceChain* findChain(int number) const noexcept;
    [[nodiscard]] SurfaceChain& requireChain(int number) const;
    [[nodiscard]] SurfaceChain& requireAddedChain(int number) const;
    [[nodiscard]] bool prepareSwapchain(SurfaceChain& chain);
    void openChain(SurfaceChain& chain);
    [[nodiscard]] int chooseSamples(int asked);
    void makeSwapchainTargets(SurfaceChain& chain);
    void releaseSwapchainTargets(SurfaceChain& chain);
    void releaseChain(SurfaceChain& chain);
    void unbindTextures();
    void unbindComputeResources();
    void unbindVertexInputs();
    void resetPassState() noexcept;
    void setViewportAndScissor(int width, int height);
    [[nodiscard]] NativeScope describeNativePass() const;
    [[nodiscard]] const ImageRules::Description* findImage(Image image) const noexcept;
    void recordPass(const PassDesc& desc, const PassRules::Extent& extent);
    void beginSwapchainPass(const PassDesc& desc);
    void beginOffscreenPass(const PassDesc& desc, const PassRules::Extent& extent);
    [[nodiscard]] Attachment& getAttachment(ImageRecord& image, int mipLevel, int layer);
    [[nodiscard]] Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> makeTextureView(ID3D11Resource& resource, const ImageRules::Description& description, std::string_view label);
    [[nodiscard]] static UINT getSubresource(const ImageRules::Description& description, int mipLevel, int layer) noexcept;
    [[nodiscard]] static std::vector<D3D11_SUBRESOURCE_DATA> describeLevels(const ImageDesc& desc);
    [[nodiscard]] static std::size_t toStageIndex(Stage stage) noexcept;
    [[nodiscard]] static std::vector<Register> readRegisters(std::span<const TextureBinding> textures);
    [[nodiscard]] static std::vector<Register> readRegisters(std::span<const StorageBinding> storageBuffers, bool writable);
    [[nodiscard]] static std::vector<Register> readRegisters(std::span<const StorageImageBinding> storageImagesOfProgram);
    [[nodiscard]] static std::vector<Register> readRegisters(std::span<const SamplerBinding> samplersOfProgram);
    [[nodiscard]] static std::vector<FrameRegister> readFrames(const ProgramDesc& desc);
    [[nodiscard]] Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> makePlaneView(ID3D11Resource& resource, DXGI_FORMAT format, std::string_view label);
    [[nodiscard]] bool samplesPlanes(DXGI_FORMAT format) const;
    void makeStages(const ProgramDesc& desc, ProgramRecord& record);
    [[nodiscard]] ID3D11UnorderedAccessView* getStorageView(ImageRecord& image, int mipLevel);
    [[nodiscard]] const BufferRules::Description* findBuffer(Buffer buffer) const noexcept;
    [[nodiscard]] const SamplerRules::Description* findSampler(Sampler sampler) const noexcept;
    void bindUnorderedViews(const PipelineRecord& pipeline, const ComputeBindings& bindings);
    void unbindUnorderedViews();
    [[nodiscard]] static UINT getByteWidth(const BufferRules::Description& description) noexcept;
    void writeMapped(BufferRecord& record, std::size_t offset, std::span<const std::byte> data);
    void writeCopied(const BufferRecord& record, std::size_t offset, std::span<const std::byte> data);
    void bindUniformBuffers(const PipelineRecord& pipeline, std::span<const BufferRange> ranges);
    void bindBlock(const BlockRegister& block, ID3D11Buffer* buffer, UINT offset);
    void writeBlock(const PipelineRecord& pipeline, std::size_t index, std::span<const std::byte> data);
    void rewriteBlocks(const PipelineRecord& pipeline, std::size_t written);
    void applyTextures(const PipelineRecord& pipeline, std::span<const Image> boundImages);
    void applyFrames(const PipelineRecord& pipeline, std::span<const Image> boundImages);
    void applyStorageBuffers(const PipelineRecord& pipeline, std::span<const Buffer> boundBuffers);
    void bindShaderResource(const Register& resource, ID3D11ShaderResourceView* view);
    void applySamplers(const PipelineRecord& pipeline, std::span<const Sampler> boundSamplers);
    void endFrames() noexcept;
    void waitForFrames() noexcept;
    void drainMessages();
    static void setName(ID3D11DeviceChild& object, std::string_view label) noexcept;

    Microsoft::WRL::ComPtr<IDXGIFactory6> factory;
    Microsoft::WRL::ComPtr<IDXGIAdapter1> adapter;
    Microsoft::WRL::ComPtr<ID3D11Device5> device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext4> context;
    // The captures of RenderDoc when RenderDoc launched the app, which names the device by its `ID3D11Device` once it exists.
    FrameCapture capture{nullptr, renderdoc::Capturer::kMissing};
    Microsoft::WRL::ComPtr<ID3DUserDefinedAnnotation> annotation;
    Microsoft::WRL::ComPtr<ID3D11InfoQueue> infoQueue;
    std::unique_ptr<direct3d::DebugMessages> messages;
    std::unique_ptr<direct3d::ShaderCompiler> compiler;
    // The first block compressed image that takes copies makes it.
    std::unique_ptr<BlockCopier> blockCopier;
    std::string adapterName;
    std::uint64_t adapterLuid = 0;
    Capabilities capabilities;
    bool lost = false;

    HandleTable<BufferRecord> buffers{"buffer"};
    HandleTable<ImageRecord> images{"image"};
    HandleTable<SamplerRecord> samplers{"sampler"};
    HandleTable<ProgramRecord> programs{"program"};
    HandleTable<PipelineRecord> pipelines{"pipeline"};
    HandleTable<QuerySetRecord> querySets{"query set"};

    std::unique_ptr<UploadRing> uniforms;
    std::unique_ptr<UploadRing> uploads;
    // The bytes of the uniform blocks applied since the pipeline, which the blocks take again when the ring starts over.
    std::array<std::vector<std::byte>, kMaxBlocks> blockBytes;
    std::array<bool, kMaxBlocks> blocksApplied{};
    std::unique_ptr<GpuTimer> timer;
    // The fence that the context signals at the end of each frame, with the value that each frame in flight signaled.
    Microsoft::WRL::ComPtr<ID3D11Fence> fence;
    Microsoft::WRL::Wrappers::Event fenceEvent;
    std::uint64_t fenceValue = 0;
    std::array<std::uint64_t, kFramesInFlight> frameFences{};
    std::size_t frameIndex = 0;
    std::uint64_t frameNumber = 1;
    bool frameOpen = false;

    // The video frames that the device holds and those that wait for the GPU before their producers take them back, whose room the imports keep, so a destroy never allocates.
    std::size_t heldFrames = 0;
    std::vector<EndedFrame> endedFrames;

    // The swapchains of the surfaces at their numbers, the window at 0, with an empty place for a surface that went away, and the samples of the window, which every surface draws with, so the pipelines of the swapchain draw into each of them.
    std::vector<std::unique_ptr<SurfaceChain>> chains;
    WindowSamples windowSamples;
    int swapchainSampleCount = 1;

    // Whether the options asked for extended range, and whether the swapchains hold it, which the device settles when it is made from what the driver shows, with the format that their passes draw into and the shaders and constants of the pass that shows what they drew.
    bool extendedRangeAsked = false;
    bool extendedRange = false;
    // Whether the options asked for the colors of Display P3, which only the swapchains of extended range show.
    bool displayP3Asked = false;
    DXGI_FORMAT swapchainColor = direct3d::Formats::kSwapchainColor;
    Microsoft::WRL::ComPtr<ID3D11VertexShader> extendedVertex;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> extendedFragment;
    Microsoft::WRL::ComPtr<ID3D11Buffer> extendedConstants;

    Microsoft::WRL::ComPtr<ID3D11Query> openQuery;
    ContextState bound;
    FrameRules rules;
    RecordedBundles bundles;
    PassState pass;
    // A pass into the swapchain of a window without a drawable, such as a minimized one, records nothing.
    bool skipping = false;
    std::array<float, 4> blendColor{};
    UINT stencilReference = 0;
    core::WideText markerText;
};

} // namespace haylen::gpu::d3d11
