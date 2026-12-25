#include "gpu/DescriptionReader.hpp"

#include <format>
#include <limits>

#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::gpu {

template <typename Item, typename Read> std::span<const Read> DescriptionReader::readAll(std::span<const Item> items, std::vector<Read>& list) {
    list.clear();
    list.reserve(items.size());
    for (const Item& item : items) {
        list.push_back(readItem(item));
    }

    return list;
}

template <typename Slot, std::size_t Count, typename Value> void DescriptionReader::readSlots(std::span<const Value> values, std::array<Slot, Count>& slots, std::string_view what) {
    if (values.size() > Count) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::format("The bindings name {} {}, and a device takes {} at most.", values.size(), what, Count));
    }

    for (std::size_t slot = 0; slot < values.size(); ++slot) {
        slots[slot] = Slot{values[slot]};
    }
}

std::size_t DescriptionReader::readSize(std::uint64_t value) {
    if constexpr (sizeof(std::size_t) < sizeof(std::uint64_t)) {
        if (value > std::numeric_limits<std::size_t>::max()) {
            throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::format("A size of {} bytes is past the memory that this machine addresses.", value));
        }
    }

    return static_cast<std::size_t>(value);
}

std::uint8_t DescriptionReader::readByte(std::uint32_t value) noexcept {
    return static_cast<std::uint8_t>(value & 0xFFU);
}

Device::Capabilities DescriptionReader::read(const DeviceCapabilities& capabilities) {
    return {
        .maxImageSize = capabilities.maxImageSize,
        .maxArrayLayers = capabilities.maxArrayLayers,
        .maxVolumeSize = capabilities.maxVolumeSize,
        .maxCubeSize = capabilities.maxCubeSize,
        .cubeArrays = capabilities.cubeArrays,
        .imageViews = capabilities.imageViews,
        .multisampledTextures = capabilities.multisampledTextures,
        .depthLayers = capabilities.depthLayers,
        .colorlessFragmentDepth = capabilities.colorlessFragmentDepth,
        .depthReadsBesideComparisons = capabilities.depthReadsBesideComparisons,
        .depthRange = capabilities.zeroToOneDepth ? math::Mat4::DepthRange::ZeroToOne : math::Mat4::DepthRange::NegativeOneToOne,
        .independentBlend = capabilities.independentBlend,
        .depthResolves = readByte(capabilities.depthResolves),
        .memorylessAttachments = capabilities.memorylessAttachments,
        .mobileGpu = capabilities.mobileGpu,
        .gpuTiming = capabilities.gpuTiming,
        .passTiming = capabilities.passTiming,
        .occlusionQueries = capabilities.occlusionQueries,
        .maxAnisotropy = capabilities.maxAnisotropy,
        .maxLodBias = capabilities.maxLodBias,
        .borderColors = capabilities.borderColors,
        .maxBufferSize = readSize(capabilities.maxBufferSize),
        .maxVertexStorageBuffers = capabilities.maxVertexStorageBuffers,
        .maxFragmentStorageBuffers = capabilities.maxFragmentStorageBuffers,
        .maxStorageBufferSize = readSize(capabilities.maxStorageBufferSize),
        .indirectBuffers = capabilities.indirectBuffers,
        .multiDrawIndirect = capabilities.multiDrawIndirect,
        .indirectDrawCount = capabilities.indirectDrawCount,
        .indirectFirstInstance = capabilities.indirectFirstInstance,
        .nativeBundles = capabilities.nativeBundles,
        .compute = capabilities.compute,
        .maxComputeStorageBuffers = capabilities.maxComputeStorageBuffers,
        .maxStorageImages = capabilities.maxStorageImages,
        .readableStorageImages = capabilities.readableStorageImages,
        .maxWorkgroupSize = {capabilities.maxWorkgroupSizeX, capabilities.maxWorkgroupSizeY, capabilities.maxWorkgroupSizeZ},
        .maxWorkgroupInvocations = capabilities.maxWorkgroupInvocations,
        .maxWorkgroupCount = capabilities.maxWorkgroupCount,
        .subgroups = capabilities.subgroups,
        .multiview = capabilities.multiview,
        .externalImages = capabilities.externalImages,
        .externalFramebuffers = capabilities.externalFramebuffers,
        .frameImports = readByte(capabilities.frameImports),
        .frameFormats = readByte(capabilities.frameFormats),
        .foveatedImages = capabilities.foveatedImages,
        .shadingRateTile = capabilities.shadingRateTile,
        .sparseImages = capabilities.sparseImages,
        .maxUniformBlockSize = readSize(capabilities.maxUniformBlockSize),
    };
}

Device::FormatSupport DescriptionReader::read(const GraphicsDeviceClient::FormatSupport& support) noexcept {
    return {
        .sample = support.sample,
        .filter = support.filter,
        .render = support.render,
        .blend = support.blend,
        .storage = support.storage,
        .mipmaps = support.mipmaps,
        .blockCopies = support.blockCopies,
        .compareFilter = support.compareFilter,
        .sparse = support.sparse,
        .sampleCounts = readByte(support.sampleCounts),
        .sampledCounts = readByte(support.sampledCounts),
    };
}

Surface::Size DescriptionReader::read(const GraphicsDeviceClient::Size& size) noexcept {
    return {.width = size.width, .height = size.height, .windowWidth = size.windowWidth, .windowHeight = size.windowHeight};
}

Device::NativeImage DescriptionReader::read(const NativeInteropClient::Image& image) noexcept {
    return {.handle = image.handle, .format = image.format, .state = image.state};
}

Device::NativeBuffer DescriptionReader::read(const NativeInteropClient::Buffer& buffer) noexcept {
    return {.handle = buffer.handle, .offset = buffer.offset, .state = buffer.state};
}

Device::NativeScope DescriptionReader::read(const NativeInteropClient::Scope& scope) noexcept {
    return {.commands = scope.commands, .encoder = scope.encoder, .target = scope.target, .colorFormat = scope.colorFormat, .depthFormat = scope.depthFormat, .samples = static_cast<int>(scope.samples)};
}

Device::BufferDesc DescriptionReader::read(const GraphicsDeviceClient::BufferOptions& options) {
    const Device::BufferUsage usage{
        .vertex = options.usage.vertex,
        .index = options.usage.index,
        .uniform = options.usage.uniform,
        .storage = options.usage.storage,
        .indirect = options.usage.indirect,
        .copySource = options.usage.copySource,
        .copyDestination = options.usage.copyDestination,
    };
    return {.size = readSize(options.size), .data = options.data, .usage = usage, .update = core::ContractEnums::check(options.update, "buffer update"), .label = options.label, .kept = {options.kept}};
}

Device::ViewDesc DescriptionReader::read(const GraphicsDeviceClient::ViewOptions& options) {
    return {
        .image = {options.image},
        .type = core::ContractEnums::check(options.type, "texture type"),
        .baseMipLevel = options.baseMipLevel,
        .mipLevels = options.mipLevels,
        .baseLayer = options.baseLayer,
        .layers = options.layers,
        .label = options.label,
        .kept = {options.kept},
    };
}

Device::SamplerDesc DescriptionReader::read(const GraphicsDeviceClient::SamplerOptions& options) {
    Device::SamplerDesc desc{
        .minification = core::ContractEnums::check(options.minification, "filter"),
        .magnification = core::ContractEnums::check(options.magnification, "filter"),
        .mipmap = core::ContractEnums::check(options.mipmap, "filter"),
        .wrapU = core::ContractEnums::check(options.wrapU, "wrap"),
        .wrapV = core::ContractEnums::check(options.wrapV, "wrap"),
        .wrapW = core::ContractEnums::check(options.wrapW, "wrap"),
        .minLod = options.minLod,
        .maxLod = options.maxLod,
        .lodBias = options.lodBias,
        .maxAnisotropy = options.maxAnisotropy,
        .borderColor = core::ContractEnums::check(options.borderColor, "border color"),
        .label = options.label,
        .kept = {options.kept},
    };
    if (options.compares) {
        desc.compare = core::ContractEnums::check(options.compare, "comparison");
    }

    return desc;
}

Device::ExternalImage DescriptionReader::read(const GraphicsDeviceClient::ExternalImage& image) {
    return {
        .kind = core::ContractEnums::check(image.kind, "kind of an external image"),
        .handle = image.handle,
        .width = image.width,
        .height = image.height,
        .layer = image.layer,
        .layers = image.layers,
        .format = core::ContractEnums::check(image.format, "pixel format"),
        .foveation = image.foveation,
        .label = image.label,
        .kept = {image.kept},
    };
}

Device::IndirectDraws DescriptionReader::read(const GraphicsDeviceClient::IndirectDraws& draws) {
    return {
        .arguments = {draws.arguments},
        .offset = readSize(draws.offset),
        .count = draws.count,
        .stride = readSize(draws.stride),
        .countBuffer = {draws.countBuffer},
        .countOffset = readSize(draws.countOffset),
    };
}

Device::ComputePipelineDesc DescriptionReader::read(const GraphicsDeviceClient::ComputePipelineOptions& options, core::SerialQueue* queue) noexcept {
    return {.program = {options.program}, .compileQueue = queue, .label = options.label, .kept = {options.kept}};
}

Device::ImageDesc DescriptionReader::read(const GraphicsDeviceClient::ImageOptions& options) {
    return {
        .type = core::ContractEnums::check(options.type, "texture type"),
        .width = options.width,
        .height = options.height,
        .layers = options.layers,
        .mipLevels = options.mipLevels,
        .sampleCount = options.sampleCount,
        .format = core::ContractEnums::check(options.format, "pixel format"),
        .kind = core::ContractEnums::check(options.kind, "kind of an image"),
        .transient = options.transient,
        .tilePool = {options.tilePool},
        .levels = readAll(options.levels, levels),
        .label = options.label,
        .kept = {options.kept},
    };
}

Device::ProgramDesc DescriptionReader::read(const GraphicsDeviceClient::ProgramOptions& options) {
    return {
        .vertex = readStage(options.vertex),
        .fragment = readStage(options.fragment),
        .compute = readStage(options.compute),
        .workgroupSize = {options.workgroupSizeX, options.workgroupSizeY, options.workgroupSizeZ},
        .attributes = readAll(options.attributes, inputs),
        .blocks = readAll(options.blocks, blocks),
        .storageBuffers = readAll(options.storageBuffers, storageBindings),
        .storageImages = readAll(options.storageImages, storageImageBindings),
        .textures = readAll(options.textures, textureBindings),
        .samplers = readAll(options.samplers, samplerBindings),
        .pairs = readAll(options.pairs, pairs),
        .frames = readAll(options.frames, frames),
        .views = options.views,
        .constants = options.constants,
        .label = options.label,
        .kept = {options.kept},
    };
}

Device::PipelineDesc DescriptionReader::read(const GraphicsDeviceClient::PipelineOptions& options, core::SerialQueue* queue) {
    return {
        .program = {options.program},
        .buffers = readAll(options.buffers, layouts),
        .attributes = readAll(options.attributes, attributes),
        .primitive = core::ContractEnums::check(options.primitive, "primitive"),
        .indexType = core::ContractEnums::check(options.indexType, "index type"),
        .colors = readAll(options.colors, targets),
        .depthStencil = readDepthStencil(options.depthStencil),
        .cullMode = core::ContractEnums::check(options.cullMode, "cull mode"),
        .frontFace = core::ContractEnums::check(options.frontFace, "front face"),
        .sampleCount = options.sampleCount,
        .alphaToCoverage = options.alphaToCoverage,
        .swapchain = options.swapchain,
        .coarseShading = options.coarseShading,
        .compileQueue = queue,
        .label = options.label,
        .kept = {options.kept},
    };
}

Device::PassDesc DescriptionReader::read(const GraphicsDeviceClient::PassOptions& options) {
    Device::PassDesc desc{
        .colors = readAll(options.colors, attachments),
        .load = core::ContractEnums::check(options.load, "load"),
        .clear = options.clear,
        .clearDepth = options.clearDepth,
        .clearStencil = readByte(options.clearStencil),
        .label = options.label,
        .surface = options.surface,
        .views = options.views,
        .queries = {options.queries},
        .shadingRates = {options.shadingRates},
    };
    if (options.depthStencil.image != 0) {
        desc.depthStencil = readAttachment(options.depthStencil);
    }

    return desc;
}

Device::BundleDesc DescriptionReader::read(const GraphicsDeviceClient::BundleOptions& options) {
    Device::BundleDesc desc{.colors = readAll(options.colors, formats), .sampleCount = options.sampleCount, .views = options.views, .swapchain = options.swapchain, .label = options.label};
    if (options.hasDepthStencil) {
        desc.depthStencil = core::ContractEnums::check(options.depthStencil, "pixel format");
    }

    return desc;
}

Device::Bindings DescriptionReader::readBindings(const GraphicsDeviceClient::Bindings& bindings) {
    if (!bindings.storageImages.empty() || !bindings.storageLevels.empty()) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The draws of a pass read no storage images, which only dispatches write.");
    }

    Device::Bindings read{.indexBuffer = {bindings.indexBuffer}, .indexOffset = bindings.indexOffset, .uniformBuffers = readRanges(bindings)};
    readSlots(bindings.vertexBuffers, read.vertexBuffers, "vertex buffers");
    readSlots(bindings.vertexOffsets, read.vertexOffsets, "offsets of vertex buffers");
    readSlots(bindings.storageBuffers, read.storageBuffers, "storage buffers");
    readSlots(bindings.textures, read.textures, "textures");
    readSlots(bindings.samplers, read.samplers, "samplers");
    return read;
}

Device::ComputeBindings DescriptionReader::readComputeBindings(const GraphicsDeviceClient::Bindings& bindings) {
    if (!bindings.vertexBuffers.empty() || !bindings.vertexOffsets.empty() || bindings.indexBuffer != 0) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "Dispatches read no vertex buffers and no index buffer.");
    }

    std::array<Device::Image, Device::kMaxStorageImages> images{};
    std::array<int, Device::kMaxStorageImages> mipLevels{};
    readSlots(bindings.storageImages, images, "storage images");
    readSlots(bindings.storageLevels, mipLevels, "mip levels of storage images");

    Device::ComputeBindings read{.uniformBuffers = readRanges(bindings)};
    readSlots(bindings.storageBuffers, read.storageBuffers, "storage buffers");
    readSlots(bindings.textures, read.textures, "textures");
    readSlots(bindings.samplers, read.samplers, "samplers");
    for (std::size_t slot = 0; slot < images.size(); ++slot) {
        read.storageImages[slot] = {.image = images[slot], .mipLevel = mipLevels[slot]};
    }

    return read;
}

std::array<Device::BufferRange, Device::kMaxBlocks> DescriptionReader::readRanges(const GraphicsDeviceClient::Bindings& bindings) {
    std::array<Device::Buffer, Device::kMaxBlocks> buffers{};
    std::array<std::uint64_t, Device::kMaxBlocks> offsets{};
    readSlots(bindings.uniformBuffers, buffers, "uniform buffers");
    readSlots(bindings.uniformOffsets, offsets, "offsets of uniform buffers");

    std::array<Device::BufferRange, Device::kMaxBlocks> ranges{};
    for (std::size_t slot = 0; slot < ranges.size(); ++slot) {
        ranges[slot] = {.buffer = buffers[slot], .offset = readSize(offsets[slot])};
    }

    return ranges;
}

std::span<const Device::ImageWrite> DescriptionReader::read(std::span<const HaylenGpuGraphicsDeviceImageWrite> values) {
    return readAll(values, writes);
}

std::span<const Device::TileBinding> DescriptionReader::read(std::span<const HaylenGpuGraphicsDeviceTileBinding> values) {
    return readAll(values, tiles);
}

std::span<const Device::NativeUse> DescriptionReader::read(std::span<const HaylenGpuNativeInteropUse> values) {
    return readAll(values, uses);
}

std::span<const std::byte> DescriptionReader::readItem(HaylenBytes pixels) noexcept {
    return core::ContractValues::fromC(pixels);
}

Device::Attribute DescriptionReader::readItem(const HaylenGpuGraphicsDeviceAttribute& item) noexcept {
    const GraphicsDeviceClient::Attribute attribute = GraphicsDeviceClient::Attribute::fromC(item);
    return {.location = attribute.location, .name = attribute.name};
}

Device::BlockBinding DescriptionReader::readItem(const HaylenGpuGraphicsDeviceBlockBinding& item) noexcept {
    const GraphicsDeviceClient::BlockBinding binding = GraphicsDeviceClient::BlockBinding::fromC(item);
    return {.slot = binding.slot, .stages = {.vertex = binding.vertex, .fragment = binding.fragment, .compute = binding.compute}, .size = binding.size, .binding = binding.binding, .set = binding.set, .glslName = binding.glslName};
}

Device::StorageBinding DescriptionReader::readItem(const HaylenGpuGraphicsDeviceStorageBinding& item) {
    const GraphicsDeviceClient::StorageBinding binding = GraphicsDeviceClient::StorageBinding::fromC(item);
    return {.slot = binding.slot, .stage = core::ContractEnums::check(binding.stage, "stage"), .size = binding.size, .stride = binding.stride, .binding = binding.binding, .set = binding.set, .writable = binding.writable};
}

Device::StorageImageBinding DescriptionReader::readItem(const HaylenGpuGraphicsDeviceStorageImageBinding& item) {
    const GraphicsDeviceClient::StorageImageBinding binding = GraphicsDeviceClient::StorageImageBinding::fromC(item);
    return {
        .slot = binding.slot,
        .type = core::ContractEnums::check(binding.type, "texture type"),
        .format = core::ContractEnums::check(binding.format, "pixel format"),
        .readable = binding.readable,
        .binding = binding.binding,
        .set = binding.set,
    };
}

Device::TextureBinding DescriptionReader::readItem(const HaylenGpuGraphicsDeviceTextureBinding& item) {
    const GraphicsDeviceClient::TextureBinding binding = GraphicsDeviceClient::TextureBinding::fromC(item);
    return {
        .slot = binding.slot,
        .stage = core::ContractEnums::check(binding.stage, "stage"),
        .type = core::ContractEnums::check(binding.type, "texture type"),
        .sampleType = core::ContractEnums::check(binding.sampleType, "sample type"),
        .multisampled = binding.multisampled,
        .binding = binding.binding,
        .set = binding.set,
    };
}

Device::SamplerBinding DescriptionReader::readItem(const HaylenGpuGraphicsDeviceSamplerBinding& item) {
    const GraphicsDeviceClient::SamplerBinding binding = GraphicsDeviceClient::SamplerBinding::fromC(item);
    return {.slot = binding.slot, .stage = core::ContractEnums::check(binding.stage, "stage"), .type = core::ContractEnums::check(binding.type, "sampler type"), .binding = binding.binding, .set = binding.set};
}

Device::TexturePair DescriptionReader::readItem(const HaylenGpuGraphicsDeviceTexturePair& item) {
    const GraphicsDeviceClient::TexturePair pair = GraphicsDeviceClient::TexturePair::fromC(item);
    return {.stage = core::ContractEnums::check(pair.stage, "stage"), .texture = pair.texture, .sampler = pair.sampler, .glslName = pair.glslName};
}

Device::FrameBinding DescriptionReader::readItem(const HaylenGpuGraphicsDeviceFrameBinding& item) {
    const GraphicsDeviceClient::FrameBinding binding = GraphicsDeviceClient::FrameBinding::fromC(item);
    Device::FrameBinding read{.stage = core::ContractEnums::check(binding.stage, "stage"), .texture = binding.texture};
    if (binding.planes) {
        read.planes = Device::FrameBinding::Planes{.chroma = binding.chroma, .conversion = binding.conversion};
    }

    return read;
}

Device::VertexBufferLayout DescriptionReader::readItem(const HaylenGpuGraphicsDeviceVertexBufferLayout& item) noexcept {
    return {.stride = item.stride, .perInstance = item.perInstance};
}

Device::VertexAttribute DescriptionReader::readItem(const HaylenGpuGraphicsDeviceVertexAttribute& item) {
    const GraphicsDeviceClient::VertexAttribute attribute = GraphicsDeviceClient::VertexAttribute::fromC(item);
    return {.location = attribute.location, .buffer = attribute.buffer, .offset = attribute.offset, .format = core::ContractEnums::check(attribute.format, "vertex format")};
}

Device::ColorTarget DescriptionReader::readItem(const HaylenGpuGraphicsDeviceColorTarget& item) {
    const GraphicsDeviceClient::ColorTarget target = GraphicsDeviceClient::ColorTarget::fromC(item);
    const std::uint32_t mask = target.writeMask & static_cast<std::uint32_t>(Device::ColorMask::All);
    return {.format = core::ContractEnums::check(target.format, "pixel format"), .writeMask = static_cast<Device::ColorMask>(mask), .blend = readBlend(target.blend)};
}

Device::ColorAttachment DescriptionReader::readItem(const HaylenGpuGraphicsDeviceColorAttachment& item) {
    const GraphicsDeviceClient::ColorAttachment attachment = GraphicsDeviceClient::ColorAttachment::fromC(item);
    return {
        .image = {attachment.image},
        .mipLevel = attachment.mipLevel,
        .layer = attachment.layer,
        .load = core::ContractEnums::check(attachment.load, "load"),
        .store = core::ContractEnums::check(attachment.store, "store"),
        .clear = attachment.clear,
        .resolve = {attachment.resolve},
        .resolveMipLevel = attachment.resolveMipLevel,
        .resolveLayer = attachment.resolveLayer,
    };
}

Device::ImageWrite DescriptionReader::readItem(const HaylenGpuGraphicsDeviceImageWrite& item) noexcept {
    const GraphicsDeviceClient::ImageWrite write = GraphicsDeviceClient::ImageWrite::fromC(item);
    return {.image = {write.image}, .mipLevel = write.mipLevel, .layer = write.layer, .region = {.x = write.x, .y = write.y, .width = write.width, .height = write.height}, .pixels = write.pixels};
}

Device::TileBinding DescriptionReader::readItem(const HaylenGpuGraphicsDeviceTileBinding& item) noexcept {
    const GraphicsDeviceClient::TileBinding binding = GraphicsDeviceClient::TileBinding::fromC(item);
    return {.image = {binding.image}, .mipLevel = binding.mipLevel, .x = binding.x, .y = binding.y, .bound = binding.bound};
}

Device::NativeUse DescriptionReader::readItem(const HaylenGpuNativeInteropUse& item) noexcept {
    return {.image = {item.image}, .buffer = {item.buffer}, .state = item.state};
}

PixelFormat DescriptionReader::readItem(std::uint32_t format) {
    return core::ContractEnums::check(static_cast<PixelFormat>(format), "pixel format");
}

Device::StageCode DescriptionReader::readStage(const GraphicsDeviceClient::StageCode& code) noexcept {
    return {.source = code.source, .bytecode = code.bytecode, .entry = code.entry, .profile = code.profile};
}

Device::Blend DescriptionReader::readBlend(const GraphicsDeviceClient::Blend& blend) {
    return {
        .enabled = blend.enabled,
        .sourceColor = core::ContractEnums::check(blend.sourceColor, "blend factor"),
        .destinationColor = core::ContractEnums::check(blend.destinationColor, "blend factor"),
        .colorOperation = core::ContractEnums::check(blend.colorOperation, "blend operation"),
        .sourceAlpha = core::ContractEnums::check(blend.sourceAlpha, "blend factor"),
        .destinationAlpha = core::ContractEnums::check(blend.destinationAlpha, "blend factor"),
        .alphaOperation = core::ContractEnums::check(blend.alphaOperation, "blend operation"),
    };
}

Device::StencilFace DescriptionReader::readFace(const GraphicsDeviceClient::StencilFace& face) {
    return {
        .compare = core::ContractEnums::check(face.compare, "comparison"),
        .fail = core::ContractEnums::check(face.fail, "stencil operation"),
        .depthFail = core::ContractEnums::check(face.depthFail, "stencil operation"),
        .pass = core::ContractEnums::check(face.pass, "stencil operation"),
    };
}

Device::DepthStencil DescriptionReader::readDepthStencil(const GraphicsDeviceClient::DepthStencil& state) {
    Device::DepthStencil read{
        .depthCompare = core::ContractEnums::check(state.depthCompare, "comparison"),
        .depthWrite = state.depthWrite,
        .stencilEnabled = state.stencilEnabled,
        .stencilFront = readFace(state.stencilFront),
        .stencilBack = readFace(state.stencilBack),
        .stencilReadMask = readByte(state.stencilReadMask),
        .stencilWriteMask = readByte(state.stencilWriteMask),
        .depthBias = state.depthBias,
        .depthBiasSlope = state.depthBiasSlope,
    };
    if (state.attached) {
        read.format = core::ContractEnums::check(state.format, "pixel format");
    }

    return read;
}

Device::DepthStencilAttachment DescriptionReader::readAttachment(const GraphicsDeviceClient::DepthStencilAttachment& attachment) {
    return {
        .image = {attachment.image},
        .mipLevel = attachment.mipLevel,
        .layer = attachment.layer,
        .depthLoad = core::ContractEnums::check(attachment.depthLoad, "load"),
        .depthStore = core::ContractEnums::check(attachment.depthStore, "store"),
        .clearDepth = attachment.clearDepth,
        .stencilLoad = core::ContractEnums::check(attachment.stencilLoad, "load"),
        .stencilStore = core::ContractEnums::check(attachment.stencilStore, "store"),
        .clearStencil = readByte(attachment.clearStencil),
        .resolve = {attachment.resolve},
        .resolveMipLevel = attachment.resolveMipLevel,
        .resolveLayer = attachment.resolveLayer,
        .resolveMode = core::ContractEnums::check(attachment.resolveMode, "depth resolve"),
    };
}

} // namespace haylen::gpu
