#include "support/OffscreenSwapchain.hpp"

#include <utility>

#include "haylen/gpu/ContractError.hpp"

namespace haylen::bench {

OffscreenSwapchain::OffscreenSwapchain(std::unique_ptr<gpu::Device> wrapped, int width, int height) : device(std::move(wrapped)) {
    target = device->makeImage({.width = width, .height = height, .format = kFormat, .kind = ImageKind::RenderTarget, .label = "haylen-benchmark-swapchain"});
}

OffscreenSwapchain::~OffscreenSwapchain() {
    device->destroy(target);
}

gpu::Language OffscreenSwapchain::getLanguage() const noexcept {
    return device->getLanguage();
}

gpu::Api OffscreenSwapchain::getApi() const noexcept {
    return device->getApi();
}

const gpu::Device::Capabilities& OffscreenSwapchain::getCapabilities() const noexcept {
    return device->getCapabilities();
}

gpu::NativeHandles OffscreenSwapchain::getNativeHandles() const noexcept {
    return device->getNativeHandles();
}

gpu::Device::NativeImage OffscreenSwapchain::getNativeImage(Image image) const {
    return device->getNativeImage(image);
}

gpu::Device::NativeBuffer OffscreenSwapchain::getNativeBuffer(Buffer buffer) const {
    return device->getNativeBuffer(buffer);
}

gpu::Device::NativeScope OffscreenSwapchain::beginNativeScope(std::span<const NativeUse> uses) {
    return device->beginNativeScope(uses);
}

void OffscreenSwapchain::endNativeScope(std::span<const NativeUse> left) {
    device->endNativeScope(left);
}

std::string OffscreenSwapchain::getAdapterName() const {
    return device->getAdapterName();
}

std::optional<gpu::Device::GpuFrameTime> OffscreenSwapchain::getGpuFrameTime() const noexcept {
    return device->getGpuFrameTime();
}

void OffscreenSwapchain::setPassTiming(bool enabled) {
    device->setPassTiming(enabled);
}

std::span<const gpu::Device::PassTime> OffscreenSwapchain::getPassTimes() const noexcept {
    return device->getPassTimes();
}

std::optional<double> OffscreenSwapchain::getInputAge() const noexcept {
    return device->getInputAge();
}

void OffscreenSwapchain::readPools(std::vector<Pool>& pools) const {
    device->readPools(pools);
}

std::size_t OffscreenSwapchain::getSpareBytes() const noexcept {
    return device->getSpareBytes();
}

bool OffscreenSwapchain::isLost() const noexcept {
    return device->isLost();
}

gpu::Device::Buffer OffscreenSwapchain::makeBuffer(const BufferDesc& desc) {
    return device->makeBuffer(desc);
}

gpu::Device::Image OffscreenSwapchain::makeImage(const ImageDesc& desc) {
    return device->makeImage(desc);
}

gpu::Device::Sampler OffscreenSwapchain::makeSampler(const SamplerDesc& desc) {
    return device->makeSampler(desc);
}

gpu::Device::Program OffscreenSwapchain::makeProgram(const ProgramDesc& desc) {
    return device->makeProgram(desc);
}

// A pipeline of the swapchain draws into the render target that stands for it, with its format, one sample and no depth, since no pipeline of the swapchain tests depth or stencil.
gpu::Device::Pipeline OffscreenSwapchain::makePipeline(const PipelineDesc& desc) {
    if (!desc.swapchain) {
        return device->makePipeline(desc);
    }

    ColorTarget color = desc.colors.empty() ? ColorTarget{} : desc.colors.front();
    color.format = kFormat;
    PipelineDesc offscreen = desc;
    offscreen.colors = std::span(&color, 1);
    offscreen.depthStencil = {};
    offscreen.sampleCount = 1;
    offscreen.swapchain = false;
    return device->makePipeline(offscreen);
}

gpu::Device::Preparation OffscreenSwapchain::prepareProgram(const ProgramDesc& desc, core::SerialQueue& preparations) {
    return device->prepareProgram(desc, preparations);
}

gpu::Device::PipelineState OffscreenSwapchain::getPipelineState(Pipeline pipeline) const {
    return device->getPipelineState(pipeline);
}

gpu::Device::PipelineCounts OffscreenSwapchain::getPipelineCounts() const noexcept {
    return device->getPipelineCounts();
}

void OffscreenSwapchain::keepPipelines(core::SerialQueue& queue) {
    device->keepPipelines(queue);
}

gpu::Device::TileLayout OffscreenSwapchain::getTileLayout(const ImageDesc& desc) const {
    return device->getTileLayout(desc);
}

gpu::Device::TilePool OffscreenSwapchain::makeTilePool(const TilePoolDesc& desc) {
    return device->makeTilePool(desc);
}

gpu::Device::QuerySet OffscreenSwapchain::makeQuerySet(const QuerySetDesc& desc) {
    return device->makeQuerySet(desc);
}

std::optional<bool> OffscreenSwapchain::getOcclusionResult(QuerySet queries, int index) const {
    return device->getOcclusionResult(queries, index);
}

void OffscreenSwapchain::continueHandles(std::uint32_t losses, std::size_t slots) noexcept {
    device->continueHandles(losses, slots);
}

std::size_t OffscreenSwapchain::getLastSlot() const noexcept {
    return device->getLastSlot();
}

void OffscreenSwapchain::destroy(Buffer buffer) noexcept {
    device->destroy(buffer);
}

void OffscreenSwapchain::destroy(Image image) noexcept {
    device->destroy(image);
}

void OffscreenSwapchain::destroy(Sampler sampler) noexcept {
    device->destroy(sampler);
}

void OffscreenSwapchain::destroy(Program program) noexcept {
    device->destroy(program);
}

void OffscreenSwapchain::destroy(Pipeline pipeline) noexcept {
    device->destroy(pipeline);
}

void OffscreenSwapchain::destroy(Bundle bundle) noexcept {
    device->destroy(bundle);
}

void OffscreenSwapchain::destroy(TilePool pool) noexcept {
    device->destroy(pool);
}

void OffscreenSwapchain::destroy(QuerySet queries) noexcept {
    device->destroy(queries);
}

void OffscreenSwapchain::writeBuffer(Buffer buffer, std::size_t offset, std::span<const std::byte> data) {
    device->writeBuffer(buffer, offset, data);
}

gpu::Device::Image OffscreenSwapchain::makeView(const ViewDesc& desc) {
    return device->makeView(desc);
}

gpu::Device::Image OffscreenSwapchain::importImage(const ExternalImage& desc) {
    return device->importImage(desc);
}

gpu::Device::Image OffscreenSwapchain::importFrame(ExternalFrame&& desc) {
    return device->importFrame(std::move(desc));
}

void OffscreenSwapchain::copyBuffer(Buffer source, std::size_t sourceOffset, Buffer destination, std::size_t destinationOffset, std::size_t size) {
    device->copyBuffer(source, sourceOffset, destination, destinationOffset, size);
}

void OffscreenSwapchain::copyBlocks(Buffer source, std::size_t offset, Image destination, int mipLevel, int layer) {
    device->copyBlocks(source, offset, destination, mipLevel, layer);
}

void OffscreenSwapchain::bindTiles(std::span<const TileBinding> bindings) {
    device->bindTiles(bindings);
}

void OffscreenSwapchain::writeImages(std::span<const ImageWrite> writes) {
    device->writeImages(writes);
}

void OffscreenSwapchain::generateMipmaps(Image image) {
    device->generateMipmaps(image);
}

void OffscreenSwapchain::beginPass(const PassDesc& desc) {
    if (!desc.colors.empty() || desc.depthStencil || desc.surface != 0) {
        device->beginPass(desc);
        return;
    }

    if (desc.queries.isValid()) {
        throw gpu::ContractError(gpu::ContractError::Rule::Query);
    }

    const ColorAttachment color{.image = target, .load = desc.load, .clear = desc.clear};
    PassDesc offscreen = desc;
    offscreen.colors = std::span(&color, 1);
    device->beginPass(offscreen);
}

int OffscreenSwapchain::getPassTurns() const noexcept {
    return device->getPassTurns();
}

void OffscreenSwapchain::applyViewport(const math::Rect2D& pixels) {
    device->applyViewport(pixels);
}

void OffscreenSwapchain::applyScissor(const math::Rect2D& pixels) {
    device->applyScissor(pixels);
}

void OffscreenSwapchain::applyPipeline(Pipeline pipeline) {
    device->applyPipeline(pipeline);
}

void OffscreenSwapchain::applyBindings(const Bindings& bindings) {
    device->applyBindings(bindings);
}

void OffscreenSwapchain::applyUniforms(int slot, std::span<const std::byte> data) {
    device->applyUniforms(slot, data);
}

void OffscreenSwapchain::applyStencilReference(std::uint8_t value) {
    device->applyStencilReference(value);
}

void OffscreenSwapchain::applyBlendColor(math::Color value) {
    device->applyBlendColor(value);
}

void OffscreenSwapchain::draw(int first, int count, int instances) {
    device->draw(first, count, instances);
}

void OffscreenSwapchain::drawIndirect(const IndirectDraws& indirect) {
    device->drawIndirect(indirect);
}

void OffscreenSwapchain::endPass() {
    device->endPass();
}

void OffscreenSwapchain::beginOcclusionQuery(int index) {
    device->beginOcclusionQuery(index);
}

void OffscreenSwapchain::endOcclusionQuery() {
    device->endOcclusionQuery();
}

void OffscreenSwapchain::beginBundle(const BundleDesc& desc) {
    device->beginBundle(desc);
}

gpu::Device::Bundle OffscreenSwapchain::endBundle() {
    return device->endBundle();
}

void OffscreenSwapchain::runBundle(Bundle bundle) {
    device->runBundle(bundle);
}

gpu::Device::Pipeline OffscreenSwapchain::makeComputePipeline(const ComputePipelineDesc& desc) {
    return device->makeComputePipeline(desc);
}

void OffscreenSwapchain::beginComputePass(std::string_view label) {
    device->beginComputePass(label);
}

void OffscreenSwapchain::applyComputePipeline(Pipeline pipeline) {
    device->applyComputePipeline(pipeline);
}

void OffscreenSwapchain::applyComputeBindings(const ComputeBindings& bindings) {
    device->applyComputeBindings(bindings);
}

void OffscreenSwapchain::dispatch(int x, int y, int z) {
    device->dispatch(x, y, z);
}

void OffscreenSwapchain::dispatchIndirect(Buffer buffer, std::size_t offset) {
    device->dispatchIndirect(buffer, offset);
}

void OffscreenSwapchain::endComputePass() {
    device->endComputePass();
}

void OffscreenSwapchain::pushDebugGroup(std::string_view name) {
    device->pushDebugGroup(name);
}

void OffscreenSwapchain::popDebugGroup() {
    device->popDebugGroup();
}

void OffscreenSwapchain::trim() {
    device->trim();
}

void OffscreenSwapchain::commit() {
    device->commit();
}

void OffscreenSwapchain::presentWithWindow() {
    device->presentWithWindow();
}

bool OffscreenSwapchain::paceWindow(int, std::function<void()>) {
    return false;
}

void OffscreenSwapchain::waitForDisplay() {
    device->waitForDisplay();
}

bool OffscreenSwapchain::canTakeFrame() const noexcept {
    return device->canTakeFrame();
}

void OffscreenSwapchain::resizeSurface(const gpu::Surface::Size& size) {
    device->resizeSurface(size);
}

void OffscreenSwapchain::setVsync(bool value) {
    device->setVsync(value);
}

void OffscreenSwapchain::detachSurface() {
    device->detachSurface();
}

void OffscreenSwapchain::attachSurface(const gpu::Surface& surface) {
    device->attachSurface(surface);
}

int OffscreenSwapchain::addSurface(const gpu::Surface& surface) {
    return device->addSurface(surface);
}

void OffscreenSwapchain::resizeSurface(int surface, const gpu::Surface::Size& size) {
    device->resizeSurface(surface, size);
}

void OffscreenSwapchain::removeSurface(int surface) {
    device->removeSurface(surface);
}

std::unique_ptr<gpu::Device::Readback> OffscreenSwapchain::readImage(Image image, int width, int height, ReadbackLayout layout) {
    return device->readImage(image, width, height, layout);
}

std::unique_ptr<gpu::Device::Readback> OffscreenSwapchain::readBuffer(Buffer buffer, std::size_t offset, std::size_t size) {
    return device->readBuffer(buffer, offset, size);
}

gpu::Device::CaptureSupport OffscreenSwapchain::getCaptureSupport() const {
    return device->getCaptureSupport();
}

gpu::Device::DynamicRange OffscreenSwapchain::getDynamicRange() const {
    return device->getDynamicRange();
}

gpu::Device::Gamut OffscreenSwapchain::getGamut() const {
    return device->getGamut();
}

void OffscreenSwapchain::beginCapture(const std::filesystem::path& path) {
    device->beginCapture(path);
}

std::filesystem::path OffscreenSwapchain::endCapture() {
    return device->endCapture();
}

} // namespace haylen::bench
