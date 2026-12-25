#pragma once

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

#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/Surface.hpp"

namespace haylen::bench {

// A GPU device that draws the swapchain passes of the window of the device it wraps into a render target of one sample and a fixed size, so a benchmark draws whole frames through a real graphics API without a window. Everything else reaches the wrapped device as it is, the surfaces beyond the window too, and the frames present nothing of the window.
class OffscreenSwapchain final : public gpu::Device {
  public:
    OffscreenSwapchain(std::unique_ptr<gpu::Device> wrapped, int width, int height);
    OffscreenSwapchain(const OffscreenSwapchain&) = delete;
    OffscreenSwapchain& operator=(const OffscreenSwapchain&) = delete;
    ~OffscreenSwapchain() override;

    [[nodiscard]] gpu::Language getLanguage() const noexcept override;
    [[nodiscard]] gpu::Api getApi() const noexcept override;
    [[nodiscard]] const Capabilities& getCapabilities() const noexcept override;
    [[nodiscard]] gpu::NativeHandles getNativeHandles() const noexcept override;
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
    [[nodiscard]] int getPassTurns() const noexcept override;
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

    // The frames of a benchmark draw into a render target that no display shows, so nothing paces them.
    [[nodiscard]] bool paceWindow(int framesPerSecond, std::function<void()> due) override;
    void trim() override;

    void resizeSurface(const gpu::Surface::Size& size) override;
    void setVsync(bool value) override;
    void detachSurface() override;
    void attachSurface(const gpu::Surface& surface) override;
    [[nodiscard]] int addSurface(const gpu::Surface& surface) override;
    void resizeSurface(int surface, const gpu::Surface::Size& size) override;
    void removeSurface(int surface) override;

    [[nodiscard]] std::unique_ptr<Readback> readImage(Image image, int width, int height, ReadbackLayout layout) override;
    [[nodiscard]] std::unique_ptr<Readback> readBuffer(Buffer buffer, std::size_t offset, std::size_t size) override;

    [[nodiscard]] CaptureSupport getCaptureSupport() const override;
    [[nodiscard]] DynamicRange getDynamicRange() const override;
    [[nodiscard]] Gamut getGamut() const override;
    void beginCapture(const std::filesystem::path& path) override;
    [[nodiscard]] std::filesystem::path endCapture() override;

  private:
    static constexpr PixelFormat kFormat = PixelFormat::Rgba8;

    std::unique_ptr<gpu::Device> device;
    Image target;
};

} // namespace haylen::bench
