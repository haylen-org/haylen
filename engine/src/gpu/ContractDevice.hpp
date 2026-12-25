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
#include <unordered_map>
#include <vector>

#include "gpu/ContractPreparation.hpp"
#include "gpu/DescriptionWriter.hpp"
#include "gpu/LentSurface.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/GraphicsDeviceClient.hpp"

namespace haylen::gpu {

// The GPU device that a plugin of any language makes through `haylen.gpu.GraphicsDevice`, on which the engine draws as on its own devices. It releases the device of the plugin as it ends, and lends it each surface for as long as the device draws into it. What the device tells about itself and never changes is read once, and the draws of a frame that repeats allocate nothing here.
class ContractDevice final : public Device {
  public:
    // Takes the device over, with the surface of the window that it was made on, or none for a device that draws offscreen. Throws `core::ContractError` for a device that names a graphics API or a shader language that the engine does not have, and releases it.
    ContractDevice(GraphicsDeviceClient device, std::unique_ptr<LentSurface> window);
    ~ContractDevice() override;
    ContractDevice(const ContractDevice&) = delete;
    ContractDevice& operator=(const ContractDevice&) = delete;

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
    // The times of the passes that the device wrote last, whose labels keep their room between the frames.
    struct Timeline {
        std::vector<PassTime> times;
        std::vector<std::string> labels;
        std::size_t count = 0;
    };

    // The surface of the window, by which its surface lies among the others.
    static constexpr int kWindow = 0;

    // Reads what the device tells about itself once.
    void describe();

    // Lets go of the preparations that nothing asks for any more, on the frame thread.
    void releasePreparations() noexcept;

    static void collectPassTime(void* user, const void* item);
    static void collectPool(void* user, const void* item);

    GraphicsDeviceClient client;
    std::unordered_map<int, std::unique_ptr<LentSurface>> surfaces;
    std::vector<std::shared_ptr<ContractPreparation>> prepared;
    Language language = Language::None;
    Api api = Api::None;
    Capabilities features{};
    DescriptionWriter writer;
    std::unique_ptr<Timeline> timeline;
};

} // namespace haylen::gpu
