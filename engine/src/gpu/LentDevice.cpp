#include "gpu/LentDevice.hpp"

#include <filesystem>
#include <optional>
#include <utility>
#include <vector>

#include "gpu/ContractPacer.hpp"
#include "gpu/DescriptionWriter.hpp"
#include "gpu/LentCalls.hpp"
#include "gpu/LentPreparation.hpp"
#include "gpu/LentQueue.hpp"
#include "gpu/LentReadback.hpp"
#include "gpu/PlatformFrames.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::gpu {

Api LentDevice::getApi() noexcept {
    return getDevice().getApi();
}

Language LentDevice::getLanguage() noexcept {
    return getDevice().getLanguage();
}

DeviceCapabilities LentDevice::getCapabilities() noexcept {
    return DescriptionWriter::write(getDevice().getCapabilities());
}

// A format that the engine does not have supports nothing.
GraphicsDeviceClient::FormatSupport LentDevice::getFormatSupport(PixelFormat format) noexcept {
    return core::EnumNames<PixelFormat>::indexOf(format) ? DescriptionWriter::write(getDevice().getCapabilities().getFormat(format)) : GraphicsDeviceClient::FormatSupport{};
}

NativeHandles LentDevice::getNativeHandles() noexcept {
    return getDevice().getNativeHandles();
}

NativeInteropClient::Image LentDevice::getNativeImage(HaylenHandle image) {
    return DescriptionWriter::write(LentCalls::run([&]() { return getDevice().getNativeImage({image}); }));
}

NativeInteropClient::Buffer LentDevice::getNativeBuffer(HaylenHandle buffer) {
    return DescriptionWriter::write(LentCalls::run([&]() { return getDevice().getNativeBuffer({buffer}); }));
}

NativeInteropClient::Scope LentDevice::beginNativeScope(std::span<const HaylenGpuNativeInteropUse> uses) {
    const std::span<const Device::NativeUse> asked = reader.read(uses);
    return DescriptionWriter::write(LentCalls::run([&]() { return getDevice().beginNativeScope(asked); }));
}

void LentDevice::endNativeScope(std::span<const HaylenGpuNativeInteropUse> left) {
    const std::span<const Device::NativeUse> leaving = reader.read(left);
    LentCalls::run([&]() { getDevice().endNativeScope(leaving); });
}

std::string_view LentDevice::getAdapterName() {
    adapterName = getDevice().getAdapterName();
    return adapterName;
}

GraphicsDeviceClient::FrameTime LentDevice::getFrameTime() noexcept {
    const std::optional<Device::GpuFrameTime> time = getDevice().getGpuFrameTime();
    return time ? GraphicsDeviceClient::FrameTime{.measured = true, .seconds = time->seconds, .frame = time->frame} : GraphicsDeviceClient::FrameTime{};
}

void LentDevice::setPassTiming(bool enabled) {
    LentCalls::run([&]() { getDevice().setPassTiming(enabled); });
}

void LentDevice::readPassTimes(HaylenSink times) noexcept {
    for (const Device::PassTime& time : getDevice().getPassTimes()) {
        const HaylenGpuGraphicsDevicePassTime written = GraphicsDeviceClient::PassTime::toC({.label = time.label, .compute = time.compute, .seconds = time.seconds, .frame = time.frame});
        times.write(times.user, &written);
    }
}

double LentDevice::getInputAge() noexcept {
    return getDevice().getInputAge().value_or(-1.0);
}

void LentDevice::readPools(HaylenSink pools) {
    std::vector<Device::Pool> read;
    LentCalls::run([&]() { getDevice().readPools(read); });
    for (const Device::Pool& pool : read) {
        const HaylenGpuGraphicsDevicePool written = GraphicsDeviceClient::Pool::toC({.name = pool.name, .used = pool.used, .size = pool.size});
        pools.write(pools.user, &written);
    }
}

std::uint64_t LentDevice::getSpareBytes() noexcept {
    return getDevice().getSpareBytes();
}

bool LentDevice::isLost() noexcept {
    return getDevice().isLost();
}

HaylenHandle LentDevice::makeBuffer(const GraphicsDeviceClient::BufferOptions& options) {
    return LentCalls::run([&]() { return getDevice().makeBuffer(DescriptionReader::read(options)).id; });
}

HaylenHandle LentDevice::makeImage(const GraphicsDeviceClient::ImageOptions& options) {
    return LentCalls::run([&]() { return getDevice().makeImage(reader.read(options)).id; });
}

HaylenHandle LentDevice::makeSampler(const GraphicsDeviceClient::SamplerOptions& options) {
    return LentCalls::run([&]() { return getDevice().makeSampler(DescriptionReader::read(options)).id; });
}

HaylenHandle LentDevice::makeProgram(const GraphicsDeviceClient::ProgramOptions& options) {
    return LentCalls::run([&]() { return getDevice().makeProgram(reader.read(options)).id; });
}

HaylenHandle LentDevice::makePipeline(const GraphicsDeviceClient::PipelineOptions& options) {
    return LentCalls::run([&]() { return getDevice().makePipeline(reader.read(options, LentQueue::find(options.queue))).id; });
}

HaylenHandle LentDevice::makeComputePipeline(const GraphicsDeviceClient::ComputePipelineOptions& options) {
    return LentCalls::run([&]() { return getDevice().makeComputePipeline(DescriptionReader::read(options, LentQueue::find(options.queue))).id; });
}

HaylenHandle LentDevice::makeView(const GraphicsDeviceClient::ViewOptions& options) {
    return LentCalls::run([&]() { return getDevice().makeView(DescriptionReader::read(options)).id; });
}

HaylenHandle LentDevice::importImage(const GraphicsDeviceClient::ExternalImage& image) {
    return LentCalls::run([&]() { return getDevice().importImage(DescriptionReader::read(image)).id; });
}

HaylenHandle LentDevice::importFrame(const GraphicsDeviceClient::ExternalFrame& frame) {
    // clang-format off
    Device::ExternalFrame made = PlatformFrames::make(frame.frame, [released = core::ContractCallback(frame.released), handle = frame.frame.handle] {
        letGo(released, handle);
    });
    // clang-format on
    made.label = frame.label;
    made.kept = {frame.kept};
    return LentCalls::run([&]() { return getDevice().importFrame(std::move(made)).id; });
}

void LentDevice::letGo(const core::ContractCallback& released, std::uint64_t handle) noexcept {
    if (!released.isPresent()) {
        return;
    }

    // clang-format off
    platform::BoundaryGuard::run("haylen.gpu.GraphicsDevice.importFrame", [&] {
        const HaylenGpuGraphicsDeviceFrameRelease arguments = GraphicsDeviceClient::FrameRelease::toC({.handle = handle});
        released.invoke(arguments.header);
    });
    // clang-format on
}

GraphicsPreparationClient LentDevice::prepareProgram(const GraphicsDeviceClient::ProgramOptions& program, GraphicsQueueClient queue) {
    core::SerialQueue& preparations = *LentQueue::find(queue);
    return LentPreparation::lend(LentCalls::run([&]() { return getDevice().prepareProgram(reader.read(program), preparations); }));
}

PipelineState LentDevice::getPipelineState(HaylenHandle pipeline) {
    return LentCalls::run([&]() { return getDevice().getPipelineState({pipeline}); });
}

GraphicsDeviceClient::PipelineCounts LentDevice::getPipelineCounts() noexcept {
    const Device::PipelineCounts counts = getDevice().getPipelineCounts();
    return {.compiled = counts.compiled, .restored = counts.restored};
}

void LentDevice::keepPipelines(GraphicsQueueClient queue) {
    core::SerialQueue& writes = *LentQueue::find(queue);
    LentCalls::run([&]() { getDevice().keepPipelines(writes); });
}

GraphicsDeviceClient::TileLayout LentDevice::getTileLayout(const GraphicsDeviceClient::ImageOptions& options) {
    const Device::TileLayout layout = LentCalls::run([&]() { return getDevice().getTileLayout(reader.read(options)); });
    return {.tileWidth = layout.tileWidth, .tileHeight = layout.tileHeight, .tailLevel = layout.tailLevel, .tailTiles = layout.tailTiles};
}

HaylenHandle LentDevice::makeTilePool(const GraphicsDeviceClient::TilePoolOptions& options) {
    return LentCalls::run([&]() { return getDevice().makeTilePool({.tiles = options.tiles, .label = options.label, .kept = {options.kept}}).id; });
}

HaylenHandle LentDevice::makeQuerySet(const GraphicsDeviceClient::QuerySetOptions& options) {
    return LentCalls::run([&]() { return getDevice().makeQuerySet({.count = options.count, .label = options.label, .kept = {options.kept}}).id; });
}

GraphicsDeviceClient::Occlusion LentDevice::getOcclusion(HaylenHandle queries, std::int32_t index) {
    using Occlusion = GraphicsDeviceClient::Occlusion;
    const std::optional<bool> visible = LentCalls::run([&]() { return getDevice().getOcclusionResult({queries}, index); });
    if (!visible) {
        return Occlusion::Pending;
    }

    return *visible ? Occlusion::Visible : Occlusion::Hidden;
}

void LentDevice::continueHandles(std::uint32_t losses, std::uint64_t slots) noexcept {
    getDevice().continueHandles(losses, static_cast<std::size_t>(slots));
}

std::uint64_t LentDevice::getLastSlot() noexcept {
    return getDevice().getLastSlot();
}

void LentDevice::destroyBuffer(HaylenHandle buffer) noexcept {
    getDevice().destroy(Device::Buffer{buffer});
}

void LentDevice::destroyImage(HaylenHandle image) noexcept {
    getDevice().destroy(Device::Image{image});
}

void LentDevice::destroySampler(HaylenHandle sampler) noexcept {
    getDevice().destroy(Device::Sampler{sampler});
}

void LentDevice::destroyProgram(HaylenHandle program) noexcept {
    getDevice().destroy(Device::Program{program});
}

void LentDevice::destroyPipeline(HaylenHandle pipeline) noexcept {
    getDevice().destroy(Device::Pipeline{pipeline});
}

void LentDevice::destroyBundle(HaylenHandle bundle) noexcept {
    getDevice().destroy(Device::Bundle{bundle});
}

void LentDevice::destroyQuerySet(HaylenHandle queries) noexcept {
    getDevice().destroy(Device::QuerySet{queries});
}

void LentDevice::destroyTilePool(HaylenHandle pool) noexcept {
    getDevice().destroy(Device::TilePool{pool});
}

void LentDevice::writeBuffer(HaylenHandle buffer, std::uint64_t offset, std::span<const std::byte> data) {
    LentCalls::run([&]() { getDevice().writeBuffer({buffer}, DescriptionReader::readSize(offset), data); });
}

void LentDevice::copyBuffer(HaylenHandle source, std::uint64_t sourceOffset, HaylenHandle destination, std::uint64_t destinationOffset, std::uint64_t size) {
    LentCalls::run([&]() { getDevice().copyBuffer({source}, DescriptionReader::readSize(sourceOffset), {destination}, DescriptionReader::readSize(destinationOffset), DescriptionReader::readSize(size)); });
}

void LentDevice::copyBlocks(HaylenHandle source, std::uint64_t offset, HaylenHandle destination, std::int32_t mipLevel, std::int32_t layer) {
    LentCalls::run([&]() { getDevice().copyBlocks({source}, DescriptionReader::readSize(offset), {destination}, mipLevel, layer); });
}

void LentDevice::bindTiles(std::span<const HaylenGpuGraphicsDeviceTileBinding> bindings) {
    LentCalls::run([&]() { getDevice().bindTiles(reader.read(bindings)); });
}

void LentDevice::writeImages(std::span<const HaylenGpuGraphicsDeviceImageWrite> writes) {
    LentCalls::run([&]() { getDevice().writeImages(reader.read(writes)); });
}

void LentDevice::generateMipmaps(HaylenHandle image) {
    LentCalls::run([&]() { getDevice().generateMipmaps({image}); });
}

void LentDevice::beginPass(const GraphicsDeviceClient::PassOptions& options) {
    LentCalls::run([&]() { getDevice().beginPass(reader.read(options)); });
}

std::int32_t LentDevice::getPassTurns() noexcept {
    return getDevice().getPassTurns();
}

void LentDevice::applyViewport(math::Rect2D pixels) {
    LentCalls::run([&]() { getDevice().applyViewport(pixels); });
}

void LentDevice::applyScissor(math::Rect2D pixels) {
    LentCalls::run([&]() { getDevice().applyScissor(pixels); });
}

void LentDevice::applyPipeline(HaylenHandle pipeline) {
    LentCalls::run([&]() { getDevice().applyPipeline({pipeline}); });
}

void LentDevice::applyBindings(const GraphicsDeviceClient::Bindings& bindings) {
    LentCalls::run([&]() { getDevice().applyBindings(DescriptionReader::readBindings(bindings)); });
}

void LentDevice::applyUniforms(std::int32_t slot, std::span<const std::byte> data) {
    LentCalls::run([&]() { getDevice().applyUniforms(slot, data); });
}

// The stencil holds the lowest byte of the reference, as every graphics API reads it.
void LentDevice::applyStencilReference(std::uint32_t value) {
    LentCalls::run([&]() { getDevice().applyStencilReference(static_cast<std::uint8_t>(value & 0xFFU)); });
}

void LentDevice::applyBlendColor(math::Color value) {
    LentCalls::run([&]() { getDevice().applyBlendColor(value); });
}

void LentDevice::draw(std::int32_t first, std::int32_t count, std::int32_t instances) {
    LentCalls::run([&]() { getDevice().draw(first, count, instances); });
}

void LentDevice::drawIndirect(const GraphicsDeviceClient::IndirectDraws& draws) {
    LentCalls::run([&]() { getDevice().drawIndirect(DescriptionReader::read(draws)); });
}

void LentDevice::endPass() {
    LentCalls::run([&]() { getDevice().endPass(); });
}

void LentDevice::beginOcclusionQuery(std::int32_t index) {
    LentCalls::run([&]() { getDevice().beginOcclusionQuery(index); });
}

void LentDevice::endOcclusionQuery() {
    LentCalls::run([&]() { getDevice().endOcclusionQuery(); });
}

void LentDevice::beginBundle(const GraphicsDeviceClient::BundleOptions& options) {
    LentCalls::run([&]() { getDevice().beginBundle(reader.read(options)); });
}

HaylenHandle LentDevice::endBundle() {
    return LentCalls::run([&]() { return getDevice().endBundle().id; });
}

void LentDevice::runBundle(HaylenHandle bundle) {
    LentCalls::run([&]() { getDevice().runBundle({bundle}); });
}

void LentDevice::beginComputePass(std::string_view label) {
    LentCalls::run([&]() { getDevice().beginComputePass(label); });
}

void LentDevice::applyComputePipeline(HaylenHandle pipeline) {
    LentCalls::run([&]() { getDevice().applyComputePipeline({pipeline}); });
}

void LentDevice::applyComputeBindings(const GraphicsDeviceClient::Bindings& bindings) {
    LentCalls::run([&]() { getDevice().applyComputeBindings(DescriptionReader::readComputeBindings(bindings)); });
}

void LentDevice::dispatch(std::int32_t x, std::int32_t y, std::int32_t z) {
    LentCalls::run([&]() { getDevice().dispatch(x, y, z); });
}

void LentDevice::dispatchIndirect(HaylenHandle buffer, std::uint64_t offset) {
    LentCalls::run([&]() { getDevice().dispatchIndirect({buffer}, DescriptionReader::readSize(offset)); });
}

void LentDevice::endComputePass() {
    LentCalls::run([&]() { getDevice().endComputePass(); });
}

void LentDevice::pushDebugGroup(std::string_view name) {
    LentCalls::run([&]() { getDevice().pushDebugGroup(name); });
}

void LentDevice::popDebugGroup() {
    LentCalls::run([&]() { getDevice().popDebugGroup(); });
}

void LentDevice::commit() {
    LentCalls::run([&]() { getDevice().commit(); });
}

void LentDevice::presentWithWindow() {
    LentCalls::run([&]() { getDevice().presentWithWindow(); });
}

void LentDevice::waitForDisplay() {
    LentCalls::run([&]() { getDevice().waitForDisplay(); });
}

bool LentDevice::canTakeFrame() noexcept {
    return getDevice().canTakeFrame();
}

bool LentDevice::paceWindow(std::int32_t framesPerSecond, GraphicsPacerClient pacer) {
    if (!pacer.isPresent()) {
        return LentCalls::run([&]() { return getDevice().paceWindow(framesPerSecond, {}); });
    }

    return LentCalls::run([&]() { return getDevice().paceWindow(framesPerSecond, [kept = std::make_shared<ContractPacer>(pacer)] { kept->play(); }); });
}

void LentDevice::trim() {
    LentCalls::run([&]() { getDevice().trim(); });
}

void LentDevice::resizeSurface(std::int32_t surface, const GraphicsDeviceClient::Size& size) {
    if (surface == kWindow) {
        LentCalls::run([&]() { getDevice().resizeSurface(DescriptionReader::read(size)); });
        return;
    }

    LentCalls::run([&]() { getDevice().resizeSurface(surface, DescriptionReader::read(size)); });
}

void LentDevice::setVsync(bool value) {
    LentCalls::run([&]() { getDevice().setVsync(value); });
}

void LentDevice::detachSurface() {
    LentCalls::run([&]() { getDevice().detachSurface(); });
}

// The surface that the window had before stays until the device took the new one.
void LentDevice::attachSurface(const GraphicsDeviceClient::Surface& surface) {
    auto read = std::make_unique<ContractSurface>(surface, surfaces[kWindow].get());
    LentCalls::run([&]() { getDevice().attachSurface(read->get()); });
    surfaces[kWindow] = std::move(read);
}

std::int32_t LentDevice::addSurface(const GraphicsDeviceClient::Surface& surface) {
    auto read = std::make_unique<ContractSurface>(surface);
    const int added = LentCalls::run([&]() { return getDevice().addSurface(read->get()); });
    surfaces[added] = std::move(read);
    return added;
}

void LentDevice::removeSurface(std::int32_t surface) {
    LentCalls::run([&]() { getDevice().removeSurface(surface); });
    surfaces.erase(surface);
}

GraphicsReadbackClient LentDevice::readImage(HaylenHandle image, std::int32_t width, std::int32_t height, ReadbackLayout layout) {
    return LentReadback::lend(LentCalls::run([&]() { return getDevice().readImage({image}, width, height, core::ContractEnums::check(layout, "layout of a copy")); }));
}

GraphicsReadbackClient LentDevice::readBuffer(HaylenHandle buffer, std::uint64_t offset, std::uint64_t size) {
    return LentReadback::lend(LentCalls::run([&]() { return getDevice().readBuffer({buffer}, DescriptionReader::readSize(offset), DescriptionReader::readSize(size)); }));
}

GraphicsDeviceClient::CaptureSupport LentDevice::getCaptureSupport() {
    Device::CaptureSupport support = LentCalls::run([&]() { return getDevice().getCaptureSupport(); });
    captureMissing = std::move(support.missing);
    return {.tool = support.tool, .missing = captureMissing};
}

GraphicsDeviceClient::DynamicRange LentDevice::getDynamicRange() {
    Device::DynamicRange range = LentCalls::run([&]() { return getDevice().getDynamicRange(); });
    rangeMissing = std::move(range.missing);
    return {.extended = range.extended, .missing = rangeMissing};
}

GraphicsDeviceClient::Gamut LentDevice::getGamut() {
    Device::Gamut gamut = LentCalls::run([&]() { return getDevice().getGamut(); });
    gamutMissing = std::move(gamut.missing);
    return {.displayP3 = gamut.displayP3, .missing = gamutMissing};
}

void LentDevice::beginCapture(std::string_view path) {
    LentCalls::run([&]() { getDevice().beginCapture(std::filesystem::path(std::u8string(path.begin(), path.end()))); });
}

std::string_view LentDevice::endCapture() {
    const std::u8string path = LentCalls::run([&]() { return getDevice().endCapture().u8string(); });
    capturePath.assign(path.begin(), path.end());
    return capturePath;
}

} // namespace haylen::gpu
