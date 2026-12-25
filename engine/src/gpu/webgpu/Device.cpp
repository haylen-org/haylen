#include "gpu/webgpu/Device.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <format>
#include <limits>
#include <stdexcept>
#include <utility>

#include <emscripten/emscripten.h>

#include "gpu/FrameHold.hpp"
#include "gpu/ImageInfo.hpp"
#include "gpu/ImageRules.hpp"
#include "gpu/MappedReadback.hpp"
#include "gpu/ObjectRules.hpp"
#include "gpu/SparseTiles.hpp"
#include "gpu/SurfaceRules.hpp"
#include "gpu/webgpu/Conversions.hpp"
#include "gpu/webgpu/Staging.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/gpu/ContractError.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

// The page keeps the video frames of producers by id, in a browser that has `VideoFrame`, and WebGPU samples one as an external texture, in colors whatever the format of its planes, until the page closes the frame.
// clang-format off
EM_JS(int, haylen_js_webgpu_has_video_frames, (), {
    return typeof VideoFrame === "undefined" ? 0 : 1;
});

EM_JS(WGPUExternalTexture, haylen_js_import_external_texture, (WGPUDevice device, std::uint32_t frame, std::int32_t width, std::int32_t height), {
    const source = Module.haylenRuntime.videoFrames.get(frame >>> 0);
    if (!source || source.displayWidth !== width || source.displayHeight !== height) {
        return 0;
    }

    return WebGPU.importJsExternalTexture(WebGPU.getJsObject(device).importExternalTexture({ source }));
});
// clang-format on

namespace haylen::gpu::webgpu {

std::uintptr_t Device::lastGeneration = 0;
std::uintptr_t Device::countedGeneration = 0;
std::uint64_t Device::finishedFrames = 0;

std::unique_ptr<gpu::Device> Device::create(const std::optional<Surface>& surface, const DeviceOptions& options) {
    return std::make_unique<Device>(Connection::take(), surface, options.extendedRange, options.displayP3);
}

bool Device::prepare(const DeviceOptions& options) {
    return Connection::request(options) != Connection::Status::Pending;
}

Device::Device(std::unique_ptr<Connection> owned, const std::optional<Surface>& surface, bool extended, bool wideGamut) : connection(std::move(owned)), device(connection->getDevice()), queue(connection->getQueue()), capabilities(describeCapabilities(*connection)), extendedRange(extended), displayP3(wideGamut), swapchainFormat(extended ? PixelFormat::Rgba16Float : Swapchain::getPreferredFormat()), uniformRing(device, WGPUBufferUsage_Uniform, connection->getLimits().minUniformBufferOffsetAlignment, "haylen-uniforms"), uploads(device, WGPUBufferUsage_CopySrc, kCopyAlignment, "haylen-uploads"), mipmaps(device, connection->getLimits().minUniformBufferOffsetAlignment) {
    if (connection->hasFeature(WGPUFeatureName_TimestampQuery)) {
        timer = std::make_unique<GpuTimer>(device);
    }

    countedGeneration = generation;
    finishedFrames = 0;

    if (surface) {
        attachSurface(*surface);
    }
}

Device::~Device() {
    if (pass != nullptr) {
        wgpuRenderPassEncoderRelease(pass);
    }

    if (computePass != nullptr) {
        wgpuComputePassEncoderRelease(computePass);
    }

    if (encoder != nullptr) {
        wgpuCommandEncoderRelease(encoder);
    }

    swapchain.reset();
    surfaces.clear();

    // clang-format off
    pipelines.forEach([](PipelineRecord& record) {
        if (record.pipeline != nullptr) {
            wgpuRenderPipelineRelease(record.pipeline);
        }

        if (record.computePipeline != nullptr) {
            wgpuComputePipelineRelease(record.computePipeline);
        }
    });
    // clang-format on
    for (const CompiledPipeline& compiled : *compiledPipelines) {
        if (compiled.pipeline != nullptr) {
            wgpuRenderPipelineRelease(compiled.pipeline);
        }

        if (compiled.computePipeline != nullptr) {
            wgpuComputePipelineRelease(compiled.computePipeline);
        }
    }

    // clang-format off
    programs.forEach([](ProgramRecord& record) {
        for (WGPUShaderModule module : {record.vertex, record.fragment, record.compute}) {
            if (module != nullptr) {
                wgpuShaderModuleRelease(module);
            }
        }
    });
    // clang-format on
    for (const auto& [id, encoded] : renderBundles) {
        wgpuRenderBundleRelease(encoded.bundle);
    }

    samplers.forEach([](SamplerRecord& record) { wgpuSamplerRelease(record.sampler); });
    images.forEach([this](ImageRecord& record) { releaseImage(record); });
    buffers.forEach([this](BufferRecord& record) { retire(Retired::Kind::Buffer, record.buffer); });
    releaseRetired();

    for (const auto& [source, module] : modules) {
        wgpuShaderModuleRelease(module.module);
    }

    for (const auto& [key, layout] : pipelineLayouts) {
        wgpuPipelineLayoutRelease(layout);
    }

    for (const auto& [key, layout] : imageLayouts) {
        wgpuBindGroupLayoutRelease(layout);
    }

    for (const auto& [key, layout] : blockLayouts) {
        for (const auto& [reads, group] : layout->groups) {
            wgpuBindGroupRelease(group);
        }

        wgpuBindGroupLayoutRelease(layout->layout);
    }
}

// WebGPU renders and samples every uncompressed color format of the RHI, while 32-bit floats filter and blend only with their features, `Rg11B10Float` renders only with its own, and the depth format with a 32-bit float and stencil exists only with its own. Each family of compressed formats samples with its feature, and WebGPU has no HDR profile of ASTC. Shaders write the storage formats of its core as storage images. Its attachments take one or four samples, except the 32-bit floats, which WebGPU resolves into no image, so they take one. A cube takes faces as large as a flat image, and the core of WebGPU has cube arrays and views of ranges of mip levels and layers. The formats that render and filter generate their mip levels through the draws of `MipmapGenerator`. The core of WebGPU, which the device asks for, reads at least 8 storage buffers in each stage and draws with indirect arguments, and a uniform block holds what one binding of the adapter reads, at most what the uniform ring takes for a block. WebGPU resolves no depth, and a transient image is an attachment of its own memory.
gpu::Device::Capabilities Device::describeCapabilities(const Connection& connection) {
    const WGPULimits& limits = connection.getLimits();
    Capabilities result;
    result.maxImageSize = static_cast<int>(limits.maxTextureDimension2D);
    result.maxArrayLayers = static_cast<int>(limits.maxTextureArrayLayers);
    result.maxVolumeSize = static_cast<int>(limits.maxTextureDimension3D);
    result.maxCubeSize = static_cast<int>(limits.maxTextureDimension2D);
    result.cubeArrays = true;
    result.depthLayers = true;
    result.imageViews = true;
    result.multisampledTextures = true;
    result.independentBlend = true;
    result.depthResolves = 0;
    result.memorylessAttachments = false;
    result.externalImages = true;
    if (haylen_js_webgpu_has_video_frames() != 0) {
        result.frameImports = static_cast<std::uint8_t>(1U << static_cast<unsigned>(FrameKind::VideoFrame));
        result.frameFormats = static_cast<std::uint8_t>(1U << static_cast<unsigned>(FrameFormat::Rgba8));
    }

    result.gpuTiming = connection.hasFeature(WGPUFeatureName_TimestampQuery);
    result.passTiming = result.gpuTiming;
    result.occlusionQueries = true;
    result.maxAnisotropy = 16;
    result.maxBufferSize = static_cast<std::size_t>(std::min<std::uint64_t>(limits.maxBufferSize, std::numeric_limits<std::size_t>::max()));
    result.maxVertexStorageBuffers = static_cast<int>(std::min(limits.maxStorageBuffersPerShaderStage, static_cast<std::uint32_t>(kMaxStorageBuffers)));
    result.maxFragmentStorageBuffers = result.maxVertexStorageBuffers;
    result.maxStorageBufferSize = static_cast<std::size_t>(limits.maxStorageBufferBindingSize);
    result.indirectBuffers = true;
    result.indirectFirstInstance = connection.hasFeature(WGPUFeatureName_IndirectFirstInstance);
    result.nativeBundles = true;
    result.maxUniformBlockSize = static_cast<std::size_t>(std::min<std::uint64_t>(limits.maxUniformBufferBindingSize, UploadRing::kMaxBlockSize));
    result.subgroups = connection.hasFeature(WGPUFeatureName_Subgroups);

    // Every WebGPU device runs compute programs, whose storage images the WGSL of the browser reads too where it knows the language feature of read and write storage textures.
    result.compute = true;
    result.maxComputeStorageBuffers = result.maxVertexStorageBuffers;
    result.maxStorageImages = static_cast<int>(std::min(limits.maxStorageTexturesPerShaderStage, static_cast<std::uint32_t>(kMaxStorageImages)));
    result.readableStorageImages = wgpuInstanceHasWGSLLanguageFeature(connection.getInstance(), WGPUWGSLLanguageFeatureName_ReadonlyAndReadwriteStorageTextures) != 0U;
    result.maxWorkgroupSize = {static_cast<int>(limits.maxComputeWorkgroupSizeX), static_cast<int>(limits.maxComputeWorkgroupSizeY), static_cast<int>(limits.maxComputeWorkgroupSizeZ)};
    result.maxWorkgroupInvocations = static_cast<int>(limits.maxComputeInvocationsPerWorkgroup);
    result.maxWorkgroupCount = static_cast<int>(std::min(limits.maxComputeWorkgroupsPerDimension, static_cast<std::uint32_t>(std::numeric_limits<int>::max())));

    const bool floatBlending = connection.hasFeature(WGPUFeatureName_Float32Blendable);
    const bool floatFiltering = connection.hasFeature(WGPUFeatureName_Float32Filterable);
    const bool depthStencil32 = connection.hasFeature(WGPUFeatureName_Depth32FloatStencil8);
    const bool packedRenders = connection.hasFeature(WGPUFeatureName_RG11B10UfloatRenderable);
    for (std::size_t index = 0; index < result.formats.size(); ++index) {
        const auto format = static_cast<PixelFormat>(index);
        FormatSupport& support = result.formats[index];
        if (ImageInfo::isCompressed(format)) {
            support.sample = hasCompression(connection, ImageInfo::getCompression(format));
            support.filter = support.sample;
            support.blockCopies = support.sample && result.maxComputeStorageBuffers > 0;
            continue;
        }

        const bool exists = format != PixelFormat::Depth32FloatStencil8 || depthStencil32;
        const bool renders = exists && (format != PixelFormat::Rg11B10Float || packedRenders);
        const bool wideFloat = format == PixelFormat::R32Float || format == PixelFormat::Rg32Float || format == PixelFormat::Rgba32Float;
        const bool storage = format == PixelFormat::Rgba8 || format == PixelFormat::Rgba16Float || format == PixelFormat::R32Float || format == PixelFormat::Rg32Float || format == PixelFormat::Rgba32Float;
        support.sample = exists;
        support.render = renders;
        support.blend = renders && !ImageInfo::isDepth(format) && (!wideFloat || floatBlending);
        support.filter = !ImageInfo::isDepth(format) && (!wideFloat || floatFiltering);
        support.compareFilter = ImageInfo::isDepth(format) && exists;
        support.storage = storage;
        support.mipmaps = support.render && support.filter;
        support.sampleCounts = !renders ? std::uint8_t{0} : (wideFloat ? std::uint8_t{1} : std::uint8_t{1 | 4});
        support.sampledCounts = ImageInfo::isDepth(format) ? std::uint8_t{0} : static_cast<std::uint8_t>(support.sampleCounts & ~1U);
    }

    return result;
}

bool Device::hasCompression(const Connection& connection, ImageInfo::Compression compression) noexcept {
    switch (compression) {
    case ImageInfo::Compression::Bc:
        return connection.hasFeature(WGPUFeatureName_TextureCompressionBC);
    case ImageInfo::Compression::Etc2:
        return connection.hasFeature(WGPUFeatureName_TextureCompressionETC2);
    case ImageInfo::Compression::Astc:
        return connection.hasFeature(WGPUFeatureName_TextureCompressionASTC);
    case ImageInfo::Compression::None:
    case ImageInfo::Compression::AstcHdr:
        return false;
    }

    return false;
}

std::uint64_t Device::alignTo(std::uint64_t value, std::uint64_t alignment) noexcept {
    return (value + alignment - 1U) / alignment * alignment;
}

gpu::Language Device::getLanguage() const noexcept {
    return Language::Wgsl;
}

gpu::Api Device::getApi() const noexcept {
    return Api::WebGpu;
}

const gpu::Device::Capabilities& Device::getCapabilities() const noexcept {
    return capabilities;
}

NativeHandles Device::getNativeHandles() const noexcept {
    return {.api = Api::WebGpu, .device = reinterpret_cast<std::uintptr_t>(device)};
}

std::string Device::getAdapterName() const {
    return connection->getAdapterName();
}

std::optional<gpu::Device::GpuFrameTime> Device::getGpuFrameTime() const noexcept {
    return timer ? timer->getTime() : std::nullopt;
}

void Device::setPassTiming(bool enabled) {
    if (timer) {
        timer->setPassTiming(enabled);
    }
}

std::span<const gpu::Device::PassTime> Device::getPassTimes() const noexcept {
    return timer ? timer->getPassTimes() : std::span<const PassTime>();
}

void Device::readPools(std::vector<Pool>& pools) const {
    pools.assign({
        {.name = "buffers", .used = buffers.size(), .size = buffers.capacity()},
        {.name = "images", .used = images.size(), .size = images.capacity()},
        {.name = "samplers", .used = samplers.size(), .size = samplers.capacity()},
        {.name = "programs", .used = programs.size(), .size = programs.capacity()},
        {.name = "pipelines", .used = pipelines.size(), .size = pipelines.capacity()},
        {.name = "querySets", .used = querySets.size(), .size = querySets.capacity()},
        {.name = "bindGroups", .used = static_cast<int>(imageGroups.size()), .size = static_cast<int>(imageGroups.capacity())},
    });
}

bool Device::isLost() const noexcept {
    return connection->isLost();
}

// Buffers with data start mapped, which hands their contents over without a copy through the queue, and every size is a multiple of four bytes, which WebGPU maps, writes and copies in. A buffer that is not immutable takes the queue writes of a stream buffer or the copies of the writes into a dynamic buffer.
gpu::Device::Buffer Device::makeBuffer(const BufferDesc& desc) {
    if (isLost()) {
        return {buffers.reserve()};
    }

    const BufferRules::Description description = BufferRules::check(desc, capabilities);
    const std::size_t size = description.size;

    WGPUBufferDescriptor descriptor = WGPU_BUFFER_DESCRIPTOR_INIT;
    descriptor.label = Conversions::toText(desc.label);
    descriptor.usage = Conversions::toBufferUsage(desc.usage) | (desc.update == BufferUpdate::Immutable ? WGPUBufferUsage_None : WGPUBufferUsage_CopyDst);
    descriptor.size = alignTo(size, 4);
    descriptor.mappedAtCreation = !desc.data.empty();
    retired.hold(1).keep();
    WGPUBuffer buffer = wgpuDeviceCreateBuffer(device, &descriptor);
    if (buffer == nullptr) {
        throw std::runtime_error(std::format("The graphics device found no memory for a buffer of {} bytes.", size));
    }

    if (!desc.data.empty()) {
        std::memcpy(wgpuBufferGetMappedRange(buffer, 0, static_cast<std::size_t>(descriptor.size)), desc.data.data(), desc.data.size());
        wgpuBufferUnmap(buffer);
    }

    return {buffers.add({.buffer = buffer, .description = description}, desc.kept.id)};
}

// A compressed level copies whole blocks, so its extent reaches the edge of its last block.
void Device::writeLevel(WGPUTexture texture, int level, int width, int height, int depth, PixelFormat format, std::span<const std::byte> pixels) {
    const ImageInfo::Block block = ImageInfo::getBlock(format);
    const std::size_t rowBytes = ImageInfo::getRowBytes(format, width);
    const int rows = ImageInfo::getRowCount(format, height);
    const std::size_t bytes = rowBytes * static_cast<std::size_t>(rows) * static_cast<std::size_t>(depth);
    WGPUTexelCopyTextureInfo destination = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
    destination.texture = texture;
    destination.mipLevel = static_cast<std::uint32_t>(level);
    WGPUTexelCopyBufferLayout layout = WGPU_TEXEL_COPY_BUFFER_LAYOUT_INIT;
    layout.bytesPerRow = static_cast<std::uint32_t>(rowBytes);
    layout.rowsPerImage = static_cast<std::uint32_t>(rows);
    const auto blockWidth = static_cast<std::uint32_t>(block.width);
    const auto blockHeight = static_cast<std::uint32_t>(block.height);
    const auto columns = static_cast<std::uint32_t>((width + block.width - 1) / block.width);
    const WGPUExtent3D extent{.width = columns * blockWidth, .height = static_cast<std::uint32_t>(rows) * blockHeight, .depthOrArrayLayers = static_cast<std::uint32_t>(depth)};
    wgpuQueueWriteTexture(queue, &destination, pixels.data(), bytes, &layout, &extent);
}

// A dynamic image or a render target of more than one mip level whose format generates them is drawn into by the passes of `MipmapGenerator`, which sample its levels too. A transient image is an attachment alone, which nothing samples or copies.
gpu::Device::Image Device::makeImage(const ImageDesc& desc) {
    if (isLost()) {
        return {images.reserve()};
    }

    const ImageRules::Description description = ImageRules::check(desc, capabilities);
    const bool generatesMipmaps = desc.mipLevels > 1 && capabilities.getFormat(desc.format).mipmaps;

    WGPUTextureDescriptor descriptor = WGPU_TEXTURE_DESCRIPTOR_INIT;
    descriptor.label = Conversions::toText(desc.label);
    descriptor.dimension = Conversions::toDimension(desc.type);
    descriptor.size = {.width = static_cast<std::uint32_t>(desc.width), .height = static_cast<std::uint32_t>(desc.height), .depthOrArrayLayers = static_cast<std::uint32_t>(desc.layers)};
    descriptor.format = Conversions::toTextureFormat(desc.format);
    descriptor.mipLevelCount = static_cast<std::uint32_t>(desc.mipLevels);
    descriptor.sampleCount = static_cast<std::uint32_t>(desc.sampleCount);
    switch (desc.kind) {
    case ImageKind::Texture:
        descriptor.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopyDst;
        break;
    case ImageKind::Dynamic:
        descriptor.usage = WGPUTextureUsage_TextureBinding | WGPUTextureUsage_CopyDst | (generatesMipmaps ? WGPUTextureUsage_RenderAttachment : WGPUTextureUsage_None);
        break;
    case ImageKind::RenderTarget:
        descriptor.usage = WGPUTextureUsage_RenderAttachment | (desc.transient ? WGPUTextureUsage_None : WGPUTextureUsage_TextureBinding | (desc.sampleCount == 1 ? WGPUTextureUsage_CopySrc : WGPUTextureUsage_None));
        break;
    case ImageKind::DepthStencil:
        descriptor.usage = WGPUTextureUsage_RenderAttachment | (desc.transient ? WGPUTextureUsage_None : WGPUTextureUsage_TextureBinding);
        break;
    case ImageKind::Storage:
        descriptor.usage = WGPUTextureUsage_StorageBinding | WGPUTextureUsage_TextureBinding | (generatesMipmaps ? WGPUTextureUsage_RenderAttachment : WGPUTextureUsage_None);
        break;
    case ImageKind::ShadingRate:
        // The rules refuse the kind on a device without tiles of shading rates, which WebGPU lacks.
        break;
    }

    retired.hold(2).keep();
    WGPUTexture texture = wgpuDeviceCreateTexture(device, &descriptor);

    // Draws sample the depth of a depth stencil image, and a multisampled image as one flat image.
    WGPUTextureViewDescriptor view = WGPU_TEXTURE_VIEW_DESCRIPTOR_INIT;
    view.dimension = desc.sampleCount > 1 ? WGPUTextureViewDimension_2D : Conversions::toViewDimension(desc.type);
    view.aspect = ImageInfo::isDepth(desc.format) ? WGPUTextureAspect_DepthOnly : WGPUTextureAspect_All;
    ImageRecord record{.texture = texture, .sampled = wgpuTextureCreateView(texture, &view), .description = description};
    if (desc.kind == ImageKind::Storage) {
        record.storageViews.resize(static_cast<std::size_t>(desc.mipLevels));
    }

    for (std::size_t level = 0; level < desc.levels.size() && desc.kind == ImageKind::Texture; ++level) {
        const ImageInfo::Extent extent = ImageInfo::getLevelExtent(desc, static_cast<int>(level));
        writeLevel(texture, static_cast<int>(level), extent.width, extent.height, extent.depth, desc.format, desc.levels[level]);
    }

    return {images.add(std::move(record), desc.kept.id)};
}

// A view is a texture view of the range of its image, of the type of the view, which samples the depth of a depth stencil image. A volume view takes the one layer that WebGPU gives the views of volumes.
gpu::Device::Image Device::makeView(const ViewDesc& desc) {
    if (isLost()) {
        return {images.reserve()};
    }

    ImageRecord& image = images.get(desc.image.id);
    const ImageRules::Description description = ImageRules::checkView(image.description, desc, capabilities);

    const bool volume = desc.type == TextureType::Volume;
    WGPUTextureViewDescriptor descriptor = WGPU_TEXTURE_VIEW_DESCRIPTOR_INIT;
    descriptor.label = Conversions::toText(desc.label);
    descriptor.dimension = Conversions::toViewDimension(desc.type);
    descriptor.baseMipLevel = static_cast<std::uint32_t>(desc.baseMipLevel);
    descriptor.mipLevelCount = static_cast<std::uint32_t>(desc.mipLevels);
    descriptor.baseArrayLayer = volume ? 0U : static_cast<std::uint32_t>(desc.baseLayer);
    descriptor.arrayLayerCount = volume ? 1U : static_cast<std::uint32_t>(desc.layers);
    descriptor.aspect = ImageInfo::isDepth(image.description.format) ? WGPUTextureAspect_DepthOnly : WGPUTextureAspect_All;
    image.views.reserve(image.views.size() + 1);
    retired.hold(1).keep();

    const std::uint64_t id = images.add({.sampled = wgpuTextureCreateView(image.texture, &descriptor), .description = description}, desc.kept.id);
    image.views.push_back(id);
    return {id};
}

gpu::Device::Sampler Device::makeSampler(const SamplerDesc& desc) {
    if (isLost()) {
        return {samplers.reserve()};
    }

    const SamplerRules::Description description = SamplerRules::check(desc, capabilities);
    WGPUSamplerDescriptor descriptor = WGPU_SAMPLER_DESCRIPTOR_INIT;
    descriptor.label = Conversions::toText(desc.label);
    descriptor.addressModeU = Conversions::toAddressMode(desc.wrapU);
    descriptor.addressModeV = Conversions::toAddressMode(desc.wrapV);
    descriptor.addressModeW = Conversions::toAddressMode(desc.wrapW);
    descriptor.magFilter = Conversions::toFilter(desc.magnification);
    descriptor.minFilter = Conversions::toFilter(desc.minification);
    descriptor.mipmapFilter = Conversions::toMipmapFilter(desc.mipmap);
    descriptor.lodMinClamp = desc.minLod;
    descriptor.lodMaxClamp = desc.maxLod;
    descriptor.compare = desc.compare ? Conversions::toCompare(*desc.compare) : WGPUCompareFunction_Undefined;
    descriptor.maxAnisotropy = static_cast<std::uint16_t>(desc.maxAnisotropy);
    retired.hold(1).keep();
    return {samplers.add({.sampler = wgpuDeviceCreateSampler(device, &descriptor), .description = description}, desc.kept.id)};
}

// Programs that run the same source share its module, and a module that `prepareProgram` made earlier is ready to use.
WGPUShaderModule Device::acquireModule(std::string_view source, std::string_view label, const std::string*& key) {
    auto found = modules.find(std::string(source));
    if (found == modules.end()) {
        WGPUShaderSourceWGSL code = WGPU_SHADER_SOURCE_WGSL_INIT;
        code.code = Conversions::toText(source);
        WGPUShaderModuleDescriptor descriptor = WGPU_SHADER_MODULE_DESCRIPTOR_INIT;
        descriptor.nextInChain = &code.chain;
        descriptor.label = Conversions::toText(label);
        retired.hold(1).keep();
        found = modules.emplace(std::string(source), ShaderModule{.module = wgpuDeviceCreateShaderModule(device, &descriptor), .overrides = StageConstants::findOverrides(source)}).first;
    }

    key = &found->first;
    return found->second.module;
}

void Device::releaseModule(const std::string* key) noexcept {
    const auto found = modules.find(*key);
    if (found == modules.end() || --found->second.programs > 0) {
        return;
    }

    retire(Retired::Kind::ShaderModule, found->second.module);
    modules.erase(found);
}

// The layouts of the bind groups are shared by the programs whose bindings match, so their bind groups serve each other.
Device::BlockLayout& Device::getBlockLayout(std::span<const BlockBinding> blocks) {
    std::vector<BlockBinding> sorted(blocks.begin(), blocks.end());
    std::ranges::sort(sorted, {}, &BlockBinding::binding);
    std::vector<std::uint64_t> key;
    for (const BlockBinding& block : sorted) {
        const std::uint64_t stages = Conversions::toStages(block.stages);
        key.push_back((static_cast<std::uint64_t>(block.binding) << 40U) | (stages << 32U) | block.size);
    }

    const auto found = blockLayouts.find(key);
    if (found != blockLayouts.end()) {
        return *found->second;
    }

    auto layout = std::make_unique<BlockLayout>();
    std::vector<WGPUBindGroupLayoutEntry> entries;
    for (const BlockBinding& block : sorted) {
        WGPUBindGroupLayoutEntry entry = WGPU_BIND_GROUP_LAYOUT_ENTRY_INIT;
        entry.binding = static_cast<std::uint32_t>(block.binding);
        entry.visibility = Conversions::toStages(block.stages);
        entry.buffer.type = WGPUBufferBindingType_Uniform;
        entry.buffer.hasDynamicOffset = 1U;
        entry.buffer.minBindingSize = block.size;
        entries.push_back(entry);
        layout->blocks.emplace_back(static_cast<std::uint32_t>(block.binding), block.size);
    }

    WGPUBindGroupLayoutDescriptor descriptor = WGPU_BIND_GROUP_LAYOUT_DESCRIPTOR_INIT;
    descriptor.label = Conversions::toText("haylen-uniform-blocks");
    descriptor.entryCount = entries.size();
    descriptor.entries = entries.data();
    layout->layout = wgpuDeviceCreateBindGroupLayout(device, &descriptor);
    return *blockLayouts.emplace(std::move(key), std::move(layout)).first->second;
}

// A storage buffer that a compute program writes binds as a storage buffer, and every other one as a read-only storage buffer. A storage image binds the one mip level that a dispatch writes, which it reads too where the slot is readable.
WGPUBindGroupLayout Device::getImageLayout(const ProgramDesc& desc) {
    std::vector<std::uint64_t> key;
    for (const StorageBinding& storage : desc.storageBuffers) {
        key.push_back((std::uint64_t{1} << 62U) | (static_cast<std::uint64_t>(storage.writable ? 1U : 0U) << 61U) | (static_cast<std::uint64_t>(storage.binding) << 40U) | (static_cast<std::uint64_t>(storage.stage) << 32U) | BufferRules::getStorageMinimum(storage));
    }

    for (const StorageImageBinding& image : desc.storageImages) {
        key.push_back((std::uint64_t{3} << 62U) | (static_cast<std::uint64_t>(image.binding) << 32U) | (static_cast<std::uint64_t>(image.type) << 24U) | (static_cast<std::uint64_t>(image.format) << 8U) | (image.readable ? 1U : 0U));
    }

    const std::uint32_t frames = getFrameTextures(desc);
    for (const TextureBinding& texture : desc.textures) {
        const bool streamed = (frames & (1U << static_cast<unsigned>(texture.slot))) != 0;
        key.push_back((static_cast<std::uint64_t>(texture.binding) << 32U) | (static_cast<std::uint64_t>(texture.stage) << 24U) | (static_cast<std::uint64_t>(texture.type) << 16U) | (static_cast<std::uint64_t>(texture.sampleType) << 8U) | (streamed ? 2U : 0U) | (texture.multisampled ? 1U : 0U));
    }

    for (const SamplerBinding& sampler : desc.samplers) {
        key.push_back((std::uint64_t{1} << 63U) | (static_cast<std::uint64_t>(sampler.binding) << 32U) | (static_cast<std::uint64_t>(sampler.stage) << 24U) | static_cast<std::uint64_t>(sampler.type));
    }

    const auto found = imageLayouts.find(key);
    if (found != imageLayouts.end()) {
        return found->second;
    }

    std::vector<WGPUBindGroupLayoutEntry> entries;
    for (const StorageBinding& storage : desc.storageBuffers) {
        WGPUBindGroupLayoutEntry entry = WGPU_BIND_GROUP_LAYOUT_ENTRY_INIT;
        entry.binding = static_cast<std::uint32_t>(storage.binding);
        entry.visibility = Conversions::toStage(storage.stage);
        entry.buffer.type = storage.writable ? WGPUBufferBindingType_Storage : WGPUBufferBindingType_ReadOnlyStorage;
        entry.buffer.minBindingSize = BufferRules::getStorageMinimum(storage);
        entries.push_back(entry);
    }

    for (const StorageImageBinding& image : desc.storageImages) {
        WGPUBindGroupLayoutEntry entry = WGPU_BIND_GROUP_LAYOUT_ENTRY_INIT;
        entry.binding = static_cast<std::uint32_t>(image.binding);
        entry.visibility = WGPUShaderStage_Compute;
        entry.storageTexture.access = image.readable ? WGPUStorageTextureAccess_ReadWrite : WGPUStorageTextureAccess_WriteOnly;
        entry.storageTexture.format = Conversions::toTextureFormat(image.format);
        entry.storageTexture.viewDimension = Conversions::toViewDimension(image.type);
        entries.push_back(entry);
    }

    // A stream frame binds an external texture, and the chained layout of each lives until the layout is made.
    std::vector<WGPUExternalTextureBindingLayout> externals(desc.textures.size(), WGPU_EXTERNAL_TEXTURE_BINDING_LAYOUT_INIT);
    for (std::size_t index = 0; index < desc.textures.size(); ++index) {
        const TextureBinding& texture = desc.textures[index];
        WGPUBindGroupLayoutEntry entry = WGPU_BIND_GROUP_LAYOUT_ENTRY_INIT;
        entry.binding = static_cast<std::uint32_t>(texture.binding);
        entry.visibility = Conversions::toStage(texture.stage);
        if ((frames & (1U << static_cast<unsigned>(texture.slot))) != 0) {
            entry.nextInChain = &externals[index].chain;
            entries.push_back(entry);
            continue;
        }

        entry.texture.sampleType = Conversions::toSampleType(texture.sampleType);
        entry.texture.viewDimension = texture.multisampled ? WGPUTextureViewDimension_2D : Conversions::toViewDimension(texture.type);
        entry.texture.multisampled = texture.multisampled ? 1U : 0U;
        entries.push_back(entry);
    }

    for (const SamplerBinding& sampler : desc.samplers) {
        WGPUBindGroupLayoutEntry entry = WGPU_BIND_GROUP_LAYOUT_ENTRY_INIT;
        entry.binding = static_cast<std::uint32_t>(sampler.binding);
        entry.visibility = Conversions::toStage(sampler.stage);
        entry.sampler.type = Conversions::toSamplerType(sampler.type);
        entries.push_back(entry);
    }

    WGPUBindGroupLayoutDescriptor descriptor = WGPU_BIND_GROUP_LAYOUT_DESCRIPTOR_INIT;
    descriptor.label = Conversions::toText("haylen-images");
    descriptor.entryCount = entries.size();
    descriptor.entries = entries.data();
    WGPUBindGroupLayout layout = wgpuDeviceCreateBindGroupLayout(device, &descriptor);
    imageLayouts.emplace(std::move(key), layout);
    return layout;
}

std::uint32_t Device::getFrameTextures(const ProgramDesc& desc) noexcept {
    std::uint32_t frames = 0;
    for (const FrameBinding& frame : desc.frames) {
        frames |= 1U << static_cast<unsigned>(frame.texture);
    }

    return frames;
}

WGPUPipelineLayout Device::getPipelineLayout(WGPUBindGroupLayout blocks, WGPUBindGroupLayout textures) {
    const auto found = pipelineLayouts.find({blocks, textures});
    if (found != pipelineLayouts.end()) {
        return found->second;
    }

    const std::array<WGPUBindGroupLayout, 2> groups{blocks, textures};
    WGPUPipelineLayoutDescriptor descriptor = WGPU_PIPELINE_LAYOUT_DESCRIPTOR_INIT;
    descriptor.bindGroupLayoutCount = groups.size();
    descriptor.bindGroupLayouts = groups.data();
    WGPUPipelineLayout layout = wgpuDeviceCreatePipelineLayout(device, &descriptor);
    pipelineLayouts.emplace(std::pair{blocks, textures}, layout);
    return layout;
}

// WebGPU programs of Haylen keep their uniform blocks in bind group 0 and their storage buffers, storage images, textures and samplers in bind group 1, as the shader compiler writes them.
gpu::Device::Program Device::makeProgram(const ProgramDesc& desc) {
    if (isLost()) {
        return {programs.reserve()};
    }

    const ProgramSlots::Description slots = ProgramSlots::check(desc, capabilities, Language::Wgsl);
    ProgramSlots::checkSets(desc, {.uniforms = 0, .resources = 1});

    ProgramRecord record{.vertexEntry = std::string(desc.vertex.entry), .fragmentEntry = std::string(desc.fragment.entry), .computeEntry = std::string(desc.compute.entry), .storageBuffers = {desc.storageBuffers.begin(), desc.storageBuffers.end()}, .storageImages = {desc.storageImages.begin(), desc.storageImages.end()}, .textures = {desc.textures.begin(), desc.textures.end()}, .samplers = {desc.samplers.begin(), desc.samplers.end()}, .slots = slots};
    if (desc.isCompute()) {
        record.compute = takeModule(desc.compute.source, desc.label, record.computeSource);
        record.computeConstants = desc.constants & modules.at(*record.computeSource).overrides;
    } else {
        record.vertex = takeModule(desc.vertex.source, desc.label, record.vertexSource);
        record.fragment = takeModule(desc.fragment.source, desc.label, record.fragmentSource);
        record.vertexConstants = desc.constants & modules.at(*record.vertexSource).overrides;
        record.fragmentConstants = desc.constants & modules.at(*record.fragmentSource).overrides;
    }

    record.blocks = &getBlockLayout(desc.blocks);
    record.images = getImageLayout(desc);
    record.layout = getPipelineLayout(record.blocks->layout, record.images);

    std::vector<BlockBinding> sorted(desc.blocks.begin(), desc.blocks.end());
    std::ranges::sort(sorted, {}, &BlockBinding::binding);
    for (const BlockBinding& block : sorted) {
        record.blockSlots[record.blockCount++] = block.slot;
    }

    return {programs.add(std::move(record), desc.kept.id)};
}

// A program holds a reference to the module of each of its stages, which the modules of the device count, so the module stays while a program runs it.
WGPUShaderModule Device::takeModule(std::string_view source, std::string_view label, const std::string*& key) {
    WGPUShaderModule module = acquireModule(source, label, key);
    ++modules.find(*key)->second.programs;
    retired.hold(1).keep();
    wgpuShaderModuleAddRef(module);
    return module;
}

void Device::releaseProgramModule(WGPUShaderModule module, const std::string* key) noexcept {
    if (module == nullptr) {
        return;
    }

    retire(Retired::Kind::ShaderModule, module);
    releaseModule(key);
}

// The browser compiles a module in the process of its GPU once it is made, so making the modules early lets that run while the app loads.
gpu::Device::Preparation Device::prepareProgram(const ProgramDesc& desc, core::SerialQueue&) {
    if (isLost()) {
        return {};
    }

    const std::string* key = nullptr;
    if (desc.isCompute()) {
        static_cast<void>(acquireModule(desc.compute.source, desc.label, key));
        return {};
    }

    static_cast<void>(acquireModule(desc.vertex.source, desc.label, key));
    static_cast<void>(acquireModule(desc.fragment.source, desc.label, key));
    return {};
}

Device::SwapchainPipeline Device::SwapchainPipeline::from(const PipelineDesc& desc) {
    return {.program = desc.program, .buffers = {desc.buffers.begin(), desc.buffers.end()}, .attributes = {desc.attributes.begin(), desc.attributes.end()}, .primitive = desc.primitive, .indexType = desc.indexType, .colors = {desc.colors.begin(), desc.colors.end()}, .depthStencil = desc.depthStencil, .cullMode = desc.cullMode, .frontFace = desc.frontFace, .alphaToCoverage = desc.alphaToCoverage, .label = std::string(desc.label)};
}

gpu::Device::PipelineDesc Device::SwapchainPipeline::describe() const noexcept {
    return {.program = program, .buffers = buffers, .attributes = attributes, .primitive = primitive, .indexType = indexType, .colors = colors, .depthStencil = depthStencil, .cullMode = cullMode, .frontFace = frontFace, .alphaToCoverage = alphaToCoverage, .swapchain = true, .label = label};
}

// A pipeline of the swapchain draws into its color format, its depth and stencil format and its sample count, keeping the depth and stencil tests the description asks for, or none.
void Device::describePipeline(const PipelineDesc& desc, PipelineDescriptor& described) const {
    const ProgramRecord& program = programs.get(desc.program.id);
    for (const VertexAttribute& attribute : desc.attributes) {
        described.attributes.at(static_cast<std::size_t>(attribute.buffer)).push_back({.nextInChain = nullptr, .format = Conversions::toVertexFormat(attribute.format), .offset = static_cast<std::uint64_t>(attribute.offset), .shaderLocation = static_cast<std::uint32_t>(attribute.location)});
    }

    for (std::size_t index = 0; index < desc.buffers.size(); ++index) {
        WGPUVertexBufferLayout& layout = described.layouts[index];
        layout = WGPU_VERTEX_BUFFER_LAYOUT_INIT;
        layout.stepMode = desc.buffers[index].perInstance ? WGPUVertexStepMode_Instance : WGPUVertexStepMode_Vertex;
        layout.arrayStride = static_cast<std::uint64_t>(desc.buffers[index].stride);
        layout.attributeCount = described.attributes[index].size();
        layout.attributes = described.attributes[index].data();
    }

    for (std::size_t index = 0; index < desc.colors.size(); ++index) {
        const ColorTarget& color = desc.colors[index];
        described.blends[index] = {.color = Conversions::toBlendComponent(color.blend.sourceColor, color.blend.destinationColor, color.blend.colorOperation), .alpha = Conversions::toBlendComponent(color.blend.sourceAlpha, color.blend.destinationAlpha, color.blend.alphaOperation)};
        WGPUColorTargetState& target = described.targets[index];
        target = WGPU_COLOR_TARGET_STATE_INIT;
        target.format = Conversions::toTextureFormat(desc.swapchain ? swapchainFormat : color.format);
        target.blend = color.blend.enabled ? &described.blends[index] : nullptr;
        target.writeMask = Conversions::toWriteMask(color.writeMask);
    }

    const DepthStencil& tests = desc.depthStencil;
    const std::optional<PixelFormat> depthFormat = desc.swapchain ? std::optional(Swapchain::kDepthFormat) : tests.format;
    const bool triangles = desc.primitive == Primitive::Triangles || desc.primitive == Primitive::TriangleStrip;
    WGPUDepthStencilState& depthStencil = described.depthStencil;
    if (depthFormat) {
        depthStencil.format = Conversions::toTextureFormat(*depthFormat);
        depthStencil.depthWriteEnabled = tests.format && tests.depthWrite ? WGPUOptionalBool_True : WGPUOptionalBool_False;
        depthStencil.depthCompare = tests.format ? Conversions::toCompare(tests.depthCompare) : WGPUCompareFunction_Always;
        if (tests.format && tests.stencilEnabled) {
            depthStencil.stencilFront = Conversions::toStencilFace(tests.stencilFront);
            depthStencil.stencilBack = Conversions::toStencilFace(tests.stencilBack);
            depthStencil.stencilReadMask = tests.stencilReadMask;
            depthStencil.stencilWriteMask = tests.stencilWriteMask;
        }

        depthStencil.depthBias = triangles ? static_cast<std::int32_t>(tests.depthBias) : 0;
        depthStencil.depthBiasSlopeScale = triangles ? tests.depthBiasSlope : 0.0F;
    }

    described.vertexConstants.set(program.vertexConstants);
    described.fragmentConstants.set(program.fragmentConstants);
    const std::span<const WGPUConstantEntry> vertexConstants = described.vertexConstants.getEntries();
    const std::span<const WGPUConstantEntry> fragmentConstants = described.fragmentConstants.getEntries();

    WGPUFragmentState& fragment = described.fragment;
    fragment.module = program.fragment;
    fragment.entryPoint = Conversions::toText(program.fragmentEntry);
    fragment.constantCount = fragmentConstants.size();
    fragment.constants = fragmentConstants.data();
    fragment.targetCount = desc.colors.size();
    fragment.targets = described.targets.data();

    WGPURenderPipelineDescriptor& descriptor = described.descriptor;
    descriptor.label = Conversions::toText(desc.label);
    descriptor.layout = program.layout;
    descriptor.vertex.module = program.vertex;
    descriptor.vertex.entryPoint = Conversions::toText(program.vertexEntry);
    descriptor.vertex.constantCount = vertexConstants.size();
    descriptor.vertex.constants = vertexConstants.data();
    descriptor.vertex.bufferCount = desc.buffers.size();
    descriptor.vertex.buffers = described.layouts.data();
    descriptor.primitive.topology = Conversions::toTopology(desc.primitive);
    descriptor.primitive.stripIndexFormat = desc.primitive == Primitive::TriangleStrip || desc.primitive == Primitive::LineStrip ? Conversions::toIndexFormat(desc.indexType) : WGPUIndexFormat_Undefined;
    descriptor.primitive.frontFace = Conversions::toFrontFace(desc.frontFace);
    descriptor.primitive.cullMode = Conversions::toCullMode(desc.cullMode);
    descriptor.depthStencil = depthFormat ? &depthStencil : nullptr;
    descriptor.multisample.count = static_cast<std::uint32_t>(desc.swapchain ? swapchainSamples : desc.sampleCount);
    // WebGPU refuses the coverage of an alpha on one sample, which a canvas without multisampling has.
    descriptor.multisample.alphaToCoverageEnabled = desc.alphaToCoverage && descriptor.multisample.count > 1 ? 1U : 0U;
    descriptor.fragment = &fragment;
}

WGPURenderPipeline Device::createPipeline(const PipelineDesc& desc) {
    PipelineDescriptor described;
    describePipeline(desc, described);
    retired.hold(1).keep();
    tally.record(false);
    return wgpuDeviceCreateRenderPipeline(device, &described.descriptor);
}

// The browser compiles the pipelines that it creates asynchronously on threads of its GPU process side by side, and the callback hands each one to the device, or releases it once the device went away.
void Device::compilePipeline(const PipelineDesc& desc, std::uint64_t id) {
    PipelineDescriptor described;
    describePipeline(desc, described);
    retired.hold(1).keep();
    auto compilation = std::make_unique<Compilation>(Compilation{.landing = compiledPipelines, .id = id});
    WGPUCreateRenderPipelineAsyncCallbackInfo callback = WGPU_CREATE_RENDER_PIPELINE_ASYNC_CALLBACK_INFO_INIT;
    callback.mode = WGPUCallbackMode_AllowSpontaneous;
    callback.callback = &Device::receivePipeline;
    callback.userdata1 = compilation.release();
    static_cast<void>(wgpuDeviceCreateRenderPipelineAsync(device, &described.descriptor, callback));
}

void Device::receivePipeline(WGPUCreatePipelineAsyncStatus status, WGPURenderPipeline pipeline, WGPUStringView message, void* first, void*) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [&] {
        const std::unique_ptr<Compilation> compilation(static_cast<Compilation*>(first));
        if (!compilation->land({.pipeline = pipeline}, status, message) && pipeline != nullptr) {
            wgpuRenderPipelineRelease(pipeline);
        }
    });
    // clang-format on
}

void Device::receiveComputePipeline(WGPUCreatePipelineAsyncStatus status, WGPUComputePipeline pipeline, WGPUStringView message, void* first, void*) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [&] {
        const std::unique_ptr<Compilation> compilation(static_cast<Compilation*>(first));
        if (!compilation->land({.computePipeline = pipeline}, status, message) && pipeline != nullptr) {
            wgpuComputePipelineRelease(pipeline);
        }
    });
    // clang-format on
}

bool Device::Compilation::land(CompiledPipeline made, WGPUCreatePipelineAsyncStatus status, WGPUStringView message) const {
    const std::shared_ptr<std::vector<CompiledPipeline>> landed = landing.lock();
    if (!landed) {
        return false;
    }

    made.id = id;
    made.compiled = status == WGPUCreatePipelineAsyncStatus_Success;
    if (!made.compiled) {
        made.error = Conversions::fromText(message);
    }

    landed->push_back(std::move(made));
    return true;
}

// A pipeline whose record went while it compiled leaves once its frame is submitted, and one that failed says why.
void Device::landPipelines() {
    for (CompiledPipeline& compiled : *compiledPipelines) {
        PipelineRecord* record = pipelines.find(compiled.id);
        if (record == nullptr) {
            if (compiled.pipeline != nullptr) {
                retire(Retired::Kind::Pipeline, compiled.pipeline);
            }

            if (compiled.computePipeline != nullptr) {
                retire(Retired::Kind::ComputePipeline, compiled.computePipeline);
            }

            continue;
        }

        record->pipeline = compiled.pipeline;
        record->computePipeline = compiled.computePipeline;
        record->progress = compiled.compiled ? PipelineState::Ready : PipelineState::Failed;
        if (!compiled.compiled) {
            core::Log::error("WebGPU reported an error: {}", compiled.error);
        } else {
            tally.record(false);
        }
    }

    compiledPipelines->clear();
}

// A lost device makes empty pipelines, which compile nothing.
gpu::Device::PipelineState Device::getPipelineState(Pipeline pipeline) const {
    if (isLost()) {
        return PipelineState::Ready;
    }

    return pipelines.get(pipeline.id).progress;
}

// The browser never tells a pipeline that it compiled in an earlier visit from one that it compiles now, so each one counts as compiled.
gpu::Device::PipelineCounts Device::getPipelineCounts() const noexcept {
    return tally.getCounts();
}

// The browser keeps the compiled pipelines of a page between visits itself and hands none of them over.
void Device::keepPipelines(core::SerialQueue&) {}

gpu::Device::Pipeline Device::makePipeline(const PipelineDesc& desc) {
    if (isLost()) {
        return {pipelines.reserve()};
    }

    // A program that its destroy keeps for the pipelines made from it takes no new pipeline.
    ProgramRecord* found = programs.find(desc.program.id);
    ProgramRecord& program = ObjectRules::require(found != nullptr && !found->destroyed ? found : nullptr);
    const PipelineRules::Description description = PipelineRules::check(desc, program.slots, capabilities);
    PipelineRecord record{.program = desc.program.id, .indexFormat = Conversions::toIndexFormat(desc.indexType), .description = description};
    if (desc.compileQueue != nullptr) {
        record.progress = PipelineState::Compiling;
        const std::uint64_t id = pipelines.add(std::move(record), desc.kept.id);
        ++program.pipelines;
        compilePipeline(desc, id);
        return {id};
    }

    record.pipeline = createPipeline(desc);
    if (desc.swapchain) {
        record.swapchain = SwapchainPipeline::from(desc);
    }

    const std::uint64_t id = pipelines.add(std::move(record), desc.kept.id);
    ++program.pipelines;
    return {id};
}

gpu::Device::Pipeline Device::makeComputePipeline(const ComputePipelineDesc& desc) {
    if (isLost()) {
        return {pipelines.reserve()};
    }

    ProgramRecord* found = programs.find(desc.program.id);
    ProgramRecord& program = ObjectRules::require(found != nullptr && !found->destroyed ? found : nullptr);
    PipelineRecord record{.program = desc.program.id, .description = PipelineRules::checkCompute(program.slots)};
    WGPUComputePipelineDescriptor descriptor = WGPU_COMPUTE_PIPELINE_DESCRIPTOR_INIT;
    descriptor.label = Conversions::toText(desc.label);
    descriptor.layout = program.layout;
    descriptor.compute.module = program.compute;
    descriptor.compute.entryPoint = Conversions::toText(program.computeEntry);
    StageConstants constants;
    constants.set(program.computeConstants);
    const std::span<const WGPUConstantEntry> entries = constants.getEntries();
    descriptor.compute.constantCount = entries.size();
    descriptor.compute.constants = entries.data();
    retired.hold(1).keep();
    if (desc.compileQueue != nullptr) {
        record.progress = PipelineState::Compiling;
        const std::uint64_t id = pipelines.add(std::move(record), desc.kept.id);
        ++program.pipelines;
        auto compilation = std::make_unique<Compilation>(Compilation{.landing = compiledPipelines, .id = id});
        WGPUCreateComputePipelineAsyncCallbackInfo callback = WGPU_CREATE_COMPUTE_PIPELINE_ASYNC_CALLBACK_INFO_INIT;
        callback.mode = WGPUCallbackMode_AllowSpontaneous;
        callback.callback = &Device::receiveComputePipeline;
        callback.userdata1 = compilation.release();
        static_cast<void>(wgpuDeviceCreateComputePipelineAsync(device, &descriptor, callback));
        return {id};
    }

    record.computePipeline = wgpuDeviceCreateComputePipeline(device, &descriptor);
    tally.record(false);
    const std::uint64_t id = pipelines.add(std::move(record), desc.kept.id);
    ++program.pipelines;
    return {id};
}

void Device::rebuildSwapchainPipelines() {
    // clang-format off
    pipelines.forEach([this](PipelineRecord& record) {
        if (!record.swapchain) {
            return;
        }

        retire(Retired::Kind::Pipeline, record.pipeline);
        record.pipeline = createPipeline(record.swapchain->describe());
    });
    // clang-format on
}

void Device::retire(Retired::Kind kind, void* handle) noexcept {
    retired.retire({.kind = kind, .handle = handle}, frame);
}

// WebGPU keeps what the submitted commands use alive, so every retired object goes once its frame is submitted.
void Device::releaseRetired() noexcept {
    retired.clear(&Device::destroyRetired);
    endedFrames.clear();
}

void Device::destroyRetired(const Retired& object) noexcept {
    switch (object.kind) {
    case Retired::Kind::Buffer:
        wgpuBufferDestroy(static_cast<WGPUBuffer>(object.handle));
        wgpuBufferRelease(static_cast<WGPUBuffer>(object.handle));
        break;
    case Retired::Kind::Texture:
        wgpuTextureDestroy(static_cast<WGPUTexture>(object.handle));
        wgpuTextureRelease(static_cast<WGPUTexture>(object.handle));
        break;
    case Retired::Kind::TextureView:
        wgpuTextureViewRelease(static_cast<WGPUTextureView>(object.handle));
        break;
    case Retired::Kind::Sampler:
        wgpuSamplerRelease(static_cast<WGPUSampler>(object.handle));
        break;
    case Retired::Kind::Pipeline:
        wgpuRenderPipelineRelease(static_cast<WGPURenderPipeline>(object.handle));
        break;
    case Retired::Kind::ComputePipeline:
        wgpuComputePipelineRelease(static_cast<WGPUComputePipeline>(object.handle));
        break;
    case Retired::Kind::ShaderModule:
        wgpuShaderModuleRelease(static_cast<WGPUShaderModule>(object.handle));
        break;
    case Retired::Kind::Bundle:
        wgpuRenderBundleRelease(static_cast<WGPURenderBundle>(object.handle));
        break;
    case Retired::Kind::ExternalTexture:
        wgpuExternalTextureRelease(static_cast<WGPUExternalTexture>(object.handle));
        break;
    }
}

// The commands that recorded a bind group keep what it points at, so the groups of the sources of the mip levels go at once.
void Device::releaseImage(ImageRecord& image) noexcept {
    if (image.external != nullptr) {
        retire(Retired::Kind::ExternalTexture, image.external);
        endedFrames.push_back(std::move(image.frame));
        --heldFrames;
    }

    for (const auto& [key, view] : image.attachments) {
        retire(Retired::Kind::TextureView, view);
    }

    for (const MipmapGenerator::Source& source : image.mipmapSources) {
        wgpuBindGroupRelease(source.group);
        retire(Retired::Kind::TextureView, source.view);
    }

    for (WGPUTextureView view : image.storageViews) {
        if (view != nullptr) {
            retire(Retired::Kind::TextureView, view);
        }
    }

    if (image.sampled != nullptr) {
        retire(Retired::Kind::TextureView, image.sampled);
    }

    if (image.texture == nullptr) {
        return;
    }

    if (image.description.external) {
        wgpuTextureRelease(image.texture);
        return;
    }

    retire(Retired::Kind::Texture, image.texture);
}

gpu::Device::TileLayout Device::getTileLayout(const ImageDesc&) const {
    return {};
}

gpu::Device::TilePool Device::makeTilePool(const TilePoolDesc&) {
    SparseTiles::refuse();
}

gpu::Device::QuerySet Device::makeQuerySet(const QuerySetDesc& desc) {
    if (isLost()) {
        return {querySets.reserve()};
    }

    QueryResults::check(desc, capabilities);
    endedQueries.reserve(endedQueries.size() + static_cast<std::size_t>(querySets.size()) + 1);
    return {querySets.add(std::make_unique<OcclusionQueries>(device, desc.count), desc.kept.id)};
}

std::optional<bool> Device::getOcclusionResult(QuerySet queries, int index) const {
    if (isLost()) {
        return std::nullopt;
    }

    return querySets.get(queries.id)->getResults().getResult(index);
}

void Device::destroy(TilePool) noexcept {}

// WebGPU refuses to submit commands that name a destroyed set, so a set goes once the commands of the frame that is open are submitted.
void Device::destroy(QuerySet queries) noexcept {
    if (std::optional<std::unique_ptr<OcclusionQueries>> record = querySets.remove(queries.id)) {
        endedQueries.push_back(std::move(*record));
    }
}

void Device::continueHandles(std::uint32_t losses, std::size_t slots) noexcept {
    buffers.continueAfter(losses, slots);
    images.continueAfter(losses, slots);
    samplers.continueAfter(losses, slots);
    programs.continueAfter(losses, slots);
    pipelines.continueAfter(losses, slots);
    querySets.continueAfter(losses, slots);
    bundles.continueAfter(losses, slots);
}

std::size_t Device::getLastSlot() const noexcept {
    return std::max({buffers.getLastSlot(), images.getLastSlot(), samplers.getLastSlot(), programs.getLastSlot(), pipelines.getLastSlot(), querySets.getLastSlot(), bundles.getLastSlot()});
}

// A destroyed object may hand its address to the next one, so the state the pass encoder holds is sent again. The commands that recorded a bind group keep what it points at, so the groups of a destroyed buffer go away at once.
void Device::destroy(Buffer buffer) noexcept {
    if (std::optional<BufferRecord> record = buffers.remove(buffer.id)) {
        releaseBlockGroups([id = buffer.id](const BlockGroupKey& key) { return std::ranges::find(key.buffers, id) != key.buffers.end(); });
        imageGroups.forgetBuffer(buffer.id);
        retire(Retired::Kind::Buffer, record->buffer);
        bound = {};
        blocksDirty = true;
        imagesDirty = true;
    }
}

// An image takes its views with it, and a view leaves its image, which forgets it.
void Device::destroy(Image image) noexcept {
    std::optional<ImageRecord> record = images.remove(image.id);
    if (!record) {
        return;
    }

    if (ImageRecord* viewed = images.find(record->description.viewed.id)) {
        std::erase(viewed->views, image.id);
    }

    for (const std::uint64_t view : record->views) {
        if (std::optional<ImageRecord> viewRecord = images.remove(view)) {
            imageGroups.forgetImage(view);
            releaseImage(*viewRecord);
        }
    }

    imageGroups.forgetImage(image.id);
    releaseImage(*record);
    bound = {};
    imagesDirty = true;
}

void Device::destroy(Sampler sampler) noexcept {
    if (std::optional<SamplerRecord> record = samplers.remove(sampler.id)) {
        imageGroups.forgetSampler(sampler.id);
        retire(Retired::Kind::Sampler, record->sampler);
        bound = {};
        imagesDirty = true;
    }
}

// The layouts and the modules of a program stay while pipelines made from it bind through them or make themselves again.
void Device::destroy(Program program) noexcept {
    ProgramRecord* record = programs.find(program.id);
    if (record == nullptr || record->destroyed) {
        return;
    }

    record->destroyed = true;
    if (record->pipelines == 0) {
        releaseProgram(program.id);
    }
}

void Device::releaseProgram(std::uint64_t program) noexcept {
    if (std::optional<ProgramRecord> record = programs.remove(program)) {
        releaseProgramModule(record->vertex, record->vertexSource);
        releaseProgramModule(record->fragment, record->fragmentSource);
        releaseProgramModule(record->compute, record->computeSource);
    }
}

void Device::forgetProgramUse(std::uint64_t program) noexcept {
    ProgramRecord* record = programs.find(program);
    if (record == nullptr) {
        return;
    }

    --record->pipelines;
    if (record->destroyed && record->pipelines == 0) {
        releaseProgram(program);
    }
}

void Device::destroy(Pipeline pipeline) noexcept {
    rules.destroy(pipeline);
    if (std::optional<PipelineRecord> record = pipelines.remove(pipeline.id)) {
        if (record->pipeline != nullptr) {
            retire(Retired::Kind::Pipeline, record->pipeline);
        }

        if (record->computePipeline != nullptr) {
            retire(Retired::Kind::ComputePipeline, record->computePipeline);
        }

        forgetProgramUse(record->program);
        bound = {};
    }
}

void Device::destroy(Bundle bundle) noexcept {
    bundles.destroy(bundle);
    const auto found = renderBundles.find(bundle.id);
    if (found == renderBundles.end()) {
        return;
    }

    retire(Retired::Kind::Bundle, found->second.bundle);
    renderBundles.erase(found);
}

void Device::writeBuffer(Buffer buffer, std::size_t offset, std::span<const std::byte> data) {
    if (isLost()) {
        return;
    }

    rules.requireNoPass(ContractError::Rule::BufferWrite);
    const BufferRecord& record = buffers.get(buffer.id);
    BufferRules::checkWrite(record.description, offset, data.size());
    rules.writeBuffer(buffer, record.description.update);

    if (record.description.update == BufferUpdate::Dynamic) {
        writeDynamic(record, offset, data);
    } else {
        writeStream(record, offset, data);
    }
}

// The queue writes the contents of a stream buffer before the commands of the frame that read them. Queue writes take offsets and sizes in multiples of four bytes, so the last bytes of data of another size go through a padded copy that ends inside the buffer, whose size is a multiple of four.
void Device::writeStream(const BufferRecord& record, std::size_t offset, std::span<const std::byte> data) {
    const std::size_t whole = data.size() & ~std::size_t{3U};
    if (whole != 0) {
        wgpuQueueWriteBuffer(queue, record.buffer, offset, data.data(), whole);
    }

    if (whole == data.size()) {
        return;
    }

    padded.assign(4, std::byte{0});
    std::memcpy(padded.data(), data.data() + whole, data.size() - whole);
    wgpuQueueWriteBuffer(queue, record.buffer, offset + whole, padded.data(), 4);
}

// The queue would write a dynamic buffer before every command of the frame, so its bytes go into the uploads of the frame, which reach the GPU before those commands, and a copy of the encoder between the passes around the write moves them into the buffer, which the passes before it never see.
void Device::writeDynamic(const BufferRecord& record, std::size_t offset, std::span<const std::byte> data) {
    if (!uploads.fits(data.size())) {
        uploads.advance(data.size());
    }

    const std::uint32_t staged = uploads.push(data);
    openEncoder();
    wgpuCommandEncoderCopyBufferToBuffer(encoder, uploads.getBuffer(uploads.getChunk()), staged, record.buffer, offset, data.size());
}

void Device::copyBuffer(Buffer source, std::size_t sourceOffset, Buffer destination, std::size_t destinationOffset, std::size_t size) {
    if (isLost()) {
        return;
    }

    rules.requireNoPass(ContractError::Rule::BufferWrite);
    const BufferRecord& from = buffers.get(source.id);
    const BufferRecord& to = buffers.get(destination.id);
    BufferRules::checkCopy(source, from.description, sourceOffset, destination, to.description, destinationOffset, size);
    rules.copyBuffer(destination);

    openEncoder();
    wgpuCommandEncoderCopyBufferToBuffer(encoder, from.buffer, sourceOffset, to.buffer, destinationOffset, size);
}

// The size of the copy counts whole blocks, so a level smaller than a block copies the whole block that holds it.
void Device::copyBlocks(Buffer source, std::size_t offset, Image destination, int mipLevel, int layer) {
    if (isLost()) {
        return;
    }

    rules.requireNoPass(ContractError::Rule::ImageWrite);
    const BufferRecord& from = buffers.get(source.id);
    const ImageRecord& image = images.get(destination.id);
    ImageRules::checkBlocks(from.description, offset, image.description, mipLevel, layer, capabilities);
    rules.copyBlocks();

    const PixelFormat format = image.description.format;
    const ImageInfo::Extent level = image.description.getLevelExtent(mipLevel);
    const ImageInfo::Block block = ImageInfo::getBlock(format);
    const int rows = ImageInfo::getRowCount(format, level.height);
    const int columns = static_cast<int>(ImageInfo::getRowBytes(format, level.width) / block.bytes);

    WGPUTexelCopyBufferInfo blocks = WGPU_TEXEL_COPY_BUFFER_INFO_INIT;
    blocks.buffer = from.buffer;
    blocks.layout.offset = offset;
    blocks.layout.bytesPerRow = static_cast<std::uint32_t>(ImageInfo::getBlockRowPitch(format, level.width));
    blocks.layout.rowsPerImage = static_cast<std::uint32_t>(rows);
    WGPUTexelCopyTextureInfo target = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
    target.texture = image.texture;
    target.mipLevel = static_cast<std::uint32_t>(mipLevel);
    target.origin = {.x = 0, .y = 0, .z = static_cast<std::uint32_t>(layer)};
    const WGPUExtent3D extent{.width = static_cast<std::uint32_t>(columns * block.width), .height = static_cast<std::uint32_t>(rows * block.height), .depthOrArrayLayers = 1};

    openEncoder();
    wgpuCommandEncoderCopyBufferToTexture(encoder, &blocks, &target, &extent);
}

void Device::bindTiles(std::span<const TileBinding>) {
    SparseTiles::refuse();
}

// Every write is checked before the first one reaches the queue, and each writes its region into its mip level at the layer of an array or a cube, or the slice of a volume, that its origin names.
void Device::writeImages(std::span<const ImageWrite> writes) {
    if (isLost()) {
        return;
    }

    rules.writeImages();
    for (const ImageWrite& write : writes) {
        ImageRules::checkWrite(images.get(write.image.id).description, write);
    }

    rules.checkDistinctWrites(writes, [this](Image image) -> const ImageRules::Description& { return images.get(image.id).description; });

    for (const ImageWrite& write : writes) {
        const ImageRecord& image = images.get(write.image.id);
        const Region& region = write.region;
        const std::size_t rowBytes = ImageInfo::getRowBytes(image.description.format, region.width);
        WGPUTexelCopyTextureInfo destination = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
        destination.texture = image.texture;
        destination.mipLevel = static_cast<std::uint32_t>(write.mipLevel);
        destination.origin = {.x = static_cast<std::uint32_t>(region.x), .y = static_cast<std::uint32_t>(region.y), .z = static_cast<std::uint32_t>(write.layer)};
        WGPUTexelCopyBufferLayout layout = WGPU_TEXEL_COPY_BUFFER_LAYOUT_INIT;
        layout.bytesPerRow = static_cast<std::uint32_t>(rowBytes);
        layout.rowsPerImage = static_cast<std::uint32_t>(region.height);
        const WGPUExtent3D extent{.width = static_cast<std::uint32_t>(region.width), .height = static_cast<std::uint32_t>(region.height), .depthOrArrayLayers = 1};
        wgpuQueueWriteTexture(queue, &destination, write.pixels.data(), write.pixels.size(), &layout, &extent);
    }
}

// Each smaller mip level draws from the source of the level above it, one pass for each of its layers or slices into the views that passes draw into it through, in the command encoder of the frame between the passes around the call. The pipeline is ready for the layers or slices of the second level, which no smaller level outnumbers.
void Device::generateMipmaps(Image image) {
    if (isLost()) {
        return;
    }

    rules.requireNoPass(ContractError::Rule::Mipmaps);
    ImageRecord& record = images.get(image.id);
    const ImageRules::Description& description = record.description;
    ImageRules::checkMipmaps(description, capabilities);
    rules.generateMipmaps();

    const bool volume = description.type == TextureType::Volume;
    if (record.mipmapSources.empty()) {
        const auto sources = static_cast<std::size_t>(description.mipLevels - 1);
        record.mipmapSources.reserve(sources);
        retired.hold(sources).keep();
        for (int level = 1; level < description.mipLevels; ++level) {
            record.mipmapSources.push_back(mipmaps.makeSource(record.texture, volume, level, description.layers));
        }
    }

    const WGPURenderPipeline pipeline = mipmaps.prepare(Conversions::toTextureFormat(description.format), volume, description.getLevelExtent(1).depth);
    openEncoder();
    for (int level = 1; level < description.mipLevels; ++level) {
        const MipmapGenerator::Source& source = record.mipmapSources[static_cast<std::size_t>(level - 1)];
        const int count = description.getLevelExtent(level).depth;
        for (int layer = 0; layer < count; ++layer) {
            const std::uint32_t depthSlice = volume ? static_cast<std::uint32_t>(layer) : WGPU_DEPTH_SLICE_UNDEFINED;
            mipmaps.draw(encoder, pipeline, source, getAttachmentView(record, level, layer), depthSlice, layer);
        }
    }
}

// A view has no texture of its own and stands for the texture of the image it views, and a frame that the browser hands as an external texture has none, so its handle is 0.
Device::NativeImage Device::getNativeImage(Image image) const {
    const ImageRecord& viewing = images.get(image.id);
    const ImageRecord& record = viewing.description.isView() ? images.get(viewing.description.viewed.id) : viewing;
    return {.handle = reinterpret_cast<std::uintptr_t>(record.texture), .format = static_cast<std::uint32_t>(Conversions::toTextureFormat(viewing.description.format))};
}

Device::NativeBuffer Device::getNativeBuffer(Buffer buffer) const {
    return {.handle = reinterpret_cast<std::uintptr_t>(buffers.get(buffer.id).buffer)};
}

// WebGPU tracks how every texture and buffer is used, so the scope moves nothing. Inside a pass the scope records into the encoder of the pass, which then gets back the viewport, the scissor, the stencil reference and the blend constant that a pass begins with, and the device binds its pipeline and groups again at the next draw.
Device::NativeScope Device::beginNativeScope(std::span<const NativeUse> uses) {
    if (isLost()) {
        return {};
    }

    rules.beginNativeScope(uses, [this](Image image) { return findImage(image); }, [this](Buffer buffer) { return findBuffer(buffer); });
    openEncoder();
    if (!rules.isPassOpen()) {
        return {.commands = reinterpret_cast<std::uintptr_t>(encoder)};
    }

    if (pass == nullptr) {
        return {};
    }

    NativeScope inside = nativePass;
    inside.commands = reinterpret_cast<std::uintptr_t>(encoder);
    inside.encoder = reinterpret_cast<std::uintptr_t>(pass);
    return inside;
}

void Device::endNativeScope(std::span<const NativeUse> left) {
    if (isLost()) {
        return;
    }

    const bool insidePass = rules.isPassOpen();
    rules.endNativeScope(left);
    if (!insidePass || pass == nullptr) {
        return;
    }

    const WGPUColor transparent{.r = 0.0, .g = 0.0, .b = 0.0, .a = 0.0};
    wgpuRenderPassEncoderSetViewport(pass, 0.0F, 0.0F, static_cast<float>(passWidth), static_cast<float>(passHeight), 0.0F, 1.0F);
    wgpuRenderPassEncoderSetScissorRect(pass, 0, 0, static_cast<std::uint32_t>(passWidth), static_cast<std::uint32_t>(passHeight));
    wgpuRenderPassEncoderSetStencilReference(pass, 0);
    wgpuRenderPassEncoderSetBlendConstant(pass, &transparent);
    bound = {};
    blocksDirty = true;
    imagesDirty = true;
    currentPipeline = 0;
}

void Device::openEncoder() {
    if (encoder == nullptr) {
        encoder = wgpuDeviceCreateCommandEncoder(device, nullptr);
    }
}

// A texture of an owner outside the device draws through a view of the layer that the owner named, which takes the place of the attachment of its first layer, and the device holds a reference to the texture until the image is destroyed, while its owner keeps destroying it.
gpu::Device::Image Device::importImage(const ExternalImage& desc) {
    if (isLost()) {
        return {images.reserve()};
    }

    const ImageRules::Description description = ImageRules::checkExternal(desc, capabilities);
    auto* texture = reinterpret_cast<WGPUTexture>(static_cast<std::uintptr_t>(desc.handle));
    wgpuTextureAddRef(texture);

    WGPUTextureViewDescriptor descriptor = WGPU_TEXTURE_VIEW_DESCRIPTOR_INIT;
    descriptor.dimension = WGPUTextureViewDimension_2D;
    descriptor.baseArrayLayer = static_cast<std::uint32_t>(desc.layer);
    descriptor.arrayLayerCount = 1;
    retired.hold(1).keep();
    ImageRecord record{.texture = texture, .description = description};
    record.attachments.emplace_back(0U, wgpuTextureCreateView(texture, &descriptor));
    return {images.add(std::move(record), desc.kept.id)};
}

// The `VideoFrame` of a producer becomes an external texture, which the program of a stream frame samples without a copy, and the frame stays open until the frame that last samples it is submitted.
gpu::Device::Image Device::importFrame(ExternalFrame&& desc) {
    FrameHold hold(std::move(desc.release));
    const ImageRules::Description description = ImageRules::checkFrame(desc, capabilities);
    if (isLost()) {
        return {images.reserve()};
    }

    WGPUExternalTexture external = haylen_js_import_external_texture(device, static_cast<std::uint32_t>(desc.handle), desc.width, desc.height);
    if (external == nullptr) {
        ImageRules::refuseFrame();
    }

    retired.hold(1).keep();
    endedFrames.reserve(endedFrames.size() + heldFrames + 1);
    const Image made{images.add({.description = description, .external = external, .frame = std::move(hold)}, desc.kept.id)};
    ++heldFrames;
    return made;
}

// The view of an attachment covers one mip level and one layer, and a volume is drawn into through a view of its level with the slice the pass names.
WGPUTextureView Device::getAttachmentView(ImageRecord& image, int mipLevel, int layer) {
    const bool volume = image.description.type == TextureType::Volume;
    const int viewLayer = volume ? 0 : layer;
    const std::uint32_t key = (static_cast<std::uint32_t>(mipLevel) << 16U) | static_cast<std::uint32_t>(viewLayer);
    const auto found = std::ranges::find(image.attachments, key, &std::pair<std::uint32_t, WGPUTextureView>::first);
    if (found != image.attachments.end()) {
        return found->second;
    }

    WGPUTextureViewDescriptor descriptor = WGPU_TEXTURE_VIEW_DESCRIPTOR_INIT;
    descriptor.dimension = volume ? WGPUTextureViewDimension_3D : WGPUTextureViewDimension_2D;
    descriptor.baseMipLevel = static_cast<std::uint32_t>(mipLevel);
    descriptor.mipLevelCount = 1;
    descriptor.baseArrayLayer = static_cast<std::uint32_t>(viewLayer);
    descriptor.arrayLayerCount = 1;
    retired.hold(1).keep();
    WGPUTextureView view = wgpuTextureCreateView(image.texture, &descriptor);
    image.attachments.emplace_back(key, view);
    return view;
}

// Every canvas draws with the samples of the canvas of the window, and the pipelines that the browser compiled since the last pass reach their records before it, so the pass draws with every one that is ready.
void Device::beginPass(const PassDesc& desc) {
    if (isLost()) {
        return;
    }

    landPipelines();

    const bool known = desc.surface == 0 || (desc.surface > 0 && static_cast<std::size_t>(desc.surface) <= surfaces.size() && surfaces[static_cast<std::size_t>(desc.surface - 1)] != nullptr);
    const std::optional<int> samples = known ? std::optional<int>(swapchainSamples) : std::nullopt;
    const PassRules::Extent extent = rules.beginPass(desc, capabilities, samples, [this](Image image) { return findImage(image); });
    openEncoder();

    if (desc.colors.empty() && !desc.depthStencil) {
        beginSwapchainPass(desc);
    } else {
        beginOffscreenPass(desc, extent);
    }

    draws.open(pass);
    bound = {};
    blocksDirty = true;
    imagesDirty = true;
    currentPipeline = 0;
}

// The swapchain keeps its depth and stencil between the passes of a frame, so a later pass that keeps the color keeps them too.
void Device::beginSwapchainPass(const PassDesc& desc) {
    Swapchain* chain = desc.surface == 0 ? swapchain.get() : &requireSwapchain(desc.surface);
    if (chain == nullptr || !chain->acquire()) {
        return;
    }

    WGPURenderPassColorAttachment color = WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;
    color.view = chain->getColorView();
    color.resolveTarget = chain->getResolveView();
    color.loadOp = Conversions::toLoad(desc.load);
    color.storeOp = WGPUStoreOp_Store;
    color.clearValue = Conversions::toColor(desc.clear);
    WGPURenderPassDepthStencilAttachment depth = WGPU_RENDER_PASS_DEPTH_STENCIL_ATTACHMENT_INIT;
    depth.view = chain->getDepthView();
    depth.depthLoadOp = Conversions::toLoad(desc.load);
    depth.depthStoreOp = WGPUStoreOp_Store;
    depth.depthClearValue = desc.clearDepth;
    depth.stencilLoadOp = Conversions::toLoad(desc.load);
    depth.stencilStoreOp = WGPUStoreOp_Store;
    depth.stencilClearValue = desc.clearStencil;

    WGPURenderPassDescriptor descriptor = WGPU_RENDER_PASS_DESCRIPTOR_INIT;
    descriptor.label = Conversions::toText(desc.label);
    descriptor.colorAttachmentCount = 1;
    descriptor.colorAttachments = &color;
    descriptor.depthStencilAttachment = &depth;
    descriptor.timestampWrites = timer ? timer->nextPass(desc.label, false) : nullptr;
    pass = wgpuCommandEncoderBeginRenderPass(encoder, &descriptor);
    passWidth = chain->getWidth();
    passHeight = chain->getHeight();
    nativePass = {.colorFormat = static_cast<std::uint32_t>(Conversions::toTextureFormat(chain->getFormat())), .depthFormat = static_cast<std::uint32_t>(Conversions::toTextureFormat(Swapchain::kDepthFormat)), .samples = swapchainSamples};
}

const ImageRules::Description* Device::findImage(Image image) const noexcept {
    const ImageRecord* record = images.find(image.id);
    return record == nullptr ? nullptr : &record->description;
}

void Device::beginOffscreenPass(const PassDesc& desc, const PassRules::Extent& extent) {
    std::array<WGPURenderPassColorAttachment, kMaxColorTargets> colors{};
    for (std::size_t index = 0; index < desc.colors.size(); ++index) {
        const ColorAttachment& attachment = desc.colors[index];
        ImageRecord& image = images.get(attachment.image.id);
        ImageRecord* resolve = attachment.resolve.isValid() ? &images.get(attachment.resolve.id) : nullptr;
        colors[index] = WGPU_RENDER_PASS_COLOR_ATTACHMENT_INIT;
        colors[index].view = getAttachmentView(image, attachment.mipLevel, attachment.layer);
        colors[index].depthSlice = image.description.type == TextureType::Volume ? static_cast<std::uint32_t>(attachment.layer) : WGPU_DEPTH_SLICE_UNDEFINED;
        colors[index].resolveTarget = resolve != nullptr ? getAttachmentView(*resolve, attachment.resolveMipLevel, attachment.resolveLayer) : nullptr;
        colors[index].loadOp = Conversions::toLoad(attachment.load);
        colors[index].storeOp = Conversions::toStore(attachment.store);
        colors[index].clearValue = Conversions::toColor(attachment.clear);
    }

    WGPURenderPassDepthStencilAttachment depth = WGPU_RENDER_PASS_DEPTH_STENCIL_ATTACHMENT_INIT;
    if (desc.depthStencil) {
        const DepthStencilAttachment& attachment = *desc.depthStencil;
        ImageRecord& image = images.get(attachment.image.id);
        depth.view = getAttachmentView(image, attachment.mipLevel, attachment.layer);
        depth.depthLoadOp = Conversions::toLoad(attachment.depthLoad);
        depth.depthStoreOp = Conversions::toStore(attachment.depthStore);
        depth.depthClearValue = attachment.clearDepth;
        if (ImageInfo::hasStencil(image.description.format)) {
            depth.stencilLoadOp = Conversions::toLoad(attachment.stencilLoad);
            depth.stencilStoreOp = Conversions::toStore(attachment.stencilStore);
            depth.stencilClearValue = attachment.clearStencil;
        }
    }

    WGPURenderPassDescriptor descriptor = WGPU_RENDER_PASS_DESCRIPTOR_INIT;
    descriptor.label = Conversions::toText(desc.label);
    descriptor.colorAttachmentCount = desc.colors.size();
    descriptor.colorAttachments = colors.data();
    descriptor.depthStencilAttachment = desc.depthStencil ? &depth : nullptr;
    descriptor.timestampWrites = timer ? timer->nextPass(desc.label, false) : nullptr;
    descriptor.occlusionQuerySet = desc.queries.isValid() ? querySets.get(desc.queries.id)->getQuerySet() : nullptr;
    pass = wgpuCommandEncoderBeginRenderPass(encoder, &descriptor);
    passWidth = extent.width;
    passHeight = extent.height;
    nativePass = {};
    if (!desc.colors.empty()) {
        const ImageRules::Description& color = images.get(desc.colors.front().image.id).description;
        nativePass.colorFormat = static_cast<std::uint32_t>(Conversions::toTextureFormat(color.format));
        nativePass.samples = color.sampleCount;
    }

    if (desc.depthStencil) {
        const ImageRules::Description& depthImage = images.get(desc.depthStencil->image.id).description;
        nativePass.depthFormat = static_cast<std::uint32_t>(Conversions::toTextureFormat(depthImage.format));
        nativePass.samples = depthImage.sampleCount;
    }
}

// A swapchain pass of a frame without a canvas to draw into records nothing.
void Device::applyViewport(const math::Rect2D& pixels) {
    if (isLost()) {
        return;
    }

    rules.applyRectangle(pixels);
    if (pass != nullptr) {
        wgpuRenderPassEncoderSetViewport(pass, pixels.x, pixels.y, pixels.width, pixels.height, 0.0F, 1.0F);
    }
}

// WebGPU keeps the scissor inside the attachments, which a rectangle that reaches past them is cut to.
void Device::applyScissor(const math::Rect2D& pixels) {
    if (isLost()) {
        return;
    }

    rules.applyRectangle(pixels);
    if (pass == nullptr) {
        return;
    }

    const long left = std::clamp(std::lround(pixels.x), 0L, static_cast<long>(passWidth));
    const long top = std::clamp(std::lround(pixels.y), 0L, static_cast<long>(passHeight));
    const long right = std::clamp(std::lround(pixels.x + pixels.width), left, static_cast<long>(passWidth));
    const long bottom = std::clamp(std::lround(pixels.y + pixels.height), top, static_cast<long>(passHeight));
    wgpuRenderPassEncoderSetScissorRect(pass, static_cast<std::uint32_t>(left), static_cast<std::uint32_t>(top), static_cast<std::uint32_t>(right - left), static_cast<std::uint32_t>(bottom - top));
}

void Device::applyPipeline(Pipeline pipeline) {
    if (isLost()) {
        return;
    }

    checkPipeline(pipeline);
    if (bundles.record(pipeline)) {
        return;
    }

    if (pass == nullptr) {
        return;
    }

    encodePipeline(pipeline);
}

void Device::checkPipeline(Pipeline pipeline) {
    rules.requirePass();
    const PipelineRecord& record = pipelines.get(pipeline.id);
    PipelineRules::requireReady(record.progress);
    rules.applyPipeline(pipeline, record.description);
}

void Device::encodePipeline(Pipeline pipeline) {
    const PipelineRecord& record = pipelines.get(pipeline.id);
    if (record.pipeline != bound.pipeline) {
        draws.setPipeline(record.pipeline);
        bound.pipeline = record.pipeline;
    }

    currentPipeline = pipeline.id;
    bufferBlocks = 0;
    blocksDirty = true;
    imagesDirty = true;
}

void Device::applyBindings(const Bindings& value) {
    if (isLost()) {
        return;
    }

    checkBindings(value);
    if (bundles.record(value)) {
        return;
    }

    if (pass == nullptr) {
        return;
    }

    encodeBindings(value);
}

void Device::checkBindings(const Bindings& value) {
    rules.applyBindings(value, capabilities, [this](Buffer buffer) { return findBuffer(buffer); }, [this](Image image) { return findImage(image); }, [this](Sampler sampler) { return findSampler(sampler); });
}

void Device::encodeBindings(const Bindings& value) {
    const ProgramRecord& program = programs.get(pipelines.get(currentPipeline).program);
    const std::uint32_t fed = getBufferBlocks(program, value);
    for (std::size_t index = 0; index < kMaxVertexBuffers; ++index) {
        if (!value.vertexBuffers[index].isValid()) {
            continue;
        }

        WGPUBuffer buffer = buffers.get(value.vertexBuffers[index].id).buffer;
        if (buffer == bound.vertexBuffers[index] && value.vertexOffsets[index] == bound.vertexOffsets[index]) {
            continue;
        }

        draws.setVertexBuffer(static_cast<std::uint32_t>(index), buffer, static_cast<std::uint64_t>(value.vertexOffsets[index]));
        bound.vertexBuffers[index] = buffer;
        bound.vertexOffsets[index] = value.vertexOffsets[index];
    }

    blocksDirty = blocksDirty || fed != bufferBlocks || value.uniformBuffers != bindings.uniformBuffers;
    imagesDirty = imagesDirty || value.storageBuffers != bindings.storageBuffers || value.textures != bindings.textures || value.samplers != bindings.samplers;
    bufferBlocks = fed;
    bindings = value;
}

const BufferRules::Description* Device::findBuffer(Buffer buffer) const noexcept {
    const BufferRecord* record = buffers.find(buffer.id);
    return record == nullptr ? nullptr : &record->description;
}

const SamplerRules::Description* Device::findSampler(Sampler sampler) const noexcept {
    const SamplerRecord* record = samplers.find(sampler.id);
    return record == nullptr ? nullptr : &record->description;
}

// A uniform block of the program reads the uniform buffer that the bindings name at its slot.
std::uint32_t Device::getBufferBlocks(const ProgramRecord& program, const Bindings& value) noexcept {
    std::uint32_t fed = 0;
    for (std::uint32_t index = 0; index < program.blockCount; ++index) {
        const int slot = program.blockSlots[index];
        if (value.uniformBuffers[static_cast<std::size_t>(slot)].buffer.isValid()) {
            fed |= 1U << static_cast<unsigned>(slot);
        }
    }

    return fed;
}

// A frame whose uniforms outgrow the chunk of the ring moves on to the next one, and the blocks that draws still read move with them, so one bind group reaches all of them.
void Device::applyUniforms(int slot, std::span<const std::byte> data) {
    if (isLost()) {
        return;
    }

    rules.applyUniforms(slot, data.size());
    if (pass == nullptr) {
        return;
    }

    if (!uniformRing.fits(data.size())) {
        uniformRing.advance(data.size());
        carryUniforms();
    }

    uniforms.at(static_cast<std::size_t>(slot)) = {.chunk = uniformRing.getChunk(), .offset = uniformRing.push(data), .size = static_cast<std::uint32_t>(data.size())};
    blocksDirty = true;
}

void Device::carryUniforms() noexcept {
    for (UniformBlock& block : uniforms) {
        if (block.size == 0) {
            continue;
        }

        block.offset = uniformRing.push(uniformRing.view(block.chunk, block.offset, block.size));
        block.chunk = uniformRing.getChunk();
    }
}

void Device::applyStencilReference(std::uint8_t value) {
    if (isLost()) {
        return;
    }

    rules.applyPassState();
    if (pass != nullptr) {
        wgpuRenderPassEncoderSetStencilReference(pass, value);
    }
}

void Device::applyBlendColor(math::Color value) {
    if (isLost()) {
        return;
    }

    rules.applyPassState();
    if (pass != nullptr) {
        const WGPUColor color = Conversions::toColor(value);
        wgpuRenderPassEncoderSetBlendConstant(pass, &color);
    }
}

WGPUBindGroup Device::getBlockGroup(BlockLayout& layout, const BlockGroupKey& key) {
    const auto found = layout.groups.find(key);
    if (found != layout.groups.end()) {
        return found->second;
    }

    std::vector<WGPUBindGroupEntry> entries;
    for (std::size_t index = 0; index < layout.blocks.size(); ++index) {
        const std::uint64_t buffer = key.buffers[index];
        WGPUBindGroupEntry entry = WGPU_BIND_GROUP_ENTRY_INIT;
        entry.binding = layout.blocks[index].first;
        entry.buffer = buffer != 0 ? buffers.get(buffer).buffer : uniformRing.getBuffer(key.chunk);
        entry.size = layout.blocks[index].second;
        entries.push_back(entry);
    }

    WGPUBindGroupDescriptor descriptor = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
    descriptor.label = Conversions::toText("haylen-uniform-blocks");
    descriptor.layout = layout.layout;
    descriptor.entryCount = entries.size();
    descriptor.entries = entries.data();
    WGPUBindGroup group = wgpuDeviceCreateBindGroup(device, &descriptor);
    layout.groups.emplace(key, group);
    return group;
}

template <typename Matches> void Device::releaseBlockGroups(Matches&& matches) noexcept {
    for (const auto& [blocks, layout] : blockLayouts) {
        for (auto entry = layout->groups.begin(); entry != layout->groups.end();) {
            if (matches(entry->first)) {
                wgpuBindGroupRelease(entry->second);
                entry = layout->groups.erase(entry);
            } else {
                ++entry;
            }
        }
    }
}

// A storage buffer is never a stream, so the group reads its one buffer whole.
WGPUBindGroup Device::makeImageGroup(const ProgramRecord& program, const BindGroupCache::Key& key) {
    std::vector<WGPUBindGroupEntry> entries;
    for (const StorageBinding& storage : program.storageBuffers) {
        const BufferRecord& record = ObjectRules::requireBound(buffers.find(key.buffers[static_cast<std::size_t>(storage.slot)]));
        WGPUBindGroupEntry entry = WGPU_BIND_GROUP_ENTRY_INIT;
        entry.binding = static_cast<std::uint32_t>(storage.binding);
        entry.buffer = record.buffer;
        entry.offset = 0;
        entry.size = WGPU_WHOLE_SIZE;
        entries.push_back(entry);
    }

    for (const StorageImageBinding& binding : program.storageImages) {
        const auto slot = static_cast<std::size_t>(binding.slot);
        ImageRecord& image = ObjectRules::requireBound(images.find(key.storageImages[slot]));
        WGPUBindGroupEntry entry = WGPU_BIND_GROUP_ENTRY_INIT;
        entry.binding = static_cast<std::uint32_t>(binding.binding);
        entry.textureView = getStorageView(image, key.storageLevels[slot]);
        entries.push_back(entry);
    }

    // A frame of a producer binds its external texture at the slot of a stream frame, which takes the view of any other image as well, and the chained entry of each lives until the group is made.
    std::vector<WGPUExternalTextureBindingEntry> externals(program.textures.size(), WGPU_EXTERNAL_TEXTURE_BINDING_ENTRY_INIT);
    for (std::size_t index = 0; index < program.textures.size(); ++index) {
        const TextureBinding& texture = program.textures[index];
        const ImageRecord& image = ObjectRules::requireBound(images.find(key.images[static_cast<std::size_t>(texture.slot)]));
        WGPUBindGroupEntry entry = WGPU_BIND_GROUP_ENTRY_INIT;
        entry.binding = static_cast<std::uint32_t>(texture.binding);
        if (image.external != nullptr) {
            externals[index].externalTexture = image.external;
            entry.nextInChain = &externals[index].chain;
        } else {
            entry.textureView = image.sampled;
        }

        entries.push_back(entry);
    }

    for (const SamplerBinding& sampler : program.samplers) {
        const SamplerRecord& record = ObjectRules::requireBound(samplers.find(key.samplers[static_cast<std::size_t>(sampler.slot)]));
        WGPUBindGroupEntry entry = WGPU_BIND_GROUP_ENTRY_INIT;
        entry.binding = static_cast<std::uint32_t>(sampler.binding);
        entry.sampler = record.sampler;
        entries.push_back(entry);
    }

    WGPUBindGroupDescriptor descriptor = WGPU_BIND_GROUP_DESCRIPTOR_INIT;
    descriptor.label = Conversions::toText("haylen-images");
    descriptor.layout = program.images;
    descriptor.entryCount = entries.size();
    descriptor.entries = entries.data();
    WGPUBindGroup group = wgpuDeviceCreateBindGroup(device, &descriptor);
    imageGroups.add(key, group, frame);
    return group;
}

// The view of a mip level of a storage image covers every layer of an array or a volume at that level.
WGPUTextureView Device::getStorageView(ImageRecord& image, int mipLevel) {
    WGPUTextureView& view = image.storageViews.at(static_cast<std::size_t>(mipLevel));
    if (view != nullptr) {
        return view;
    }

    WGPUTextureViewDescriptor descriptor = WGPU_TEXTURE_VIEW_DESCRIPTOR_INIT;
    descriptor.dimension = Conversions::toViewDimension(image.description.type);
    descriptor.baseMipLevel = static_cast<std::uint32_t>(mipLevel);
    descriptor.mipLevelCount = 1;
    retired.hold(1).keep();
    view = wgpuTextureCreateView(image.texture, &descriptor);
    return view;
}

// Each block reads its range of the uniform buffer of the bindings from the dynamic offset of the range, or its bytes in the uniform ring.
void Device::bindBlocks(const ProgramRecord& program) {
    if (!blocksDirty) {
        return;
    }

    blocksDirty = false;

    BlockGroupKey key;
    std::array<std::uint32_t, kMaxBlocks> offsets{};
    bool readsRing = false;
    for (std::uint32_t index = 0; index < program.blockCount; ++index) {
        const auto slot = static_cast<std::size_t>(program.blockSlots[index]);
        if ((bufferBlocks & (1U << static_cast<unsigned>(slot))) == 0) {
            offsets[index] = uniforms[slot].offset;
            readsRing = true;
            continue;
        }

        const BufferRange& range = bindings.uniformBuffers[slot];
        key.buffers[index] = range.buffer.id;
        offsets[index] = static_cast<std::uint32_t>(range.offset);
    }

    key.chunk = readsRing ? uniformRing.getChunk() : 0U;
    WGPUBindGroup group = getBlockGroup(*program.blocks, key);
    if (group == bound.blockGroup && offsets == bound.blockOffsets) {
        return;
    }

    draws.setBindGroup(0, group, std::span(offsets.data(), program.blockCount));
    bound.blockGroup = group;
    bound.blockOffsets = offsets;
}

void Device::bindImages(const ProgramRecord& program) {
    if (!imagesDirty) {
        return;
    }

    imagesDirty = false;

    BindGroupCache::Key key{.layout = program.images};
    for (const StorageBinding& storage : program.storageBuffers) {
        key.buffers[static_cast<std::size_t>(storage.slot)] = bindings.storageBuffers[static_cast<std::size_t>(storage.slot)].id;
    }

    for (const TextureBinding& texture : program.textures) {
        key.images[static_cast<std::size_t>(texture.slot)] = bindings.textures[static_cast<std::size_t>(texture.slot)].id;
    }

    for (const SamplerBinding& sampler : program.samplers) {
        key.samplers[static_cast<std::size_t>(sampler.slot)] = bindings.samplers[static_cast<std::size_t>(sampler.slot)].id;
    }

    WGPUBindGroup group = imageGroups.find(key, frame);
    if (group == nullptr) {
        group = makeImageGroup(program, key);
    }

    if (group != bound.imageGroup) {
        draws.setBindGroup(1, group, {});
        bound.imageGroup = group;
    }
}

void Device::bindIndexBuffer(WGPUIndexFormat format) {
    WGPUBuffer buffer = buffers.get(bindings.indexBuffer.id).buffer;
    if (buffer == bound.indexBuffer && bindings.indexOffset == bound.indexOffset && format == bound.indexFormat) {
        return;
    }

    draws.setIndexBuffer(buffer, format, static_cast<std::uint64_t>(bindings.indexOffset));
    bound.indexBuffer = buffer;
    bound.indexOffset = bindings.indexOffset;
    bound.indexFormat = format;
}

void Device::draw(int first, int count, int instances) {
    if (isLost()) {
        return;
    }

    rules.draw(first, count, instances);
    if (bundles.record(RecordedBundles::Draw{.first = first, .count = count, .instances = instances})) {
        return;
    }

    if (pass == nullptr) {
        return;
    }

    encodeDraw(first, count, instances);
}

void Device::encodeDraw(int first, int count, int instances) {
    if (count == 0 || instances == 0) {
        return;
    }

    const PipelineRecord& pipeline = pipelines.get(currentPipeline);
    const ProgramRecord& program = programs.get(pipeline.program);
    bindBlocks(program);
    bindImages(program);

    if (pipeline.indexFormat == WGPUIndexFormat_Undefined) {
        draws.draw(static_cast<std::uint32_t>(count), static_cast<std::uint32_t>(instances), static_cast<std::uint32_t>(first));
        return;
    }

    bindIndexBuffer(pipeline.indexFormat);
    draws.drawIndexed(static_cast<std::uint32_t>(count), static_cast<std::uint32_t>(instances), static_cast<std::uint32_t>(first));
}

void Device::drawIndirect(const IndirectDraws& indirect) {
    if (isLost()) {
        return;
    }

    checkDrawIndirect(indirect);
    if (bundles.record(indirect)) {
        return;
    }

    if (pass == nullptr) {
        return;
    }

    encodeDrawIndirect(indirect);
}

void Device::checkDrawIndirect(const IndirectDraws& indirect) {
    const BufferRecord& arguments = buffers.get(indirect.arguments.id);
    const BufferRules::Description* count = indirect.countBuffer.isValid() ? &buffers.get(indirect.countBuffer.id).description : nullptr;
    rules.drawIndirect(indirect, arguments.description, count, capabilities);
}

// WebGPU reads one record of arguments for each draw, so the records run one command each.
void Device::encodeDrawIndirect(const IndirectDraws& indirect) {
    const BufferRecord& arguments = buffers.get(indirect.arguments.id);
    const PipelineRecord& pipeline = pipelines.get(currentPipeline);
    const ProgramRecord& program = programs.get(pipeline.program);
    bindBlocks(program);
    bindImages(program);

    const bool indexed = pipeline.indexFormat != WGPUIndexFormat_Undefined;
    if (indexed) {
        bindIndexBuffer(pipeline.indexFormat);
    }

    const std::size_t stride = BufferRules::getDrawStride(indirect, indexed);
    for (int record = 0; record < indirect.count; ++record) {
        const auto offset = static_cast<std::uint64_t>(indirect.offset + (static_cast<std::size_t>(record) * stride));
        if (indexed) {
            draws.drawIndexedIndirect(arguments.buffer, offset);
        } else {
            draws.drawIndirect(arguments.buffer, offset);
        }
    }
}

void Device::endPass() {
    if (isLost()) {
        return;
    }

    rules.endPass();
    draws.close();
    if (pass != nullptr) {
        wgpuRenderPassEncoderEnd(pass);
        wgpuRenderPassEncoderRelease(pass);
        pass = nullptr;
    }
}

void Device::beginOcclusionQuery(int index) {
    if (isLost()) {
        return;
    }

    // clang-format off
    const FrameRules::OcclusionQuery query = rules.beginOcclusionQuery(index, [this](QuerySet queries) {
        const std::unique_ptr<OcclusionQueries>* record = querySets.find(queries.id);
        return record == nullptr ? nullptr : &(*record)->getResults();
    });
    // clang-format on
    wgpuRenderPassEncoderBeginOcclusionQuery(pass, static_cast<std::uint32_t>(index));
    querySets.get(query.queries.id)->run(index);
}

void Device::endOcclusionQuery() {
    if (isLost()) {
        return;
    }

    static_cast<void>(rules.endOcclusionQuery());
    wgpuRenderPassEncoderEndOcclusionQuery(pass);
}

void Device::beginBundle(const BundleDesc& desc) {
    if (isLost()) {
        return;
    }

    rules.beginBundle(desc, capabilities);
    bundles.begin(desc.label);
}

gpu::Device::Bundle Device::endBundle() {
    if (isLost()) {
        return {};
    }

    const PipelineRules::Targets targets = rules.endBundle();
    const Bundle bundle = bundles.end(targets);
    renderBundles.emplace(bundle.id, EncodedBundle{.bundle = encodeBundle(bundles.get(bundle)), .samples = swapchainSamples});
    return bundle;
}

// The pass checks every call of the bundle against its rules, as if it made them, before the render bundle runs, and WebGPU leaves the pass without a pipeline, bind groups and buffers after it. A bundle of the swapchain that was encoded for canvases of another sample count encodes again with the swapchain pipelines made for the canvases.
void Device::runBundle(Bundle bundle) {
    if (isLost()) {
        return;
    }

    const RecordedBundles::Bundle& recorded = bundles.get(bundle);
    rules.runBundle(recorded.targets, [this, &recorded] { checkBundle(recorded); });
    if (pass == nullptr) {
        return;
    }

    EncodedBundle& encoded = renderBundles.at(bundle.id);
    if (recorded.targets.swapchain && encoded.samples != swapchainSamples) {
        retire(Retired::Kind::Bundle, encoded.bundle);
        encoded = {.bundle = encodeBundle(recorded), .samples = swapchainSamples};
    }

    wgpuRenderPassEncoderExecuteBundles(pass, 1, &encoded.bundle);
    bound = {};
    currentPipeline = 0;
    blocksDirty = true;
    imagesDirty = true;
}

void Device::checkBundle(const RecordedBundles::Bundle& recorded) {
    const BundleChecks checks{.device = *this};
    for (const RecordedBundles::Command& command : recorded.commands) {
        std::visit(checks, command);
    }
}

// A bundle of the swapchain draws into the format, the depth format and the samples of the canvases, and every command starts from an encoder that holds nothing. The draws go back to the pass, if one is open, once the bundle is encoded.
WGPURenderBundle Device::encodeBundle(const RecordedBundles::Bundle& recorded) {
    const PipelineRules::Targets& targets = recorded.targets;
    std::array<WGPUTextureFormat, kMaxColorTargets> colors{};
    WGPURenderBundleEncoderDescriptor descriptor = WGPU_RENDER_BUNDLE_ENCODER_DESCRIPTOR_INIT;
    descriptor.label = Conversions::toText(recorded.label);
    descriptor.colorFormats = colors.data();
    if (targets.swapchain) {
        colors[0] = Conversions::toTextureFormat(swapchainFormat);
        descriptor.colorFormatCount = 1;
        descriptor.depthStencilFormat = Conversions::toTextureFormat(Swapchain::kDepthFormat);
        descriptor.sampleCount = static_cast<std::uint32_t>(swapchainSamples);
    } else {
        for (std::size_t index = 0; index < targets.colorCount; ++index) {
            colors[index] = Conversions::toTextureFormat(targets.colors[index]);
        }

        descriptor.colorFormatCount = targets.colorCount;
        descriptor.depthStencilFormat = targets.depthStencil ? Conversions::toTextureFormat(*targets.depthStencil) : WGPUTextureFormat_Undefined;
        descriptor.sampleCount = static_cast<std::uint32_t>(targets.sampleCount);
    }

    retired.hold(1).keep();
    WGPURenderBundleEncoder bundleEncoder = wgpuDeviceCreateRenderBundleEncoder(device, &descriptor);
    draws.open(bundleEncoder);
    bound = {};
    currentPipeline = 0;
    const BundleCommands commands{.device = *this};
    for (const RecordedBundles::Command& command : recorded.commands) {
        std::visit(commands, command);
    }

    draws.open(pass);
    WGPURenderBundleDescriptor finished = WGPU_RENDER_BUNDLE_DESCRIPTOR_INIT;
    finished.label = Conversions::toText(recorded.label);
    WGPURenderBundle encoded = wgpuRenderBundleEncoderFinish(bundleEncoder, &finished);
    wgpuRenderBundleEncoderRelease(bundleEncoder);
    return encoded;
}

void Device::BundleChecks::operator()(Pipeline pipeline) const {
    device.checkPipeline(pipeline);
}

void Device::BundleChecks::operator()(const Bindings& value) const {
    device.checkBindings(value);
}

void Device::BundleChecks::operator()(const RecordedBundles::Draw& draw) const {
    device.rules.draw(draw.first, draw.count, draw.instances);
}

void Device::BundleChecks::operator()(const IndirectDraws& indirect) const {
    device.checkDrawIndirect(indirect);
}

void Device::BundleCommands::operator()(Pipeline pipeline) const {
    device.encodePipeline(pipeline);
}

void Device::BundleCommands::operator()(const Bindings& value) const {
    device.encodeBindings(value);
}

void Device::BundleCommands::operator()(const RecordedBundles::Draw& draw) const {
    device.encodeDraw(draw.first, draw.count, draw.instances);
}

void Device::BundleCommands::operator()(const IndirectDraws& indirect) const {
    device.encodeDrawIndirect(indirect);
}

// WebGPU makes the writes of each dispatch visible to the dispatches, passes and copies after it, so a compute pass records its dispatches without barriers of its own.
void Device::beginComputePass(std::string_view label) {
    if (isLost()) {
        return;
    }

    rules.beginComputePass(label, capabilities);
    openEncoder();
    WGPUComputePassDescriptor descriptor = WGPU_COMPUTE_PASS_DESCRIPTOR_INIT;
    descriptor.label = Conversions::toText(label);
    descriptor.timestampWrites = timer ? timer->nextPass(label, true) : nullptr;
    computePass = wgpuCommandEncoderBeginComputePass(encoder, &descriptor);
    currentPipeline = 0;
}

void Device::applyComputePipeline(Pipeline pipeline) {
    if (isLost()) {
        return;
    }

    const PipelineRecord& record = pipelines.get(pipeline.id);
    PipelineRules::requireReady(record.progress);
    rules.applyComputePipeline(pipeline, record.description);
    wgpuComputePassEncoderSetPipeline(computePass, record.computePipeline);
    currentPipeline = pipeline.id;
}

// Each uniform block reads its range of the uniform buffer at its slot from the dynamic offset of the range, and the storage buffers, storage images, textures and samplers share a bind group of the cache.
void Device::applyComputeBindings(const ComputeBindings& value) {
    if (isLost()) {
        return;
    }

    rules.applyComputeBindings(value, capabilities, [this](Buffer buffer) { return findBuffer(buffer); }, [this](Image image) { return findImage(image); }, [this](Sampler sampler) { return findSampler(sampler); });
    const ProgramRecord& program = programs.get(pipelines.get(currentPipeline).program);

    BlockGroupKey blocks;
    std::array<std::uint32_t, kMaxBlocks> offsets{};
    for (std::uint32_t index = 0; index < program.blockCount; ++index) {
        const BufferRange& range = value.uniformBuffers[static_cast<std::size_t>(program.blockSlots[index])];
        blocks.buffers[index] = range.buffer.id;
        offsets[index] = static_cast<std::uint32_t>(range.offset);
    }

    wgpuComputePassEncoderSetBindGroup(computePass, 0, getBlockGroup(*program.blocks, blocks), program.blockCount, offsets.data());

    BindGroupCache::Key key{.layout = program.images};
    for (const StorageBinding& storage : program.storageBuffers) {
        const auto slot = static_cast<std::size_t>(storage.slot);
        key.buffers[slot] = value.storageBuffers[slot].id;
    }

    for (const StorageImageBinding& image : program.storageImages) {
        const auto slot = static_cast<std::size_t>(image.slot);
        key.storageImages[slot] = value.storageImages[slot].image.id;
        key.storageLevels[slot] = value.storageImages[slot].mipLevel;
    }

    for (const TextureBinding& texture : program.textures) {
        const auto slot = static_cast<std::size_t>(texture.slot);
        key.images[slot] = value.textures[slot].id;
    }

    for (const SamplerBinding& sampler : program.samplers) {
        const auto slot = static_cast<std::size_t>(sampler.slot);
        key.samplers[slot] = value.samplers[slot].id;
    }

    WGPUBindGroup group = imageGroups.find(key, frame);
    if (group == nullptr) {
        group = makeImageGroup(program, key);
    }

    wgpuComputePassEncoderSetBindGroup(computePass, 1, group, 0, nullptr);
}

void Device::dispatch(int x, int y, int z) {
    if (isLost()) {
        return;
    }

    rules.dispatch(x, y, z, capabilities);
    wgpuComputePassEncoderDispatchWorkgroups(computePass, static_cast<std::uint32_t>(x), static_cast<std::uint32_t>(y), static_cast<std::uint32_t>(z));
}

void Device::dispatchIndirect(Buffer buffer, std::size_t offset) {
    if (isLost()) {
        return;
    }

    const BufferRecord& record = buffers.get(buffer.id);
    rules.dispatchIndirect(buffer, record.description, offset);
    wgpuComputePassEncoderDispatchWorkgroupsIndirect(computePass, record.buffer, static_cast<std::uint64_t>(offset));
}

void Device::endComputePass() {
    if (isLost()) {
        return;
    }

    rules.endComputePass();
    wgpuComputePassEncoderEnd(computePass);
    wgpuComputePassEncoderRelease(computePass);
    computePass = nullptr;
}

// The rules keep a group inside the pass or between the passes that it was pushed in, so a group pushed in a pass goes to the encoder of the pass and one pushed between passes, or in a pass that records nothing, to the command encoder.
void Device::pushDebugGroup(std::string_view name) {
    if (isLost()) {
        return;
    }

    rules.pushDebugGroup(name);
    if (pass != nullptr) {
        wgpuRenderPassEncoderPushDebugGroup(pass, Conversions::toText(name));
        return;
    }

    if (computePass != nullptr) {
        wgpuComputePassEncoderPushDebugGroup(computePass, Conversions::toText(name));
        return;
    }

    openEncoder();
    wgpuCommandEncoderPushDebugGroup(encoder, Conversions::toText(name));
}

void Device::popDebugGroup() {
    if (isLost()) {
        return;
    }

    rules.popDebugGroup();
    if (pass != nullptr) {
        wgpuRenderPassEncoderPopDebugGroup(pass);
        return;
    }

    if (computePass != nullptr) {
        wgpuComputePassEncoderPopDebugGroup(computePass);
        return;
    }

    wgpuCommandEncoderPopDebugGroup(encoder);
}

void Device::trim() {
    rules.requireNoPass();

    const std::size_t kept = uniformRing.trim();
    releaseBlockGroups([kept](const BlockGroupKey& key) { return key.chunk >= kept; });
    uploads.trim();
}

std::size_t Device::getSpareBytes() const noexcept {
    return uniformRing.getSpareBytes() + uploads.getSpareBytes();
}

// The uniforms of the frame reach the GPU through the queue before the commands that read them, and what the frame destroyed goes to WebGPU once the commands that may record it are submitted.
// A lost device ends its frame wherever it stood and records nothing.
void Device::commit() {
    if (isLost()) {
        rules.abandonFrame();
        return;
    }

    rules.commit();
    landPipelines();
    uniformRing.flush(queue);
    uploads.flush(queue);

    if (encoder != nullptr) {
        if (swapchain) {
            swapchain->recordScale(encoder);
        }

        for (const std::unique_ptr<Swapchain>& chain : surfaces) {
            if (chain != nullptr) {
                chain->recordScale(encoder);
            }
        }

        if (timer) {
            timer->resolve(encoder);
        }

        querySets.forEach([this](const std::unique_ptr<OcclusionQueries>& set) { set->resolve(encoder); });

        WGPUCommandBuffer commands = wgpuCommandEncoderFinish(encoder, nullptr);
        wgpuQueueSubmit(queue, 1, &commands);
        wgpuCommandBufferRelease(commands);
        wgpuCommandEncoderRelease(encoder);
        encoder = nullptr;
        countFinishedWork();

        if (timer) {
            timer->submitted();
        }

        querySets.forEach([](const std::unique_ptr<OcclusionQueries>& set) { set->submitted(); });
    }

    querySets.forEach([](const std::unique_ptr<OcclusionQueries>& set) { set->collect(); });
    endedQueries.clear();

    if (swapchain) {
        swapchain->release();
    }

    for (const std::unique_ptr<Swapchain>& chain : surfaces) {
        if (chain != nullptr) {
            chain->release();
        }
    }

    releaseRetired();
    mipmaps.releaseOutgrown();
    imageGroups.trim(frame);
    uniforms.fill({});
    ++frame;
}

// A page shows the frame of its canvas with the changes of the document that the same task made, the places of native views among them, so every frame presents with the window already.
void Device::presentWithWindow() {}

bool Device::paceWindow(int, std::function<void()>) {
    rules.requireNoPass();
    return false;
}

// The browser shows the canvases of a page at its own animation frames, which pace the frames of the app, and a page may not block, so the device waits for nothing between frames.
void Device::waitForDisplay() {
    rules.requireNoPass();
}

// A page may never wait for the GPU, so the device counts the frames whose work the queue finished and takes no frame while the GPU still runs as many as it keeps in flight. A lost device finishes no more work, and the platform then replaces it.
bool Device::canTakeFrame() const noexcept {
    return isLost() || submittedFrames - finishedFrames < kFramesInFlight;
}

void Device::countFinishedWork() {
    ++submittedFrames;

    WGPUQueueWorkDoneCallbackInfo callback = WGPU_QUEUE_WORK_DONE_CALLBACK_INFO_INIT;
    callback.mode = WGPUCallbackMode_AllowSpontaneous;
    callback.callback = &Device::receiveFinishedWork;
    callback.userdata1 = reinterpret_cast<void*>(generation);
    static_cast<void>(wgpuQueueOnSubmittedWorkDone(queue, callback));
}

// Work that ends with an error or with the device has left the GPU too.
void Device::receiveFinishedWork(WGPUQueueWorkDoneStatus, WGPUStringView, void* first, void*) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [&] {
        if (reinterpret_cast<std::uintptr_t>(first) == countedGeneration) {
            ++finishedFrames;
        }
    });
    // clang-format on
}

void Device::resizeSurface(const Surface::Size& size) {
    rules.requireNoPass();
    if (swapchain) {
        swapchain->resize(size);
    }
}

// The browser shows each frame of a canvas with the refresh of the page, and WebGPU offers a page no other way.
void Device::setVsync(bool) {}

void Device::detachSurface() {
    rules.releaseSurface(0);
    swapchain.reset();
}

// A window that comes back with another sample count gives it to the swapchain pipelines and to the canvases beyond it, which draw through those pipelines.
void Device::attachSurface(const Surface& surface) {
    rules.requireNoPass();
    swapchain = std::make_unique<Swapchain>(connection->getInstance(), device, surface, swapchainFormat, windowSamples.choose(surface.sampleCount, WindowSamples::getCounts(capabilities, swapchainFormat, Swapchain::kDepthFormat)), displayP3);
    if (swapchain->getSampleCount() == swapchainSamples) {
        return;
    }

    swapchainSamples = swapchain->getSampleCount();
    for (const std::unique_ptr<Swapchain>& added : surfaces) {
        if (added != nullptr) {
            added->setSampleCount(swapchainSamples);
        }
    }

    rebuildSwapchainPipelines();
}

// Another canvas draws through the swapchain pipelines, in the format that the browser prefers for every canvas and with the samples of the canvas of the window.
int Device::addSurface(const Surface& surface) {
    rules.requireNoPass();
    auto chain = std::make_unique<Swapchain>(connection->getInstance(), device, surface, swapchainFormat, swapchainSamples, displayP3);

    const auto free = std::ranges::find_if(surfaces, [](const std::unique_ptr<Swapchain>& slot) { return slot == nullptr; });
    if (free != surfaces.end()) {
        *free = std::move(chain);
        return static_cast<int>(free - surfaces.begin()) + 1;
    }

    surfaces.push_back(std::move(chain));
    return static_cast<int>(surfaces.size());
}

Swapchain& Device::requireSwapchain(int surface) {
    return *requireAddedSurface(surface);
}

std::unique_ptr<Swapchain>& Device::requireAddedSurface(int surface) {
    std::unique_ptr<Swapchain>* found = surface >= 1 && static_cast<std::size_t>(surface) <= surfaces.size() ? &surfaces[static_cast<std::size_t>(surface - 1)] : nullptr;
    return SurfaceRules::require(found != nullptr && *found != nullptr ? found : nullptr);
}

void Device::resizeSurface(int surface, const Surface::Size& size) {
    rules.requireNoPass();
    requireSwapchain(surface).resize(size);
}

void Device::removeSurface(int surface) {
    rules.releaseSurface(surface);
    requireAddedSurface(surface).reset();
}

std::unique_ptr<gpu::Device::Readback> Device::readImage(Image image, int width, int height, ReadbackLayout layout) {
    if (isLost()) {
        return MappedReadback::lostImage();
    }

    const ImageRecord& record = images.get(image.id);
    rules.readImage(image, record.description);
    ImageRules::checkReadback(record.description, width, height);
    // The rows of the copy are as wide as WebGPU aligns them.
    const PixelFormat format = record.description.format;
    const std::size_t rowBytes = (ImageInfo::getRowBytes(format, width) + kReadbackRowAlignment - 1) / kReadbackRowAlignment * kReadbackRowAlignment;
    auto staging = std::make_unique<Staging>(device, static_cast<std::uint64_t>(rowBytes) * static_cast<std::uint64_t>(height), rowBytes, "haylen-readback");
    WGPUCommandEncoder copyEncoder = wgpuDeviceCreateCommandEncoder(device, nullptr);
    WGPUTexelCopyTextureInfo from = WGPU_TEXEL_COPY_TEXTURE_INFO_INIT;
    from.texture = record.texture;
    WGPUTexelCopyBufferInfo to = WGPU_TEXEL_COPY_BUFFER_INFO_INIT;
    to.buffer = staging->getBuffer();
    to.layout.bytesPerRow = static_cast<std::uint32_t>(rowBytes);
    to.layout.rowsPerImage = static_cast<std::uint32_t>(height);
    const WGPUExtent3D extent{.width = static_cast<std::uint32_t>(width), .height = static_cast<std::uint32_t>(height), .depthOrArrayLayers = 1};
    wgpuCommandEncoderCopyTextureToBuffer(copyEncoder, &from, &to, &extent);
    staging->submit(queue, copyEncoder);
    return std::make_unique<MappedReadback>(std::move(staging), MappedReadback::Pixels{.format = format, .layout = layout, .width = width, .height = height});
}

std::unique_ptr<gpu::Device::Readback> Device::readBuffer(Buffer buffer, std::size_t offset, std::size_t size) {
    if (isLost()) {
        return MappedReadback::lostBuffer();
    }

    const BufferRecord& record = buffers.get(buffer.id);
    rules.readBuffer(buffer, record.description);
    BufferRules::checkRead(record.description, offset, size);
    auto staging = std::make_unique<Staging>(device, size, size, "haylen-buffer-readback");
    WGPUCommandEncoder copyEncoder = wgpuDeviceCreateCommandEncoder(device, nullptr);
    wgpuCommandEncoderCopyBufferToBuffer(copyEncoder, record.buffer, offset, staging->getBuffer(), 0, size);
    staging->submit(queue, copyEncoder);
    return std::make_unique<MappedReadback>(std::move(staging), size);
}

gpu::Device::CaptureSupport Device::getCaptureSupport() const {
    return capture.getSupport();
}

gpu::Device::DynamicRange Device::getDynamicRange() const {
    if (swapchain && swapchain->isExtended()) {
        return {.extended = true};
    }

    if (!extendedRange) {
        return {};
    }

    return {.missing = "This browser shows the canvas of the WebGPU device in standard range, since it takes no extended tone mapping of canvases."};
}

// A canvas of extended sRGB holds the colors of Display P3 below 0 and above 1, so a device of extended range shows them through a canvas of either kind that the browser took.
gpu::Device::Gamut Device::getGamut() const {
    if (!displayP3) {
        return {};
    }

    if (swapchain && (swapchain->isExtended() || swapchain->showsDisplayP3())) {
        return {.displayP3 = true};
    }

    if (extendedRange) {
        return {.missing = "This browser shows the canvas of the WebGPU device in standard range, whose colors of sRGB hold no colors of Display P3."};
    }

    return {.missing = "This browser shows the canvas of the WebGPU device in the colors of sRGB, since it takes no canvas of Display P3."};
}

void Device::beginCapture(const std::filesystem::path& path) {
    capture.begin(rules, path);
}

std::filesystem::path Device::endCapture() {
    return capture.end(rules);
}

} // namespace haylen::gpu::webgpu
