#include "haylen/graphics/Device.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

#include "gpu/ImageInfo.hpp"
#include "graphics/BufferResource.hpp"
#include "graphics/DeviceState.hpp"
#include "graphics/RenderTargetResource.hpp"
#include "graphics/ShaderResource.hpp"
#include "graphics/StreamedTexture.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/core/FrameThread.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/TextureCompression.hpp"
#include "haylen/graphics/TextureDisplay.hpp"
#include "haylen/graphics/TextureImage.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics {

void Device::checkThread() {
    core::FrameThread::check(kOwnedObjects);
}

void Device::validateSize(int width, int height, int limit) {
    if (width <= 0 || height <= 0) {
        throw std::invalid_argument("Texture dimensions must be positive.");
    }

    if (width > limit || height > limit) {
        throw UnsupportedError("Texture dimensions exceed the device limit.");
    }
}

void Device::validateDistances(int width, int height, std::span<const std::uint16_t> distances, int limit) {
    validateSize(width, height, limit);

    if (distances.size() != static_cast<std::size_t>(width) * static_cast<std::size_t>(height)) {
        throw std::invalid_argument("The distances of a distance texture do not match its dimensions.");
    }
}

// The checks that the GPU device makes of a buffer as breaks of its contract, said here as what the app asked for.
void Device::validateBuffer(std::size_t size, bool data, const Buffer::Options& options) const {
    const Buffer::Usage& usage = options.usage;
    if (size == 0) {
        throw std::invalid_argument("A buffer needs a size of at least 1 byte.");
    }

    if (usage == Buffer::Usage{}) {
        throw std::invalid_argument("A buffer needs at least one usage: \"vertex\", \"index\", \"uniform\", \"storage\", \"indirect\", \"copySource\" or \"copyDestination\".");
    }

    const gpu::Device::Capabilities& capabilities = state->gpu->getCapabilities();
    const bool storage = capabilities.hasStorageBuffers() || capabilities.compute;
    if ((usage.storage && !storage) || (usage.indirect && !capabilities.indirectBuffers)) {
        throw UnsupportedError(std::format("The graphics API \"{}\" has no {} buffers.", getApiName(), usage.storage && !storage ? "storage" : "indirect"));
    }

    if (usage.storage && (size % 4 != 0 || size > capabilities.maxStorageBufferSize)) {
        throw std::invalid_argument(std::format("A storage buffer holds whole words of 4 bytes, at most the {} bytes that the graphics API \"{}\" reads, not {} bytes.", capabilities.maxStorageBufferSize, getApiName(), size));
    }

    validateBufferSize(size);

    if (usage.storage && options.update == Buffer::Update::Stream) {
        throw std::invalid_argument("A storage buffer keeps its contents across frames, so it is \"immutable\" or \"dynamic\", never \"stream\".");
    }

    if (usage.uniform && (usage.vertex || usage.index || usage.storage || usage.indirect)) {
        throw std::invalid_argument("A uniform buffer serves no other draw. Make a buffer of its own for the vertices, indices, storage or indirect arguments.");
    }

    if (usage.index && usage.vertex) {
        throw std::invalid_argument("An index buffer holds no vertices. Make a buffer of its own for the vertices.");
    }

    if (options.update == Buffer::Update::Immutable && (!data || usage.copyDestination)) {
        throw std::invalid_argument("An immutable buffer keeps the data it is made with, so it needs data and takes no \"copyDestination\" usage.");
    }

    if (options.update == Buffer::Update::Stream && (usage.copySource || usage.copyDestination)) {
        throw std::invalid_argument("A stream buffer holds new contents every frame, so it takes no \"copySource\" or \"copyDestination\" usage.");
    }
}

void Device::validateBufferSize(std::size_t size) const {
    const std::size_t most = state->gpu->getCapabilities().maxBufferSize;
    if (size > most) {
        throw UnsupportedError(std::format("A buffer of {} bytes is larger than the graphics API \"{}\" of this device makes, at most {} bytes.", size, getApiName(), most));
    }
}

// The sides multiply past the memory of any machine long before one of them reaches its own limit, so a filled texture checks its bytes before it makes a pixel.
void Device::validateFill(const TextureData& shape, math::Color fill) const {
    if (!isFilledWithColors(shape.format) && fill != math::Color::transparent()) {
        throw std::invalid_argument(std::format("A color fills a texture of the format \"rgba8\" or \"rgba8Srgb\", and one of the format \"{}\" starts with zeros. Leave the color out, or bring the pixels of the texture.", core::EnumNames<gpu::Device::PixelFormat>::name(shape.format)));
    }

    const std::uint64_t layers = static_cast<std::uint64_t>(DeviceState::getLayers(shape));
    const std::uint64_t rows = static_cast<std::uint64_t>(gpu::ImageInfo::getRowCount(shape.format, shape.height));
    const std::uint64_t bytes = static_cast<std::uint64_t>(gpu::ImageInfo::getRowBytes(shape.format, shape.width)) * rows * layers;
    const std::size_t most = state->gpu->getCapabilities().maxBufferSize;
    if (bytes > most) {
        throw UnsupportedError(std::format("A texture of {} by {} pixels with {} layers or slices needs {} bytes to fill with a color, more than the {} bytes that the graphics API \"{}\" of this device uploads at once.", shape.width, shape.height, layers, bytes, most, getApiName()));
    }
}

bool Device::isFilledWithColors(gpu::Device::PixelFormat format) noexcept {
    return format == gpu::Device::PixelFormat::Rgba8 || format == gpu::Device::PixelFormat::Rgba8Srgb;
}

void Device::validateRange(const Buffer& buffer, std::size_t offset, std::size_t size, std::string_view action, bool wholeWords) {
    if (!buffer.isValid()) {
        throw std::invalid_argument(std::format("To {} a buffer, it must be a valid buffer.", action));
    }

    if (size == 0 || offset > buffer.getSize() || size > buffer.getSize() - offset) {
        throw std::invalid_argument(std::format("To {} {} bytes at the offset {} of a buffer of {} bytes, the range must lie inside the buffer.", action, size, offset, buffer.getSize()));
    }

    if (offset % 4 != 0 || (wholeWords && size % 4 != 0)) {
        throw std::invalid_argument(std::format("To {} a buffer, the offset must be a multiple of 4 bytes, and the size too unless the buffer is a stream buffer, not {} and {}.", action, offset, size));
    }
}

Buffer Device::createBuffer(std::size_t size, const Buffer::Options& options) {
    validateBuffer(size, false, options);
    const std::vector<std::byte> zeros(size);
    return createBuffer(zeros, options);
}

Buffer Device::createBuffer(std::span<const std::byte> data, const Buffer::Options& options) {
    checkThread();
    validateBuffer(data.size(), true, options);
    auto resource = std::make_shared<BufferResource>();
    resource->buffer = state->makeBuffer({.data = data, .usage = options.usage, .update = options.update, .label = options.label}, options.keepContent);
    resource->size = data.size();
    resource->usage = options.usage;
    resource->update = options.update;
    resource->label = std::string(options.label);
    resource->keepContent = options.keepContent;
    resource->announcesLoss = options.announcesLoss;
    resource->tracked.setBytes(data.size());
    state->buffers.add(resource);
    return Buffer(std::move(resource));
}

void Device::writeBuffer(const Buffer& buffer, std::size_t offset, std::span<const std::byte> data) {
    checkThread();
    if (buffer.isValid() && buffer.getUpdate() == Buffer::Update::Immutable) {
        throw std::invalid_argument("An immutable buffer keeps the data it was made with. Make it dynamic or stream to write into it.");
    }

    // A stream buffer takes the bytes of a frame whatever their count, and a dynamic one whole words.
    const bool stream = buffer.isValid() && buffer.getUpdate() == Buffer::Update::Stream;
    validateRange(buffer, offset, data.size(), "write", !stream);
    state->work.addWrite(data.size());
    state->gpu->writeBuffer(buffer.getGpuBuffer(), offset, data);
    if (data.size() == buffer.getSize()) {
        buffer.getResource()->emptied = false;
    }
}

void Device::copyBuffer(const Buffer& source, std::size_t sourceOffset, const Buffer& destination, std::size_t destinationOffset, std::size_t size) {
    checkThread();
    validateRange(source, sourceOffset, size, "copy from", true);
    validateRange(destination, destinationOffset, size, "copy into", true);
    if (!source.getUsage().copySource || !destination.getUsage().copyDestination) {
        throw std::invalid_argument("A copy reads a buffer with the \"copySource\" usage and writes one with the \"copyDestination\" usage.");
    }

    if (source == destination) {
        throw std::invalid_argument("A copy moves bytes between two buffers. Copy through a buffer of its own to move bytes inside one buffer.");
    }

    state->work.addPass();
    state->gpu->copyBuffer(source.getGpuBuffer(), sourceOffset, destination.getGpuBuffer(), destinationOffset, size);
    if (size == destination.getSize()) {
        destination.getResource()->emptied = false;
    }
}

void Device::readBuffer(const Buffer& buffer, std::size_t offset, std::size_t size, BufferReadCallback done, core::Lifetime owner) {
    checkThread();
    done = owner.guard(std::move(done));
    validateRange(buffer, offset, size, "read", true);
    if (!buffer.getUsage().copySource) {
        throw std::invalid_argument("A read copies the bytes of a buffer, so the buffer needs the \"copySource\" usage.");
    }

    state->readbacks.readBuffer(buffer, offset, size, std::move(done));
}

Device::Device(std::unique_ptr<gpu::Device> device, core::JobSystem& jobs) : state(std::make_unique<DeviceState>(std::move(device), jobs)) {
    state->white = createTexture(Image(1, 1, math::Color::white()), {.filter = Texture::Filter::Nearest});
}

Device::~Device() {
    cancelCapture();
    state->white = {};
    state->whites = {};
    state->retained.clear();
    state->streams.clear();
    state->textureReads.clear();
    state->compressor.clear();
    state->compiling.clear();
    state->imageClears.clear();
    state->graveyard->collect(*state->gpu, state->objects);
    state->graveyard.reset();
}

void Device::follow(Follower follower, const core::Lifetime& owner) {
    if (follower.released) {
        state->released.connect(std::move(follower.released), {.owner = owner});
    }

    if (follower.restored) {
        state->restored.connect(std::move(follower.restored), {.owner = owner});
    }

    if (follower.refill) {
        state->refill.connect(std::move(follower.refill), {.owner = owner});
    }
}

// The lost device goes last, since its followers still let go of what they made on it, and the stand-in goes on from the handles that everything made until then has.
std::vector<std::exception_ptr> Device::releaseGpu(std::unique_ptr<gpu::Device> standIn) {
    state->lostApi = state->gpu->getApi();
    state->lostAdapter = state->gpu->getAdapterName();
    state->lostCapabilities = state->gpu->getCapabilities();
    std::vector<std::exception_ptr> failures = releaseObjects(*standIn);
    state->lastSlot = std::max(state->lastSlot, state->gpu->getLastSlot());
    standIn->continueHandles(++state->losses, state->lastSlot);
    state->samplers.leave(*standIn);
    state->gpu.replace(std::move(standIn));
    return failures;
}

// The callbacks of the reads run while the lost device still answers, and what waits for it, such as a program that prepares, ends before it goes.
std::vector<std::exception_ptr> Device::releaseObjects(gpu::Device& standIn) {
    core::FailureList failures;
    failures.attempt([this] { state->capture.fail(*state->gpu, std::string(kLostCapture)); });
    for (std::exception_ptr& failure : state->released.emitCollecting(standIn)) {
        failures.add(std::move(failure));
    }

    state->compressor.failAll(std::string(kLostCompression), failures);
    state->textureReads.failAll(std::string(kLostRead), failures);
    state->readbacks.failAll(std::string(kLostRead), failures);
    state->streams.clear();
    state->retained.clear();
    state->nativeScopeOpen = false;
    failures.add(state->preparations.drain());
    for (std::exception_ptr& failure : state->pipelineCompiles.drain()) {
        failures.add(std::move(failure));
    }

    failures.add(state->pipelineWrites.drain());
    state->graveyard->collect(*state->gpu, state->objects);
    return failures.take();
}

bool Device::canRestore(const gpu::Device& replacement) const {
    return replacement.getApi() == state->lostApi && replacement.getAdapterName() == state->lostAdapter && replacement.getCapabilities() == state->lostCapabilities;
}

void Device::restore(std::unique_ptr<gpu::Device> replacement) {
    state->gpu.replace(std::move(replacement));
    restoreObjects();
}

// Every object of the lost device comes back before the engine makes a new one, whose handle could otherwise take the place of an object that still waits.
void Device::restoreObjects() {
    gpu::Device& gpu = *state->gpu;
    gpu.continueHandles(++state->losses, 0);
    state->samplers.restore(gpu);
    state->objects.restoreResources(gpu);
    // A stream buffer holds nothing past the frame that wrote it, so it never counts as empty.
    state->buffers.forEach([](BufferResource& buffer) { buffer.emptied = buffer.update == Buffer::Update::Dynamic || (buffer.update == Buffer::Update::Immutable && !buffer.keepContent); });
    std::unordered_set<std::uint64_t> programs;
    state->shaders.forEach([&](ShaderResource& shader) { shader.restore(gpu, state->preparations, programs); });
    state->objects.restorePipelines(gpu, programs);
    state->restored.emitToAll(gpu);
    state->restoreTextures();
    state->streaming.restore(*this);
    state->imageClears.restore();
    gpu.setPassTiming(state->passTiming);
    state->keptSpare = 0;
    state->sinceSpare.reset();
    state->sinceTrim = kTrimDelay;
    state->pipelinesCompiled = 0;
    state->pipelinesWritten = 0;
}

std::vector<std::exception_ptr> Device::refill() {
    core::FailureList failures;
    state->contents.forEach([this, &failures](Content& content) { failures.attempt([this, &content] { content.write(*this); }); });
    for (std::exception_ptr& failure : state->refill.emitCollecting()) {
        failures.add(std::move(failure));
    }

    return failures.take();
}

void Device::follow(const std::shared_ptr<Content>& content) {
    state->contents.add(content);
}

ContentCopy Device::copyContent(std::span<const std::span<const std::byte>> parts) const {
    return ContentCopy(parts, state->jobs);
}

// The levels of a streamed texture come back through its streaming.
void Device::restoreTexture(const Texture& live, const Texture& made) {
    if (live.getResource()->streamed) {
        return;
    }

    takeImage(live.getResource(), *made.getResource());
}

void Device::restoreBuffer(const Buffer& live, const Buffer& made) {
    if (live.getSize() != made.getSize()) {
        throw std::invalid_argument("The bytes that bring a buffer back take the size of the buffer.");
    }

    BufferResource& resource = *live.getResource();
    resource.buffer = std::move(made.getResource()->buffer);
    resource.emptied = false;
}

void Device::noteWritten(const gpu::Device::PassDesc& pass) {
    for (const gpu::Device::ColorAttachment& color : pass.colors) {
        state->noteWritten(color.image);
        state->noteWritten(color.resolve);
    }

    if (pass.depthStencil) {
        state->noteWritten(pass.depthStencil->image);
        state->noteWritten(pass.depthStencil->resolve);
    }
}

void Device::noteWritten(const Texture& texture) {
    state->noteWritten(texture.getResource()->getViewed().getImage());
}

std::uint64_t Device::getLastWrite(const Texture& texture) const noexcept {
    return state->objects.getLastWrite(texture.getResource()->getViewed().getImage());
}

Device::GraphicsRestored Device::describeRestored() const {
    GraphicsRestored described;
    std::unordered_set<const TextureResource*> targets;
    for (std::shared_ptr<RenderTargetResource>& target : state->renderTargets.getObjects()) {
        bool emptied = false;
        for (const Texture& texture : target->textures) {
            targets.insert(texture.getResource().get());
            emptied = emptied || texture.getResource()->emptied;
        }

        if (target->depthTexture.isValid()) {
            targets.insert(target->depthTexture.getResource().get());
            emptied = emptied || target->depthTexture.getResource()->emptied;
        }

        if (emptied && target->options.announcesLoss) {
            described.renderTargets.push_back(RenderTarget(std::move(target)));
        }
    }

    for (std::shared_ptr<TextureResource>& texture : state->textures.getObjects()) {
        if (texture->emptied && texture->options.announcesLoss && !targets.contains(texture.get())) {
            described.textures.push_back(Texture(std::move(texture)));
        }
    }

    for (std::shared_ptr<BufferResource>& buffer : state->buffers.getObjects()) {
        if (buffer->emptied && buffer->announcesLoss) {
            described.buffers.push_back(Buffer(std::move(buffer)));
        }
    }

    return described;
}

gpu::Device& Device::getGpu() noexcept {
    return *state->gpu;
}

gpu::Device::NativeScope Device::beginNativeScope(std::span<const gpu::Device::NativeUse> uses) {
    const gpu::Device::NativeScope scope = state->gpu->beginNativeScope(uses);
    state->nativeUses.assign(uses.begin(), uses.end());
    state->nativeScopeOpen = true;
    return scope;
}

void Device::endNativeScope(std::span<const gpu::Device::NativeUse> left) {
    state->gpu->endNativeScope(left);
    state->nativeScopeOpen = false;
}

void Device::closeNativeScope() {
    if (std::exchange(state->nativeScopeOpen, false)) {
        state->gpu->endNativeScope(state->nativeUses);
    }
}

void Device::leaveOut(std::string_view feature) {
    if (!leavesOut(feature)) {
        state->leftOut.emplace_back(feature);
    }
}

bool Device::leavesOut(std::string_view feature) const noexcept {
    return std::ranges::find(state->leftOut, feature) != state->leftOut.end();
}

core::SerialQueue& Device::getPreparations() noexcept {
    return state->preparations;
}

void Device::setPipelineMemory(std::uint64_t memory) {
    state->pipelineCompiles.setCount(PipelineQueues::countAtOnce(memory, state->jobs.getWorkerCount()));
    state->pipelineLimit = static_cast<std::size_t>((memory == 0 ? kUsualMemory : memory) / kPipelineShare / kPipelineBytes);
}

core::SerialQueue& Device::getPipelineQueue() noexcept {
    return state->pipelineCompiles.getNext();
}

void Device::prepareDecoded(const std::shared_ptr<ShaderResource>& shader, std::string program, core::TaskHandle decode) {
    const bool kept = std::ranges::any_of(state->preparing, [&](const DeviceState::Preparation& preparation) { return preparation.program == program && preparation.shader.lock() == shader; });
    if (!kept) {
        state->preparing.push_back({.shader = shader, .program = std::move(program), .decode = std::move(decode), .version = shader->version});
    }
}

// A shader whose contents changed or whose last handle went since its decode started has nothing left to prepare, and a decode that failed reaches the draw that needs the program.
void Device::processPreparations() {
    // clang-format off
    std::erase_if(state->preparing, [this](const DeviceState::Preparation& preparation) {
        if (!preparation.decode.isDone()) {
            return false;
        }

        const std::shared_ptr<ShaderResource> shader = preparation.shader.lock();
        if (shader && shader->version == preparation.version && !shader->compiled.contains(preparation.program)) {
            const auto found = shader->decodes.find(preparation.program);
            if (found != shader->decodes.end() && found->second.task.isDone() && !found->second.outcome->failure) {
                shader->prepare(*state->gpu, state->preparations, preparation.program);
            }
        }

        return true;
    });
    // clang-format on
}

void Device::followCompile(const ComputeProgram& program) {
    if (std::ranges::find(state->compiling, program) == state->compiling.end()) {
        state->compiling.push_back(program);
    }
}

bool Device::advanceCompiles() {
    const bool followed = !state->compiling.empty();
    // clang-format off
    std::erase_if(state->compiling, [this](const ComputeProgram& program) {
        try {
            return program.advance(*this);
        } catch (const std::exception&) {
            // The program keeps its failure, which whoever asks for it next receives.
            return true;
        }
    });
    // clang-format on
    return followed;
}

Texture::Filter Device::getDefaultFilter() const noexcept {
    return state->defaultFilter;
}

void Device::setDefaultFilter(Texture::Filter value) {
    checkThread();
    state->defaultFilter = value;
}

Texture::Options Device::settleFilter(Texture::Options options, gpu::Device::PixelFormat format) const noexcept {
    if (!options.filter) {
        const bool blends = !gpu::ImageInfo::holdsWholeFloats(format) && state->gpu->getCapabilities().getFormat(format).filter;
        options.filter = blends ? state->defaultFilter : Texture::Filter::Nearest;
    }

    return options;
}

// An image of Display P3 reaches the GPU as the half floats of a prepared image, which this converts on the frame thread.
Texture Device::createTexture(const Image& image, Texture::Options options) {
    checkThread();
    options = settleFilter(options);
    if (options.colorSpace == Texture::ColorSpace::DisplayP3) {
        return createTexture(TextureImage::prepare(image, options), options);
    }

    validateSize(image.getWidth(), image.getHeight(), getMaxTextureSize());
    options.mipmaps = options.hasMipmaps();
    state->samplers.check(options);
    DeviceState::settleColorSpace(options, gpu::Device::PixelFormat::Rgba8);

    auto resource = std::make_shared<TextureResource>();
    std::size_t bytes = 0;
    resource->image = state->createTextureImage(image, options, bytes, resource->mipLevels);
    resource->tracked.setBytes(bytes);
    resource->sampler = state->samplers.share(options);
    resource->width = image.getWidth();
    resource->height = image.getHeight();
    state->addTexture(resource);
    resource->options = options;
    return Texture(std::move(resource));
}

// A texture takes the levels of its data from the largest down, and keeps only the first one when it keeps no mipmaps. A texture that brings its first level alone and keeps mipmaps takes them from the GPU, which generates them from that level once it reached the image.
// A texture whose one level is its whole chain of mipmaps, such as one of a single pixel, needs no levels from the GPU.
Texture Device::createTexture(const TextureData& data, Texture::Options options) {
    checkThread();
    options = settleFilter(options, data.format);
    validateData(data, options);
    const gpu::Device::ImageDesc shape{.type = data.type, .width = data.width, .height = data.height, .layers = DeviceState::getLayers(data), .format = data.format};
    if (options.mipmaps.value_or(false) && data.levels.size() == 1 && gpu::ImageInfo::getMaxMipLevels(shape) > 1) {
        return state->createStagedTexture(data, options, false);
    }

    options.mipmaps = options.mipmaps.value_or(data.levels.size() > 1);
    state->samplers.check(options);
    DeviceState::settleColorSpace(options, data.format);
    const std::span<const std::span<const std::byte>> levels = *options.mipmaps ? data.levels : data.levels.first(1);

    std::size_t bytes = 0;
    for (const std::span<const std::byte> level : levels) {
        bytes += level.size();
    }

    auto resource = std::make_shared<TextureResource>();
    const int layers = DeviceState::getLayers(data);
    resource->image = state->makeImage({.type = data.type, .width = data.width, .height = data.height, .layers = layers, .mipLevels = static_cast<int>(levels.size()), .format = data.format, .kind = gpu::Device::ImageKind::Texture, .levels = levels, .label = "haylen-texture"}, options.keepContent);
    resource->tracked.setBytes(bytes);
    resource->sampler = state->samplers.share(options);
    resource->width = data.width;
    resource->height = data.height;
    state->addTexture(resource);
    resource->options = options;
    state->setFormat(*resource, data.format);
    resource->type = data.type;
    resource->layers = layers;
    resource->mipLevels = static_cast<int>(levels.size());
    return Texture(std::move(resource));
}

Texture Device::createTexture(const TextureImage& image, Texture::Options options) {
    Texture texture = makeTexture(image, options);
    texture.getResource()->opaque = image.isOpaque();
    return texture;
}

// The half floats of a prepared image hold the colors of sRGB of an image of Display P3 or the linear light of an image of high dynamic range, with every mip level they were prepared with, and the levels of a KTX2 file hold its kind of texture in its format, whose color space the options may name.
// The device chose the format of a KTX2 file, so a file of one level in a format whose mipmaps the GPU does not generate, as no GPU does for compressed blocks, draws with that level alone, which anisotropic filtering has no levels to choose from.
Texture Device::makeTexture(const TextureImage& image, Texture::Options options) {
    options = settleFilter(options, image.getFormat());
    if (image.getFormat() == gpu::Device::PixelFormat::Rgba8 && image.getFileLevels().empty()) {
        return createTexture(image.getImage(), options);
    }

    if (!image.getFileLevels().empty()) {
        std::vector<std::span<const std::byte>> levels;
        levels.reserve(image.getFileLevels().size());
        for (const std::vector<std::byte>& level : image.getFileLevels()) {
            levels.emplace_back(level);
        }

        if (image.getFileLevels().size() == 1 && !state->gpu->getCapabilities().getFormat(image.getFormat()).mipmaps) {
            options.mipmaps = false;
            options.anisotropy = 1;
        }

        options.colorSpace = options.colorSpace.value_or(image.getColorSpace());
        Texture texture = createTexture(TextureData{.type = image.getType(), .width = image.getWidth(), .height = image.getHeight(), .layers = image.getLayers(), .depth = image.getDepth(), .format = image.getFormat(), .levels = levels}, options);
        if (image.getStream() != nullptr) {
            state->streaming.add(StreamedTexture::begin(texture.getResource(), image.getStream()));
        }

        return texture;
    }

    std::vector<std::span<const std::byte>> levels;
    levels.reserve(image.getHalfLevels().size());
    for (const std::vector<std::uint16_t>& level : image.getHalfLevels()) {
        levels.push_back(std::as_bytes(std::span(level)));
    }

    options.mipmaps = options.hasMipmaps();
    options.colorSpace = image.getColorSpace();
    return createTexture(TextureData{.width = image.getWidth(), .height = image.getHeight(), .format = gpu::Device::PixelFormat::Rgba16Float, .levels = levels}, options);
}

Texture Device::createTexture(const TextureData& shape, math::Color fill, Texture::Options options) {
    validateShape(shape);
    validateFill(shape, fill);
    const std::vector<std::uint8_t> pixels = fillLayers(shape, fill);
    const std::array<std::span<const std::byte>, 1> levels{std::as_bytes(std::span(pixels))};
    TextureData data = shape;
    data.levels = levels;
    options = settleFilter(options, shape.format);
    options.mipmaps = options.mipmaps.value_or(options.hasMipmaps() && state->gpu->getCapabilities().getFormat(shape.format).mipmaps);
    return createTexture(data, options);
}

Texture Device::createDynamicTexture(const TextureData& shape, math::Color fill, Texture::Options options) {
    validateShape(shape);
    validateFill(shape, fill);
    const std::vector<std::uint8_t> pixels = fillLayers(shape, fill);
    const std::array<std::span<const std::byte>, 1> levels{std::as_bytes(std::span(pixels))};
    TextureData data = shape;
    data.levels = levels;
    return createDynamicTexture(data, options);
}

// Every pixel of every layer of the first level takes the color in a format of four bytes of color, and zeros in any other one.
std::vector<std::uint8_t> Device::fillLayers(const TextureData& shape, math::Color fill) {
    const auto layers = static_cast<std::size_t>(DeviceState::getLayers(shape));
    if (!isFilledWithColors(shape.format)) {
        return std::vector<std::uint8_t>(gpu::ImageInfo::getRegionBytes(shape.format, shape.width, shape.height) * layers);
    }

    const Image layer(shape.width, shape.height, fill);
    const std::span<const std::uint8_t> one = layer.getPixels();
    std::vector<std::uint8_t> pixels;
    pixels.reserve(one.size() * layers);
    for (std::size_t index = 0; index < layers; ++index) {
        pixels.insert(pixels.end(), one.begin(), one.end());
    }

    return pixels;
}

Texture Device::createDynamicTexture(const TextureData& data, Texture::Options options) {
    checkThread();
    options = settleFilter(options, data.format);
    validateData(data, options);
    if (data.levels.size() != 1) {
        throw std::invalid_argument("A dynamic texture takes the pixels of its first level alone, and the GPU generates the others when it keeps mipmaps.");
    }

    if (gpu::ImageInfo::isCompressed(data.format)) {
        throw std::invalid_argument(std::format("A dynamic texture changes its pixels, which the blocks of the format \"{}\" do not.", core::EnumNames<gpu::Device::PixelFormat>::name(data.format)));
    }

    return state->createStagedTexture(data, options, true);
}

// A storage texture keeps the full chain of its mip levels when it asks for mipmaps, since each dispatch writes one level, and its values are linear unless its format decodes sRGB.
Texture Device::createStorageTexture(const TextureData& shape, Texture::Options options) {
    checkThread();
    options = settleFilter(options, shape.format);
    validateStorage(shape, options);
    const bool mipmaps = options.mipmaps.value_or(false);
    options.mipmaps = mipmaps;
    state->samplers.check(options);
    DeviceState::settleColorSpace(options, shape.format);

    const int layers = DeviceState::getLayers(shape);
    const gpu::Device::ImageDesc desc{.type = shape.type, .width = shape.width, .height = shape.height, .layers = layers, .format = shape.format, .kind = gpu::Device::ImageKind::Storage, .label = "haylen-storage-texture"};
    const int mipLevels = mipmaps ? gpu::ImageInfo::getMaxMipLevels(desc) : 1;
    gpu::Device::ImageDesc made = desc;
    made.mipLevels = mipLevels;

    std::size_t bytes = 0;
    for (int level = 0; level < mipLevels; ++level) {
        bytes += gpu::ImageInfo::getLevelBytes(desc, level);
    }

    auto resource = std::make_shared<TextureResource>();
    resource->image = state->makeImage(made);
    resource->tracked.setBytes(bytes);
    resource->sampler = state->samplers.share(options);
    resource->width = shape.width;
    resource->height = shape.height;
    state->addTexture(resource);
    resource->options = options;
    state->setFormat(*resource, shape.format);
    resource->type = shape.type;
    resource->layers = layers;
    resource->mipLevels = mipLevels;
    resource->target = true;
    resource->storage = true;
    return Texture(std::move(resource));
}

void Device::validateStorage(const TextureData& shape, Texture::Options options) const {
    const gpu::Device::Capabilities& capabilities = state->gpu->getCapabilities();
    if (!capabilities.compute) {
        throw UnsupportedError(std::format("The graphics API \"{}\" of this device runs no compute programs, so it makes no storage textures. Check \"compute\" of \"graphics.capabilities()\" before making one.", getApiName()));
    }

    const bool writable = shape.type == gpu::Device::TextureType::Flat || shape.type == gpu::Device::TextureType::Array || shape.type == gpu::Device::TextureType::Volume;
    if (!writable) {
        throw std::invalid_argument(std::format("A storage texture is of the kind \"flat\", \"array\" or \"volume\", not \"{}\".", Texture::typeName(shape.type)));
    }

    if (!shape.levels.empty()) {
        throw std::invalid_argument("A storage texture takes no pixels, since dispatches of compute programs write them.");
    }

    validateShape(shape);
    const std::string_view format = core::EnumNames<gpu::Device::PixelFormat>::name(shape.format);
    const gpu::Device::FormatSupport& support = capabilities.getFormat(shape.format);
    if (!support.storage) {
        throw UnsupportedError(std::format("The graphics API \"{}\" of this device writes no storage texture of the format \"{}\". Check \"storage\" of \"graphics.formatSupport()\" before making one.", getApiName(), format));
    }

    validateSampling(shape.format, options);
}

// A format that the device samples only without filtering takes options whose lookups read one pixel.
void Device::validateSampling(gpu::Device::PixelFormat format, Texture::Options options) const {
    const std::string_view name = core::EnumNames<gpu::Device::PixelFormat>::name(format);
    const gpu::Device::FormatSupport& support = state->gpu->getCapabilities().getFormat(format);
    if (!support.sample) {
        throw UnsupportedError(std::format("The graphics API \"{}\" of this device samples no texture of the format \"{}\". Make the texture in a format that the device samples, as its format support tells.", getApiName(), name));
    }

    if (!support.filter && options.filters()) {
        throw UnsupportedError(std::format("The graphics API \"{}\" of this device samples the format \"{}\" only without filtering. Give the texture the filter \"nearest\", also for \"minFilter\" and \"mipFilter\", or make it in a format that the device filters, as its format support tells.", getApiName(), name));
    }
}

// A view shows its range of the image of its texture with the sampler of that texture, at the size of its first mip level.
Texture Device::createView(const Texture& texture, const TextureView& view) {
    checkThread();
    validateView(texture, view);
    const std::shared_ptr<TextureResource>& viewed = texture.getResource();
    const bool volume = view.type == gpu::Device::TextureType::Volume;
    auto resource = std::make_shared<TextureResource>();
    resource->asked = {.type = view.type, .baseMipLevel = view.mipLevel, .mipLevels = view.mipLevels, .baseLayer = view.layer, .layers = view.layers, .label = "haylen-texture-view"};
    resource->image = state->makeView(getShownRange(resource->asked, *viewed));
    resource->sampler = viewed->sampler;
    resource->width = std::max(1, viewed->width >> view.mipLevel);
    resource->height = std::max(1, viewed->height >> view.mipLevel);
    state->addTexture(resource);
    resource->options = viewed->options;
    state->setFormat(*resource, viewed->format);
    resource->type = view.type;
    resource->layers = volume ? std::max(1, viewed->layers >> view.mipLevel) : view.layers;
    resource->mipLevels = view.mipLevels;
    resource->label = viewed->label;
    resource->baseMipLevel = view.mipLevel;
    resource->viewed = viewed;
    state->views.add(resource);
    return Texture(std::move(resource));
}

// A view keeps the type of its texture, or shows faces of a cube or a cube array as an array, within the mip levels and layers that the texture holds.
void Device::validateView(const Texture& texture, const TextureView& view) const {
    if (!state->gpu->getCapabilities().imageViews) {
        throw UnsupportedError(std::format("The graphics API \"{}\" of this device makes no views of textures. Check \"imageViews\" of \"graphics.capabilities()\" before making one.", getApiName()));
    }

    const std::shared_ptr<TextureResource>& viewed = texture.getResource();
    if (viewed == nullptr || viewed->viewed != nullptr) {
        throw std::invalid_argument("A view shows a range of a texture, not of another view.");
    }

    if (viewed->isSimulated()) {
        throw std::invalid_argument("The texture of a state of a simulation has no views, since each step shows another image in it. Sample the texture itself.");
    }

    if (viewed->streamed) {
        throw std::invalid_argument("A texture that streams its levels has no views, since its image changes with the levels that it holds. Load it without \"stream\" to make views of it.");
    }

    const gpu::Device::TextureType type = viewed->type;
    const bool faces = view.type == gpu::Device::TextureType::Array && (type == gpu::Device::TextureType::Cube || type == gpu::Device::TextureType::CubeArray);
    if (view.type != type && !faces) {
        throw std::invalid_argument(std::format("A texture of the kind \"{}\" has no view of the kind \"{}\".", Texture::typeName(type), Texture::typeName(view.type)));
    }

    if (view.mipLevel < 0 || view.mipLevels < 1 || view.mipLevel + view.mipLevels > viewed->mipLevels) {
        throw std::invalid_argument(std::format("The mip levels of a view lie within the {} mip levels of its texture, which {} levels from the level {} do not.", viewed->mipLevels, view.mipLevels, view.mipLevel));
    }

    switch (view.type) {
    case gpu::Device::TextureType::Flat:
    case gpu::Device::TextureType::Volume:
        if (view.layer != 0 || view.layers != 1) {
            throw std::invalid_argument(std::format("A view of the kind \"{}\" shows the whole texture, so its layer is 0 and it has 1 layer.", Texture::typeName(view.type)));
        }

        break;
    case gpu::Device::TextureType::Cube:
        if (view.layer != 0 || view.layers != 6) {
            throw std::invalid_argument("A view of the kind \"cube\" shows the 6 faces of its cube, from the layer 0.");
        }

        break;
    case gpu::Device::TextureType::Array:
    case gpu::Device::TextureType::CubeArray:
        if (view.layer < 0 || view.layers < 1 || view.layer + view.layers > viewed->layers) {
            throw std::invalid_argument(std::format("The layers of a view lie within the {} layers of its texture, which {} layers from the layer {} do not.", viewed->layers, view.layers, view.layer));
        }

        if (view.type == gpu::Device::TextureType::CubeArray && (view.layer % 6 != 0 || view.layers % 6 != 0)) {
            throw std::invalid_argument("A view of the kind \"cubeArray\" shows whole cubes, 6 layers for each, from a layer that is a multiple of 6.");
        }

        break;
    }
}

// The data of a texture fits the device before any of it reaches the GPU: a type and a size that the device takes, a color format that the device samples, with the filters that the options ask for, sides of whole blocks, no compressed volume, a level of the right size for each mip level it brings, and a format whose mipmaps the GPU generates when it brings its first level alone and keeps mipmaps.
void Device::validateData(const TextureData& data, Texture::Options options) const {
    validateShape(data);
    const std::string_view format = core::EnumNames<gpu::Device::PixelFormat>::name(data.format);
    if (gpu::ImageInfo::isDepth(data.format)) {
        throw std::invalid_argument(std::format("The format \"{}\" belongs to depth attachments, so no texture is made in it.", format));
    }

    validateSampling(data.format, options);
    const gpu::ImageInfo::Block block = gpu::ImageInfo::getBlock(data.format);
    if (data.width % block.width != 0 || data.height % block.height != 0) {
        throw std::invalid_argument(std::format("A texture of the format \"{}\" has sides of whole blocks of {} by {} pixels, which {} by {} pixels are not.", format, block.width, block.height, data.width, data.height));
    }

    if (data.type == gpu::Device::TextureType::Volume && gpu::ImageInfo::isCompressed(data.format)) {
        throw std::invalid_argument(std::format("A texture of the kind \"volume\" holds no blocks of the format \"{}\", since compressed formats hold flat blocks.", format));
    }

    const gpu::Device::ImageDesc shape{.type = data.type, .width = data.width, .height = data.height, .layers = DeviceState::getLayers(data), .format = data.format};
    const int most = gpu::ImageInfo::getMaxMipLevels(shape);
    if (data.levels.empty() || static_cast<int>(data.levels.size()) > most) {
        throw std::invalid_argument(std::format("A texture of {} by {} pixels brings from 1 to {} levels, not {}.", data.width, data.height, most, data.levels.size()));
    }

    if (options.mipmaps.value_or(false) && data.levels.size() == 1 && most > 1 && !state->gpu->getCapabilities().getFormat(data.format).mipmaps) {
        throw UnsupportedError(std::format("The graphics API \"{}\" of this device generates no mipmaps of the format \"{}\", so a texture of it brings each of its levels.", getApiName(), format));
    }

    for (std::size_t level = 0; level < data.levels.size(); ++level) {
        const std::size_t expected = gpu::ImageInfo::getLevelBytes(shape, static_cast<int>(level));
        if (data.levels[level].size() != expected) {
            throw std::invalid_argument(std::format("The mip level {} of a texture of {} by {} pixels of the format \"{}\" holds {} bytes, and it needs {}.", level, data.width, data.height, format, data.levels[level].size(), expected));
        }
    }
}

// A texture has the sides, the layers and the slices that its type takes within the limits of the device.
void Device::validateShape(const TextureData& data) const {
    const gpu::Device::Capabilities& capabilities = state->gpu->getCapabilities();
    const std::string_view kind = Texture::typeName(data.type);
    if (data.type != gpu::Device::TextureType::Volume && data.depth != 1) {
        throw std::invalid_argument(std::format("Only a texture of the kind \"volume\" has a depth, and one of the kind \"{}\" has none.", kind));
    }

    const bool single = data.type == gpu::Device::TextureType::Flat || data.type == gpu::Device::TextureType::Volume;
    if (single && data.layers != 1) {
        throw std::invalid_argument(std::format("A texture of the kind \"{}\" has 1 layer, not {}.", kind, data.layers));
    }

    const bool cube = data.type == gpu::Device::TextureType::Cube || data.type == gpu::Device::TextureType::CubeArray;
    if (cube && data.width != data.height) {
        throw std::invalid_argument(std::format("A texture of the kind \"{}\" has square faces, which {} by {} pixels are not.", kind, data.width, data.height));
    }

    switch (data.type) {
    case gpu::Device::TextureType::Flat:
        validateSize(data.width, data.height, capabilities.maxTextureSize);
        break;
    case gpu::Device::TextureType::Array:
        validateSize(data.width, data.height, capabilities.maxTextureSize);
        if (data.layers < 1 || data.layers > capabilities.maxArrayLayers) {
            throw UnsupportedError(std::format("A texture of the kind \"array\" has from 1 to {} layers on this device, not {}.", capabilities.maxArrayLayers, data.layers));
        }

        break;
    case gpu::Device::TextureType::Volume:
        validateSize(data.width, data.height, capabilities.maxVolumeSize);
        if (data.depth < 1 || data.depth > capabilities.maxVolumeSize) {
            throw UnsupportedError(std::format("A texture of the kind \"volume\" has from 1 to {} slices on this device, not {}.", capabilities.maxVolumeSize, data.depth));
        }

        break;
    case gpu::Device::TextureType::Cube:
        validateSize(data.width, data.height, capabilities.maxCubeSize);
        if (data.layers != 6) {
            throw std::invalid_argument(std::format("A texture of the kind \"cube\" has 6 layers, one for each face, not {}.", data.layers));
        }

        break;
    case gpu::Device::TextureType::CubeArray:
        if (!capabilities.cubeArrays) {
            throw UnsupportedError(std::format("The graphics API \"{}\" of this device has no textures of the kind \"cubeArray\". Check \"cubeArrays\" of \"graphics.capabilities()\" before making one.", getApiName()));
        }

        validateSize(data.width, data.height, capabilities.maxCubeSize);
        if (data.layers < 6 || data.layers % 6 != 0 || data.layers > capabilities.maxArrayLayers) {
            const std::string refusal = std::format("A texture of the kind \"cubeArray\" has 6 layers for each of its cubes, up to {} on this device, not {}.", capabilities.maxArrayLayers, data.layers);
            if (data.layers > capabilities.maxArrayLayers) {
                throw UnsupportedError(refusal);
            }

            throw std::invalid_argument(refusal);
        }

        break;
    }
}

Texture Device::createTexture(int width, int height, math::Color fill, Texture::Options options) {
    validateSize(width, height, getMaxTextureSize());
    validateFill({.width = width, .height = height}, fill);
    return createTexture(Image(width, height, fill), options);
}

const Texture& Device::getWhiteTexture() const noexcept {
    return state->white;
}

const Texture& Device::getWhiteTexture(gpu::Device::TextureType type) {
    if (type == gpu::Device::TextureType::Flat) {
        return state->white;
    }

    Texture& white = state->whites[static_cast<std::size_t>(type)];
    if (!white.isValid()) {
        const bool cube = type == gpu::Device::TextureType::Cube || type == gpu::Device::TextureType::CubeArray;
        white = createTexture(TextureData{.type = type, .width = 1, .height = 1, .layers = cube ? 6 : 1}, math::Color::white(), {.filter = Texture::Filter::Nearest});
    }

    return white;
}

RenderTarget Device::createRenderTarget(int width, int height, Texture::Options options, const RenderTarget::Options& attachments) {
    checkThread();
    validateSize(width, height, getMaxTextureSize());

    validateAttachments(attachments);
    if (options.mipmaps.value_or(false)) {
        validateTargetMipmaps(attachments);
    }

    return state->createRenderTarget(width, height, settleFilter(options, attachments.colorFormats.front()), attachments);
}

Texture Device::createAttachment(const gpu::Device::ImageDesc& shape, std::string_view label, Texture::Filter filter) {
    checkThread();
    if (shape.kind != gpu::Device::ImageKind::RenderTarget && shape.kind != gpu::Device::ImageKind::DepthStencil) {
        throw std::invalid_argument("An attachment is an image that passes draw their colors or their depth into.");
    }

    if (shape.sampleCount > 1 || shape.mipLevels > 1 || shape.transient) {
        throw std::invalid_argument("An attachment that draws sample has one sample and one mip level, and keeps what its passes leave in it.");
    }

    Texture made = state->createTargetTexture(shape, {.filter = filter, .announcesLoss = false});
    setTextureLabel(made, label);
    return made;
}

// Canvases and captures draw into the first color alone, so the levels of a second color would hold what nothing generated.
void Device::validateTargetMipmaps(const RenderTarget::Options& attachments) const {
    if (attachments.colorFormats.size() > 1) {
        throw std::invalid_argument(std::format("A render target with mipmaps has one color, not {}.", attachments.colorFormats.size()));
    }

    const gpu::Device::PixelFormat format = attachments.colorFormats.front();
    if (!state->gpu->getCapabilities().getFormat(format).mipmaps) {
        throw UnsupportedError(std::format("The graphics API \"{}\" of this device generates no mipmaps of the format \"{}\". Make the render target without mipmaps or in a format whose \"mipmaps\" its format support holds.", getApiName(), core::EnumNames<gpu::Device::PixelFormat>::name(format)));
    }
}

void Device::generateMipmaps(const RenderTarget& target) {
    checkThread();
    const TextureResource& texture = *target.getTexture().getResource();
    if (texture.generatesMipmaps) {
        state->gpu->generateMipmaps(texture.getImage());
        state->objects.noteWrite(texture.getImage());
    }
}

RenderTarget Device::importRenderTarget(const RenderTarget::External& images) {
    checkThread();
    const gpu::Device::Capabilities& capabilities = state->gpu->getCapabilities();
    const gpu::Device::ExternalImage& color = images.color;
    const bool framebuffer = color.kind == gpu::Device::ExternalImage::Kind::Framebuffer;
    if (!capabilities.externalImages || (framebuffer && !capabilities.externalFramebuffers)) {
        throw UnsupportedError(std::format("The graphics API \"{}\" of this device draws into no images of an owner outside the engine.", getApiName()));
    }

    validateExternal(color);
    if (gpu::ImageInfo::isDepth(color.format) || !capabilities.getFormat(color.format).render) {
        throw UnsupportedError(std::format("The graphics API \"{}\" of this device draws into no color of the format \"{}\" of the image of an owner outside the engine.", getApiName(), core::EnumNames<gpu::Device::PixelFormat>::name(color.format)));
    }

    if (!images.depth) {
        return state->importRenderTarget(images);
    }

    const gpu::Device::ExternalImage& depth = *images.depth;
    if (framebuffer || depth.width != color.width || depth.height != color.height) {
        throw std::invalid_argument("The depth of the images of an owner outside the engine has the size of their color, and a framebuffer keeps its own depth.");
    }

    validateExternal(depth);
    if (!gpu::ImageInfo::isDepth(depth.format) || !capabilities.getFormat(depth.format).render) {
        throw UnsupportedError(std::format("The graphics API \"{}\" of this device draws into no depth of the format \"{}\" of the image of an owner outside the engine.", getApiName(), core::EnumNames<gpu::Device::PixelFormat>::name(depth.format)));
    }

    return state->importRenderTarget(images);
}

void Device::validateExternal(const gpu::Device::ExternalImage& image) const {
    using Kind = gpu::Device::ExternalImage::Kind;
    if (image.handle == 0) {
        throw std::invalid_argument("The image of an owner outside the engine needs the handle of its graphics API.");
    }

    validateSize(image.width, image.height, getMaxTextureSize());
    if (image.layers < 1 || image.layer < 0 || image.layer >= image.layers || (image.kind == Kind::Framebuffer && image.layers != 1)) {
        throw std::invalid_argument(std::format("A pass draws into one of the layers of the image of an owner outside the engine, counted from 0, and a framebuffer has one, so the layer {} of {} is none.", image.layer, image.layers));
    }

    if (image.kind == Kind::Cube && (image.layers != 6 || image.width != image.height || gpu::ImageInfo::isDepth(image.format))) {
        throw std::invalid_argument("A cube of an owner outside the engine has 6 square faces that hold colors.");
    }

    if (image.foveation != 0 && (!state->gpu->getCapabilities().foveatedImages || image.kind == Kind::Framebuffer)) {
        throw UnsupportedError(std::format("The graphics API \"{}\" of this device shades no fewer pixels of the image of an owner outside the engine. Hand it over without a foveation.", getApiName()));
    }
}

// Every color is a format that the device draws into and filters, the depth a depth format that it draws into, each of them takes the samples, and a kept depth is one the device samples, which a target of several samples resolves by a mode the device has from a format without stencil.
void Device::validateAttachments(const RenderTarget::Options& attachments) const {
    const gpu::Device::Capabilities& capabilities = state->gpu->getCapabilities();
    if (attachments.colorFormats.empty() || attachments.colorFormats.size() > gpu::Device::kMaxColorTargets) {
        throw std::invalid_argument(std::format("A render target has from 1 to {} colors, not {}.", gpu::Device::kMaxColorTargets, attachments.colorFormats.size()));
    }

    if (attachments.sampleCount < 1 || !std::has_single_bit(static_cast<unsigned>(attachments.sampleCount))) {
        throw std::invalid_argument(std::format("The samples of a render target are a power of two from 1, not {}.", attachments.sampleCount));
    }

    for (const gpu::Device::PixelFormat format : attachments.colorFormats) {
        const gpu::Device::FormatSupport& support = capabilities.getFormat(format);
        if (gpu::ImageInfo::isDepth(format) || !support.render) {
            throw UnsupportedError(std::format("The graphics API \"{}\" of this device draws into no color of the format \"{}\". Make the render target in a format whose \"render\" its format support holds.", getApiName(), core::EnumNames<gpu::Device::PixelFormat>::name(format)));
        }

        if (!support.filter) {
            throw UnsupportedError(std::format("The graphics API \"{}\" of this device samples the format \"{}\" only without filtering, and the textures of a render target filter. Make the render target in a format that the device filters, as its format support tells.", getApiName(), core::EnumNames<gpu::Device::PixelFormat>::name(format)));
        }

        validateSamples(format, attachments.sampleCount);
    }

    if (!attachments.depthFormat) {
        if (attachments.depthTexture) {
            throw std::invalid_argument("A render target keeps a depth texture only with a \"depthFormat\".");
        }

        return;
    }

    const gpu::Device::PixelFormat depth = *attachments.depthFormat;
    if (!gpu::ImageInfo::isDepth(depth) || !capabilities.getFormat(depth).render) {
        throw UnsupportedError(std::format("The graphics API \"{}\" of this device draws into no depth of the format \"{}\". Name a depth format whose \"render\" its format support holds.", getApiName(), core::EnumNames<gpu::Device::PixelFormat>::name(depth)));
    }

    validateSamples(depth, attachments.sampleCount);
    if (!attachments.depthTexture) {
        return;
    }

    if (!capabilities.getFormat(depth).sample) {
        throw UnsupportedError(std::format("The graphics API \"{}\" of this device samples no depth of the format \"{}\", so a render target keeps no depth texture of it.", getApiName(), core::EnumNames<gpu::Device::PixelFormat>::name(depth)));
    }

    if (attachments.sampleCount == 1) {
        return;
    }

    if (gpu::ImageInfo::hasStencil(depth)) {
        throw std::invalid_argument(std::format("A render target of several samples keeps a depth texture only of a depth format without stencil, which \"{}\" has.", core::EnumNames<gpu::Device::PixelFormat>::name(depth)));
    }

    if (!capabilities.hasDepthResolve(attachments.depthResolve)) {
        throw UnsupportedError(std::format("The graphics API \"{}\" of this device resolves no depth by \"{}\". Name a \"depthResolve\" of the \"depthResolves\" of \"graphics.capabilities()\", or keep no depth texture.", getApiName(), getDepthResolveName(attachments.depthResolve)));
    }
}

void Device::validateSamples(gpu::Device::PixelFormat format, int samples) const {
    if (!state->gpu->getCapabilities().takesSamples(format, samples)) {
        throw UnsupportedError(std::format("The graphics API \"{}\" of this device takes no {} samples of the format \"{}\". Use one of the \"sampleCounts\" of its format support.", getApiName(), samples, core::EnumNames<gpu::Device::PixelFormat>::name(format)));
    }
}

std::string_view Device::getDepthResolveName(gpu::Device::DepthResolve mode) noexcept {
    return core::EnumNames<gpu::Device::DepthResolve>::name(mode);
}

void Device::setTexturePath(const Texture& texture, std::string_view path) {
    texture.getResource()->path = std::string(path);
    setTextureLabel(texture, path);
}

void Device::setTextureLabel(const Texture& texture, std::string_view label) {
    texture.getResource()->label = std::string(label);
}

void Device::replaceTexture(const Texture& texture, const Image& image) {
    checkThread();
    validateSize(image.getWidth(), image.getHeight(), getMaxTextureSize());
    const std::shared_ptr<TextureResource>& resource = texture.getResource();
    if (resource->type != gpu::Device::TextureType::Flat || resource->viewed != nullptr) {
        throw std::invalid_argument("Only a flat texture that is no view takes the pixels of an image in place of its own.");
    }

    validateReplaced(*resource);

    // The old image is released only once the new one exists, so a failed creation leaves the texture intact. A dynamic texture stays dynamic, and its new pixels reach the GPU with the next upload.
    std::size_t bytes = DeviceState::getImageBytes(image.getWidth(), image.getHeight(), gpu::Device::PixelFormat::Rgba8);
    int mipLevels = 1;
    const TextureData shape{.width = image.getWidth(), .height = image.getHeight()};
    GpuObject<gpu::Device::Image> created = resource->dynamic ? state->createStagedImage(shape, resource->options.mipmaps.value_or(false), mipLevels) : state->createTextureImage(image, resource->options, bytes, mipLevels);
    requireViews(*resource, mipLevels, 1);
    StreamedTexture::end(*resource);
    resource->image = std::move(created);
    resource->content.reset();
    resource->emptied = false;
    resource->opaque = false;
    resource->frame = false;
    state->setFormat(*resource, gpu::Device::PixelFormat::Rgba8);
    resource->width = image.getWidth();
    resource->height = image.getHeight();
    resource->mipLevels = mipLevels;
    resource->tracked.setBytes(bytes);
    ++resource->revision;
    renewViews(*resource);

    // The region that waited for an upload belongs to the old image, so the new pixels go whole.
    if (resource->dynamic) {
        resource->generatesMipmaps = mipLevels > 1;
        TextureUploads::discard(*resource, 0);
        state->uploads.stage(resource, 0, image.getPixels(), {0, 0, image.getWidth(), image.getHeight()});
        return;
    }

    // The image of any other texture holds every level from the start.
    resource->staged.clear();
    resource->generatesMipmaps = false;
}

// The device imports the frame first, so a frame that it refuses leaves the texture as it was, and the image of the texture stays for the frames that follow at its size and format. The pixels that waited for an upload belong to the image that the frame replaces, so they go with it.
void Device::replaceTexture(const Texture& texture, gpu::Device::ExternalFrame&& frame) {
    if (!core::FrameThread::isCurrent()) {
        releaseFrame(frame);
        throw std::logic_error(core::FrameThread::describeRefusal(kOwnedObjects));
    }

    // A device that copies the frame lets go of it before the import returns, and its producer may let go of the texture as it hears that.
    const std::shared_ptr<TextureResource> resource = texture.getResource();
    gpu::Device& gpu = *state->gpu;
    if (resource->type != gpu::Device::TextureType::Flat || resource->viewed != nullptr || !resource->dynamic) {
        releaseFrame(frame);
        throw std::invalid_argument("Only a flat dynamic texture that is no view shows a frame of a buffer of the platform.");
    }

    if (frame.width <= 0 || frame.height <= 0 || frame.width > getMaxTextureSize() || frame.height > getMaxTextureSize()) {
        releaseFrame(frame);
        throw UnsupportedError(std::format("A frame of a buffer of the platform must be from 1 to {} pixels on each side, the largest texture of this device.", getMaxTextureSize()));
    }

    if (!gpu.getCapabilities().hasFrameImport(frame.kind)) {
        releaseFrame(frame);
        throw UnsupportedError(getFrameRefusal(gpu.getApi(), frame.kind));
    }

    if ((getFrameFormats(gpu.getCapabilities()) & (1U << static_cast<unsigned>(frame.format))) == 0) {
        releaseFrame(frame);
        throw UnsupportedError(getFrameRefusal(gpu.getApi(), frame.format));
    }

    const gpu::Device::PixelFormat format = StreamFrames::getImageFormat(frame.format);
    const int width = frame.width;
    const int height = frame.height;
    GpuObject<gpu::Device::Image> imported = state->own(gpu.importFrame(std::move(frame)));
    const bool kept = resource->frame && resource->width == width && resource->height == height && resource->format == format;
    if (!kept) {
        requireViews(*resource, 1, 1);
        resource->image = state->makeImage({.width = width, .height = height, .format = format, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-stream-frame"});
        state->setFormat(*resource, format);
        resource->width = width;
        resource->height = height;
        resource->mipLevels = 1;
        resource->frame = true;
        resource->emptied = false;
        resource->tracked.setBytes(DeviceState::getImageBytes(width, height, format));
        renewViews(*resource);
    }

    TextureUploads::discard(*resource, 0);
    state->streams.queue(*this, resource, std::move(imported));
    ++resource->revision;
}

std::string Device::getFrameRefusal(gpu::Api api, gpu::FrameKind kind) {
    return std::format("The graphics API \"{}\" of this device does not show {}, so it cannot show the frame without a copy. Push the pixels of the frame instead.", core::EnumNames<gpu::Api>::name(api), kFrameKindPhrases[static_cast<std::size_t>(kind)]);
}

std::string Device::getFrameRefusal(gpu::Api api, gpu::FrameFormat format) {
    return std::format("The graphics API \"{}\" of this device does not draw {}, so it cannot show the frame without a copy. Push the frame in a format that it draws, or its pixels.", core::EnumNames<gpu::Api>::name(api), kFrameFormatPhrases[static_cast<std::size_t>(format)]);
}

// A frame of 10-bit video converts into half floats, which a device that draws none into an image leaves out.
std::uint8_t Device::getFrameFormats(const gpu::Device::Capabilities& capabilities) noexcept {
    if (capabilities.getFormat(gpu::Device::PixelFormat::Rgba16Float).render) {
        return capabilities.frameFormats;
    }

    return capabilities.frameFormats & static_cast<std::uint8_t>(~(1U << static_cast<unsigned>(gpu::FrameFormat::P010)));
}

void Device::releaseFrame(gpu::Device::ExternalFrame& frame) {
    if (!frame.release.isEmpty()) {
        frame.release();
        frame.release.reset();
    }
}

// An image that takes the place of one that passes or dispatches write would leave them without the image that they write.
void Device::validateReplaced(const TextureResource& texture) {
    if (texture.target || texture.simulated) {
        throw std::invalid_argument("The texture of a render target, of a simulation or of a compute program takes no image in place of its own, since the GPU draws it.");
    }
}

// A prepared image of bytes replaces the pixels as an image does, and one of half floats takes the place of the image of a texture that keeps its pixels.
void Device::replaceTexture(const Texture& texture, const TextureImage& image) {
    checkThread();
    if (image.getFormat() == gpu::Device::PixelFormat::Rgba8 && image.getFileLevels().empty()) {
        replaceTexture(texture, image.getImage());
        texture.getResource()->opaque = !texture.getResource()->dynamic && image.isOpaque();
        return;
    }

    const std::shared_ptr<TextureResource>& resource = texture.getResource();
    if (resource->type != image.getType() || resource->viewed != nullptr) {
        throw std::invalid_argument(std::format("Only a texture of the kind \"{}\" that is no view takes the levels of a file of that kind in place of its own.", Texture::typeName(image.getType())));
    }

    validateReplaced(*resource);

    if (resource->dynamic) {
        throw std::invalid_argument("A dynamic texture changes its pixels in place, so it takes no image of half floats.");
    }

    const gpu::Device::ImageDesc shape{.width = image.getWidth(), .height = image.getHeight(), .format = gpu::Device::PixelFormat::Rgba16Float};
    if (image.getFileLevels().empty() && resource->options.hasMipmaps() && image.getHalfLevels().size() != static_cast<std::size_t>(gpu::ImageInfo::getMaxMipLevels(shape))) {
        throw std::invalid_argument("The image of half floats was prepared without the mipmaps that the texture keeps. Prepare it with the options of the texture.");
    }

    const Texture made = createTexture(image, resource->options);
    const std::shared_ptr<TextureResource>& replacement = made.getResource();
    if (resource->filterable && !replacement->filterable) {
        throw UnsupportedError(std::format("The image holds the format \"{}\", which this device samples only without filtering, so it replaces no image in a format that the device filters. Load it as a texture of its own, or keep the file in a format that the device filters.", core::EnumNames<gpu::Device::PixelFormat>::name(replacement->format)));
    }

    requireViews(*resource, replacement->mipLevels, replacement->layers);
    StreamedTexture::move(*replacement, resource);
    takeImage(resource, *replacement);
}

// A texture whose smaller levels the GPU makes holds nothing until its first level uploads, so what the new one still waits to upload moves with its image.
void Device::takeImage(const std::shared_ptr<TextureResource>& texture, TextureResource& made) {
    TextureResource& resource = *texture;
    resource.image = std::move(made.image);
    resource.content = std::move(made.content);
    resource.format = made.format;
    resource.filterable = made.filterable;
    resource.width = made.width;
    resource.height = made.height;
    resource.mipLevels = made.mipLevels;
    resource.layers = made.layers;
    resource.generatesMipmaps = made.generatesMipmaps;
    resource.blocks = made.blocks;
    resource.opaque = made.opaque;
    state->uploads.move(made, texture);
    resource.tracked.setBytes(made.tracked.getBytes());
    resource.emptied = false;
    ++resource.revision;
    renewViews(resource);
}

// The image of a texture destroys its views as it goes, so an image that holds nothing of the range of a view is refused before it takes the place of the one that the texture has.
void Device::requireViews(const TextureResource& resource, int mipLevels, int layers) const {
    // clang-format off
    state->views.forEach([&](const TextureResource& view) {
        if (view.viewed.get() != &resource) {
            return;
        }

        if (view.asked.baseMipLevel >= mipLevels) {
            throw std::invalid_argument(std::format("The view of the texture \"{}\" from its mip level {} shows nothing of the new image, which has {} mip levels, counted from 0. Let go of the view first, or bring an image with more mip levels.", resource.label, view.asked.baseMipLevel, mipLevels));
        }

        if (view.asked.baseLayer >= layers) {
            throw std::invalid_argument(std::format("The view of the texture \"{}\" from its layer {} shows nothing of the new image, which has {} layers, counted from 0. Let go of the view first, or bring an image with more layers.", resource.label, view.asked.baseLayer, layers));
        }
    });
    // clang-format on
}

void Device::renewViews(const TextureResource& resource) {
    // clang-format off
    state->views.forEach([&](TextureResource& view) {
        if (view.viewed.get() != &resource) {
            return;
        }

        const gpu::Device::ViewDesc shown = getShownRange(view.asked, resource);
        const bool volume = shown.type == gpu::Device::TextureType::Volume;
        view.image = state->makeView(shown);
        view.width = std::max(1, resource.width >> shown.baseMipLevel);
        view.height = std::max(1, resource.height >> shown.baseMipLevel);
        view.layers = volume ? std::max(1, resource.layers >> shown.baseMipLevel) : shown.layers;
        view.mipLevels = shown.mipLevels;
        state->setFormat(view, resource.format);
    });
    // clang-format on
}

// The part of the range of a view that the image of its texture holds, and every slice of a volume.
gpu::Device::ViewDesc Device::getShownRange(const gpu::Device::ViewDesc& asked, const TextureResource& texture) noexcept {
    const bool volume = asked.type == gpu::Device::TextureType::Volume;
    gpu::Device::ViewDesc shown = asked;
    shown.image = texture.image.get();
    shown.mipLevels = std::min(asked.mipLevels, texture.mipLevels - asked.baseMipLevel);
    shown.layers = volume ? texture.layers : std::min(asked.layers, texture.layers - asked.baseLayer);
    return shown;
}

void Device::readTarget(const RenderTarget& target, ReadCallback done, core::Lifetime owner) {
    checkThread();
    done = owner.guard(std::move(done));
    validateReadTarget(target);
    state->readbacks.readTarget(target, std::move(done));
}

void Device::readTargetLight(const RenderTarget& target, LightReadCallback done, core::Lifetime owner) {
    checkThread();
    done = owner.guard(std::move(done));
    validateReadTarget(target);
    state->readbacks.readTarget(target, std::move(done));
}

void Device::validateReadTarget(const RenderTarget& target) {
    if (!target.isValid()) {
        throw std::invalid_argument("A read needs a valid render target.");
    }

    if (target.isImported()) {
        throw std::invalid_argument("A read takes a render target of the engine, and this one draws into the images of an owner outside it, which reads them itself.");
    }
}

void Device::readTexture(const Texture& texture, TextureLayer place, ReadCallback done, core::Lifetime owner) {
    checkThread();
    done = owner.guard(std::move(done));
    validateReadTexture(texture, place);
    state->textureReads.read(texture, place, std::move(done));
}

void Device::readTextureLight(const Texture& texture, TextureLayer place, LightReadCallback done, core::Lifetime owner) {
    checkThread();
    done = owner.guard(std::move(done));
    validateReadTexture(texture, place);
    state->textureReads.read(texture, place, std::move(done));
}

void Device::displayTexture(FrameComposer& composer, const Texture& texture, const TextureDisplay& display, const RenderTarget& picture) {
    checkThread();
    validateDisplay(texture, display);
    if (!picture.isValid()) {
        throw std::invalid_argument("A picture of a texture needs a valid render target.");
    }

    const RenderTarget::Options& attachments = picture.getOptions();
    if (picture.getColorCount() != 1 || attachments.sampleCount > 1 || picture.getTexture().getFormat() != gpu::Device::PixelFormat::Rgba8) {
        throw std::invalid_argument("A picture of a texture draws into a render target of one color of the format \"rgba8\" and one sample.");
    }

    if (&texture.getResource()->getViewed() == picture.getTexture().getResource().get()) {
        throw std::invalid_argument("A picture of a texture draws into another render target than the one it shows.");
    }

    state->textureReads.show(composer, texture, display, picture);
}

void Device::validateDisplay(const Texture& texture, const TextureDisplay& display) {
    if (!texture.isValid()) {
        throw std::invalid_argument("A picture of a texture needs a valid texture.");
    }

    if (texture.getResource()->isFrame()) {
        throw std::invalid_argument("A picture shows a texture of the engine, and this one shows the frames of a stream of the system.");
    }

    if (!(display.high > display.low)) {
        throw std::invalid_argument(std::format("The range of a picture of a texture runs from its low to its high value, and {} is not below {}.", display.low, display.high));
    }

    validateLayer(texture, display.place, "a picture");
}

void Device::readTextures(std::vector<Texture>& textures) const {
    textures.clear();
    for (std::shared_ptr<TextureResource>& resource : state->textures.getObjects()) {
        textures.emplace_back(std::move(resource));
    }
}

void Device::validateReadTexture(const Texture& texture, TextureLayer place) {
    if (!texture.isValid()) {
        throw std::invalid_argument("A read needs a valid texture.");
    }

    if (gpu::ImageInfo::isDepth(texture.getFormat())) {
        throw std::invalid_argument("A read takes the colors of a texture, and this one holds the depth of a render target.");
    }

    validateLayer(texture, place, "a read");
}

void Device::validateLayer(const Texture& texture, TextureLayer place, std::string_view use) {
    if (place.mipLevel < 0 || place.mipLevel >= texture.getMipLevels()) {
        throw std::invalid_argument(std::format("The texture has {} mip levels, counted from 0, so {} of the level {} finds none.", texture.getMipLevels(), use, place.mipLevel));
    }

    if (const int first = texture.getResource()->getLoadedLevel(); place.mipLevel < first) {
        throw std::invalid_argument(std::format("The texture \"{}\" streams its levels and holds them from the level {} on, so the level {} cannot be read. Ask for it with \"requestLevels\" in every frame until it arrived.", texture.getLabel(), first, place.mipLevel));
    }

    const int layers = texture.getLevelLayers(place.mipLevel);
    if (place.layer < 0 || place.layer >= layers) {
        throw std::invalid_argument(std::format("The mip level {} of the texture has {} layers, counted from 0, so {} of the layer {} finds none.", place.mipLevel, layers, use, place.layer));
    }
}

void Device::drawImageClears(FrameComposer& composer) {
    state->imageClears.draw(composer);
}

TextureCompression::Support Device::getCompressionSupport(const Texture& texture, const TextureCompression& options) const {
    return TextureCompressor::getSupport(texture, options, state->gpu->getCapabilities());
}

// A texture without colors of sRGB in its format keeps them encoded in its bytes, as its color space tells, which its blocks then hold as they are.
void Device::compressTexture(const Texture& texture, const TextureCompression& options, CompressCallback done, core::Lifetime owner) {
    checkThread();
    const TextureCompression::Support support = getCompressionSupport(texture, options);
    if (!support.format) {
        throw std::runtime_error(support.reason);
    }

    Texture target = options.target;
    if (!target.isValid()) {
        const gpu::Device::PixelFormat format = *support.format;
        const int mipLevels = TextureCompressor::getMipLevels(texture, options);
        Texture::Options sampling = options.sampling.value_or(TextureCompression::getSampling(texture));
        sampling.mipmaps = mipLevels > 1;
        validateSampling(format, sampling);
        if (!sampling.colorSpace && !gpu::ImageInfo::isSrgb(texture.getFormat())) {
            sampling.colorSpace = texture.getColorSpace();
        }

        target = state->createBlockTexture({.type = texture.getType(), .width = texture.getWidth(), .height = texture.getHeight(), .layers = texture.getLayers(), .mipLevels = mipLevels, .format = format, .kind = gpu::Device::ImageKind::Dynamic, .label = "haylen-compressed-texture"}, sampling);
    }

    done = owner.guard(std::move(done));
    state->compressor.compress(*this, texture, target, options.alpha, std::move(done), std::move(owner));
}

std::size_t Device::getPendingCompressionCount() const noexcept {
    return state->compressor.getPendingCount();
}

void Device::drawCompressions() {
    state->compressor.draw(*this, *state, state->textureReads);
}

void Device::drawTextureReads() {
    state->textureReads.draw(*this, state->readbacks);
}

void Device::gatherReads() {
    state->readbacks.gather(*this);
}

void Device::processReads(core::JobSystem& jobs) {
    state->compressor.finish();
    state->readbacks.process(*state->gpu, jobs);
}

void Device::cancelReads() noexcept {
    state->compressor.cancel();
    state->textureReads.cancel();
    state->readbacks.cancel();
}

std::size_t Device::getPendingReadCount() const noexcept {
    return state->textureReads.getPendingCount() + state->readbacks.getPendingCount();
}

gpu::Device::CaptureSupport Device::getCaptureSupport() const {
    return state->gpu->getCaptureSupport();
}

void Device::captureFrames(int frames, const std::filesystem::path& path, CaptureCallback done, core::Lifetime owner) {
    state->capture.begin(*state->gpu, frames, path, owner.guard(std::move(done)));
}

bool Device::isCapturing() const noexcept {
    return state->capture.isRecording();
}

void Device::processCapture() {
    state->capture.process(*state->gpu);
}

void Device::cancelCapture() noexcept {
    state->capture.cancel(*state->gpu);
}

Texture Device::createDynamicTexture(const Image& image, Texture::Options options) {
    DeviceState::settleColorSpace(options, gpu::Device::PixelFormat::Rgba8);
    const std::array<std::span<const std::byte>, 1> levels{std::as_bytes(image.getPixels())};
    return createDynamicTexture(TextureData{.width = image.getWidth(), .height = image.getHeight(), .levels = levels}, options);
}

Texture Device::createDynamicTexture(int width, int height, math::Color fill, Texture::Options options) {
    validateSize(width, height, getMaxTextureSize());
    validateFill({.width = width, .height = height}, fill);
    return createDynamicTexture(Image(width, height, fill), options);
}

// The texture takes the bytes of the halves as they lie in memory, which is how the GPU reads them.
Texture Device::createDynamicDistanceTexture(int width, int height, std::span<const std::uint16_t> distances, Texture::Options options) {
    validateDistances(width, height, distances, getMaxTextureSize());
    const std::array<std::span<const std::byte>, 1> levels{std::as_bytes(distances)};
    return createDynamicTexture(TextureData{.width = width, .height = height, .format = gpu::Device::PixelFormat::R16Float, .levels = levels}, options);
}

void Device::updateTexture(const Texture& texture, std::span<const std::uint8_t> pixels) {
    updateTexture(texture, pixels, {0, 0, texture.getWidth(), texture.getHeight()});
}

void Device::updateTexture(const Texture& texture, std::span<const std::uint8_t> pixels, Region changed) {
    updateTexture(texture, 0, pixels, changed);
}

void Device::updateTexture(const Texture& texture, int layer, std::span<const std::uint8_t> pixels, Region changed) {
    checkThread();
    checkUpdate(texture, layer, changed);
    const std::shared_ptr<TextureResource>& resource = texture.getResource();
    if (pixels.size() != DeviceState::getImageBytes(resource->width, resource->height, resource->format)) {
        throw std::invalid_argument("The pixels do not match the size of the dynamic texture.");
    }

    state->uploads.stage(resource, layer, pixels, changed);
    resource->emptied = false;
    ++resource->revision;
}

void Device::updateTextureRegion(const Texture& texture, int layer, std::span<const std::uint8_t> pixels, Region region, std::size_t rowBytes) {
    checkThread();
    checkUpdate(texture, layer, region);
    const std::shared_ptr<TextureResource>& resource = texture.getResource();
    const std::size_t regionRow = gpu::ImageInfo::getRowBytes(resource->format, region.width);
    const std::size_t row = rowBytes != 0 ? rowBytes : regionRow;
    if (row < regionRow) {
        throw std::invalid_argument(std::format("A row of the region of the texture update takes {} bytes, so its rows cannot start {} bytes apart.", regionRow, rowBytes));
    }

    const auto rowsBefore = static_cast<std::size_t>(region.height - 1);
    const bool holds = pixels.size() >= regionRow && (rowsBefore == 0 || row <= (pixels.size() - regionRow) / rowsBefore);
    if (!holds) {
        throw std::invalid_argument("The pixels of the texture update end before the last row of its region does.");
    }

    state->uploads.stageRegion(resource, layer, pixels, row, region);
    resource->emptied = resource->emptied && !state->uploads.isWaitingWhole(*resource);
    ++resource->revision;
}

std::size_t Device::getRegionBytes(const Texture& texture, Region region) noexcept {
    return region.isEmpty() ? 0 : gpu::ImageInfo::getRegionBytes(texture.getFormat(), region.width, region.height);
}

void Device::checkUpdate(const Texture& texture, int layer, Region region) {
    const std::shared_ptr<TextureResource>& resource = texture.getResource();
    if (!resource || !resource->dynamic) {
        throw std::logic_error("Only a dynamic texture changes its pixels in place.");
    }

    if (resource->frame) {
        throw std::logic_error("A texture that shows a frame of a buffer of the platform takes pixels only through an image that replaces the frame.");
    }

    if (layer < 0 || layer >= resource->layers) {
        throw std::invalid_argument(std::format("The dynamic texture has {} layers from 0, so it has no layer {}.", resource->layers, layer));
    }

    const bool inside = region.x >= 0 && region.y >= 0 && region.width > 0 && region.height > 0 && region.width <= resource->width - region.x && region.height <= resource->height - region.y;
    if (!inside) {
        throw std::invalid_argument("The region of a texture update must lie inside the dynamic texture and hold at least one pixel.");
    }
}

// Every texture uploads the regions that changed since the last upload, from the last pixels it received.
std::size_t Device::gatherUploads(std::vector<gpu::Device::ImageWrite>& writes) {
    return state->uploads.gather(writes);
}

// The frames of streams convert once the uploads were written, since a device writes the images of a frame before its first pass.
void Device::finishUploads() {
    state->uploads.finish(*state->gpu);
    state->streams.convert(*this);
}

gpu::Device::Sampler Device::getSampler(const Texture::Options& options) {
    const Texture::Options settled = settleFilter(options);
    state->samplers.check(settled);
    return state->samplers.get(settled);
}

int Device::getAnisotropy(const Texture& texture) const noexcept {
    return texture.getOptions().getAnisotropy(state->gpu->getCapabilities().maxAnisotropy);
}

gpu::Device::PixelFormat Device::getOffscreenFormat() const noexcept {
    return state->offscreenFormat;
}

void Device::requestLevels(const Texture& texture, float pixels) noexcept {
    if (texture.isValid()) {
        std::atomic<float>& asked = texture.getResource()->askedPixels;
        float largest = asked.load(std::memory_order_relaxed);
        bool stored = largest >= pixels;
        while (!stored) {
            stored = asked.compare_exchange_weak(largest, pixels, std::memory_order_relaxed) || largest >= pixels;
        }
    }
}

void Device::addStreamedResource(std::shared_ptr<StreamedResource> resource) {
    checkThread();
    state->streaming.add(std::move(resource));
}

void Device::setStreamingBudget(std::size_t bytes) {
    checkThread();
    state->streaming.setBudget(bytes);
}

Device::StreamingStats Device::getStreaming() const noexcept {
    return state->streaming.getStats();
}

std::size_t Device::getStreamingLimit() const noexcept {
    return state->streaming.getLimit();
}

void Device::holdPages(std::size_t bytes) noexcept {
    state->streaming.holdPages(bytes);
}

void Device::releasePages(std::size_t bytes) noexcept {
    state->streaming.releasePages(bytes);
}

bool Device::isStreaming() const noexcept {
    return state->streaming.isBusy();
}

bool Device::isRestoringLevels() const noexcept {
    return state->streaming.isRestoring();
}

void Device::streamLevels(bool drew) {
    state->streaming.update(*this, drew);
}

void Device::releaseLevels(bool every) {
    checkThread();
    state->streaming.release(*this, every);
}

void Device::retain(const Texture& texture) {
    requestLevels(texture);
    const std::shared_ptr<TextureResource>& resource = texture.getResource();
    if (resource->retainedFrame != state->frame) {
        resource->retainedFrame = state->frame;
        state->retained.push_back(resource);
    }
}

GpuObject<gpu::Device::Image> Device::makeImage(const gpu::Device::ImageDesc& desc, bool keepContent) {
    return state->makeImage(desc, keepContent);
}

GpuObject<gpu::Device::Image> Device::makeView(const gpu::Device::ViewDesc& desc) {
    return state->makeView(desc);
}

GpuObject<gpu::Device::Buffer> Device::makeBuffer(const gpu::Device::BufferDesc& desc, bool keepContent) {
    validateBufferSize(desc.data.empty() ? desc.size : desc.data.size());
    return state->makeBuffer(desc, keepContent);
}

GpuObject<gpu::Device::Sampler> Device::makeSampler(const gpu::Device::SamplerDesc& desc) {
    return state->keep(state->gpu->makeSampler(desc), desc);
}

GpuObject<gpu::Device::Pipeline> Device::makePipeline(const gpu::Device::PipelineDesc& desc) {
    return state->keep(state->gpu->makePipeline(desc), desc);
}

GpuObject<gpu::Device::Pipeline> Device::makeComputePipeline(const gpu::Device::ComputePipelineDesc& desc) {
    return state->keep(state->gpu->makeComputePipeline(desc), desc);
}

GpuObject<gpu::Device::QuerySet> Device::makeQuerySet(const gpu::Device::QuerySetDesc& desc) {
    return state->keep(state->gpu->makeQuerySet(desc), desc);
}

template <typename Handle> GpuObject<Handle> Device::own(Handle handle) const noexcept {
    return state->own(handle);
}

template GpuObject<gpu::Device::Image> Device::own(gpu::Device::Image handle) const noexcept;
template GpuObject<gpu::Device::Buffer> Device::own(gpu::Device::Buffer handle) const noexcept;
template GpuObject<gpu::Device::Program> Device::own(gpu::Device::Program handle) const noexcept;
template GpuObject<gpu::Device::Pipeline> Device::own(gpu::Device::Pipeline handle) const noexcept;
template GpuObject<gpu::Device::Sampler> Device::own(gpu::Device::Sampler handle) const noexcept;
template GpuObject<gpu::Device::QuerySet> Device::own(gpu::Device::QuerySet handle) const noexcept;

std::string_view Device::getApiName() const {
    return core::EnumNames<gpu::Api>::name(state->gpu->getApi());
}

std::optional<gpu::Device::GpuFrameTime> Device::getGpuFrameTime() const noexcept {
    return state->gpu->getGpuFrameTime();
}

void Device::setPassTiming(bool enabled) {
    state->passTiming = enabled;
    state->gpu->setPassTiming(enabled);
}

std::span<const gpu::Device::PassTime> Device::getPassTimes() const noexcept {
    return state->gpu->getPassTimes();
}

std::optional<double> Device::getInputAge() const noexcept {
    return state->gpu->getInputAge();
}

std::string Device::getAdapterName() const {
    return state->gpu->getAdapterName();
}

// A texture never outgrows the longest side of an image, which the pixels of every texture and every read back pass through.
int Device::getMaxTextureSize() const noexcept {
    return std::min(state->gpu->getCapabilities().maxTextureSize, Image::kMaxSide);
}

void Device::readPools(std::vector<Pool>& pools) const {
    state->gpu->readPools(pools);
}

// The textures that the frame kept go first, so the objects of those that nothing else holds go with the others.
void Device::collectGarbage() {
    state->retained.clear();
    ++state->frame;
    state->graveyard->collect(*state->gpu, state->objects);
    state->samplers.collect();
}

void Device::followSpareMemory(double seconds) {
    state->sinceTrim += seconds;
    const std::size_t spare = state->gpu->getSpareBytes();
    if (spare <= state->keptSpare) {
        state->keptSpare = spare;
        state->sinceSpare.reset();
        return;
    }

    if (!state->sinceSpare) {
        const bool cameBack = state->sinceTrim < kTrimDelay;
        state->trimDelay = cameBack ? std::min(2.0 * state->lastTrimDelay, kLongestTrimDelay) : kTrimDelay;
        state->sinceSpare = 0.0;
        return;
    }

    *state->sinceSpare += seconds;
    if (*state->sinceSpare >= state->trimDelay) {
        trim();
        state->lastTrimDelay = state->trimDelay;
        state->sinceTrim = 0.0;
    }
}

void Device::keepShaderCode(const ShaderResource& shader) {
    state->sinceLastDecode = 0.0;
    const bool kept = std::ranges::any_of(state->decodedPackages, [&shader](const std::weak_ptr<const ShaderPackage>& package) { return package.lock() == shader.package; });
    if (!kept) {
        state->decodedPackages.push_back(shader.package);
    }
}

// A decode that still waits on the queue of preparations keeps the code of every package, which it may share.
void Device::followShaderCode(double seconds) {
    if (state->decodedPackages.empty() || !state->preparing.empty()) {
        return;
    }

    state->sinceLastDecode += seconds;
    if (state->sinceLastDecode < kCodeKeepDelay) {
        return;
    }

    for (const std::weak_ptr<const ShaderPackage>& kept : state->decodedPackages) {
        if (const std::shared_ptr<const ShaderPackage> package = kept.lock()) {
            package->letGo();
        }
    }

    state->decodedPackages.clear();
}

void Device::releaseIdlePipelines() {
    checkThread();
    state->shaders.forEach([](ShaderResource& shader) { shader.releaseIdlePipelines(); });
}

std::size_t Device::getPipelineLimit() const noexcept {
    return state->pipelineLimit;
}

void Device::followPipelines(double seconds) {
    state->sincePipelineRound += seconds;
    if (state->sincePipelineRound >= kPipelineRound) {
        state->sincePipelineRound = 0.0;
        state->boundPipelines();
    }

    const std::uint64_t compiled = state->gpu->getPipelineCounts().compiled;
    if (compiled == state->pipelinesWritten) {
        return;
    }

    state->sinceUnwrittenPipeline += seconds;
    state->sinceLastPipeline = compiled == state->pipelinesCompiled ? state->sinceLastPipeline + seconds : 0.0;
    state->pipelinesCompiled = compiled;
    if (state->sinceLastPipeline >= kPipelineWriteDelay || state->sinceUnwrittenPipeline >= kPipelineWriteLimit) {
        keepPipelines();
    }
}

void Device::keepPipelines() {
    const std::uint64_t compiled = state->gpu->getPipelineCounts().compiled;
    if (compiled == state->pipelinesWritten) {
        return;
    }

    state->pipelinesCompiled = compiled;
    state->pipelinesWritten = compiled;
    state->sinceLastPipeline = 0.0;
    state->sinceUnwrittenPipeline = 0.0;
    state->gpu->keepPipelines(state->pipelineWrites);
}

void Device::finishPipelines() {
    keepPipelines();
    if (const std::exception_ptr failure = state->pipelineWrites.drain()) {
        std::rethrow_exception(failure);
    }
}

// A trim may come in the middle of a frame, so the textures that the frame keeps stay.
void Device::trim() {
    state->graveyard->collect(*state->gpu, state->objects);
    state->gpu->trim();
    state->keptSpare = state->gpu->getSpareBytes();
    state->sinceSpare.reset();
}

std::size_t Device::getSpareBytes() const noexcept {
    return state->gpu->getSpareBytes();
}

} // namespace haylen::graphics
