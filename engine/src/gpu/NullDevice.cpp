#include "gpu/NullDevice.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

#include "gpu/ImageInfo.hpp"
#include "gpu/ImageRules.hpp"
#include "gpu/PipelineRules.hpp"
#include "gpu/ProgramSlots.hpp"
#include "gpu/SamplerRules.hpp"
#include "haylen/gpu/ContractError.hpp"

namespace haylen::gpu {

MappedReadback::Staging::Status NullDevice::Staging::map(MappedReadback::Mapping& mapping) {
    if (!std::exchange(started, true)) {
        return Status::Copying;
    }

    mapping = {.bytes = bytes, .rowPitch = rowPitch};
    return Status::Mapped;
}

Device::Capabilities NullDevice::getDefaultCapabilities() noexcept {
    Capabilities capabilities{.maxImageSize = kMaxImageSize, .maxArrayLayers = kMaxArrayLayers, .maxVolumeSize = kMaxVolumeSize, .maxCubeSize = kMaxImageSize, .independentBlend = false, .gpuTiming = false, .maxAnisotropy = kMaxAnisotropy, .maxLodBias = kMaxLodBias, .borderColors = true, .maxVertexStorageBuffers = static_cast<int>(kMaxStorageBuffers), .maxFragmentStorageBuffers = static_cast<int>(kMaxStorageBuffers), .maxStorageBufferSize = kMaxStorageBufferSize, .indirectBuffers = true, .maxUniformBlockSize = kMaxUniformBlockSize};
    capabilities.cubeArrays = true;
    capabilities.imageViews = true;
    capabilities.multisampledTextures = true;
    capabilities.depthLayers = true;
    capabilities.memorylessAttachments = true;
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
        support.compareFilter = depth;
        support.sampleCounts = compressed ? std::uint8_t{0} : kSampleCounts;
        support.sampledCounts = color ? static_cast<std::uint8_t>(kSampleCounts & ~1U) : std::uint8_t{0};
    }

    return capabilities;
}

void NullDevice::requireRoom(std::size_t used, int size, std::string_view message) {
    if (used >= static_cast<std::size_t>(size)) {
        throw std::runtime_error(std::vformat(message, std::make_format_args(size)));
    }
}

Device::Language NullDevice::getLanguage() const noexcept {
    return language;
}

Device::Api NullDevice::getApi() const noexcept {
    return api;
}

const Device::Capabilities& NullDevice::getCapabilities() const noexcept {
    return features;
}

std::string NullDevice::getAdapterName() const {
    return {};
}

std::optional<double> NullDevice::getGpuFrameSeconds() const noexcept {
    return std::nullopt;
}

void NullDevice::readPools(std::vector<Pool>& pools) const {
    pools.assign({
        {.name = "images", .used = static_cast<int>(images.size()), .size = kImagePoolSize},
        {.name = "buffers", .used = static_cast<int>(buffers.size()), .size = kBufferPoolSize},
        {.name = "samplers", .used = static_cast<int>(samplers.size()), .size = kSamplerPoolSize},
        {.name = "programs", .used = static_cast<int>(programs.size()), .size = kProgramPoolSize},
        {.name = "pipelines", .used = static_cast<int>(pipelines.size()), .size = kPipelinePoolSize},
    });
}

bool NullDevice::isLost() const noexcept {
    return lost;
}

Device::Buffer NullDevice::makeBuffer(const BufferDesc& desc) {
    const BufferRules::Description description = BufferRules::check(desc, features);
    requireRoom(buffers.size(), kBufferPoolSize, "The graphics device has no room for another buffer. At most {} baked sprite batches and draw buffers can exist at once.");
    const std::uint64_t id = nextId++;
    buffers.emplace(id, BufferState{.description = description});
    return {id};
}

Device::Image NullDevice::makeImage(const ImageDesc& desc) {
    const ImageRules::Description description = ImageRules::check(desc, features);
    requireRoom(images.size(), kImagePoolSize, "The graphics device has no room for another texture. At most {} textures and render targets can exist at once.");
    const std::uint64_t id = nextId++;
    images.emplace(id, description);
    return {id};
}

Device::Image NullDevice::makeView(const ViewDesc& desc) {
    const ImageRules::Description description = ImageRules::checkView(getImage(desc.image), desc, features);
    requireRoom(images.size(), kImagePoolSize, "The graphics device has no room for another texture. At most {} textures and render targets can exist at once.");
    const std::uint64_t id = nextId++;
    images.emplace(id, description);
    return {id};
}

Device::Sampler NullDevice::makeSampler(const SamplerDesc& desc) {
    const SamplerRules::Description description = SamplerRules::check(desc, features);
    requireRoom(samplers.size(), kSamplerPoolSize, "The graphics device has no room for another sampler. At most {} samplers can exist at once.");
    const std::uint64_t id = nextId++;
    SamplerState state{.desc = desc, .description = description};
    state.desc.label = {};
    samplers.emplace(id, state);
    return {id};
}

Device::Program NullDevice::makeProgram(const ProgramDesc& desc) {
    const ProgramSlots::Description slots = ProgramSlots::check(desc, features);
    ProgramRecord program{.blocks = {desc.blocks.begin(), desc.blocks.end()}, .storageBuffers = {desc.storageBuffers.begin(), desc.storageBuffers.end()}, .textures = {desc.textures.begin(), desc.textures.end()}, .samplers = {desc.samplers.begin(), desc.samplers.end()}, .vertexBytes = desc.vertex.bytecode.size(), .fragmentBytes = desc.fragment.bytecode.size(), .slots = slots};

    // SPIR-V comes as the words of a module, the language of a port as the bytes its shader tool wrote, and every other language as text.
    if (language == Language::Spirv && (desc.vertex.bytecode.empty() || desc.fragment.bytecode.empty() || desc.vertex.bytecode.size() % 4 != 0 || desc.fragment.bytecode.size() % 4 != 0)) {
        throw ContractError(ContractError::Rule::Program);
    }

    if (language == Language::Port && (desc.vertex.bytecode.empty() || desc.fragment.bytecode.empty())) {
        throw ContractError(ContractError::Rule::Program);
    }

    if (language != Language::None && language != Language::Spirv && language != Language::Port && (desc.vertex.source.empty() || desc.fragment.source.empty())) {
        throw ContractError(ContractError::Rule::Program);
    }

    requireRoom(programs.size(), kProgramPoolSize, "The graphics device has no room for another shader. At most {} shader programs can exist at once.");
    const std::uint64_t id = nextId++;
    programs.emplace(id, std::move(program));
    return {id};
}

Device::Pipeline NullDevice::makePipeline(const PipelineDesc& desc) {
    const auto program = programs.find(desc.program.id);
    if (program == programs.end()) {
        throw ContractError(ContractError::Rule::MissingObject);
    }

    const PipelineState state{.description = PipelineRules::check(desc, program->second.slots, features), .firstMask = desc.colors.empty() ? ColorMask::None : desc.colors.front().writeMask};

    requireRoom(pipelines.size(), kPipelinePoolSize, "The graphics device has no room for another pipeline. At most {} pipelines can exist at once.");
    const std::uint64_t id = nextId++;
    pipelines.emplace(id, state);
    return {id};
}

void NullDevice::prepareProgram(const ProgramDesc&, core::SerialQueue&) {
    ++preparedPrograms;
}

void NullDevice::destroy(Buffer buffer) noexcept {
    const auto found = buffers.find(buffer.id);
    if (found != buffers.end()) {
        spare += found->second.description.size;
        buffers.erase(found);
    }
}

// Destroying an image destroys its views with it, while a view holds no memory of its own.
void NullDevice::destroy(Image image) noexcept {
    const auto found = images.find(image.id);
    if (found == images.end()) {
        return;
    }

    const ImageRules::Description& desc = found->second;
    if (!desc.isView()) {
        spare += ImageInfo::getRegionBytes(desc.format, desc.width, desc.height) * static_cast<std::size_t>(desc.layers);
        std::erase_if(images, [image](const auto& entry) { return entry.second.viewed == image; });
    }

    images.erase(image.id);
}

void NullDevice::destroy(Sampler sampler) noexcept {
    samplers.erase(sampler.id);
}

void NullDevice::destroy(Program program) noexcept {
    programs.erase(program.id);
}

void NullDevice::destroy(Pipeline pipeline) noexcept {
    rules.destroy(pipeline);
    pipelines.erase(pipeline.id);
}

NullDevice::BufferState& NullDevice::getBuffer(Buffer buffer) {
    const auto found = buffers.find(buffer.id);
    if (found == buffers.end()) {
        throw ContractError(ContractError::Rule::MissingObject);
    }

    return found->second;
}

const NullDevice::BufferState& NullDevice::getBuffer(Buffer buffer) const {
    const auto found = buffers.find(buffer.id);
    if (found == buffers.end()) {
        throw ContractError(ContractError::Rule::MissingObject);
    }

    return found->second;
}

const ImageRules::Description* NullDevice::findImage(Image image) const noexcept {
    const auto found = images.find(image.id);
    return found == images.end() ? nullptr : &found->second;
}

const ImageRules::Description& NullDevice::getImage(Image image) const {
    const ImageRules::Description* description = findImage(image);
    if (description == nullptr) {
        throw ContractError(ContractError::Rule::MissingObject);
    }

    return *description;
}

void NullDevice::writeBuffer(Buffer buffer, std::size_t offset, std::span<const std::byte> data) {
    rules.requireNoPass(ContractError::Rule::BufferWrite);
    BufferState& state = getBuffer(buffer);
    BufferRules::checkWrite(state.description, offset, data.size());
    rules.writeBuffer(state.description.update);
    if (state.description.update != BufferUpdate::Dynamic) {
        writeStream(state, offset, data.size());
    }

    if (recordingWrites) {
        bufferWrites.push_back({.buffer = buffer, .offset = offset, .bytes = std::vector<std::byte>(data.begin(), data.end())});
    }

    ++currentFrame.bufferWrites;
}

// A frame writes each part of a stream buffer once, before any pass of the frame binds the buffer, so a device may place the writes of a frame where its draws read them.
void NullDevice::writeStream(BufferState& state, std::size_t offset, std::size_t size) {
    if (state.boundFrame == frame) {
        throw ContractError(ContractError::Rule::BufferWrite);
    }

    if (state.writtenFrame != frame) {
        state.writtenFrame = frame;
        state.written.clear();
    }

    const auto overlaps = [offset, end = offset + size](const WrittenRange& range) { return offset < range.offset + range.size && range.offset < end; };
    if (std::ranges::any_of(state.written, overlaps)) {
        throw ContractError(ContractError::Rule::BufferWrite);
    }

    state.written.push_back({.offset = offset, .size = size});
}

void NullDevice::copyBuffer(Buffer source, std::size_t sourceOffset, Buffer destination, std::size_t destinationOffset, std::size_t size) {
    rules.requireNoPass(ContractError::Rule::BufferWrite);
    BufferRules::checkCopy(source, getBuffer(source).description, sourceOffset, destination, getBuffer(destination).description, destinationOffset, size);
    rules.copyBuffer();
    ++currentFrame.bufferCopies;
}

void NullDevice::writeImages(std::span<const ImageWrite> writes) {
    rules.writeImages();

    std::size_t bytes = 0;
    for (const ImageWrite& write : writes) {
        ImageRules::checkWrite(getImage(write.image), write);
        ++currentFrame.imageWrites;
        currentFrame.imageWriteBytes += write.pixels.size();
        bytes += write.pixels.size();
    }

    ImageRules::checkDistinctWrites(writes);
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
    rules.requireNoPass(ContractError::Rule::Mipmaps);
    ImageRules::checkMipmaps(getImage(image), features);
    rules.generateMipmaps();
    ++currentFrame.mipmapGenerations;
}

void NullDevice::recordPass(bool swapchain, int surface, Load load, math::Color clear, std::size_t colors) {
    if (recordedPasses == currentFrame.passes.size()) {
        currentFrame.passes.emplace_back();
    }

    PassRecord& record = currentFrame.passes[recordedPasses++];
    record.swapchain = swapchain;
    record.surface = surface;
    record.load = load;
    record.clear = clear;
    record.colors = colors;
    record.masks.clear();
    record.draws = 0;
    record.instances = 0;
}

void NullDevice::beginPass(const PassDesc& desc) {
    const bool added = desc.surface == 0 || addedSurfaces.contains(desc.surface);
    const std::optional<int> samples = added ? std::optional<int>(surfaceSamples) : std::nullopt;
    (void)rules.beginPass(desc, features, samples, [this](Image image) { return findImage(image); });
    appliedScissor = {};
    appliedUniforms.clear();

    const bool firstColor = !desc.colors.empty();
    recordPass(desc.colors.empty() && !desc.depthStencil, desc.surface, firstColor ? desc.colors.front().load : desc.load, firstColor ? desc.colors.front().clear : desc.clear, desc.colors.size());
}

void NullDevice::applyViewport(const math::Rect& pixels) {
    rules.applyRectangle(pixels);
}

void NullDevice::applyScissor(const math::Rect& pixels) {
    rules.applyRectangle(pixels);
    appliedScissor = pixels;
}

void NullDevice::applyPipeline(Pipeline pipeline) {
    rules.requirePass();
    const auto found = pipelines.find(pipeline.id);
    if (found == pipelines.end()) {
        throw ContractError(ContractError::Rule::MissingObject);
    }

    rules.applyPipeline(pipeline, found->second.description);
    currentFrame.passes[recordedPasses - 1].masks.push_back(found->second.firstMask);
}

// A buffer that the bindings bind counts as bound in the frame, which no write of a stream buffer may follow.
void NullDevice::applyBindings(const Bindings& bindings) {
    const auto bindBuffer = [this](Buffer buffer) -> const BufferRules::Description* {
        const auto found = buffers.find(buffer.id);
        if (found == buffers.end()) {
            return nullptr;
        }

        found->second.boundFrame = frame;
        return &found->second.description;
    };
    const auto findSampler = [this](Sampler sampler) -> const SamplerRules::Description* {
        const auto found = samplers.find(sampler.id);
        return found == samplers.end() ? nullptr : &found->second.description;
    };
    rules.applyBindings(bindings, features, bindBuffer, [this](Image image) { return findImage(image); }, findSampler);
}

void NullDevice::applyUniforms(int slot, std::span<const std::byte> data) {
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

void NullDevice::applyStencilReference(std::uint8_t) {
    rules.requirePass();
}

void NullDevice::applyBlendColor(math::Color) {
    rules.requirePass();
}

void NullDevice::draw(int first, int count, int instances) {
    rules.draw(first, count, instances);
    PassRecord& record = currentFrame.passes[recordedPasses - 1];
    ++record.draws;
    record.instances += instances;

    if (recordingDraws) {
        draws.push_back({.scissor = appliedScissor, .uniforms = appliedUniforms});
    }
}

void NullDevice::endPass() {
    rules.endPass();
}

void NullDevice::pushDebugGroup(std::string_view name) {
    rules.pushDebugGroup(name);
}

void NullDevice::popDebugGroup() {
    rules.popDebugGroup();
}

void NullDevice::commit() {
    rules.commit();

    // The records of both frames keep their storage, so a frame that repeats the one before it allocates nothing.
    lastFrame.passes.resize(recordedPasses);

    for (std::size_t index = 0; index < recordedPasses; ++index) {
        const PassRecord& made = currentFrame.passes[index];
        presentedSinceWait = presentedSinceWait || made.swapchain;
        PassRecord& kept = lastFrame.passes[index];
        kept.swapchain = made.swapchain;
        kept.surface = made.surface;
        kept.load = made.load;
        kept.clear = made.clear;
        kept.colors = made.colors;
        kept.masks.assign(made.masks.begin(), made.masks.end());
        kept.draws = made.draws;
        kept.instances = made.instances;
    }

    lastFrame.imageWrites = std::exchange(currentFrame.imageWrites, 0);
    lastFrame.imageWriteBytes = std::exchange(currentFrame.imageWriteBytes, 0);
    lastFrame.bufferWrites = std::exchange(currentFrame.bufferWrites, 0);
    lastFrame.bufferCopies = std::exchange(currentFrame.bufferCopies, 0);
    lastFrame.mipmapGenerations = std::exchange(currentFrame.mipmapGenerations, 0);
    recordedPasses = 0;
    std::swap(lastBufferWrites, bufferWrites);
    bufferWrites.clear();
    std::swap(lastDraws, draws);
    draws.clear();
    ++frame;
}

bool NullDevice::paceWindow(int framesPerSecond, std::function<void()>) {
    rules.requireNoPass();

    if (framesPerSecond < 0) {
        throw ContractError(ContractError::Rule::Surface);
    }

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
    checkSize(size);
    surfaceSize = size;
}

void NullDevice::detachSurface() {
    rules.requireNoPass();

    if (!surfaceAttached) {
        throw ContractError(ContractError::Rule::Surface);
    }

    surfaceAttached = false;
}

// A window draws into a color image of the swapchain and its depth and stencil, which both take its samples.
void NullDevice::checkSurface(const Surface& surface) const {
    checkSize(surface.size);

    if (!ImageRules::takesSamples(features, PixelFormat::Rgba8, surface.sampleCount) || !ImageRules::takesSamples(features, PixelFormat::Depth24Stencil8, surface.sampleCount)) {
        throw ContractError(ContractError::Rule::Surface);
    }
}

// The platform hands the device only a drawable with an area, and a window shows its drawable at the size of the drawable or larger.
void NullDevice::checkSize(const Surface::Size& size) {
    if (!size.hasArea() || size.windowWidth < size.width || size.windowHeight < size.height) {
        throw ContractError(ContractError::Rule::Surface);
    }
}

void NullDevice::attachSurface(const Surface& surface) {
    rules.requireNoPass();

    if (surfaceAttached) {
        throw ContractError(ContractError::Rule::Surface);
    }

    checkSurface(surface);
    surfaceAttached = true;
    surfaceSize = surface.size;
    surfaceSamples = surface.sampleCount;
}

int NullDevice::addSurface(const Surface& surface) {
    rules.requireNoPass();
    checkSurface(surface);
    const int number = nextSurface++;
    addedSurfaces.emplace(number, surface);
    return number;
}

void NullDevice::resizeSurface(int surface, const Surface::Size& size) {
    rules.requireNoPass();
    const auto found = addedSurfaces.find(surface);
    if (found == addedSurfaces.end()) {
        throw ContractError(ContractError::Rule::Surface);
    }

    checkSize(size);
    found->second.size = size;
}

void NullDevice::removeSurface(int surface) {
    rules.requireNoPass();

    if (addedSurfaces.erase(surface) == 0) {
        throw ContractError(ContractError::Rule::Surface);
    }
}

std::unique_ptr<Device::Readback> NullDevice::readImage(Image image, int width, int height, ReadbackLayout layout) {
    rules.readImage();
    const ImageRules::Description& description = getImage(image);
    ImageRules::checkReadback(description, width, height);
    const std::size_t rowBytes = ImageInfo::getRowBytes(description.format, width);
    auto staging = std::make_unique<Staging>(rowBytes * static_cast<std::size_t>(height), rowBytes);
    return std::make_unique<MappedReadback>(std::move(staging), MappedReadback::Pixels{.format = description.format, .layout = layout, .width = width, .height = height});
}

std::unique_ptr<Device::Readback> NullDevice::readBuffer(Buffer buffer, std::size_t offset, std::size_t size) {
    rules.readBuffer();
    BufferRules::checkRead(getBuffer(buffer).description, offset, size);
    return std::make_unique<MappedReadback>(std::make_unique<Staging>(size, size), size);
}

Device::CaptureSupport NullDevice::getCaptureSupport() const {
    if (captureTool == CaptureTool::None) {
        return {.tool = CaptureTool::None, .missing = std::string(kMissingCaptureTool)};
    }

    return {.tool = captureTool, .missing = {}};
}

void NullDevice::trim() {
    rules.requireNoPass();
    spare = 0;
    ++trims;
}

void NullDevice::beginCapture(const std::filesystem::path& path) {
    rules.requireNoPass();

    if (captureTool == CaptureTool::None) {
        throw ContractError(ContractError::Rule::Capture);
    }

    rules.beginCapture();
    capturePath = path;
    captureFrame = frame;
}

std::filesystem::path NullDevice::endCapture() {
    rules.endCapture();
    capturedFrames.push_back(frame - captureFrame);
    std::filesystem::path written = *std::exchange(capturePath, std::nullopt);
    written += ".capture";
    return written;
}

} // namespace haylen::gpu
