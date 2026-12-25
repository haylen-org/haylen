#include "gpu/NullDevice.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

#include "gpu/BindingAccesses.hpp"
#include "gpu/ImageInfo.hpp"
#include "gpu/ImageRules.hpp"
#include "gpu/ObjectRules.hpp"
#include "gpu/PipelineRules.hpp"
#include "gpu/ProgramSlots.hpp"
#include "gpu/SamplerRules.hpp"
#include "gpu/SurfaceRules.hpp"
#include "haylen/gpu/ContractError.hpp"

namespace haylen::gpu {

NullDevice::NullDevice(Language runs, const Capabilities& capabilities, Api reported, CaptureTool tool) : language(runs), api(reported), features(capabilities), capture(tool == CaptureTool::None ? nullptr : std::make_unique<Recorder>(tool, frame, capturedFrames), kMissingCaptureTool) {}

MappedReadback::Staging::Status NullDevice::Staging::map(MappedReadback::Mapping& mapping) {
    if (!std::exchange(started, true)) {
        return Status::Copying;
    }

    mapping = {.bytes = bytes, .rowPitch = rowPitch};
    return Status::Mapped;
}

Device::Capabilities NullDevice::getDefaultCapabilities() noexcept {
    Capabilities capabilities{.maxImageSize = kMaxImageSize, .maxArrayLayers = kMaxArrayLayers, .maxVolumeSize = kMaxVolumeSize, .maxCubeSize = kMaxImageSize, .independentBlend = false, .gpuTiming = false, .maxAnisotropy = kMaxAnisotropy, .maxLodBias = kMaxLodBias, .borderColors = true, .maxBufferSize = kMaxBufferSize, .maxVertexStorageBuffers = static_cast<int>(kMaxStorageBuffers), .maxFragmentStorageBuffers = static_cast<int>(kMaxStorageBuffers), .maxStorageBufferSize = kMaxStorageBufferSize, .indirectBuffers = true, .multiDrawIndirect = true, .indirectDrawCount = true, .indirectFirstInstance = true, .maxUniformBlockSize = kMaxUniformBlockSize};
    capabilities.cubeArrays = true;
    capabilities.imageViews = true;
    capabilities.multisampledTextures = true;
    capabilities.depthLayers = true;
    capabilities.memorylessAttachments = true;
    capabilities.externalImages = true;
    capabilities.externalFramebuffers = true;
    capabilities.foveatedImages = true;
    capabilities.shadingRateTile = kShadingRateTile;
    capabilities.sparseImages = true;
    capabilities.multiview = true;
    capabilities.occlusionQueries = true;
    capabilities.compute = true;
    capabilities.frameImports = kFrameImports;
    capabilities.frameFormats = kFrameFormats;
    capabilities.maxComputeStorageBuffers = static_cast<int>(kMaxStorageBuffers);
    capabilities.maxStorageImages = static_cast<int>(kMaxStorageImages);
    capabilities.readableStorageImages = true;
    capabilities.maxWorkgroupSize = kMaxWorkgroupSize;
    capabilities.maxWorkgroupInvocations = kMaxWorkgroupInvocations;
    capabilities.maxWorkgroupCount = kMaxWorkgroupCount;
    for (const auto& [name, mode] : core::EnumNames<DepthResolve>::kNames) {
        capabilities.depthResolves |= static_cast<std::uint8_t>(1U << static_cast<unsigned>(mode));
    }

    for (std::size_t format = 0; format < capabilities.formats.size(); ++format) {
        const auto pixelFormat = static_cast<PixelFormat>(format);
        const bool wide = pixelFormat == PixelFormat::R32Float || pixelFormat == PixelFormat::Rg32Float || pixelFormat == PixelFormat::Rgba32Float;
        const bool depth = ImageInfo::isDepth(pixelFormat);
        const bool compressed = ImageInfo::isCompressed(pixelFormat);
        const bool color = !depth && !compressed;
        FormatSupport& support = capabilities.formats[format];
        support.sample = true;
        support.filter = !wide && !depth;
        support.render = !compressed;
        support.blend = color && !wide;
        support.storage = color && pixelFormat != PixelFormat::Rgba8Srgb && pixelFormat != PixelFormat::Bgra8;
        support.mipmaps = color && support.filter;
        support.blockCopies = compressed;
        support.compareFilter = depth;
        support.sparse = !depth;
        support.sampleCounts = compressed ? std::uint8_t{0} : kSampleCounts;
        support.sampledCounts = color ? static_cast<std::uint8_t>(kSampleCounts & ~1U) : std::uint8_t{0};
    }

    return capabilities;
}

void NullDevice::requireRoom(int used, int size, std::string_view message) {
    if (used >= size) {
        throw std::runtime_error(std::vformat(message, std::make_format_args(size)));
    }
}

Language NullDevice::getLanguage() const noexcept {
    return language;
}

Api NullDevice::getApi() const noexcept {
    return api;
}

const Device::Capabilities& NullDevice::getCapabilities() const noexcept {
    return features;
}

// The device of the headless platform draws through no graphics API, so it has no handles whatever API it reports.
NativeHandles NullDevice::getNativeHandles() const noexcept {
    return {};
}

Device::NativeImage NullDevice::getNativeImage(Image image) const {
    const ImageRules::Description& description = getImage(image);
    return {.handle = image.id, .format = static_cast<std::uint32_t>(description.format)};
}

Device::NativeBuffer NullDevice::getNativeBuffer(Buffer buffer) const {
    static_cast<void>(ObjectRules::require(findBuffer(buffer)));
    return {.handle = buffer.id};
}

// What the scope wrote is visible to every use after it, as the barrier of a real device makes it, so the accesses of what it used start again.
Device::NativeScope NullDevice::beginNativeScope(std::span<const NativeUse> uses) {
    if (isLost()) {
        return {};
    }

    rules.beginNativeScope(uses, [this](Image image) { return findImage(image); }, [this](Buffer buffer) { return findBuffer(buffer); });
    for (const NativeUse& use : uses) {
        if (use.buffer.isValid()) {
            getBuffer(use.buffer).access = {};
        } else {
            std::ranges::fill(images.get(use.image.id).levels, AccessState{});
        }
    }

    ++currentFrame.nativeScopes;
    return {};
}

void NullDevice::endNativeScope(std::span<const NativeUse> left) {
    if (isLost()) {
        return;
    }

    rules.endNativeScope(left);
}

std::string NullDevice::getAdapterName() const {
    return {};
}

std::optional<Device::GpuFrameTime> NullDevice::getGpuFrameTime() const noexcept {
    return frameTime;
}

void NullDevice::setPassTiming(bool enabled) {
    passTimes.setEnabled(enabled && features.passTiming);
}

std::span<const Device::PassTime> NullDevice::getPassTimes() const noexcept {
    return passTimes.getTimes();
}

void NullDevice::readPools(std::vector<Pool>& pools) const {
    pools.assign({
        {.name = "images", .used = images.size(), .size = kImagePoolSize},
        {.name = "buffers", .used = buffers.size(), .size = kBufferPoolSize},
        {.name = "samplers", .used = samplers.size(), .size = kSamplerPoolSize},
        {.name = "programs", .used = programs.size(), .size = kProgramPoolSize},
        {.name = "pipelines", .used = pipelines.size(), .size = kPipelinePoolSize},
        {.name = "bundles", .used = bundles.size(), .size = kBundlePoolSize},
        {.name = "querySets", .used = querySets.size(), .size = kQuerySetPoolSize},
    });
}

bool NullDevice::isLost() const noexcept {
    return lost;
}

Device::Buffer NullDevice::makeBuffer(const BufferDesc& desc) {
    if (isLost()) {
        return {buffers.reserve()};
    }

    const BufferRules::Description description = BufferRules::check(desc, features);
    requireRoom(buffers.size(), kBufferPoolSize, "The graphics device has no room for another buffer. At most {} baked sprite batches and draw buffers can exist at once.");
    return {buffers.add(BufferState{.description = description}, desc.kept.id)};
}

Device::Image NullDevice::makeImage(const ImageDesc& desc) {
    if (isLost()) {
        return {images.reserve()};
    }

    const ImageRules::Description description = ImageRules::check(desc, features);
    requireRoom(images.size(), kImagePoolSize, "The graphics device has no room for another texture. At most {} textures and render targets can exist at once.");
    std::vector<AccessState> levels(desc.kind == ImageKind::Storage ? static_cast<std::size_t>(desc.mipLevels) : 0);
    ImageState made{.description = description, .views = {}, .levels = std::move(levels)};
    if (desc.kind == ImageKind::Sparse) {
        made.pool = tilePools.get(desc.tilePool.id);
        made.tiles.emplace(description, SparseTiles::getStandardLayout(desc));
    } else {
        spare -= std::min(spare, getImageBytes(description));
    }

    return {images.add(std::move(made), desc.kept.id)};
}

// An image of an owner outside the device is a handle that the null device only checks and keeps, since it draws nothing.
Device::Image NullDevice::importImage(const ExternalImage& desc) {
    if (isLost()) {
        return {images.reserve()};
    }

    const ImageRules::Description description = ImageRules::checkExternal(desc, features);
    requireRoom(images.size(), kImagePoolSize, "The graphics device has no room for another texture. At most {} textures and render targets can exist at once.");
    ++externalImages;
    return {images.add(ImageState{.description = description, .views = {}, .levels = {}}, desc.kept.id)};
}

// A frame is a handle that the null device only checks, keeping its release until the image goes, since it never reads the buffer.
Device::Image NullDevice::importFrame(ExternalFrame&& desc) {
    FrameHold hold(std::move(desc.release));
    if (isLost()) {
        return {images.reserve()};
    }

    const ImageRules::Description description = ImageRules::checkFrame(desc, features);
    requireRoom(images.size(), kImagePoolSize, "The graphics device has no room for another texture. At most {} textures and render targets can exist at once.");
    ++frameImages;
    return {images.add(ImageState{.description = description, .views = {}, .hold = std::move(hold), .levels = {}}, desc.kept.id)};
}

// The image keeps the id of the view, and holds room for it before the view exists, so a view that the table holds always joins its image.
Device::Image NullDevice::makeView(const ViewDesc& desc) {
    if (isLost()) {
        return {images.reserve()};
    }

    const ImageRules::Description description = ImageRules::checkView(getImage(desc.image), desc, features);
    requireRoom(images.size(), kImagePoolSize, "The graphics device has no room for another texture. At most {} textures and render targets can exist at once.");
    ImageState& image = images.get(desc.image.id);
    image.views.reserve(image.views.size() + 1);
    const std::uint64_t view = images.add(ImageState{.description = description, .views = {}, .levels = {}}, desc.kept.id);
    image.views.push_back(view);
    return {view};
}

Device::Sampler NullDevice::makeSampler(const SamplerDesc& desc) {
    if (isLost()) {
        return {samplers.reserve()};
    }

    const SamplerRules::Description description = SamplerRules::check(desc, features);
    requireRoom(samplers.size(), kSamplerPoolSize, "The graphics device has no room for another sampler. At most {} samplers can exist at once.");
    SamplerState state{.desc = desc, .description = description};
    state.desc.label = {};
    return {samplers.add(std::move(state), desc.kept.id)};
}

Device::Program NullDevice::makeProgram(const ProgramDesc& desc) {
    if (isLost()) {
        return {programs.reserve()};
    }

    const ProgramSlots::Description slots = ProgramSlots::check(desc, features, language);
    ProgramRecord program{.blocks = {desc.blocks.begin(), desc.blocks.end()}, .storageBuffers = {desc.storageBuffers.begin(), desc.storageBuffers.end()}, .storageImages = {desc.storageImages.begin(), desc.storageImages.end()}, .textures = {desc.textures.begin(), desc.textures.end()}, .samplers = {desc.samplers.begin(), desc.samplers.end()}, .vertexBytes = desc.vertex.bytecode.size(), .fragmentBytes = desc.fragment.bytecode.size(), .computeBytes = desc.compute.bytecode.size(), .constants = desc.constants, .slots = slots};

    requireRoom(programs.size(), kProgramPoolSize, "The graphics device has no room for another shader. At most {} shader programs can exist at once.");
    return {programs.add(std::move(program), desc.kept.id)};
}

Device::Pipeline NullDevice::makePipeline(const PipelineDesc& desc) {
    if (isLost()) {
        return {pipelines.reserve()};
    }

    const ProgramRecord& program = programs.get(desc.program.id);
    PipelineRecord record{.description = PipelineRules::check(desc, program.slots, features), .firstMask = desc.colors.empty() ? ColorMask::None : desc.colors.front().writeMask, .progress = startPipeline(desc.compileQueue != nullptr, false, desc.label)};

    requireRoom(pipelines.size(), kPipelinePoolSize, "The graphics device has no room for another pipeline. At most {} pipelines can exist at once.");
    ++pipelineCounts.compiled;
    return {pipelines.add(std::move(record), desc.kept.id)};
}

Device::Pipeline NullDevice::makeComputePipeline(const ComputePipelineDesc& desc) {
    if (isLost()) {
        return {pipelines.reserve()};
    }

    const ProgramRecord& program = programs.get(desc.program.id);
    PipelineRecord record{.description = PipelineRules::checkCompute(program.slots), .firstMask = ColorMask::None, .progress = startPipeline(desc.compileQueue != nullptr, true, desc.label)};

    requireRoom(pipelines.size(), kPipelinePoolSize, "The graphics device has no room for another pipeline. At most {} pipelines can exist at once.");
    ++pipelineCounts.compiled;
    return {pipelines.add(std::move(record), desc.kept.id)};
}

Device::PipelineState NullDevice::startPipeline(bool background, bool compute, std::string_view label) const {
    if (pipelinesRefused && !background) {
        throw std::runtime_error(std::format("The graphics device refused the pipeline \"{}\".", label));
    }

    if (background && (pipelinesHeld == Held::All || (compute && pipelinesHeld == Held::Compute))) {
        return Device::PipelineState::Compiling;
    }

    return pipelinesRefused ? Device::PipelineState::Failed : Device::PipelineState::Ready;
}

Device::Preparation NullDevice::prepareProgram(const ProgramDesc&, core::SerialQueue&) {
    if (isLost()) {
        return {};
    }

    ++preparedPrograms;
    return Preparation([held = stagesHeld] { return !*held; });
}

Device::PipelineState NullDevice::getPipelineState(Pipeline pipeline) const {
    if (isLost()) {
        return Device::PipelineState::Ready;
    }

    return pipelines.get(pipeline.id).progress;
}

void NullDevice::hold(Held value) {
    pipelinesHeld = value;
    if (pipelinesHeld != Held::None) {
        if (!*stagesHeld) {
            stagesHeld = std::make_shared<bool>(true);
        }

        return;
    }

    *stagesHeld = false;
    // clang-format off
    pipelines.forEach([this](PipelineRecord& record) {
        if (record.progress == Device::PipelineState::Compiling) {
            record.progress = pipelinesRefused ? Device::PipelineState::Failed : Device::PipelineState::Ready;
        }
    });
    // clang-format on
}

Device::PipelineCounts NullDevice::getPipelineCounts() const noexcept {
    return pipelineCounts;
}

void NullDevice::keepPipelines(core::SerialQueue&) {
    ++pipelineWrites;
}

void NullDevice::continueHandles(std::uint32_t losses, std::size_t slots) noexcept {
    buffers.continueAfter(losses, slots);
    images.continueAfter(losses, slots);
    samplers.continueAfter(losses, slots);
    programs.continueAfter(losses, slots);
    pipelines.continueAfter(losses, slots);
    querySets.continueAfter(losses, slots);
    tilePools.continueAfter(losses, slots);
    bundles.continueAfter(losses, slots);
}

std::size_t NullDevice::getLastSlot() const noexcept {
    return std::max({buffers.getLastSlot(), images.getLastSlot(), samplers.getLastSlot(), programs.getLastSlot(), pipelines.getLastSlot(), querySets.getLastSlot(), tilePools.getLastSlot(), bundles.getLastSlot()});
}

void NullDevice::destroy(Buffer buffer) noexcept {
    if (const std::optional<BufferState> removed = buffers.remove(buffer.id)) {
        spare += removed->description.size;
    }
}

std::size_t NullDevice::getImageBytes(const ImageRules::Description& image) noexcept {
    return ImageInfo::getRegionBytes(image.format, image.width, image.height) * static_cast<std::size_t>(image.layers);
}

// Destroying an image destroys its views with it, while a view and an image of another owner hold no memory of the device.
void NullDevice::destroy(Image image) noexcept {
    const std::optional<ImageState> removed = images.remove(image.id);
    if (!removed) {
        return;
    }

    const ImageRules::Description& desc = removed->description;
    if (desc.external) {
        --externalImages;
        return;
    }

    if (desc.frame) {
        --frameImages;
        return;
    }

    if (desc.isView()) {
        if (ImageState* viewed = images.find(desc.viewed.id)) {
            std::erase(viewed->views, image.id);
        }

        return;
    }

    if (removed->tiles) {
        removed->pool->bound -= removed->tiles->getBoundCount();
    } else {
        spare += getImageBytes(desc);
    }

    for (const std::uint64_t view : removed->views) {
        images.remove(view).reset();
    }
}

void NullDevice::destroy(Sampler sampler) noexcept {
    samplers.remove(sampler.id).reset();
}

void NullDevice::destroy(Program program) noexcept {
    programs.remove(program.id).reset();
}

void NullDevice::destroy(Pipeline pipeline) noexcept {
    rules.destroy(pipeline);
    pipelines.remove(pipeline.id).reset();
}

void NullDevice::destroy(Bundle bundle) noexcept {
    bundles.destroy(bundle);
}

void NullDevice::destroy(QuerySet queries) noexcept {
    querySets.remove(queries.id).reset();
}

Device::TileLayout NullDevice::getTileLayout(const ImageDesc& desc) const {
    return features.sparseImages && desc.type == TextureType::Flat && features.getFormat(desc.format).sparse ? SparseTiles::getStandardLayout(desc) : TileLayout{};
}

Device::TilePool NullDevice::makeTilePool(const TilePoolDesc& desc) {
    if (isLost()) {
        return {tilePools.reserve()};
    }

    SparseTiles::checkPool(desc, features);
    requireRoom(tilePools.size(), kTilePoolSize, "The graphics device has no room for another tile pool. At most {} pools can exist at once.");
    return {tilePools.add(std::make_shared<PoolState>(PoolState{.tiles = desc.tiles}), desc.kept.id)};
}

void NullDevice::destroy(TilePool pool) noexcept {
    tilePools.remove(pool.id).reset();
}

int NullDevice::getBoundTiles(TilePool pool) const {
    return tilePools.get(pool.id)->bound;
}

void NullDevice::bindTiles(std::span<const TileBinding> bindings) {
    if (isLost()) {
        return;
    }

    rules.bindTiles();
    for (const TileBinding& binding : bindings) {
        ImageState& image = images.get(binding.image.id);
        if (!image.tiles) {
            SparseTiles::refuse();
        }

        PoolState& pool = *image.pool;
        pool.bound += image.tiles->change(binding, pool.tiles - pool.bound);
        ++currentFrame.tileBindings;
    }
}

Device::QuerySet NullDevice::makeQuerySet(const QuerySetDesc& desc) {
    if (isLost()) {
        return {querySets.reserve()};
    }

    QueryResults::check(desc, features);
    requireRoom(querySets.size(), kQuerySetPoolSize, "The graphics device has no room for another set of queries. At most {} sets can exist at once.");
    return {querySets.add({.results = QueryResults(desc.count, 1), .visible = std::vector<bool>(static_cast<std::size_t>(desc.count))}, desc.kept.id)};
}

std::optional<bool> NullDevice::getOcclusionResult(QuerySet queries, int index) const {
    if (isLost()) {
        return std::nullopt;
    }

    return querySets.get(queries.id).results.getResult(index);
}

NullDevice::BufferState& NullDevice::getBuffer(Buffer buffer) {
    return buffers.get(buffer.id);
}

const NullDevice::BufferState& NullDevice::getBuffer(Buffer buffer) const {
    return buffers.get(buffer.id);
}

// A buffer that the bindings or an indirect dispatch bind counts as bound in the frame, which no write of a stream buffer may follow.
const BufferRules::Description* NullDevice::bindBuffer(Buffer buffer) noexcept {
    BufferState* state = buffers.find(buffer.id);
    if (state == nullptr) {
        return nullptr;
    }

    state->stream.bind(frame);
    return &state->description;
}

const BufferRules::Description* NullDevice::findBuffer(Buffer buffer) const noexcept {
    const BufferState* state = buffers.find(buffer.id);
    return state == nullptr ? nullptr : &state->description;
}

const SamplerRules::Description* NullDevice::findSampler(Sampler sampler) const noexcept {
    const SamplerState* state = samplers.find(sampler.id);
    return state == nullptr ? nullptr : &state->description;
}

const ImageRules::Description* NullDevice::findImage(Image image) const noexcept {
    const ImageState* state = images.find(image.id);
    return state == nullptr ? nullptr : &state->description;
}

const ImageRules::Description& NullDevice::getImage(Image image) const {
    return ObjectRules::require(findImage(image));
}

void NullDevice::writeBuffer(Buffer buffer, std::size_t offset, std::span<const std::byte> data) {
    if (isLost()) {
        return;
    }

    rules.requireNoPass(ContractError::Rule::BufferWrite);
    BufferState& state = getBuffer(buffer);
    BufferRules::checkWrite(state.description, offset, data.size());
    rules.writeBuffer(buffer, state.description.update);
    if (state.description.update != BufferUpdate::Dynamic) {
        state.stream.write(frame, offset, data.size());
    } else {
        useBuffer(buffer, Accesses::of(Accesses::Kind::CopyWrite));
    }

    if (recordingWrites) {
        bufferWrites.push_back({.buffer = buffer, .offset = offset, .bytes = std::vector<std::byte>(data.begin(), data.end())});
    }

    ++currentFrame.bufferWrites;
}

void NullDevice::copyBuffer(Buffer source, std::size_t sourceOffset, Buffer destination, std::size_t destinationOffset, std::size_t size) {
    if (isLost()) {
        return;
    }

    rules.requireNoPass(ContractError::Rule::BufferWrite);
    BufferRules::checkCopy(source, getBuffer(source).description, sourceOffset, destination, getBuffer(destination).description, destinationOffset, size);
    rules.copyBuffer(destination);
    useBuffer(source, Accesses::of(Accesses::Kind::CopyRead));
    useBuffer(destination, Accesses::of(Accesses::Kind::CopyWrite));
    ++currentFrame.bufferCopies;
}

// A use of a buffer that is no stream waits for what its state asks, and a write that a copy makes is visible to every read that the usages of the buffer allow once the copy ends.
void NullDevice::useBuffer(Buffer buffer, Accesses access) {
    BufferState& state = getBuffer(buffer);
    if (state.description.update == BufferUpdate::Stream) {
        return;
    }

    recordBarrier(access.hasWrites() ? state.access.write(access) : state.access.read(access), state.description.label);
    if (access.has(Accesses::Kind::CopyWrite)) {
        recordBarrier(state.access.publish(Accesses::readsOf(state.description.usage)), state.description.label);
    }
}

// A view reaches the mip levels of its image from the first one of its range, and only the levels of storage images keep a state.
void NullDevice::useImage(Image image, int mipLevel, Accesses access) {
    const ImageRules::Description& description = getImage(image);
    ImageState& state = images.get(description.isView() ? description.viewed.id : image.id);
    if (state.levels.empty()) {
        return;
    }

    const int first = mipLevel >= 0 ? mipLevel : description.baseMipLevel;
    const int count = mipLevel >= 0 ? 1 : description.mipLevels;
    for (int level = first; level < first + count; ++level) {
        AccessState& levelState = state.levels[static_cast<std::size_t>(level)];
        recordBarrier(access.hasWrites() ? levelState.write(access) : levelState.read(access), description.label);
        if (access.has(Accesses::Kind::CopyWrite)) {
            recordBarrier(levelState.publish(Accesses::readsOfStorageImage()), description.label);
        }
    }
}

void NullDevice::recordBarrier(const AccessState::Barrier& barrier, const std::string& resource) {
    if (barrier.isEmpty()) {
        return;
    }

    if (recordedBarriers == currentFrame.barriers.size()) {
        currentFrame.barriers.emplace_back();
    }

    BarrierRecord& record = currentFrame.barriers[recordedBarriers++];
    record.before = barrier.before;
    record.after = barrier.after;
    record.resource.assign(resource);
}

void NullDevice::copyBlocks(Buffer source, std::size_t offset, Image destination, int mipLevel, int layer) {
    if (isLost()) {
        return;
    }

    rules.requireNoPass(ContractError::Rule::ImageWrite);
    ImageRules::checkBlocks(getBuffer(source).description, offset, getImage(destination), mipLevel, layer, features);
    rules.copyBlocks();
    useBuffer(source, Accesses::of(Accesses::Kind::CopyRead));
    ++currentFrame.blockCopies;
}

void NullDevice::writeImages(std::span<const ImageWrite> writes) {
    if (isLost()) {
        return;
    }

    rules.writeImages();

    std::size_t bytes = 0;
    for (const ImageWrite& write : writes) {
        ImageRules::checkWrite(getImage(write.image), write);
        if (const std::optional<SparseTiles>& tiles = images.get(write.image.id).tiles) {
            tiles->checkWrite(write);
        }

        ++currentFrame.imageWrites;
        currentFrame.imageWriteBytes += write.pixels.size();
        bytes += write.pixels.size();
    }

    rules.checkDistinctWrites(writes, [this](Image image) -> const ImageRules::Description& { return getImage(image); });
    if (!recordingWrites) {
        return;
    }

    // The pixels of every write are kept together, so their spans hold while the storage holds still.
    writtenPixels.resize(bytes);
    writtenRegions.clear();
    std::size_t offset = 0;
    for (const ImageWrite& write : writes) {
        std::ranges::copy(write.pixels, writtenPixels.begin() + static_cast<std::ptrdiff_t>(offset));
        writtenRegions.push_back({.image = write.image, .layer = write.layer, .region = write.region, .pixels = std::span(writtenPixels).subspan(offset, write.pixels.size())});
        offset += write.pixels.size();
    }
}

void NullDevice::generateMipmaps(Image image) {
    if (isLost()) {
        return;
    }

    rules.requireNoPass(ContractError::Rule::Mipmaps);
    const ImageRules::Description& description = getImage(image);
    ImageRules::checkMipmaps(description, features);
    rules.generateMipmaps();
    useImage(image, 0, Accesses::of(Accesses::Kind::CopyRead));
    for (int level = 1; level < description.mipLevels; ++level) {
        useImage(image, level, Accesses::of(Accesses::Kind::CopyWrite));
    }

    ++currentFrame.mipmapGenerations;
}

void NullDevice::recordPass(const PassDesc& desc) {
    if (recordedPasses == currentFrame.passes.size()) {
        currentFrame.passes.emplace_back();
    }

    PassRecord& record = currentFrame.passes[recordedPasses++];
    const bool firstColor = !desc.colors.empty();
    record.swapchain = desc.colors.empty() && !desc.depthStencil;
    record.surface = desc.surface;
    record.load = firstColor ? desc.colors.front().load : desc.load;
    record.clear = firstColor ? desc.colors.front().clear : desc.clear;
    record.colors = desc.colors.size();
    record.views = desc.views;
    record.format = firstColor ? std::optional(findImage(desc.colors.front().image)->format) : std::nullopt;
    record.masks.clear();
    record.stencilReferences.clear();
    record.draws = 0;
    record.indirectDraws = 0;
    record.bundles = 0;
    record.shadingRates = desc.shadingRates.isValid();
    record.coarseDraws = 0;
    record.instances = 0;
    record.groups.assign(groupPath);
}

void NullDevice::beginPass(const PassDesc& desc) {
    if (isLost()) {
        return;
    }

    const bool added = desc.surface == 0 || addedSurfaces.contains(desc.surface);
    const std::optional<int> samples = added ? std::optional<int>(surfaceSamples) : std::nullopt;
    static_cast<void>(rules.beginPass(desc, features, samples, [this](Image image) { return findImage(image); }));
    appliedScissor = {};
    appliedUniforms.clear();
    recordPass(desc);
    static_cast<void>(passTimes.addPass(0, desc.label, false));
}

void NullDevice::applyViewport(const math::Rect2D& pixels) {
    if (isLost()) {
        return;
    }

    rules.applyRectangle(pixels);
}

void NullDevice::applyScissor(const math::Rect2D& pixels) {
    if (isLost()) {
        return;
    }

    rules.applyRectangle(pixels);
    appliedScissor = pixels;
}

void NullDevice::applyPipeline(Pipeline pipeline) {
    if (isLost()) {
        return;
    }

    rules.requirePass();
    const PipelineRecord& record = pipelines.get(pipeline.id);
    PipelineRules::requireReady(record.progress);
    rules.applyPipeline(pipeline, record.description);
    if (bundles.record(pipeline)) {
        return;
    }

    appliedPipeline = pipeline.id;
    currentFrame.passes[recordedPasses - 1].masks.push_back(record.firstMask);
}

void NullDevice::applyBindings(const Bindings& bindings) {
    if (isLost()) {
        return;
    }

    rules.applyBindings(bindings, features, [this](Buffer buffer) { return bindBuffer(buffer); }, [this](Image image) { return findImage(image); }, [this](Sampler sampler) { return findSampler(sampler); });
    if (bundles.record(bindings)) {
        return;
    }

    const PipelineRules::Description& pipeline = pipelines.get(appliedPipeline).description;
    BindingAccesses::forDraw(bindings, pipeline, [this](Buffer buffer, Accesses access) { useBuffer(buffer, access); }, [this](Image image, int mipLevel, Accesses access) { useImage(image, mipLevel, access); });
}

void NullDevice::applyUniforms(int slot, std::span<const std::byte> data) {
    if (isLost()) {
        return;
    }

    rules.applyUniforms(slot, data.size());
    if (!recordingDraws) {
        return;
    }

    const auto kept = std::ranges::find(appliedUniforms, slot, &std::pair<int, std::vector<std::byte>>::first);
    if (kept == appliedUniforms.end()) {
        appliedUniforms.emplace_back(slot, std::vector<std::byte>(data.begin(), data.end()));
    } else {
        kept->second.assign(data.begin(), data.end());
    }
}

void NullDevice::applyStencilReference(std::uint8_t value) {
    if (isLost()) {
        return;
    }

    rules.applyPassState();
    currentFrame.passes[recordedPasses - 1].stencilReferences.push_back(value);
}

void NullDevice::applyBlendColor(math::Color) {
    if (isLost()) {
        return;
    }

    rules.applyPassState();
}

void NullDevice::draw(int first, int count, int instances) {
    if (isLost()) {
        return;
    }

    rules.draw(first, count, instances);
    if (bundles.record(RecordedBundles::Draw{.first = first, .count = count, .instances = instances})) {
        return;
    }

    PassRecord& record = currentFrame.passes[recordedPasses - 1];
    countDraw(record);
    record.instances += instances;

    if (recordingDraws) {
        draws.push_back({.vertices = count, .instances = instances, .scissor = appliedScissor, .uniforms = appliedUniforms});
    }
}

// The counts of an indirect draw come from the GPU, so the record keeps the draw with no vertices or instances.
void NullDevice::drawIndirect(const IndirectDraws& indirect) {
    if (isLost()) {
        return;
    }

    const BufferRules::Description* count = indirect.countBuffer.isValid() ? &ObjectRules::require(bindBuffer(indirect.countBuffer)) : nullptr;
    rules.drawIndirect(indirect, ObjectRules::require(bindBuffer(indirect.arguments)), count, features);
    if (bundles.record(indirect)) {
        return;
    }

    useBuffer(indirect.arguments, Accesses::of(Accesses::Kind::Indirect));
    if (count != nullptr) {
        useBuffer(indirect.countBuffer, Accesses::of(Accesses::Kind::Indirect));
    }

    PassRecord& record = currentFrame.passes[recordedPasses - 1];
    countDraw(record);
    ++record.indirectDraws;
}

void NullDevice::countDraw(PassRecord& record) {
    ++record.draws;
    if (record.shadingRates && pipelines.get(appliedPipeline).description.coarseShading) {
        ++record.coarseDraws;
    }
}

void NullDevice::endPass() {
    if (isLost()) {
        return;
    }

    rules.endPass();
}

// The draws of a pass and those of its indirect calls count alike, since a record of either stands for draws that the GPU would test.
void NullDevice::beginOcclusionQuery(int index) {
    if (isLost()) {
        return;
    }

    // clang-format off
    static_cast<void>(rules.beginOcclusionQuery(index, [this](QuerySet queries) {
        QuerySetState* state = querySets.find(queries.id);
        return state == nullptr ? nullptr : &state->results;
    }));
    // clang-format on
    const PassRecord& record = currentFrame.passes[recordedPasses - 1];
    drawsBeforeQuery = record.draws + record.indirectDraws;
}

void NullDevice::endOcclusionQuery() {
    if (isLost()) {
        return;
    }

    const FrameRules::OcclusionQuery ended = rules.endOcclusionQuery();
    const PassRecord& record = currentFrame.passes[recordedPasses - 1];
    QuerySetState& state = querySets.get(ended.queries.id);
    state.visible[static_cast<std::size_t>(ended.index)] = !queriesHidden && record.draws + record.indirectDraws > drawsBeforeQuery;
    state.results.run(0, ended.index);
}

void NullDevice::beginBundle(const BundleDesc& desc) {
    if (isLost()) {
        return;
    }

    rules.beginBundle(desc, features);
    bundles.begin(desc.label);
}

Device::Bundle NullDevice::endBundle() {
    if (isLost()) {
        return {};
    }

    const PipelineRules::Targets targets = rules.endBundle();
    requireRoom(bundles.size(), kBundlePoolSize, "The graphics device has no room for another bundle. At most {} recorded parts of frames can exist at once.");
    return bundles.end(targets);
}

// The draws of a bundle count among the draws of the pass that runs it, as the calls of the bundle make them again.
void NullDevice::runBundle(Bundle bundle) {
    if (isLost()) {
        return;
    }

    const RecordedBundles::Bundle& recorded = bundles.get(bundle);
    rules.runBundle(recorded.targets, [this, &recorded] { RecordedBundles::replay(*this, recorded); });
    ++currentFrame.passes[recordedPasses - 1].bundles;
}

void NullDevice::beginComputePass(std::string_view label) {
    if (isLost()) {
        return;
    }

    rules.beginComputePass(label, features);
    ++currentFrame.computePasses;
    static_cast<void>(passTimes.addPass(0, label, true));
}

void NullDevice::applyComputePipeline(Pipeline pipeline) {
    if (isLost()) {
        return;
    }

    const PipelineRecord& record = pipelines.get(pipeline.id);
    PipelineRules::requireReady(record.progress);
    rules.applyComputePipeline(pipeline, record.description);
    computePipeline = pipeline.id;
}

void NullDevice::applyComputeBindings(const ComputeBindings& bindings) {
    if (isLost()) {
        return;
    }

    rules.applyComputeBindings(bindings, features, [this](Buffer buffer) { return bindBuffer(buffer); }, [this](Image image) { return findImage(image); }, [this](Sampler sampler) { return findSampler(sampler); });
    computeBindings = bindings;
}

void NullDevice::dispatch(int x, int y, int z) {
    if (isLost()) {
        return;
    }

    rules.dispatch(x, y, z, features);
    prepareDispatch();
    ++currentFrame.dispatches;
}

void NullDevice::dispatchIndirect(Buffer buffer, std::size_t offset) {
    if (isLost()) {
        return;
    }

    rules.dispatchIndirect(buffer, ObjectRules::require(bindBuffer(buffer)), offset);
    useBuffer(buffer, Accesses::of(Accesses::Kind::Indirect));
    prepareDispatch();
    ++currentFrame.dispatches;
}

// A dispatch waits for the writes before it that it reads or writes, and for the reads before it of what it writes, and keeps what it writes for the end of the pass.
void NullDevice::prepareDispatch() {
    const ProgramSlots::Description& program = pipelines.get(computePipeline).description.program;
    // clang-format off
    BindingAccesses::forDispatch(computeBindings, program,
        [this](Buffer buffer, Accesses access) {
            useBuffer(buffer, access);
            if (access.hasWrites() && std::ranges::find(computeBuffers, buffer.id) == computeBuffers.end()) {
                computeBuffers.push_back(buffer.id);
            }
        },
        [this](Image image, int mipLevel, Accesses access) {
            useImage(image, mipLevel, access);
            const bool kept = std::ranges::any_of(computeLevels, [&image, mipLevel](const StoredLevel& level) { return level.image == image.id && level.mipLevel == mipLevel; });
            if (access.hasWrites() && !kept) {
                computeLevels.push_back({.image = image.id, .mipLevel = mipLevel});
            }
        });
    // clang-format on
}

// The writes of the pass become visible to every read that may follow, as a device that places no barrier inside a pass needs.
void NullDevice::endComputePass() {
    if (isLost()) {
        return;
    }

    rules.endComputePass();
    for (const std::uint64_t id : computeBuffers) {
        BufferState* state = buffers.find(id);
        if (state != nullptr) {
            recordBarrier(state->access.publish(Accesses::readsOf(state->description.usage)), state->description.label);
        }
    }

    for (const StoredLevel& level : computeLevels) {
        ImageState* image = images.find(level.image);
        if (image != nullptr) {
            recordBarrier(image->levels[static_cast<std::size_t>(level.mipLevel)].publish(Accesses::readsOfStorageImage()), image->description.label);
        }
    }

    computeBuffers.clear();
    computeLevels.clear();
}

void NullDevice::pushDebugGroup(std::string_view name) {
    if (isLost()) {
        return;
    }

    rules.pushDebugGroup(name);
    groupStarts.push_back(groupPath.size());
    if (!groupPath.empty()) {
        groupPath += '/';
    }

    groupPath += name;
}

void NullDevice::popDebugGroup() {
    if (isLost()) {
        return;
    }

    rules.popDebugGroup();
    groupPath.resize(groupStarts.back());
    groupStarts.pop_back();
}

// A copy into a record that exists keeps its storage, and the records that a shorter frame leaves wait for the next longer one, so frames that repeat allocate nothing, even when their lengths alternate. The spare list has room for as many records as the kept one, so a record that moves to it allocates nothing either.
template <typename Record> void NullDevice::keepRecords(std::span<const Record> recorded, std::vector<Record>& kept, std::vector<Record>& spare) {
    while (kept.size() > recorded.size()) {
        spare.push_back(std::move(kept.back()));
        kept.pop_back();
    }

    while (kept.size() < recorded.size() && !spare.empty()) {
        kept.push_back(std::move(spare.back()));
        spare.pop_back();
    }

    kept.resize(recorded.size());
    spare.reserve(kept.capacity());
    std::ranges::copy(recorded, kept.begin());
}

void NullDevice::commit() {
    if (isLost()) {
        rules.abandonFrame();
        groupPath.clear();
        groupStarts.clear();
        return;
    }

    rules.commit();

    const std::span<const PassRecord> passes(currentFrame.passes.data(), recordedPasses);
    keepRecords(passes, lastFrame.passes, sparePasses);
    keepRecords(std::span<const BarrierRecord>(currentFrame.barriers.data(), recordedBarriers), lastFrame.barriers, spareBarriers);
    static_cast<FrameCounts&>(lastFrame) = std::exchange(static_cast<FrameCounts&>(currentFrame), {});

    const bool presented = std::ranges::any_of(passes, &PassRecord::swapchain);
    presentedSinceWait = presentedSinceWait || presented;
    presents += presented ? 1 : 0;
    recordedBarriers = 0;
    recordedPasses = 0;
    std::swap(lastBufferWrites, bufferWrites);
    bufferWrites.clear();
    std::swap(lastDraws, draws);
    draws.clear();

    if (features.gpuTiming) {
        frameTime = {.seconds = frameSeconds, .frame = frame};
    }

    passTimes.finishFrame(0, std::span<const double>(passSeconds));
    passTimes.beginFrame(0, frame + 1);
    querySets.forEach([](QuerySetState& state) { state.results.collect(0, [&state](std::uint32_t index) { return static_cast<bool>(state.visible[index]); }); });
    ++frame;
    lost = losesAtCommit;
}

// The headless platform has no window, so the device only records that the frame asked.
void NullDevice::presentWithWindow() {
    currentFrame.withWindow = true;
}

bool NullDevice::paceWindow(int framesPerSecond, std::function<void()>) {
    rules.requireNoPass();

    SurfaceRules::checkPacing(framesPerSecond);
    return false;
}

// The platform waits between frames, where readbacks that it started after a commit may already have opened the next frame, so only a pass that is open breaks the contract.
void NullDevice::waitForDisplay() {
    rules.requireNoPass();

    ++displayWaits;
    if (std::exchange(presentedSinceWait, false)) {
        ++presentedWaits;
    }
}

// The null device runs no frame on a GPU, so it takes every frame unless `holdFrames` holds them.
bool NullDevice::canTakeFrame() const noexcept {
    return !framesHeld;
}

void NullDevice::resizeSurface(const Surface::Size& size) {
    rules.requireNoPass();
    SurfaceRules::checkSize(size);
    surfaceSize = size;
}

void NullDevice::setVsync(bool value) {
    rules.requireNoPass();
    surfaceVsync = value;
    for (auto& [number, surface] : addedSurfaces) {
        surface.vsync = value;
    }
}

void NullDevice::detachSurface() {
    rules.releaseSurface(0);

    SurfaceRules::requireAttached(surfaceAttached, true);
    surfaceAttached = false;
}

void NullDevice::attachSurface(const Surface& surface) {
    rules.requireNoPass();

    SurfaceRules::requireAttached(surfaceAttached, false);
    SurfaceRules::checkSize(surface.size);
    surfaceSamples = windowSamples.choose(surface.sampleCount, WindowSamples::getCounts(features, PixelFormat::Rgba8, PixelFormat::Depth24Stencil8));
    surfaceAttached = true;
    surfaceSize = surface.size;
    surfaceVsync = surface.vsync;
}

int NullDevice::addSurface(const Surface& surface) {
    rules.requireNoPass();
    SurfaceRules::checkSize(surface.size);
    const int number = nextSurface++;
    addedSurfaces.emplace(number, surface);
    return number;
}

void NullDevice::resizeSurface(int surface, const Surface::Size& size) {
    rules.requireNoPass();
    const auto found = addedSurfaces.find(surface);
    Surface& added = SurfaceRules::require(found == addedSurfaces.end() ? nullptr : &found->second);
    SurfaceRules::checkSize(size);
    added.size = size;
}

void NullDevice::removeSurface(int surface) {
    rules.releaseSurface(surface);

    const auto found = addedSurfaces.find(surface);
    static_cast<void>(SurfaceRules::require(found == addedSurfaces.end() ? nullptr : &found->second));
    addedSurfaces.erase(found);
}

std::unique_ptr<Device::Readback> NullDevice::readImage(Image image, int width, int height, ReadbackLayout layout) {
    if (isLost()) {
        return MappedReadback::lostImage();
    }

    const ImageRules::Description& description = getImage(image);
    rules.readImage(image, description);
    ImageRules::checkReadback(description, width, height);
    useImage(image, 0, Accesses::of(Accesses::Kind::CopyRead));
    const std::size_t rowBytes = ImageInfo::getRowBytes(description.format, width);
    auto staging = std::make_unique<Staging>(rowBytes * static_cast<std::size_t>(height), rowBytes);
    return std::make_unique<MappedReadback>(std::move(staging), MappedReadback::Pixels{.format = description.format, .layout = layout, .width = width, .height = height});
}

std::unique_ptr<Device::Readback> NullDevice::readBuffer(Buffer buffer, std::size_t offset, std::size_t size) {
    if (isLost()) {
        return MappedReadback::lostBuffer();
    }

    const BufferRules::Description& description = getBuffer(buffer).description;
    rules.readBuffer(buffer, description);
    BufferRules::checkRead(description, offset, size);
    useBuffer(buffer, Accesses::of(Accesses::Kind::CopyRead));
    return std::make_unique<MappedReadback>(std::make_unique<Staging>(size, size), size);
}

Device::CaptureSupport NullDevice::getCaptureSupport() const {
    return capture.getSupport();
}

void NullDevice::setExtendedRange(bool value) noexcept {
    extendedRange = value;
}

void NullDevice::setDisplayP3(bool value) noexcept {
    displayP3 = value;
}

// The null device makes the swapchain of any range and any colors, since it shows nothing.
Device::DynamicRange NullDevice::getDynamicRange() const {
    return {.extended = extendedRange};
}

Device::Gamut NullDevice::getGamut() const {
    return {.displayP3 = displayP3};
}

void NullDevice::trim() {
    rules.requireNoPass();
    spare = 0;
    ++trims;
}

void NullDevice::beginCapture(const std::filesystem::path& path) {
    capture.begin(rules, path);
}

std::filesystem::path NullDevice::endCapture() {
    return capture.end(rules);
}

void NullDevice::Recorder::start(const std::filesystem::path& path) {
    document = path;
    document += ".capture";
    firstFrame = frame;
}

std::filesystem::path NullDevice::Recorder::finish() {
    captured.push_back(frame - firstFrame);
    return document;
}

} // namespace haylen::gpu
