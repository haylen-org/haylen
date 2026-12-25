#include "gpu/DescriptionWriter.hpp"

#include <bit>
#include <cstddef>

#include "haylen/core/ContractValues.hpp"

namespace haylen::gpu {

template <typename Item, typename Written> std::span<const Written> DescriptionWriter::writeAll(std::span<const Item> items, std::vector<Written>& list) {
    list.clear();
    list.reserve(items.size());
    for (const Item& item : items) {
        list.push_back(writeItem(item));
    }

    return list;
}

DeviceCapabilities DescriptionWriter::write(const Device::Capabilities& capabilities) noexcept {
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
        .zeroToOneDepth = capabilities.depthRange == math::Mat4::DepthRange::ZeroToOne,
        .independentBlend = capabilities.independentBlend,
        .depthResolves = capabilities.depthResolves,
        .memorylessAttachments = capabilities.memorylessAttachments,
        .mobileGpu = capabilities.mobileGpu,
        .gpuTiming = capabilities.gpuTiming,
        .passTiming = capabilities.passTiming,
        .occlusionQueries = capabilities.occlusionQueries,
        .maxAnisotropy = capabilities.maxAnisotropy,
        .maxLodBias = capabilities.maxLodBias,
        .borderColors = capabilities.borderColors,
        .maxBufferSize = capabilities.maxBufferSize,
        .maxVertexStorageBuffers = capabilities.maxVertexStorageBuffers,
        .maxFragmentStorageBuffers = capabilities.maxFragmentStorageBuffers,
        .maxStorageBufferSize = capabilities.maxStorageBufferSize,
        .indirectBuffers = capabilities.indirectBuffers,
        .multiDrawIndirect = capabilities.multiDrawIndirect,
        .indirectDrawCount = capabilities.indirectDrawCount,
        .indirectFirstInstance = capabilities.indirectFirstInstance,
        .nativeBundles = capabilities.nativeBundles,
        .compute = capabilities.compute,
        .maxComputeStorageBuffers = capabilities.maxComputeStorageBuffers,
        .maxStorageImages = capabilities.maxStorageImages,
        .readableStorageImages = capabilities.readableStorageImages,
        .maxWorkgroupSizeX = capabilities.maxWorkgroupSize[0],
        .maxWorkgroupSizeY = capabilities.maxWorkgroupSize[1],
        .maxWorkgroupSizeZ = capabilities.maxWorkgroupSize[2],
        .maxWorkgroupInvocations = capabilities.maxWorkgroupInvocations,
        .maxWorkgroupCount = capabilities.maxWorkgroupCount,
        .subgroups = capabilities.subgroups,
        .multiview = capabilities.multiview,
        .shadingRateTile = capabilities.shadingRateTile,
        .sparseImages = capabilities.sparseImages,
        .externalImages = capabilities.externalImages,
        .externalFramebuffers = capabilities.externalFramebuffers,
        .foveatedImages = capabilities.foveatedImages,
        .frameImports = capabilities.frameImports,
        .frameFormats = capabilities.frameFormats,
        .maxUniformBlockSize = capabilities.maxUniformBlockSize,
    };
}

GraphicsDeviceClient::FormatSupport DescriptionWriter::write(const Device::FormatSupport& support) noexcept {
    return {
        .sample = support.sample,
        .filter = support.filter,
        .render = support.render,
        .blend = support.blend,
        .storage = support.storage,
        .mipmaps = support.mipmaps,
        .blockCopies = support.blockCopies,
        .sparse = support.sparse,
        .compareFilter = support.compareFilter,
        .sampleCounts = support.sampleCounts,
        .sampledCounts = support.sampledCounts,
    };
}

GraphicsDeviceClient::Size DescriptionWriter::write(const Surface::Size& size) noexcept {
    return {.width = size.width, .height = size.height, .windowWidth = size.windowWidth, .windowHeight = size.windowHeight};
}

NativeInteropClient::Image DescriptionWriter::write(const Device::NativeImage& image) noexcept {
    return {.handle = image.handle, .format = image.format, .state = image.state};
}

NativeInteropClient::Buffer DescriptionWriter::write(const Device::NativeBuffer& buffer) noexcept {
    return {.handle = buffer.handle, .offset = buffer.offset, .state = buffer.state};
}

NativeInteropClient::Scope DescriptionWriter::write(const Device::NativeScope& scope) noexcept {
    return {.commands = scope.commands, .encoder = scope.encoder, .target = scope.target, .colorFormat = scope.colorFormat, .depthFormat = scope.depthFormat, .samples = static_cast<std::uint32_t>(scope.samples)};
}

GraphicsDeviceClient::BufferOptions DescriptionWriter::write(const Device::BufferDesc& desc) noexcept {
    const GraphicsDeviceClient::BufferUsage usage{
        .vertex = desc.usage.vertex,
        .index = desc.usage.index,
        .uniform = desc.usage.uniform,
        .storage = desc.usage.storage,
        .indirect = desc.usage.indirect,
        .copySource = desc.usage.copySource,
        .copyDestination = desc.usage.copyDestination,
    };
    return {.size = desc.size, .data = desc.data, .usage = usage, .update = desc.update, .label = desc.label, .kept = desc.kept.id};
}

GraphicsDeviceClient::ViewOptions DescriptionWriter::write(const Device::ViewDesc& desc) noexcept {
    return {
        .image = desc.image.id,
        .type = desc.type,
        .baseMipLevel = desc.baseMipLevel,
        .mipLevels = desc.mipLevels,
        .baseLayer = desc.baseLayer,
        .layers = desc.layers,
        .label = desc.label,
        .kept = desc.kept.id,
    };
}

GraphicsDeviceClient::SamplerOptions DescriptionWriter::write(const Device::SamplerDesc& desc) noexcept {
    return {
        .minification = desc.minification,
        .magnification = desc.magnification,
        .mipmap = desc.mipmap,
        .wrapU = desc.wrapU,
        .wrapV = desc.wrapV,
        .wrapW = desc.wrapW,
        .minLod = desc.minLod,
        .maxLod = desc.maxLod,
        .lodBias = desc.lodBias,
        .maxAnisotropy = desc.maxAnisotropy,
        .compares = desc.compare.has_value(),
        .compare = desc.compare.value_or(CompareFunction::Always),
        .borderColor = desc.borderColor,
        .label = desc.label,
        .kept = desc.kept.id,
    };
}

GraphicsDeviceClient::ExternalImage DescriptionWriter::write(const Device::ExternalImage& image) noexcept {
    return {
        .kind = image.kind,
        .handle = image.handle,
        .width = image.width,
        .height = image.height,
        .layer = image.layer,
        .layers = image.layers,
        .format = image.format,
        .foveation = image.foveation,
        .label = image.label,
        .kept = image.kept.id,
    };
}

GraphicsDeviceClient::IndirectDraws DescriptionWriter::write(const Device::IndirectDraws& draws) noexcept {
    return {
        .arguments = draws.arguments.id,
        .offset = draws.offset,
        .count = draws.count,
        .stride = draws.stride,
        .countBuffer = draws.countBuffer.id,
        .countOffset = draws.countOffset,
    };
}

GraphicsDeviceClient::ComputePipelineOptions DescriptionWriter::write(const Device::ComputePipelineDesc& desc, GraphicsQueueClient queue) noexcept {
    return {.program = desc.program.id, .queue = queue, .label = desc.label, .kept = desc.kept.id};
}

GraphicsDeviceClient::ImageOptions DescriptionWriter::write(const Device::ImageDesc& desc) {
    return {
        .type = desc.type,
        .width = desc.width,
        .height = desc.height,
        .layers = desc.layers,
        .mipLevels = desc.mipLevels,
        .sampleCount = desc.sampleCount,
        .format = desc.format,
        .kind = desc.kind,
        .transient = desc.transient,
        .tilePool = desc.tilePool.id,
        .levels = writeAll(desc.levels, levels),
        .label = desc.label,
        .kept = desc.kept.id,
    };
}

GraphicsDeviceClient::ProgramOptions DescriptionWriter::write(const Device::ProgramDesc& desc) {
    return {
        .vertex = writeStage(desc.vertex),
        .fragment = writeStage(desc.fragment),
        .compute = writeStage(desc.compute),
        .workgroupSizeX = desc.workgroupSize[0],
        .workgroupSizeY = desc.workgroupSize[1],
        .workgroupSizeZ = desc.workgroupSize[2],
        .attributes = writeAll(desc.attributes, inputs),
        .blocks = writeAll(desc.blocks, blocks),
        .storageBuffers = writeAll(desc.storageBuffers, storageBindings),
        .storageImages = writeAll(desc.storageImages, storageImageBindings),
        .textures = writeAll(desc.textures, textureBindings),
        .samplers = writeAll(desc.samplers, samplerBindings),
        .pairs = writeAll(desc.pairs, pairs),
        .frames = writeAll(desc.frames, frames),
        .views = desc.views,
        .constants = desc.constants,
        .label = desc.label,
        .kept = desc.kept.id,
    };
}

GraphicsDeviceClient::PipelineOptions DescriptionWriter::write(const Device::PipelineDesc& desc, GraphicsQueueClient queue) {
    return {
        .program = desc.program.id,
        .buffers = writeAll(desc.buffers, layouts),
        .attributes = writeAll(desc.attributes, attributes),
        .primitive = desc.primitive,
        .indexType = desc.indexType,
        .colors = writeAll(desc.colors, targets),
        .depthStencil = writeDepthStencil(desc.depthStencil),
        .cullMode = desc.cullMode,
        .frontFace = desc.frontFace,
        .sampleCount = desc.sampleCount,
        .alphaToCoverage = desc.alphaToCoverage,
        .swapchain = desc.swapchain,
        .coarseShading = desc.coarseShading,
        .queue = queue,
        .label = desc.label,
        .kept = desc.kept.id,
    };
}

GraphicsDeviceClient::PassOptions DescriptionWriter::write(const Device::PassDesc& desc) {
    return {
        .colors = writeAll(desc.colors, attachments),
        .depthStencil = writeAttachment(desc.depthStencil.value_or(Device::DepthStencilAttachment())),
        .load = desc.load,
        .clear = desc.clear,
        .clearDepth = desc.clearDepth,
        .clearStencil = desc.clearStencil,
        .label = desc.label,
        .surface = desc.surface,
        .views = desc.views,
        .queries = desc.queries.id,
        .shadingRates = desc.shadingRates.id,
    };
}

GraphicsDeviceClient::BundleOptions DescriptionWriter::write(const Device::BundleDesc& desc) {
    return {
        .colors = writeAll(desc.colors, formats),
        .hasDepthStencil = desc.depthStencil.has_value(),
        .depthStencil = desc.depthStencil.value_or(PixelFormat::Rgba8),
        .sampleCount = desc.sampleCount,
        .views = desc.views,
        .swapchain = desc.swapchain,
        .label = desc.label,
    };
}

// The handles of the device are structs of one id, so an array of them is an array of the handles of the contract.
GraphicsDeviceClient::Bindings DescriptionWriter::write(const Device::Bindings& bindings) noexcept {
    writeRanges(bindings.uniformBuffers);
    vertexBuffers = std::bit_cast<decltype(vertexBuffers)>(bindings.vertexBuffers);
    storageBuffers = std::bit_cast<decltype(storageBuffers)>(bindings.storageBuffers);
    textures = std::bit_cast<decltype(textures)>(bindings.textures);
    samplers = std::bit_cast<decltype(samplers)>(bindings.samplers);
    return {
        .vertexBuffers = vertexBuffers,
        .vertexOffsets = bindings.vertexOffsets,
        .indexBuffer = bindings.indexBuffer.id,
        .indexOffset = bindings.indexOffset,
        .uniformBuffers = uniformBuffers,
        .uniformOffsets = uniformOffsets,
        .storageBuffers = storageBuffers,
        .textures = textures,
        .samplers = samplers,
    };
}

GraphicsDeviceClient::Bindings DescriptionWriter::write(const Device::ComputeBindings& bindings) noexcept {
    writeRanges(bindings.uniformBuffers);
    storageBuffers = std::bit_cast<decltype(storageBuffers)>(bindings.storageBuffers);
    textures = std::bit_cast<decltype(textures)>(bindings.textures);
    samplers = std::bit_cast<decltype(samplers)>(bindings.samplers);
    for (std::size_t slot = 0; slot < bindings.storageImages.size(); ++slot) {
        storageImages[slot] = bindings.storageImages[slot].image.id;
        storageLevels[slot] = bindings.storageImages[slot].mipLevel;
    }

    return {
        .uniformBuffers = uniformBuffers,
        .uniformOffsets = uniformOffsets,
        .storageBuffers = storageBuffers,
        .textures = textures,
        .samplers = samplers,
        .storageImages = storageImages,
        .storageLevels = storageLevels,
    };
}

void DescriptionWriter::writeRanges(const std::array<Device::BufferRange, Device::kMaxBlocks>& ranges) noexcept {
    for (std::size_t slot = 0; slot < ranges.size(); ++slot) {
        uniformBuffers[slot] = ranges[slot].buffer.id;
        uniformOffsets[slot] = ranges[slot].offset;
    }
}

std::span<const HaylenGpuGraphicsDeviceImageWrite> DescriptionWriter::write(std::span<const Device::ImageWrite> values) {
    return writeAll(values, writes);
}

std::span<const HaylenGpuGraphicsDeviceTileBinding> DescriptionWriter::write(std::span<const Device::TileBinding> values) {
    return writeAll(values, tiles);
}

std::span<const HaylenGpuNativeInteropUse> DescriptionWriter::write(std::span<const Device::NativeUse> values) {
    return writeAll(values, uses);
}

HaylenBytes DescriptionWriter::writeItem(std::span<const std::byte> pixels) noexcept {
    return core::ContractValues::toC(pixels);
}

HaylenGpuGraphicsDeviceAttribute DescriptionWriter::writeItem(const Device::Attribute& attribute) noexcept {
    return GraphicsDeviceClient::Attribute::toC({.location = attribute.location, .name = attribute.name});
}

HaylenGpuGraphicsDeviceBlockBinding DescriptionWriter::writeItem(const Device::BlockBinding& binding) noexcept {
    return GraphicsDeviceClient::BlockBinding::toC({
        .slot = binding.slot,
        .vertex = binding.stages.vertex,
        .fragment = binding.stages.fragment,
        .compute = binding.stages.compute,
        .size = binding.size,
        .binding = binding.binding,
        .set = binding.set,
        .glslName = binding.glslName,
    });
}

HaylenGpuGraphicsDeviceStorageBinding DescriptionWriter::writeItem(const Device::StorageBinding& binding) noexcept {
    return GraphicsDeviceClient::StorageBinding::toC({.slot = binding.slot, .stage = binding.stage, .size = binding.size, .stride = binding.stride, .binding = binding.binding, .set = binding.set, .writable = binding.writable});
}

HaylenGpuGraphicsDeviceStorageImageBinding DescriptionWriter::writeItem(const Device::StorageImageBinding& binding) noexcept {
    return GraphicsDeviceClient::StorageImageBinding::toC({.slot = binding.slot, .type = binding.type, .format = binding.format, .readable = binding.readable, .binding = binding.binding, .set = binding.set});
}

HaylenGpuGraphicsDeviceTextureBinding DescriptionWriter::writeItem(const Device::TextureBinding& binding) noexcept {
    return GraphicsDeviceClient::TextureBinding::toC({.slot = binding.slot, .stage = binding.stage, .type = binding.type, .sampleType = binding.sampleType, .multisampled = binding.multisampled, .binding = binding.binding, .set = binding.set});
}

HaylenGpuGraphicsDeviceSamplerBinding DescriptionWriter::writeItem(const Device::SamplerBinding& binding) noexcept {
    return GraphicsDeviceClient::SamplerBinding::toC({.slot = binding.slot, .stage = binding.stage, .type = binding.type, .binding = binding.binding, .set = binding.set});
}

HaylenGpuGraphicsDeviceTexturePair DescriptionWriter::writeItem(const Device::TexturePair& pair) noexcept {
    return GraphicsDeviceClient::TexturePair::toC({.stage = pair.stage, .texture = pair.texture, .sampler = pair.sampler, .glslName = pair.glslName});
}

HaylenGpuGraphicsDeviceFrameBinding DescriptionWriter::writeItem(const Device::FrameBinding& binding) noexcept {
    const Device::FrameBinding::Planes planes = binding.planes.value_or(Device::FrameBinding::Planes());
    return GraphicsDeviceClient::FrameBinding::toC({.stage = binding.stage, .texture = binding.texture, .planes = binding.planes.has_value(), .chroma = planes.chroma, .conversion = planes.conversion});
}

HaylenGpuGraphicsDeviceVertexBufferLayout DescriptionWriter::writeItem(const Device::VertexBufferLayout& layout) noexcept {
    return GraphicsDeviceClient::VertexBufferLayout::toC({.stride = layout.stride, .perInstance = layout.perInstance});
}

HaylenGpuGraphicsDeviceVertexAttribute DescriptionWriter::writeItem(const Device::VertexAttribute& attribute) noexcept {
    return GraphicsDeviceClient::VertexAttribute::toC({.location = attribute.location, .buffer = attribute.buffer, .offset = attribute.offset, .format = attribute.format});
}

HaylenGpuGraphicsDeviceColorTarget DescriptionWriter::writeItem(const Device::ColorTarget& target) noexcept {
    return GraphicsDeviceClient::ColorTarget::toC({.format = target.format, .writeMask = static_cast<std::uint32_t>(target.writeMask), .blend = writeBlend(target.blend)});
}

HaylenGpuGraphicsDeviceColorAttachment DescriptionWriter::writeItem(const Device::ColorAttachment& attachment) noexcept {
    return GraphicsDeviceClient::ColorAttachment::toC({
        .image = attachment.image.id,
        .mipLevel = attachment.mipLevel,
        .layer = attachment.layer,
        .load = attachment.load,
        .store = attachment.store,
        .clear = attachment.clear,
        .resolve = attachment.resolve.id,
        .resolveMipLevel = attachment.resolveMipLevel,
        .resolveLayer = attachment.resolveLayer,
    });
}

HaylenGpuGraphicsDeviceTileBinding DescriptionWriter::writeItem(const Device::TileBinding& binding) noexcept {
    return GraphicsDeviceClient::TileBinding::toC({.image = binding.image.id, .mipLevel = binding.mipLevel, .x = binding.x, .y = binding.y, .bound = binding.bound});
}

HaylenGpuGraphicsDeviceImageWrite DescriptionWriter::writeItem(const Device::ImageWrite& write) noexcept {
    return GraphicsDeviceClient::ImageWrite::toC({
        .image = write.image.id,
        .mipLevel = write.mipLevel,
        .layer = write.layer,
        .x = write.region.x,
        .y = write.region.y,
        .width = write.region.width,
        .height = write.region.height,
        .pixels = write.pixels,
    });
}

HaylenGpuNativeInteropUse DescriptionWriter::writeItem(const Device::NativeUse& use) noexcept {
    return NativeInteropClient::Use::toC({.image = use.image.id, .buffer = use.buffer.id, .state = use.state});
}

std::uint32_t DescriptionWriter::writeItem(PixelFormat format) noexcept {
    return static_cast<std::uint32_t>(format);
}

GraphicsDeviceClient::StageCode DescriptionWriter::writeStage(const Device::StageCode& code) noexcept {
    return {.source = code.source, .bytecode = code.bytecode, .entry = code.entry, .profile = code.profile};
}

GraphicsDeviceClient::Blend DescriptionWriter::writeBlend(const Device::Blend& blend) noexcept {
    return {
        .enabled = blend.enabled,
        .sourceColor = blend.sourceColor,
        .destinationColor = blend.destinationColor,
        .colorOperation = blend.colorOperation,
        .sourceAlpha = blend.sourceAlpha,
        .destinationAlpha = blend.destinationAlpha,
        .alphaOperation = blend.alphaOperation,
    };
}

GraphicsDeviceClient::StencilFace DescriptionWriter::writeFace(const Device::StencilFace& face) noexcept {
    return {.compare = face.compare, .fail = face.fail, .depthFail = face.depthFail, .pass = face.pass};
}

GraphicsDeviceClient::DepthStencil DescriptionWriter::writeDepthStencil(const Device::DepthStencil& state) noexcept {
    return {
        .attached = state.format.has_value(),
        .format = state.format.value_or(PixelFormat::Rgba8),
        .depthCompare = state.depthCompare,
        .depthWrite = state.depthWrite,
        .stencilEnabled = state.stencilEnabled,
        .stencilFront = writeFace(state.stencilFront),
        .stencilBack = writeFace(state.stencilBack),
        .stencilReadMask = state.stencilReadMask,
        .stencilWriteMask = state.stencilWriteMask,
        .depthBias = state.depthBias,
        .depthBiasSlope = state.depthBiasSlope,
    };
}

GraphicsDeviceClient::DepthStencilAttachment DescriptionWriter::writeAttachment(const Device::DepthStencilAttachment& attachment) noexcept {
    return {
        .image = attachment.image.id,
        .mipLevel = attachment.mipLevel,
        .layer = attachment.layer,
        .depthLoad = attachment.depthLoad,
        .depthStore = attachment.depthStore,
        .clearDepth = attachment.clearDepth,
        .stencilLoad = attachment.stencilLoad,
        .stencilStore = attachment.stencilStore,
        .clearStencil = attachment.clearStencil,
        .resolve = attachment.resolve.id,
        .resolveMipLevel = attachment.resolveMipLevel,
        .resolveLayer = attachment.resolveLayer,
        .resolveMode = attachment.resolveMode,
    };
}

} // namespace haylen::gpu
