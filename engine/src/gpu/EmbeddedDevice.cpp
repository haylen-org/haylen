#include "gpu/EmbeddedDevice.hpp"

#include <stdexcept>
#include <utility>

#include "haylen/gpu/ContractError.hpp"

namespace haylen::gpu {

EmbeddedDevice::EmbeddedDevice(Device& device, Census& objects) : host(&device), census(objects), features(getFeatures(device)), depthFormat(getDepthFormat(device)) {}

// The passes of the device are those of the app around the embedded one too, so that app alone measures them.
Device::Capabilities EmbeddedDevice::getFeatures(const Device& device) {
    Capabilities capabilities = device.getCapabilities();
    capabilities.passTiming = false;
    return capabilities;
}

// The depth stencil of a swapchain keeps a float depth where the device draws into one, as reversed depth needs, with the stencil that masks take.
Device::PixelFormat EmbeddedDevice::getDepthFormat(const Device& device) noexcept {
    const bool floatDepth = device.getCapabilities().getFormat(PixelFormat::Depth32FloatStencil8).render;
    return floatDepth ? PixelFormat::Depth32FloatStencil8 : PixelFormat::Depth24Stencil8;
}

void EmbeddedDevice::setImages(const Images& value) noexcept {
    images = value;
}

void EmbeddedDevice::setHost(Device& device) noexcept {
    host = &device;
}

Language EmbeddedDevice::getLanguage() const noexcept {
    return host->getLanguage();
}

Api EmbeddedDevice::getApi() const noexcept {
    return host->getApi();
}

const Device::Capabilities& EmbeddedDevice::getCapabilities() const noexcept {
    return features;
}

std::string EmbeddedDevice::getAdapterName() const {
    return host->getAdapterName();
}

std::optional<Device::GpuFrameTime> EmbeddedDevice::getGpuFrameTime() const noexcept {
    return host->getGpuFrameTime();
}

void EmbeddedDevice::setPassTiming(bool) {}

std::span<const Device::PassTime> EmbeddedDevice::getPassTimes() const noexcept {
    return {};
}

std::optional<double> EmbeddedDevice::getInputAge() const noexcept {
    return host->getInputAge();
}

void EmbeddedDevice::readPools(std::vector<Pool>& pools) const {
    host->readPools(pools);
}

std::size_t EmbeddedDevice::getSpareBytes() const noexcept {
    return host->getSpareBytes();
}

bool EmbeddedDevice::isLost() const noexcept {
    return host->isLost();
}

NativeHandles EmbeddedDevice::getNativeHandles() const noexcept {
    return host->getNativeHandles();
}

Device::NativeImage EmbeddedDevice::getNativeImage(Image image) const {
    return host->getNativeImage(image);
}

Device::NativeBuffer EmbeddedDevice::getNativeBuffer(Buffer buffer) const {
    return host->getNativeBuffer(buffer);
}

Device::NativeScope EmbeddedDevice::beginNativeScope(std::span<const NativeUse> uses) {
    return host->beginNativeScope(uses);
}

void EmbeddedDevice::endNativeScope(std::span<const NativeUse> left) {
    host->endNativeScope(left);
}

Device::Buffer EmbeddedDevice::makeBuffer(const BufferDesc& desc) {
    return count(Census::Kind::Buffer, host->makeBuffer(desc), desc.kept);
}

Device::Image EmbeddedDevice::makeImage(const ImageDesc& desc) {
    return count(Census::Kind::Image, host->makeImage(desc), desc.kept);
}

Device::Sampler EmbeddedDevice::makeSampler(const SamplerDesc& desc) {
    return count(Census::Kind::Sampler, host->makeSampler(desc), desc.kept);
}

Device::Program EmbeddedDevice::makeProgram(const ProgramDesc& desc) {
    return count(Census::Kind::Program, host->makeProgram(desc), desc.kept);
}

// A pipeline of the swapchain draws into the images of the embedded app, one sample each, with the blends and masks that it names.
Device::Pipeline EmbeddedDevice::makePipeline(const PipelineDesc& desc) {
    if (!desc.swapchain) {
        return count(Census::Kind::Pipeline, host->makePipeline(desc), desc.kept);
    }

    swapchainColors.assign(desc.colors.begin(), desc.colors.end());
    for (ColorTarget& color : swapchainColors) {
        color.format = kColorFormat;
    }

    PipelineDesc offscreen = desc;
    offscreen.colors = swapchainColors;
    offscreen.depthStencil.format = depthFormat;
    offscreen.sampleCount = 1;
    offscreen.alphaToCoverage = false;
    offscreen.swapchain = false;
    return count(Census::Kind::Pipeline, host->makePipeline(offscreen), desc.kept);
}

Device::PipelineState EmbeddedDevice::getPipelineState(Pipeline pipeline) const {
    return host->getPipelineState(pipeline);
}

Device::PipelineCounts EmbeddedDevice::getPipelineCounts() const noexcept {
    return host->getPipelineCounts();
}

// The app around the embedded one keeps the pipelines of the device that both draw with.
void EmbeddedDevice::keepPipelines(core::SerialQueue&) {}

Device::TileLayout EmbeddedDevice::getTileLayout(const ImageDesc& desc) const {
    return host->getTileLayout(desc);
}

Device::TilePool EmbeddedDevice::makeTilePool(const TilePoolDesc& desc) {
    return count(Census::Kind::TilePool, host->makeTilePool(desc), desc.kept);
}

Device::QuerySet EmbeddedDevice::makeQuerySet(const QuerySetDesc& desc) {
    return count(Census::Kind::QuerySet, host->makeQuerySet(desc), desc.kept);
}

std::optional<bool> EmbeddedDevice::getOcclusionResult(QuerySet queries, int index) const {
    return host->getOcclusionResult(queries, index);
}

Device::Image EmbeddedDevice::makeView(const ViewDesc& desc) {
    return count(Census::Kind::Image, host->makeView(desc), desc.kept);
}

Device::Image EmbeddedDevice::importImage(const ExternalImage& desc) {
    return count(Census::Kind::Image, host->importImage(desc), desc.kept);
}

Device::Image EmbeddedDevice::importFrame(ExternalFrame&& desc) {
    const Image kept = desc.kept;
    return count(Census::Kind::Image, host->importFrame(std::move(desc)), kept);
}

Device::Preparation EmbeddedDevice::prepareProgram(const ProgramDesc& desc, core::SerialQueue& preparations) {
    return host->prepareProgram(desc, preparations);
}

// The handles are those of the device of the host, which starts them when it replaces a lost one.
void EmbeddedDevice::continueHandles(std::uint32_t, std::size_t) noexcept {}

std::size_t EmbeddedDevice::getLastSlot() const noexcept {
    return host->getLastSlot();
}

void EmbeddedDevice::destroy(Buffer buffer) noexcept {
    discount(Census::Kind::Buffer, buffer);
    host->destroy(buffer);
}

void EmbeddedDevice::destroy(Image image) noexcept {
    discount(Census::Kind::Image, image);
    host->destroy(image);
}

void EmbeddedDevice::destroy(Sampler sampler) noexcept {
    discount(Census::Kind::Sampler, sampler);
    host->destroy(sampler);
}

void EmbeddedDevice::destroy(Program program) noexcept {
    discount(Census::Kind::Program, program);
    host->destroy(program);
}

void EmbeddedDevice::destroy(Pipeline pipeline) noexcept {
    discount(Census::Kind::Pipeline, pipeline);
    host->destroy(pipeline);
}

void EmbeddedDevice::destroy(Bundle bundle) noexcept {
    discount(Census::Kind::Bundle, bundle);
    host->destroy(bundle);
}

void EmbeddedDevice::destroy(QuerySet queries) noexcept {
    discount(Census::Kind::QuerySet, queries);
    host->destroy(queries);
}

void EmbeddedDevice::destroy(TilePool pool) noexcept {
    discount(Census::Kind::TilePool, pool);
    host->destroy(pool);
}

void EmbeddedDevice::writeBuffer(Buffer buffer, std::size_t offset, std::span<const std::byte> data) {
    host->writeBuffer(buffer, offset, data);
}

void EmbeddedDevice::copyBuffer(Buffer source, std::size_t sourceOffset, Buffer destination, std::size_t destinationOffset, std::size_t size) {
    host->copyBuffer(source, sourceOffset, destination, destinationOffset, size);
}

void EmbeddedDevice::copyBlocks(Buffer source, std::size_t offset, Image destination, int mipLevel, int layer) {
    host->copyBlocks(source, offset, destination, mipLevel, layer);
}

void EmbeddedDevice::bindTiles(std::span<const TileBinding> bindings) {
    host->bindTiles(bindings);
}

void EmbeddedDevice::writeImages(std::span<const ImageWrite> writes) {
    host->writeImages(writes);
}

void EmbeddedDevice::generateMipmaps(Image image) {
    host->generateMipmaps(image);
}

// A swapchain pass draws into the images of the embedded app and keeps them, so a pass that loads the contents finds them whatever ran in between.
void EmbeddedDevice::beginPass(const PassDesc& desc) {
    if (!desc.colors.empty() || desc.depthStencil) {
        host->beginPass(desc);
        return;
    }

    if (desc.surface != 0) {
        throw std::runtime_error("An embedded app draws into no surface beyond its own.");
    }

    if (desc.queries.isValid()) {
        throw ContractError(ContractError::Rule::Query);
    }

    const ColorAttachment color{.image = images.color, .load = desc.load, .store = Store::Store, .clear = desc.clear};
    const DepthStencilAttachment depth{.image = images.depth, .depthLoad = desc.load, .depthStore = Store::Store, .clearDepth = desc.clearDepth, .stencilLoad = desc.load, .stencilStore = Store::Store, .clearStencil = desc.clearStencil};
    host->beginPass({.colors = std::span(&color, 1), .depthStencil = depth, .label = desc.label});
}

int EmbeddedDevice::getPassTurns() const noexcept {
    return host->getPassTurns();
}

void EmbeddedDevice::applyViewport(const math::Rect2D& pixels) {
    host->applyViewport(pixels);
}

void EmbeddedDevice::applyScissor(const math::Rect2D& pixels) {
    host->applyScissor(pixels);
}

void EmbeddedDevice::applyPipeline(Pipeline pipeline) {
    host->applyPipeline(pipeline);
}

void EmbeddedDevice::applyBindings(const Bindings& bindings) {
    host->applyBindings(bindings);
}

void EmbeddedDevice::applyUniforms(int slot, std::span<const std::byte> data) {
    host->applyUniforms(slot, data);
}

void EmbeddedDevice::applyStencilReference(std::uint8_t value) {
    host->applyStencilReference(value);
}

void EmbeddedDevice::applyBlendColor(math::Color value) {
    host->applyBlendColor(value);
}

void EmbeddedDevice::draw(int first, int count, int instances) {
    host->draw(first, count, instances);
}

void EmbeddedDevice::drawIndirect(const IndirectDraws& indirect) {
    host->drawIndirect(indirect);
}

void EmbeddedDevice::endPass() {
    host->endPass();
}

void EmbeddedDevice::beginOcclusionQuery(int index) {
    host->beginOcclusionQuery(index);
}

void EmbeddedDevice::endOcclusionQuery() {
    host->endOcclusionQuery();
}

void EmbeddedDevice::beginBundle(const BundleDesc& desc) {
    host->beginBundle(desc);
}

Device::Bundle EmbeddedDevice::endBundle() {
    return count(Census::Kind::Bundle, host->endBundle());
}

void EmbeddedDevice::runBundle(Bundle bundle) {
    host->runBundle(bundle);
}

Device::Pipeline EmbeddedDevice::makeComputePipeline(const ComputePipelineDesc& desc) {
    return count(Census::Kind::Pipeline, host->makeComputePipeline(desc), desc.kept);
}

void EmbeddedDevice::beginComputePass(std::string_view label) {
    host->beginComputePass(label);
}

void EmbeddedDevice::applyComputePipeline(Pipeline pipeline) {
    host->applyComputePipeline(pipeline);
}

void EmbeddedDevice::applyComputeBindings(const ComputeBindings& bindings) {
    host->applyComputeBindings(bindings);
}

void EmbeddedDevice::dispatch(int x, int y, int z) {
    host->dispatch(x, y, z);
}

void EmbeddedDevice::dispatchIndirect(Buffer buffer, std::size_t offset) {
    host->dispatchIndirect(buffer, offset);
}

void EmbeddedDevice::endComputePass() {
    host->endComputePass();
}

void EmbeddedDevice::pushDebugGroup(std::string_view name) {
    host->pushDebugGroup(name);
}

void EmbeddedDevice::popDebugGroup() {
    host->popDebugGroup();
}

// The passes of the embedded app join the frame of the host, which submits them with its own.
void EmbeddedDevice::commit() {}

void EmbeddedDevice::presentWithWindow() {}

void EmbeddedDevice::waitForDisplay() {}

bool EmbeddedDevice::canTakeFrame() const noexcept {
    return true;
}

bool EmbeddedDevice::paceWindow(int, std::function<void()>) {
    return false;
}

void EmbeddedDevice::trim() {
    host->trim();
}

void EmbeddedDevice::resizeSurface(const Surface::Size&) {}

// The app around it owns the window that shows the texture, and with it whether the frames wait for the display.
void EmbeddedDevice::setVsync(bool) {}

void EmbeddedDevice::detachSurface() {}

void EmbeddedDevice::attachSurface(const Surface&) {}

int EmbeddedDevice::addSurface(const Surface&) {
    throw std::runtime_error("An embedded app shows nothing on other displays, since it draws into a texture of the app around it.");
}

void EmbeddedDevice::resizeSurface(int, const Surface::Size&) {
    throw std::runtime_error("An embedded app has no surface beyond its own.");
}

void EmbeddedDevice::removeSurface(int) {
    throw std::runtime_error("An embedded app has no surface beyond its own.");
}

std::unique_ptr<Device::Readback> EmbeddedDevice::readImage(Image image, int width, int height, ReadbackLayout layout) {
    return host->readImage(image, width, height, layout);
}

std::unique_ptr<Device::Readback> EmbeddedDevice::readBuffer(Buffer buffer, std::size_t offset, std::size_t size) {
    return host->readBuffer(buffer, offset, size);
}

Device::CaptureSupport EmbeddedDevice::getCaptureSupport() const {
    return {.tool = CaptureTool::None, .missing = "An embedded app shares the frames of the app around it, so a capture of the GPU of that app holds its frames."};
}

Device::DynamicRange EmbeddedDevice::getDynamicRange() const {
    return {.extended = false, .missing = "An embedded app draws into a texture of standard range of the app around it."};
}

Device::Gamut EmbeddedDevice::getGamut() const {
    return {.displayP3 = false, .missing = "An embedded app draws in the colors of sRGB into a texture of the app around it."};
}

void EmbeddedDevice::beginCapture(const std::filesystem::path&) {
    throw std::runtime_error("An embedded app shares the frames of the app around it, so capture the GPU of that app.");
}

std::filesystem::path EmbeddedDevice::endCapture() {
    throw std::runtime_error("An embedded app shares the frames of the app around it, so capture the GPU of that app.");
}

} // namespace haylen::gpu
