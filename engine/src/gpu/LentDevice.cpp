#include "gpu/LentDevice.hpp"

#include <filesystem>
#include <optional>
#include <utility>
#include <vector>

#include "core/ContractEnums.hpp"
#include "gpu/ContractPacer.hpp"
#include "gpu/DescriptionWriter.hpp"
#include "gpu/LentPreparation.hpp"
#include "gpu/LentQueue.hpp"
#include "gpu/LentReadback.hpp"
#include "gpu/NativeCalls.hpp"
#include "gpu/PlatformFrames.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::gpu {

LentDevice::LentDevice(std::unique_ptr<Device> lent, std::unique_ptr<ContractSurface> window) : device(std::move(lent)) {
    surfaces.emplace(kWindow, std::move(window));
}

// The receiver owns the lent object from here on and ends it with `release`.
GraphicsDeviceClient LentDevice::lend(std::unique_ptr<Device> device, std::unique_ptr<ContractSurface> window) {
    auto* lent = new LentDevice(std::move(device), std::move(window));
    return lent->getClient();
}

void LentDevice::release() noexcept {
    delete this;
}

Api LentDevice::getApi() noexcept {
    return device->getApi();
}

Language LentDevice::getLanguage() noexcept {
    return device->getLanguage();
}

DeviceClient::Capabilities LentDevice::getCapabilities() noexcept {
    return DescriptionWriter::write(device->getCapabilities());
}

// A format that the engine does not have supports nothing.
GraphicsDeviceClient::FormatSupport LentDevice::getFormatSupport(PixelFormat format) noexcept {
    return core::EnumNames<PixelFormat>::indexOf(format) ? DescriptionWriter::write(device->getCapabilities().getFormat(format)) : GraphicsDeviceClient::FormatSupport{};
}

NativeHandles LentDevice::getNativeHandles() noexcept {
    return device->getNativeHandles();
}

NativeInteropClient::Image LentDevice::getNativeImage(HaylenHandle image) {
    return DescriptionWriter::write(NativeCalls::run([&]() { return device->getNativeImage({image}); }));
}

NativeInteropClient::Buffer LentDevice::getNativeBuffer(HaylenHandle buffer) {
    return DescriptionWriter::write(NativeCalls::run([&]() { return device->getNativeBuffer({buffer}); }));
}

NativeInteropClient::Scope LentDevice::beginNativeScope(std::span<const HaylenGpuNativeInteropUse> uses) {
    const std::span<const Device::NativeUse> asked = reader.read(uses);
    return DescriptionWriter::write(NativeCalls::run([&]() { return device->beginNativeScope(asked); }));
}

void LentDevice::endNativeScope(std::span<const HaylenGpuNativeInteropUse> left) {
    const std::span<const Device::NativeUse> leaving = reader.read(left);
    NativeCalls::run([&]() { device->endNativeScope(leaving); });
}

std::string_view LentDevice::getAdapterName() {
    adapterName = device->getAdapterName();
    return adapterName;
}

GraphicsDeviceClient::FrameTime LentDevice::getFrameTime() noexcept {
    const std::optional<Device::GpuFrameTime> time = device->getGpuFrameTime();
    return time ? GraphicsDeviceClient::FrameTime{.measured = true, .seconds = time->seconds, .frame = time->frame} : GraphicsDeviceClient::FrameTime{};
}

void LentDevice::setPassTiming(bool enabled) {
    device->setPassTiming(enabled);
}

void LentDevice::readPassTimes(HaylenSink times) noexcept {
    for (const Device::PassTime& time : device->getPassTimes()) {
        const HaylenGpuGraphicsDevicePassTime written = GraphicsDeviceClient::PassTime::toC({.label = time.label, .compute = time.compute, .seconds = time.seconds, .frame = time.frame});
        times.write(times.user, &written);
    }
}

double LentDevice::getInputAge() noexcept {
    return device->getInputAge().value_or(-1.0);
}

void LentDevice::readPools(HaylenSink pools) {
    std::vector<Device::Pool> read;
    device->readPools(read);
    for (const Device::Pool& pool : read) {
        const HaylenGpuGraphicsDevicePool written = GraphicsDeviceClient::Pool::toC({.name = pool.name, .used = pool.used, .size = pool.size});
        pools.write(pools.user, &written);
    }
}

std::uint64_t LentDevice::getSpareBytes() noexcept {
    return device->getSpareBytes();
}

bool LentDevice::isLost() noexcept {
    return device->isLost();
}

HaylenHandle LentDevice::makeBuffer(const GraphicsDeviceClient::BufferOptions& options) {
    return device->makeBuffer(DescriptionReader::read(options)).id;
}

HaylenHandle LentDevice::makeImage(const GraphicsDeviceClient::ImageOptions& options) {
    return device->makeImage(reader.read(options)).id;
}

HaylenHandle LentDevice::makeSampler(const GraphicsDeviceClient::SamplerOptions& options) {
    return device->makeSampler(DescriptionReader::read(options)).id;
}

HaylenHandle LentDevice::makeProgram(const GraphicsDeviceClient::ProgramOptions& options) {
    return device->makeProgram(reader.read(options)).id;
}

HaylenHandle LentDevice::makePipeline(const GraphicsDeviceClient::PipelineOptions& options) {
    return device->makePipeline(reader.read(options, LentQueue::find(options.queue))).id;
}

HaylenHandle LentDevice::makeComputePipeline(const GraphicsDeviceClient::ComputePipelineOptions& options) {
    return device->makeComputePipeline(DescriptionReader::read(options, LentQueue::find(options.queue))).id;
}

HaylenHandle LentDevice::makeView(const GraphicsDeviceClient::ViewOptions& options) {
    return device->makeView(DescriptionReader::read(options)).id;
}

HaylenHandle LentDevice::importImage(const GraphicsDeviceClient::ExternalImage& image) {
    return device->importImage(DescriptionReader::read(image)).id;
}

HaylenHandle LentDevice::importFrame(const GraphicsDeviceClient::ExternalFrame& frame) {
    // clang-format off
    Device::ExternalFrame made = PlatformFrames::make(frame.frame, [released = core::ContractCallback(frame.released), handle = frame.frame.handle] {
        letGo(released, handle);
    });
    // clang-format on
    made.label = frame.label;
    made.kept = {frame.kept};
    return device->importFrame(std::move(made)).id;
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
    core::SerialQueue* const preparations = LentQueue::find(queue);
    if (preparations == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The preparation of a program needs the queue that runs it. Pass the queue that the engine handed the device.");
    }

    return LentPreparation::lend(device->prepareProgram(reader.read(program), *preparations));
}

PipelineState LentDevice::getPipelineState(HaylenHandle pipeline) {
    return device->getPipelineState({pipeline});
}

GraphicsDeviceClient::PipelineCounts LentDevice::getPipelineCounts() noexcept {
    const Device::PipelineCounts counts = device->getPipelineCounts();
    return {.compiled = counts.compiled, .restored = counts.restored};
}

void LentDevice::keepPipelines(GraphicsQueueClient queue) {
    core::SerialQueue* const writes = LentQueue::find(queue);
    if (writes == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "Keeping the pipelines needs the queue that writes them. Pass the queue that the engine handed the device.");
    }

    device->keepPipelines(*writes);
}

HaylenHandle LentDevice::makeQuerySet(const GraphicsDeviceClient::QuerySetOptions& options) {
    return device->makeQuerySet({.count = options.count, .label = options.label, .kept = {options.kept}}).id;
}

GraphicsDeviceClient::Occlusion LentDevice::getOcclusion(HaylenHandle queries, std::int32_t index) {
    using Occlusion = GraphicsDeviceClient::Occlusion;
    const std::optional<bool> visible = device->getOcclusionResult({queries}, index);
    if (!visible) {
        return Occlusion::Pending;
    }

    return *visible ? Occlusion::Visible : Occlusion::Hidden;
}

void LentDevice::continueHandles(std::uint32_t losses, std::uint64_t slots) noexcept {
    device->continueHandles(losses, static_cast<std::size_t>(slots));
}

std::uint64_t LentDevice::getLastSlot() noexcept {
    return device->getLastSlot();
}

void LentDevice::destroyBuffer(HaylenHandle buffer) noexcept {
    device->destroy(Device::Buffer{buffer});
}

void LentDevice::destroyImage(HaylenHandle image) noexcept {
    device->destroy(Device::Image{image});
}

void LentDevice::destroySampler(HaylenHandle sampler) noexcept {
    device->destroy(Device::Sampler{sampler});
}

void LentDevice::destroyProgram(HaylenHandle program) noexcept {
    device->destroy(Device::Program{program});
}

void LentDevice::destroyPipeline(HaylenHandle pipeline) noexcept {
    device->destroy(Device::Pipeline{pipeline});
}

void LentDevice::destroyBundle(HaylenHandle bundle) noexcept {
    device->destroy(Device::Bundle{bundle});
}

void LentDevice::destroyQuerySet(HaylenHandle queries) noexcept {
    device->destroy(Device::QuerySet{queries});
}

void LentDevice::writeBuffer(HaylenHandle buffer, std::uint64_t offset, std::span<const std::byte> data) {
    device->writeBuffer({buffer}, DescriptionReader::readSize(offset), data);
}

void LentDevice::copyBuffer(HaylenHandle source, std::uint64_t sourceOffset, HaylenHandle destination, std::uint64_t destinationOffset, std::uint64_t size) {
    device->copyBuffer({source}, DescriptionReader::readSize(sourceOffset), {destination}, DescriptionReader::readSize(destinationOffset), DescriptionReader::readSize(size));
}

void LentDevice::copyBlocks(HaylenHandle source, std::uint64_t offset, HaylenHandle destination, std::int32_t mipLevel, std::int32_t layer) {
    device->copyBlocks({source}, DescriptionReader::readSize(offset), {destination}, mipLevel, layer);
}

void LentDevice::writeImages(std::span<const HaylenGpuGraphicsDeviceImageWrite> writes) {
    device->writeImages(reader.read(writes));
}

void LentDevice::generateMipmaps(HaylenHandle image) {
    device->generateMipmaps({image});
}

void LentDevice::beginPass(const GraphicsDeviceClient::PassOptions& options) {
    device->beginPass(reader.read(options));
}

std::int32_t LentDevice::getPassTurns() noexcept {
    return device->getPassTurns();
}

void LentDevice::applyViewport(math::Rect2D pixels) {
    device->applyViewport(pixels);
}

void LentDevice::applyScissor(math::Rect2D pixels) {
    device->applyScissor(pixels);
}

void LentDevice::applyPipeline(HaylenHandle pipeline) {
    device->applyPipeline({pipeline});
}

void LentDevice::applyBindings(const GraphicsDeviceClient::Bindings& bindings) {
    device->applyBindings(DescriptionReader::readBindings(bindings));
}

void LentDevice::applyUniforms(std::int32_t slot, std::span<const std::byte> data) {
    device->applyUniforms(slot, data);
}

// The stencil holds the lowest byte of the reference, as every graphics API reads it.
void LentDevice::applyStencilReference(std::uint32_t value) {
    device->applyStencilReference(static_cast<std::uint8_t>(value & 0xFFU));
}

void LentDevice::applyBlendColor(math::Color value) {
    device->applyBlendColor(value);
}

void LentDevice::draw(std::int32_t first, std::int32_t count, std::int32_t instances) {
    device->draw(first, count, instances);
}

void LentDevice::drawIndirect(const GraphicsDeviceClient::IndirectDraws& draws) {
    device->drawIndirect(DescriptionReader::read(draws));
}

void LentDevice::endPass() {
    device->endPass();
}

void LentDevice::beginOcclusionQuery(std::int32_t index) {
    device->beginOcclusionQuery(index);
}

void LentDevice::endOcclusionQuery() {
    device->endOcclusionQuery();
}

void LentDevice::beginBundle(const GraphicsDeviceClient::BundleOptions& options) {
    device->beginBundle(reader.read(options));
}

HaylenHandle LentDevice::endBundle() {
    return device->endBundle().id;
}

void LentDevice::runBundle(HaylenHandle bundle) {
    device->runBundle({bundle});
}

void LentDevice::beginComputePass(std::string_view label) {
    device->beginComputePass(label);
}

void LentDevice::applyComputePipeline(HaylenHandle pipeline) {
    device->applyComputePipeline({pipeline});
}

void LentDevice::applyComputeBindings(const GraphicsDeviceClient::Bindings& bindings) {
    device->applyComputeBindings(DescriptionReader::readComputeBindings(bindings));
}

void LentDevice::dispatch(std::int32_t x, std::int32_t y, std::int32_t z) {
    device->dispatch(x, y, z);
}

void LentDevice::dispatchIndirect(HaylenHandle buffer, std::uint64_t offset) {
    device->dispatchIndirect({buffer}, DescriptionReader::readSize(offset));
}

void LentDevice::endComputePass() {
    device->endComputePass();
}

void LentDevice::pushDebugGroup(std::string_view name) {
    device->pushDebugGroup(name);
}

void LentDevice::popDebugGroup() {
    device->popDebugGroup();
}

void LentDevice::commit() {
    device->commit();
}

void LentDevice::presentWithWindow() {
    device->presentWithWindow();
}

void LentDevice::waitForDisplay() {
    device->waitForDisplay();
}

bool LentDevice::canTakeFrame() noexcept {
    return device->canTakeFrame();
}

bool LentDevice::paceWindow(std::int32_t framesPerSecond, GraphicsPacerClient pacer) {
    if (!pacer.isPresent()) {
        return device->paceWindow(framesPerSecond, {});
    }

    return device->paceWindow(framesPerSecond, [kept = std::make_shared<ContractPacer>(pacer)] { kept->play(); });
}

void LentDevice::trim() {
    device->trim();
}

void LentDevice::resizeSurface(std::int32_t surface, const GraphicsDeviceClient::Size& size) {
    if (surface == kWindow) {
        device->resizeSurface(DescriptionReader::read(size));
        return;
    }

    device->resizeSurface(surface, DescriptionReader::read(size));
}

void LentDevice::setVsync(bool value) {
    device->setVsync(value);
}

void LentDevice::detachSurface() {
    device->detachSurface();
}

// The surface that the window had before stays until the device took the new one.
void LentDevice::attachSurface(const GraphicsDeviceClient::Surface& surface) {
    auto read = std::make_unique<ContractSurface>(surface, surfaces[kWindow].get());
    device->attachSurface(read->get());
    surfaces[kWindow] = std::move(read);
}

std::int32_t LentDevice::addSurface(const GraphicsDeviceClient::Surface& surface) {
    auto read = std::make_unique<ContractSurface>(surface);
    const int added = device->addSurface(read->get());
    surfaces[added] = std::move(read);
    return added;
}

void LentDevice::removeSurface(std::int32_t surface) {
    device->removeSurface(surface);
    surfaces.erase(surface);
}

GraphicsReadbackClient LentDevice::readImage(HaylenHandle image, std::int32_t width, std::int32_t height, ReadbackLayout layout) {
    return LentReadback::lend(device->readImage({image}, width, height, core::ContractEnums::check(layout, "layout of a copy")));
}

GraphicsReadbackClient LentDevice::readBuffer(HaylenHandle buffer, std::uint64_t offset, std::uint64_t size) {
    return LentReadback::lend(device->readBuffer({buffer}, DescriptionReader::readSize(offset), DescriptionReader::readSize(size)));
}

GraphicsDeviceClient::CaptureSupport LentDevice::getCaptureSupport() {
    Device::CaptureSupport support = device->getCaptureSupport();
    captureMissing = std::move(support.missing);
    return {.tool = support.tool, .missing = captureMissing};
}

GraphicsDeviceClient::DynamicRange LentDevice::getDynamicRange() {
    Device::DynamicRange range = device->getDynamicRange();
    rangeMissing = std::move(range.missing);
    return {.extended = range.extended, .missing = rangeMissing};
}

GraphicsDeviceClient::Gamut LentDevice::getGamut() {
    Device::Gamut gamut = device->getGamut();
    gamutMissing = std::move(gamut.missing);
    return {.displayP3 = gamut.displayP3, .missing = gamutMissing};
}

void LentDevice::beginCapture(std::string_view path) {
    device->beginCapture(std::filesystem::path(std::u8string(path.begin(), path.end())));
}

std::string_view LentDevice::endCapture() {
    const std::u8string path = device->endCapture().u8string();
    capturePath.assign(path.begin(), path.end());
    return capturePath;
}

} // namespace haylen::gpu
