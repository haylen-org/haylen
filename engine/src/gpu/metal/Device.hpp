#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>

#include "gpu/PassRules.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/Devices.hpp"

namespace haylen::gpu::metal {

// The device of Metal on macOS, iOS, iPadOS, Mac Catalyst, tvOS and visionOS. It records each frame into one command buffer that holds no references, keeps up to `kFramesInFlight` frames on the GPU behind a semaphore, one that the GPU runs while the next one records, and releases destroyed objects once the frames that may use them finished. Uniforms, the pixels of dynamic images and the writes into dynamic buffers pass through the chunks of each frame of an upload arena in shared memory, views of images are texture views of Metal, images generate their mip levels through blits between the passes of the frame, stream buffers keep a region for each frame in flight, dynamic buffers live in the memory of the GPU and take their writes and copies as blits between the passes of the frame, readbacks copy on command buffers of their own, and the encoder of a pass receives only the state that changes. Swapchain passes draw into the drawables of the `CAMetalLayer` of the surface, with their multisampled color and their depth and stencil in tile memory on Apple GPUs, where transient images live in tile memory too. Its Metal objects live in the source file, so the device factory includes this header from C++.
class Device final : public gpu::Device {
  public:
    static constexpr int kFramesInFlight = 2;

    // Creates the device of the GPU that shows the layer of the surface, or of the default GPU to draw offscreen without one. Throws `std::runtime_error` when the machine has no Metal GPU or the surface holds no `CAMetalLayer`.
    [[nodiscard]] static std::unique_ptr<gpu::Device> create(const std::optional<Surface>& surface, const DeviceOptions& options);

    Device(const Device&) = delete;
    Device& operator=(const Device&) = delete;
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
    [[nodiscard]] std::optional<double> getInputAge() const noexcept override;
    void setPassTiming(bool enabled) override;
    [[nodiscard]] std::span<const PassTime> getPassTimes() const noexcept override;
    void readPools(std::vector<Pool>& pools) const override;
    [[nodiscard]] std::size_t getSpareBytes() const noexcept override;
    [[nodiscard]] bool isLost() const noexcept override;

    [[nodiscard]] Buffer makeBuffer(const BufferDesc& desc) override;
    [[nodiscard]] Image makeImage(const ImageDesc& desc) override;
    [[nodiscard]] Sampler makeSampler(const SamplerDesc& desc) override;
    [[nodiscard]] Program makeProgram(const ProgramDesc& desc) override;
    [[nodiscard]] Pipeline makePipeline(const PipelineDesc& desc) override;
    [[nodiscard]] Pipeline makeComputePipeline(const ComputePipelineDesc& desc) override;
    [[nodiscard]] TileLayout getTileLayout(const ImageDesc& desc) const override;
    [[nodiscard]] TilePool makeTilePool(const TilePoolDesc& desc) override;
    [[nodiscard]] QuerySet makeQuerySet(const QuerySetDesc& desc) override;
    [[nodiscard]] std::optional<bool> getOcclusionResult(QuerySet queries, int index) const override;
    [[nodiscard]] Image makeView(const ViewDesc& desc) override;
    [[nodiscard]] Image importImage(const ExternalImage& desc) override;
    [[nodiscard]] Image importFrame(ExternalFrame&& desc) override;
    [[nodiscard]] Preparation prepareProgram(const ProgramDesc& desc, core::SerialQueue& preparations) override;

    [[nodiscard]] PipelineState getPipelineState(Pipeline pipeline) const override;
    [[nodiscard]] PipelineCounts getPipelineCounts() const noexcept override;
    void keepPipelines(core::SerialQueue& queue) override;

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

    // Claims the slot of the next frame, once the GPU finished the frame before the last, and takes the next drawable of every surface that presented, which comes once the display took the frame before, so the next frame reads its input with a drawable at hand.
    void waitForDisplay() override;
    [[nodiscard]] bool canTakeFrame() const noexcept override;

    // Paces the window through the display link of its layer where the system has one, from macOS 14, iOS 17 and tvOS 17 on, which offers the drawable of each frame once the display took the frame before, and the moment it offers one is the moment the next frame reads its input.
    [[nodiscard]] bool paceWindow(int framesPerSecond, std::function<void()> due) override;

    // Releases the objects that the GPU finished with and the upload chunks that the last frame of each slot left empty. Metal frees the memory of every object that the device releases, so the upload chunks are all that the device keeps for later.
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
    struct Native;

    explicit Device(std::unique_ptr<Native> state);

    void openFrame();
    void measurePass(std::string_view label);
    void endPendingPass();
    void prepareCopy();
    void submitTransfers();
    void reportErrors();
    void beginSwapchainPass(const PassDesc& desc);
    void beginOffscreenPass(const PassDesc& desc, const PassRules::Extent& extent);
    void uploadLevels(Image image, std::span<const std::span<const std::byte>> levels);

    std::unique_ptr<Native> native;
};

} // namespace haylen::gpu::metal
