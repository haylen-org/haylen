#include "gpu/ContractDevice.hpp"

#include <utility>

#include "gpu/ContractReadback.hpp"
#include "gpu/DescriptionReader.hpp"
#include "gpu/LentPacer.hpp"
#include "gpu/LentQueue.hpp"
#include "gpu/PixelConverter.hpp"
#include "gpu/PlatformFrames.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::gpu {

ContractDevice::ContractDevice(GraphicsDeviceClient device, std::unique_ptr<LentSurface> window) : client(device), timeline(std::make_unique<Timeline>()) {
    try {
        describe();
        surfaces.emplace(kWindow, std::move(window));
    } catch (...) {
        client.release();
        throw;
    }
}

// The device lets go of its preparations and its surfaces before they end.
ContractDevice::~ContractDevice() {
    for (const std::shared_ptr<ContractPreparation>& preparation : prepared) {
        preparation->release();
    }

    client.release();
}

void ContractDevice::describe() {
    language = core::ContractEnums::check(client.getLanguage(), "shader language");
    api = core::ContractEnums::check(client.getApi(), "graphics API");
    features = DescriptionReader::read(client.getCapabilities());
    for (const PixelFormat format : core::EnumNames<PixelFormat>::values()) {
        features.getFormat(format) = DescriptionReader::read(client.getFormatSupport(format));
    }
}

Language ContractDevice::getLanguage() const noexcept {
    return language;
}

Api ContractDevice::getApi() const noexcept {
    return api;
}

const Device::Capabilities& ContractDevice::getCapabilities() const noexcept {
    return features;
}

NativeHandles ContractDevice::getNativeHandles() const noexcept {
    return client.getNativeHandles();
}

Device::NativeImage ContractDevice::getNativeImage(Image image) const {
    return DescriptionReader::read(client.getNativeImage(image.id));
}

Device::NativeBuffer ContractDevice::getNativeBuffer(Buffer buffer) const {
    return DescriptionReader::read(client.getNativeBuffer(buffer.id));
}

Device::NativeScope ContractDevice::beginNativeScope(std::span<const NativeUse> uses) {
    return DescriptionReader::read(client.beginNativeScope(writer.write(uses)));
}

void ContractDevice::endNativeScope(std::span<const NativeUse> left) {
    client.endNativeScope(writer.write(left));
}

std::string ContractDevice::getAdapterName() const {
    return std::string(client.getAdapterName());
}

std::optional<Device::GpuFrameTime> ContractDevice::getGpuFrameTime() const noexcept {
    const GraphicsDeviceClient::FrameTime time = client.getFrameTime();
    if (!time.measured) {
        return std::nullopt;
    }

    return GpuFrameTime{.seconds = time.seconds, .frame = time.frame};
}

void ContractDevice::setPassTiming(bool enabled) {
    client.setPassTiming(enabled);
}

std::span<const Device::PassTime> ContractDevice::getPassTimes() const noexcept {
    timeline->times.clear();
    timeline->count = 0;
    client.readPassTimes({.write = &ContractDevice::collectPassTime, .user = timeline.get()});

    // The labels move while their list grows, so the times name them once every one is there.
    for (std::size_t index = 0; index < timeline->times.size(); ++index) {
        timeline->times[index].label = timeline->labels[index];
    }

    return timeline->times;
}

void ContractDevice::collectPassTime(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const auto time = GraphicsDeviceClient::PassTime::fromC(*static_cast<const HaylenGpuGraphicsDevicePassTime*>(item));
        Timeline& kept = *static_cast<Timeline*>(user);
        if (kept.count == kept.labels.size()) {
            kept.labels.emplace_back();
        }

        kept.labels[kept.count].assign(time.label);
        kept.times.push_back({.compute = time.compute, .seconds = time.seconds, .frame = time.frame});
        ++kept.count;
    });
    // clang-format on
}

std::optional<double> ContractDevice::getInputAge() const noexcept {
    const double age = client.getInputAge();
    return age < 0.0 ? std::nullopt : std::optional<double>(age);
}

void ContractDevice::readPools(std::vector<Pool>& pools) const {
    client.readPools({.write = &ContractDevice::collectPool, .user = &pools});
}

void ContractDevice::collectPool(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const auto pool = GraphicsDeviceClient::Pool::fromC(*static_cast<const HaylenGpuGraphicsDevicePool*>(item));
        static_cast<std::vector<Pool>*>(user)->push_back({.name = pool.name, .used = pool.used, .size = pool.size});
    });
    // clang-format on
}

std::size_t ContractDevice::getSpareBytes() const noexcept {
    return static_cast<std::size_t>(client.getSpareBytes());
}

bool ContractDevice::isLost() const noexcept {
    return client.isLost();
}

Device::Buffer ContractDevice::makeBuffer(const BufferDesc& desc) {
    return {client.makeBuffer(DescriptionWriter::write(desc))};
}

Device::Image ContractDevice::makeImage(const ImageDesc& desc) {
    return {client.makeImage(writer.write(desc))};
}

Device::Sampler ContractDevice::makeSampler(const SamplerDesc& desc) {
    return {client.makeSampler(DescriptionWriter::write(desc))};
}

Device::Program ContractDevice::makeProgram(const ProgramDesc& desc) {
    return {client.makeProgram(writer.write(desc))};
}

Device::Pipeline ContractDevice::makePipeline(const PipelineDesc& desc) {
    if (desc.compileQueue == nullptr) {
        return {client.makePipeline(writer.write(desc, {}))};
    }

    LentQueue queue(*desc.compileQueue);
    return {client.makePipeline(writer.write(desc, queue.getClient()))};
}

Device::Pipeline ContractDevice::makeComputePipeline(const ComputePipelineDesc& desc) {
    if (desc.compileQueue == nullptr) {
        return {client.makeComputePipeline(DescriptionWriter::write(desc, {}))};
    }

    LentQueue queue(*desc.compileQueue);
    return {client.makeComputePipeline(DescriptionWriter::write(desc, queue.getClient()))};
}

Device::Image ContractDevice::makeView(const ViewDesc& desc) {
    return {client.makeView(DescriptionWriter::write(desc))};
}

Device::Image ContractDevice::importImage(const ExternalImage& desc) {
    return {client.importImage(DescriptionWriter::write(desc))};
}

// The device of the plugin owns the callback from the call on, also when the import fails.
Device::Image ContractDevice::importFrame(ExternalFrame&& desc) {
    GraphicsDeviceClient::ExternalFrame frame{.frame = PlatformFrames::describe(desc), .label = desc.label, .kept = desc.kept.id};
    if (!desc.release.isEmpty()) {
        auto release = std::make_shared<core::InplaceFunction<void()>>(std::move(desc.release));
        frame.released = core::ContractCallback::make<GraphicsDeviceClient::FrameRelease>([release](const GraphicsDeviceClient::FrameRelease&) { (*release)(); });
    }

    return {client.importFrame(frame)};
}

Device::Preparation ContractDevice::prepareProgram(const ProgramDesc& desc, core::SerialQueue& preparations) {
    LentQueue queue(preparations);
    const GraphicsPreparationClient started = client.prepareProgram(writer.write(desc), queue.getClient());
    if (!started.isPresent()) {
        return {};
    }

    const std::shared_ptr<ContractPreparation>& kept = prepared.emplace_back(std::make_shared<ContractPreparation>(started));
    return Preparation([preparation = kept] { return preparation->isDone(); });
}

void ContractDevice::releasePreparations() noexcept {
    std::erase_if(prepared, [](const std::shared_ptr<ContractPreparation>& preparation) { return preparation.use_count() == 1; });
}

PipelineState ContractDevice::getPipelineState(Pipeline pipeline) const {
    return core::ContractEnums::check(client.getPipelineState(pipeline.id), "state of a pipeline");
}

Device::PipelineCounts ContractDevice::getPipelineCounts() const noexcept {
    const GraphicsDeviceClient::PipelineCounts counts = client.getPipelineCounts();
    return {.compiled = counts.compiled, .restored = counts.restored};
}

void ContractDevice::keepPipelines(core::SerialQueue& queue) {
    LentQueue lent(queue);
    client.keepPipelines(lent.getClient());
}

Device::TileLayout ContractDevice::getTileLayout(const ImageDesc& desc) const {
    const GraphicsDeviceClient::TileLayout layout = client.getTileLayout(DescriptionWriter().write(desc));
    return {.tileWidth = layout.tileWidth, .tileHeight = layout.tileHeight, .tailLevel = layout.tailLevel, .tailTiles = layout.tailTiles};
}

Device::TilePool ContractDevice::makeTilePool(const TilePoolDesc& desc) {
    return {client.makeTilePool({.tiles = desc.tiles, .label = desc.label, .kept = desc.kept.id})};
}

Device::QuerySet ContractDevice::makeQuerySet(const QuerySetDesc& desc) {
    return {client.makeQuerySet({.count = desc.count, .label = desc.label, .kept = desc.kept.id})};
}

std::optional<bool> ContractDevice::getOcclusionResult(QuerySet queries, int index) const {
    using Occlusion = GraphicsDeviceClient::Occlusion;
    const Occlusion occlusion = core::ContractEnums::check(client.getOcclusion(queries.id, index), "answer of an occlusion query");
    return occlusion == Occlusion::Pending ? std::nullopt : std::optional<bool>(occlusion == Occlusion::Visible);
}

void ContractDevice::continueHandles(std::uint32_t losses, std::size_t slots) noexcept {
    client.continueHandles(losses, slots);
}

std::size_t ContractDevice::getLastSlot() const noexcept {
    return static_cast<std::size_t>(client.getLastSlot());
}

void ContractDevice::destroy(Buffer buffer) noexcept {
    client.destroyBuffer(buffer.id);
}

void ContractDevice::destroy(Image image) noexcept {
    client.destroyImage(image.id);
}

void ContractDevice::destroy(Sampler sampler) noexcept {
    client.destroySampler(sampler.id);
}

void ContractDevice::destroy(Program program) noexcept {
    client.destroyProgram(program.id);
}

void ContractDevice::destroy(Pipeline pipeline) noexcept {
    client.destroyPipeline(pipeline.id);
}

void ContractDevice::destroy(Bundle bundle) noexcept {
    client.destroyBundle(bundle.id);
}

void ContractDevice::destroy(QuerySet queries) noexcept {
    client.destroyQuerySet(queries.id);
}

void ContractDevice::destroy(TilePool pool) noexcept {
    client.destroyTilePool(pool.id);
}

void ContractDevice::writeBuffer(Buffer buffer, std::size_t offset, std::span<const std::byte> data) {
    client.writeBuffer(buffer.id, offset, data);
}

void ContractDevice::copyBuffer(Buffer source, std::size_t sourceOffset, Buffer destination, std::size_t destinationOffset, std::size_t size) {
    client.copyBuffer(source.id, sourceOffset, destination.id, destinationOffset, size);
}

void ContractDevice::copyBlocks(Buffer source, std::size_t offset, Image destination, int mipLevel, int layer) {
    client.copyBlocks(source.id, offset, destination.id, mipLevel, layer);
}

void ContractDevice::bindTiles(std::span<const TileBinding> bindings) {
    client.bindTiles(writer.write(bindings));
}

void ContractDevice::writeImages(std::span<const ImageWrite> writes) {
    client.writeImages(writer.write(writes));
}

void ContractDevice::generateMipmaps(Image image) {
    client.generateMipmaps(image.id);
}

void ContractDevice::beginPass(const PassDesc& desc) {
    client.beginPass(writer.write(desc));
}

int ContractDevice::getPassTurns() const noexcept {
    return client.getPassTurns();
}

void ContractDevice::applyViewport(const math::Rect2D& pixels) {
    client.applyViewport(pixels);
}

void ContractDevice::applyScissor(const math::Rect2D& pixels) {
    client.applyScissor(pixels);
}

void ContractDevice::applyPipeline(Pipeline pipeline) {
    client.applyPipeline(pipeline.id);
}

void ContractDevice::applyBindings(const Bindings& bindings) {
    client.applyBindings(writer.write(bindings));
}

void ContractDevice::applyUniforms(int slot, std::span<const std::byte> data) {
    client.applyUniforms(slot, data);
}

void ContractDevice::applyStencilReference(std::uint8_t value) {
    client.applyStencilReference(value);
}

void ContractDevice::applyBlendColor(math::Color value) {
    client.applyBlendColor(value);
}

void ContractDevice::draw(int first, int count, int instances) {
    client.draw(first, count, instances);
}

void ContractDevice::drawIndirect(const IndirectDraws& indirect) {
    client.drawIndirect(DescriptionWriter::write(indirect));
}

void ContractDevice::endPass() {
    client.endPass();
}

void ContractDevice::beginOcclusionQuery(int index) {
    client.beginOcclusionQuery(index);
}

void ContractDevice::endOcclusionQuery() {
    client.endOcclusionQuery();
}

void ContractDevice::beginBundle(const BundleDesc& desc) {
    client.beginBundle(writer.write(desc));
}

Device::Bundle ContractDevice::endBundle() {
    return {client.endBundle()};
}

void ContractDevice::runBundle(Bundle bundle) {
    client.runBundle(bundle.id);
}

void ContractDevice::beginComputePass(std::string_view label) {
    client.beginComputePass(label);
}

void ContractDevice::applyComputePipeline(Pipeline pipeline) {
    client.applyComputePipeline(pipeline.id);
}

void ContractDevice::applyComputeBindings(const ComputeBindings& bindings) {
    client.applyComputeBindings(writer.write(bindings));
}

void ContractDevice::dispatch(int x, int y, int z) {
    client.dispatch(x, y, z);
}

void ContractDevice::dispatchIndirect(Buffer buffer, std::size_t offset) {
    client.dispatchIndirect(buffer.id, offset);
}

void ContractDevice::endComputePass() {
    client.endComputePass();
}

void ContractDevice::pushDebugGroup(std::string_view name) {
    client.pushDebugGroup(name);
}

void ContractDevice::popDebugGroup() {
    client.popDebugGroup();
}

void ContractDevice::commit() {
    releasePreparations();
    client.commit();
}

void ContractDevice::presentWithWindow() {
    client.presentWithWindow();
}

void ContractDevice::waitForDisplay() {
    client.waitForDisplay();
}

bool ContractDevice::canTakeFrame() const noexcept {
    return client.canTakeFrame();
}

bool ContractDevice::paceWindow(int framesPerSecond, std::function<void()> due) {
    return client.paceWindow(framesPerSecond, LentPacer::lend(std::move(due)));
}

void ContractDevice::trim() {
    client.trim();
}

void ContractDevice::resizeSurface(const Surface::Size& size) {
    client.resizeSurface(kWindow, DescriptionWriter::write(size));
}

void ContractDevice::setVsync(bool value) {
    client.setVsync(value);
}

void ContractDevice::detachSurface() {
    client.detachSurface();
}

// The surface that the window had before stays until the device took the new one.
void ContractDevice::attachSurface(const Surface& surface) {
    auto lent = std::make_unique<LentSurface>(surface, surfaces[kWindow].get());
    client.attachSurface(lent->get());
    surfaces[kWindow] = std::move(lent);
}

int ContractDevice::addSurface(const Surface& surface) {
    auto lent = std::make_unique<LentSurface>(surface);
    const int added = client.addSurface(lent->get());
    surfaces[added] = std::move(lent);
    return added;
}

void ContractDevice::resizeSurface(int surface, const Surface::Size& size) {
    client.resizeSurface(surface, DescriptionWriter::write(size));
}

void ContractDevice::removeSurface(int surface) {
    client.removeSurface(surface);
    surfaces.erase(surface);
}

std::unique_ptr<Device::Readback> ContractDevice::readImage(Image image, int width, int height, ReadbackLayout layout) {
    const std::size_t bytes = static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * PixelConverter::getPixelBytes(layout);
    return std::make_unique<ContractReadback>(client.readImage(image.id, width, height, layout), bytes);
}

std::unique_ptr<Device::Readback> ContractDevice::readBuffer(Buffer buffer, std::size_t offset, std::size_t size) {
    return std::make_unique<ContractReadback>(client.readBuffer(buffer.id, offset, size), size);
}

Device::CaptureSupport ContractDevice::getCaptureSupport() const {
    const GraphicsDeviceClient::CaptureSupport support = client.getCaptureSupport();
    return {.tool = core::ContractEnums::check(support.tool, "capture tool"), .missing = std::string(support.missing)};
}

Device::DynamicRange ContractDevice::getDynamicRange() const {
    const GraphicsDeviceClient::DynamicRange range = client.getDynamicRange();
    return {.extended = range.extended, .missing = std::string(range.missing)};
}

Device::Gamut ContractDevice::getGamut() const {
    const GraphicsDeviceClient::Gamut gamut = client.getGamut();
    return {.displayP3 = gamut.displayP3, .missing = std::string(gamut.missing)};
}

void ContractDevice::beginCapture(const std::filesystem::path& path) {
    const std::u8string text = path.u8string();
    client.beginCapture(std::string(text.begin(), text.end()));
}

std::filesystem::path ContractDevice::endCapture() {
    const std::string_view path = client.endCapture();
    return std::filesystem::path(std::u8string(path.begin(), path.end()));
}

} // namespace haylen::gpu
