#pragma once

#include <array>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/NativeHandles.hpp"

namespace haylen::gpu {

// The GPU device of an embedded app, which draws through the device of the app around it, so both share every object and no frame crosses the CPU. Every call reaches the device of the host as it is, besides the swapchain: a swapchain pass draws into the color and depth images that the host owns and samples as a texture, the pipelines of the swapchain take their formats, and the commit, the present and the pacing belong to the frames of the host. The images change with the size of the embedded app through `setImages`, which takes effect at the next swapchain pass.
class EmbeddedDevice final : public Device {
  public:
    // The images that the swapchain passes of the embedded app draw into, a color of `kColorFormat` and a depth stencil of the depth format of the device, with their size in pixels.
    struct Images {
        Image color{};
        Image depth{};
        int width = 0;
        int height = 0;
    };

    // The objects that the embedded app made on the device of the host and did not destroy yet, which outlives the device, so what is left once the engine of the app closed is what it leaked.
    class Census final {
      public:
        enum class Kind : std::uint8_t {
            Buffer,
            Image,
            Sampler,
            Program,
            Pipeline,
            Bundle,
            QuerySet,
            TilePool,
        };

        static constexpr std::array<std::string_view, 8> kKinds{"GpuBuffer", "GpuImage", "GpuSampler", "GpuProgram", "GpuPipeline", "GpuBundle", "GpuQuerySet", "GpuTilePool"};

        void add(Kind kind) noexcept {
            ++counts[static_cast<std::size_t>(kind)];
        }
        void remove(Kind kind) noexcept {
            --counts[static_cast<std::size_t>(kind)];
        }

        // The objects of each kind, in the order of `kKinds`.
        [[nodiscard]] const std::array<int, kKinds.size()>& getCounts() const noexcept {
            return counts;
        }

      private:
        std::array<int, kKinds.size()> counts{};
    };

    static constexpr PixelFormat kColorFormat = PixelFormat::Rgba8;

    EmbeddedDevice(Device& device, Census& objects);

    // The depth stencil format that the swapchain of an embedded app takes on the device.
    [[nodiscard]] static PixelFormat getDepthFormat(const Device& device) noexcept;
    [[nodiscard]] static Capabilities getFeatures(const Device& device);

    void setImages(const Images& value) noexcept;

    // Forwards to another device from now on, the one that replaced the lost device of the host, whose objects kept their handles.
    void setHost(Device& device) noexcept;

    [[nodiscard]] Language getLanguage() const noexcept override;
    [[nodiscard]] Api getApi() const noexcept override;
    [[nodiscard]] const Capabilities& getCapabilities() const noexcept override;
    [[nodiscard]] std::string getAdapterName() const override;
    [[nodiscard]] std::optional<GpuFrameTime> getGpuFrameTime() const noexcept override;
    void setPassTiming(bool enabled) override;
    [[nodiscard]] std::span<const PassTime> getPassTimes() const noexcept override;
    [[nodiscard]] std::optional<double> getInputAge() const noexcept override;
    void readPools(std::vector<Pool>& pools) const override;
    [[nodiscard]] std::size_t getSpareBytes() const noexcept override;
    [[nodiscard]] bool isLost() const noexcept override;
    [[nodiscard]] NativeHandles getNativeHandles() const noexcept override;
    [[nodiscard]] NativeImage getNativeImage(Image image) const override;
    [[nodiscard]] NativeBuffer getNativeBuffer(Buffer buffer) const override;
    [[nodiscard]] NativeScope beginNativeScope(std::span<const NativeUse> uses) override;
    void endNativeScope(std::span<const NativeUse> left) override;
    [[nodiscard]] Buffer makeBuffer(const BufferDesc& desc) override;
    [[nodiscard]] Image makeImage(const ImageDesc& desc) override;
    [[nodiscard]] Sampler makeSampler(const SamplerDesc& desc) override;
    [[nodiscard]] Program makeProgram(const ProgramDesc& desc) override;
    [[nodiscard]] Pipeline makePipeline(const PipelineDesc& desc) override;
    [[nodiscard]] Pipeline makeComputePipeline(const ComputePipelineDesc& desc) override;
    [[nodiscard]] PipelineState getPipelineState(Pipeline pipeline) const override;
    [[nodiscard]] PipelineCounts getPipelineCounts() const noexcept override;
    void keepPipelines(core::SerialQueue& queue) override;
    [[nodiscard]] TileLayout getTileLayout(const ImageDesc& desc) const override;
    [[nodiscard]] TilePool makeTilePool(const TilePoolDesc& desc) override;
    [[nodiscard]] QuerySet makeQuerySet(const QuerySetDesc& desc) override;
    [[nodiscard]] std::optional<bool> getOcclusionResult(QuerySet queries, int index) const override;
    [[nodiscard]] Image makeView(const ViewDesc& desc) override;
    [[nodiscard]] Image importImage(const ExternalImage& desc) override;
    [[nodiscard]] Image importFrame(ExternalFrame&& desc) override;
    [[nodiscard]] Preparation prepareProgram(const ProgramDesc& desc, core::SerialQueue& preparations) override;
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
    [[nodiscard]] bool paceWindow(int framesPerSecond, std::function<void()> due) override;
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
    // Counts an object that the host made, or one that goes, besides the empty handle, which names none, and an object that the host made again under the handle it had, which counts already.
    template <typename Handle> [[nodiscard]] Handle count(Census::Kind kind, Handle handle, Handle kept = {}) noexcept {
        if (handle.isValid() && !kept.isValid()) {
            census.add(kind);
        }

        return handle;
    }
    template <typename Handle> void discount(Census::Kind kind, Handle handle) noexcept {
        if (handle.isValid()) {
            census.remove(kind);
        }
    }

    Device* host;
    Census& census;
    Images images;
    Capabilities features;
    PixelFormat depthFormat;
    std::vector<ColorTarget> swapchainColors;
};

} // namespace haylen::gpu
