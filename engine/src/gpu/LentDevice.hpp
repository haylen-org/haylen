#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>

#include "gpu/ContractSurface.hpp"
#include "gpu/DescriptionReader.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/DeviceCapabilities.hpp"
#include "haylen/gpu/GraphicsDeviceClient.hpp"
#include "haylen/gpu/GraphicsDeviceProvider.hpp"

namespace haylen::gpu {

// A GPU device of the engine lent to a plugin through `haylen.gpu.GraphicsDevice`: the device under the one of a plugin, `UnderDevice`, or the one that draws the app, `graphics::CurrentDevice`. It keeps the surfaces that the plugin gives the device until the device lets go of them, and the draws of a frame that repeats allocate nothing here.
class LentDevice : public GraphicsDeviceProvider {
  public:
    [[nodiscard]] Api getApi() noexcept override;
    [[nodiscard]] Language getLanguage() noexcept override;
    [[nodiscard]] DeviceCapabilities getCapabilities() noexcept override;
    [[nodiscard]] GraphicsDeviceClient::FormatSupport getFormatSupport(PixelFormat format) noexcept override;
    [[nodiscard]] NativeHandles getNativeHandles() noexcept override;
    [[nodiscard]] NativeInteropClient::Image getNativeImage(HaylenHandle image) override;
    [[nodiscard]] NativeInteropClient::Buffer getNativeBuffer(HaylenHandle buffer) override;
    [[nodiscard]] NativeInteropClient::Scope beginNativeScope(std::span<const HaylenGpuNativeInteropUse> uses) override;
    void endNativeScope(std::span<const HaylenGpuNativeInteropUse> left) override;
    [[nodiscard]] std::string_view getAdapterName() override;
    [[nodiscard]] GraphicsDeviceClient::FrameTime getFrameTime() noexcept override;
    void setPassTiming(bool enabled) override;
    void readPassTimes(HaylenSink times) noexcept override;
    [[nodiscard]] double getInputAge() noexcept override;
    void readPools(HaylenSink pools) override;
    [[nodiscard]] std::uint64_t getSpareBytes() noexcept override;
    [[nodiscard]] bool isLost() noexcept override;

    [[nodiscard]] HaylenHandle makeBuffer(const GraphicsDeviceClient::BufferOptions& options) override;
    [[nodiscard]] HaylenHandle makeImage(const GraphicsDeviceClient::ImageOptions& options) override;
    [[nodiscard]] HaylenHandle makeSampler(const GraphicsDeviceClient::SamplerOptions& options) override;
    [[nodiscard]] HaylenHandle makeProgram(const GraphicsDeviceClient::ProgramOptions& options) override;
    [[nodiscard]] HaylenHandle makePipeline(const GraphicsDeviceClient::PipelineOptions& options) override;
    [[nodiscard]] HaylenHandle makeComputePipeline(const GraphicsDeviceClient::ComputePipelineOptions& options) override;
    [[nodiscard]] HaylenHandle makeView(const GraphicsDeviceClient::ViewOptions& options) override;
    [[nodiscard]] HaylenHandle importImage(const GraphicsDeviceClient::ExternalImage& image) override;
    [[nodiscard]] HaylenHandle importFrame(const GraphicsDeviceClient::ExternalFrame& frame) override;
    [[nodiscard]] GraphicsPreparationClient prepareProgram(const GraphicsDeviceClient::ProgramOptions& program, GraphicsQueueClient queue) override;
    [[nodiscard]] PipelineState getPipelineState(HaylenHandle pipeline) override;
    [[nodiscard]] GraphicsDeviceClient::PipelineCounts getPipelineCounts() noexcept override;
    void keepPipelines(GraphicsQueueClient queue) override;
    [[nodiscard]] GraphicsDeviceClient::TileLayout getTileLayout(const GraphicsDeviceClient::ImageOptions& options) override;
    [[nodiscard]] HaylenHandle makeTilePool(const GraphicsDeviceClient::TilePoolOptions& options) override;
    [[nodiscard]] HaylenHandle makeQuerySet(const GraphicsDeviceClient::QuerySetOptions& options) override;
    [[nodiscard]] GraphicsDeviceClient::Occlusion getOcclusion(HaylenHandle queries, std::int32_t index) override;
    void continueHandles(std::uint32_t losses, std::uint64_t slots) noexcept override;
    [[nodiscard]] std::uint64_t getLastSlot() noexcept override;
    void destroyBuffer(HaylenHandle buffer) noexcept override;
    void destroyImage(HaylenHandle image) noexcept override;
    void destroySampler(HaylenHandle sampler) noexcept override;
    void destroyProgram(HaylenHandle program) noexcept override;
    void destroyPipeline(HaylenHandle pipeline) noexcept override;
    void destroyBundle(HaylenHandle bundle) noexcept override;
    void destroyQuerySet(HaylenHandle queries) noexcept override;
    void destroyTilePool(HaylenHandle pool) noexcept override;

    void writeBuffer(HaylenHandle buffer, std::uint64_t offset, std::span<const std::byte> data) override;
    void copyBuffer(HaylenHandle source, std::uint64_t sourceOffset, HaylenHandle destination, std::uint64_t destinationOffset, std::uint64_t size) override;
    void copyBlocks(HaylenHandle source, std::uint64_t offset, HaylenHandle destination, std::int32_t mipLevel, std::int32_t layer) override;
    void bindTiles(std::span<const HaylenGpuGraphicsDeviceTileBinding> bindings) override;
    void writeImages(std::span<const HaylenGpuGraphicsDeviceImageWrite> writes) override;
    void generateMipmaps(HaylenHandle image) override;

    void beginPass(const GraphicsDeviceClient::PassOptions& options) override;
    [[nodiscard]] std::int32_t getPassTurns() noexcept override;
    void applyViewport(math::Rect2D pixels) override;
    void applyScissor(math::Rect2D pixels) override;
    void applyPipeline(HaylenHandle pipeline) override;
    void applyBindings(const GraphicsDeviceClient::Bindings& bindings) override;
    void applyUniforms(std::int32_t slot, std::span<const std::byte> data) override;
    void applyStencilReference(std::uint32_t value) override;
    void applyBlendColor(math::Color value) override;
    void draw(std::int32_t first, std::int32_t count, std::int32_t instances) override;
    void drawIndirect(const GraphicsDeviceClient::IndirectDraws& draws) override;
    void endPass() override;
    void beginOcclusionQuery(std::int32_t index) override;
    void endOcclusionQuery() override;
    void beginBundle(const GraphicsDeviceClient::BundleOptions& options) override;
    [[nodiscard]] HaylenHandle endBundle() override;
    void runBundle(HaylenHandle bundle) override;

    void beginComputePass(std::string_view label) override;
    void applyComputePipeline(HaylenHandle pipeline) override;
    void applyComputeBindings(const GraphicsDeviceClient::Bindings& bindings) override;
    void dispatch(std::int32_t x, std::int32_t y, std::int32_t z) override;
    void dispatchIndirect(HaylenHandle buffer, std::uint64_t offset) override;
    void endComputePass() override;

    void pushDebugGroup(std::string_view name) override;
    void popDebugGroup() override;
    void commit() override;
    void presentWithWindow() override;
    void waitForDisplay() override;
    [[nodiscard]] bool canTakeFrame() noexcept override;
    [[nodiscard]] bool paceWindow(std::int32_t framesPerSecond, GraphicsPacerClient pacer) override;
    void trim() override;

    void resizeSurface(std::int32_t surface, const GraphicsDeviceClient::Size& size) override;
    void setVsync(bool value) override;
    void detachSurface() override;
    void attachSurface(const GraphicsDeviceClient::Surface& surface) override;
    [[nodiscard]] std::int32_t addSurface(const GraphicsDeviceClient::Surface& surface) override;
    void removeSurface(std::int32_t surface) override;

    [[nodiscard]] GraphicsReadbackClient readImage(HaylenHandle image, std::int32_t width, std::int32_t height, ReadbackLayout layout) override;
    [[nodiscard]] GraphicsReadbackClient readBuffer(HaylenHandle buffer, std::uint64_t offset, std::uint64_t size) override;
    [[nodiscard]] GraphicsDeviceClient::CaptureSupport getCaptureSupport() override;
    [[nodiscard]] GraphicsDeviceClient::DynamicRange getDynamicRange() override;
    [[nodiscard]] GraphicsDeviceClient::Gamut getGamut() override;
    void beginCapture(std::string_view path) override;
    [[nodiscard]] std::string_view endCapture() override;

  protected:
    // The surface of the window, by which its surface lies among the others.
    static constexpr int kWindow = 0;

    LentDevice() = default;

    // The device that the calls reach.
    [[nodiscard]] virtual Device& getDevice() const noexcept = 0;

    std::unordered_map<int, std::unique_ptr<ContractSurface>> surfaces;
    DescriptionReader reader;

  private:
    // Tells the plugin that the device let go of the buffer of a frame that it handed over.
    static void letGo(const core::ContractCallback& released, std::uint64_t handle) noexcept;

    // The texts that the last call of each function answered.
    std::string adapterName;
    std::string captureMissing;
    std::string rangeMissing;
    std::string gamutMissing;
    std::string capturePath;
};

} // namespace haylen::gpu
