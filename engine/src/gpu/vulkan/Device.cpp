#include "gpu/vulkan/Device.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstring>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "gpu/BindingAccesses.hpp"
#include "gpu/DriverIssues.hpp"
#include "gpu/FrameHold.hpp"
#include "gpu/ImageInfo.hpp"
#include "gpu/ImageRules.hpp"
#include "gpu/MappedReadback.hpp"
#include "gpu/ObjectRules.hpp"
#include "gpu/SparseTiles.hpp"
#include "gpu/SurfaceRules.hpp"
#include "gpu/vulkan/ComputeBuild.hpp"
#include "gpu/vulkan/Context.hpp"
#include "gpu/vulkan/Conversions.hpp"
#include "gpu/vulkan/ImageLayouts.hpp"
#include "gpu/vulkan/Instance.hpp"
#include "gpu/vulkan/PreparedModules.hpp"
#include "gpu/vulkan/Staging.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/SerialQueue.hpp"
#include "haylen/gpu/ContractError.hpp"
#include "haylen/gpu/SurfaceTurn.hpp"

namespace haylen::gpu::vulkan {

std::unique_ptr<gpu::Device> Device::create(const std::optional<Surface>& surface, const DeviceOptions& options) {
    return std::make_unique<Device>(surface, Settings{.validation = options.validation, .adapter = options.adapter, .extendedRange = options.extendedRange, .displayP3 = options.displayP3, .requests = options.requests, .pipelineCache = options.pipelineCache});
}

Device::Device(const std::optional<Surface>& surface, const Settings& settings) : requests(settings.requests), instance(std::make_unique<Instance>(settings.validation, requests)), chains(makeChains(*instance, surface)), context(std::make_unique<Context>(*instance, chains.front()->swapchain ? chains.front()->swapchain->getSurface() : VK_NULL_HANDLE, settings.adapter, requests)), conversions(*context), layouts(*context), descriptors(*context, releases), renderPasses(*context, releases), stagingMemory(*context, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, "haylen-staging"), uniformMemory(*context, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, "haylen-uniforms"), staging(stagingMemory, kStagingChunkSize, kFramesInFlight), uniforms(uniformMemory, kUniformChunkSize, kFramesInFlight), readbacks(*context), prepared(std::make_shared<PreparedModules>(*context)), vk(context->getFunctions()), dynamicRendering(settings.dynamicRendering && context->hasDynamicRendering()) {
    try {
        pipelineCache.emplace(*context, settings.pipelineCache);
        makeFrameSampler();

        if (dynamicRendering) {
            const bool core = context->getApiVersion() >= VK_API_VERSION_1_3;
            beginRenderingCommand = core ? vk.vkCmdBeginRendering : vk.vkCmdBeginRenderingKHR;
            endRenderingCommand = core ? vk.vkCmdEndRendering : vk.vkCmdEndRenderingKHR;
        }

        if (context->hasDrawIndirectCount()) {
            const bool core = context->getApiVersion() >= VK_API_VERSION_1_2;
            drawIndirectCountCommand = core ? vk.vkCmdDrawIndirectCount : vk.vkCmdDrawIndirectCountKHR;
            drawIndexedIndirectCountCommand = core ? vk.vkCmdDrawIndexedIndirectCount : vk.vkCmdDrawIndexedIndirectCountKHR;
        }

        labels = instance->hasDebugUtils() && vkCmdBeginDebugUtilsLabelEXT != nullptr;
        createFrames();
        fillCapabilities();
        adapter = HardwareBuffers::getAdapter(*context);
        readDriverIssues();
        swapchainTarget.depth = context->getDepthStencilFormat();
        extendedRange = settings.extendedRange;
        displayP3 = settings.displayP3;
        colorSpace = chooseColorSpace();

        if (surface) {
            SurfaceChain& window = *chains.front();
            window.swapchain->attach(*context, frames.size(), VK_FORMAT_UNDEFINED, colorSpace);
            window.settings = {.size = surface->size, .sampleCount = chooseSamples(surface->sampleCount), .vsync = surface->vsync, .transparent = surface->transparent};
            window.swapchain->configure(window.settings);
            window.transactions = surface->transactions;
            configureWindowFrames(window);
            updateSwapchainTarget();
        }
    } catch (...) {
        shutdown();
        throw;
    }

    core::Log::info("The Vulkan device draws with \"{}\" through Vulkan {}.{} with {}.", getAdapterName(), VK_API_VERSION_MAJOR(context->getApiVersion()), VK_API_VERSION_MINOR(context->getApiVersion()), dynamicRendering ? "dynamic rendering" : "render passes");
}

void Device::makeFrameSampler() {
    const VkSamplerCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .magFilter = VK_FILTER_LINEAR,
        .minFilter = VK_FILTER_LINEAR,
        .mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .mipLodBias = 0.0F,
        .anisotropyEnable = VK_FALSE,
        .maxAnisotropy = 1.0F,
        .compareEnable = VK_FALSE,
        .compareOp = VK_COMPARE_OP_ALWAYS,
        .minLod = 0.0F,
        .maxLod = 0.0F,
        .borderColor = VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK,
        .unnormalizedCoordinates = VK_FALSE,
    };
    Context::check(vk.vkCreateSampler(context->getDevice(), &info, nullptr, &frameSampler), "make the sampler of stream frames");
    context->setName(VK_OBJECT_TYPE_SAMPLER, frameSampler, "haylen-frames");
}

void Device::readDriverIssues() {
    const VkPhysicalDeviceProperties& properties = context->getProperties();
    const DriverIssues::Driver driver{.api = Api::Vulkan, .renderer = properties.deviceName, .versionNumber = properties.driverVersion};
    const std::optional<std::string_view> keptDepth = DriverIssues::find(driver, DriverIssues::Issue::StoreKeptDepth);
    if (keptDepth) {
        core::Log::info("The Vulkan device works around its driver. {}", *keptDepth);
    }

    storeKeptDepth = keptDepth.has_value();

    const std::optional<std::string_view> unboundedAcquire = DriverIssues::find(driver, DriverIssues::Issue::UnboundedAcquire);
    if (unboundedAcquire) {
        core::Log::info("The Vulkan device works around its driver. {}", *unboundedAcquire);
        acquireTimeout = std::numeric_limits<std::uint64_t>::max();
    }
}

Device::~Device() {
    shutdown();
}

std::vector<std::unique_ptr<Device::SurfaceChain>> Device::makeChains(const Instance& owner, const std::optional<Surface>& surface) {
    std::vector<std::unique_ptr<SurfaceChain>> made;
    made.push_back(std::make_unique<SurfaceChain>());
    if (surface) {
        made.front()->swapchain = std::make_unique<Swapchain>(owner.getHandle(), owner.createSurface(*surface));
    }

    return made;
}

void Device::createFrames() {
    const VkDevice device = context->getDevice();
    const VkCommandPoolCreateInfo poolInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .pNext = nullptr, .flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT, .queueFamilyIndex = context->getQueueFamily()};
    const VkFenceCreateInfo fenceInfo{.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, .pNext = nullptr, .flags = VK_FENCE_CREATE_SIGNALED_BIT};
    const VkQueryPoolCreateInfo queryInfo{.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO, .pNext = nullptr, .flags = 0, .queryType = VK_QUERY_TYPE_TIMESTAMP, .queryCount = kFrameQueries + static_cast<std::uint32_t>(PassTimes::kMaxPasses * 2U), .pipelineStatistics = 0};
    for (Frame& frame : frames) {
        Context::check(vk.vkCreateCommandPool(device, &poolInfo, nullptr, &frame.pool), "make the command pool of a frame");
        const VkCommandBufferAllocateInfo commandsInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .pNext = nullptr, .commandPool = frame.pool, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 2};
        std::array<VkCommandBuffer, 2> commands{};
        Context::check(vk.vkAllocateCommandBuffers(device, &commandsInfo, commands.data()), "allocate the command buffers of a frame");
        frame.uploads = commands[0];
        frame.graphics = commands[1];
        Context::check(vk.vkCreateFence(device, &fenceInfo, nullptr, &frame.fence), "make the fence of a frame");
        if (context->getTimestampBits() > 0) {
            Context::check(vk.vkCreateQueryPool(device, &queryInfo, nullptr, &frame.timestamps), "make the timestamp queries of a frame");
        }

        if (context->hasSparseImages()) {
            const VkSemaphoreCreateInfo semaphoreInfo{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO, .pNext = nullptr, .flags = 0};
            Context::check(vk.vkCreateSemaphore(device, &semaphoreInfo, nullptr, &frame.tilesIdle), "make a semaphore of the tiles of a frame");
            Context::check(vk.vkCreateSemaphore(device, &semaphoreInfo, nullptr, &frame.tilesBound), "make a semaphore of the tiles of a frame");
        }
    }
}

// A format takes the kind of image that `makeImage` makes of it only with every use that `makeImage` gives that kind: a texture is sampled and copied into, a render target is drawn into, sampled, copied into and read back, and a depth stencil image is drawn into, sampled and copied into. The sample counts of a format are the ones the GPU takes for its attachments of that use. A format generates its mip levels where the GPU blits from and into its images and filters it linearly, since the levels come from linear blits.
void Device::fillCapabilities() {
    const VkPhysicalDeviceLimits& limits = context->getProperties().limits;
    if (limits.minUniformBufferOffsetAlignment > kUniformBufferAlignment) {
        throw std::runtime_error(std::format("The Vulkan driver of \"{}\" aligns uniform buffers to {} bytes, more than the {} bytes that Vulkan allows.", getAdapterName(), limits.minUniformBufferOffsetAlignment, kUniformBufferAlignment));
    }

    uniformAlignment = static_cast<std::size_t>(limits.minUniformBufferOffsetAlignment);
    capabilities.maxImageSize = static_cast<int>(limits.maxImageDimension2D);
    capabilities.maxArrayLayers = static_cast<int>(limits.maxImageArrayLayers);
    capabilities.maxVolumeSize = static_cast<int>(limits.maxImageDimension3D);
    capabilities.maxCubeSize = static_cast<int>(limits.maxImageDimensionCube);
    capabilities.independentBlend = context->getEnabledFeatures().independentBlend == VK_TRUE;
    capabilities.gpuTiming = context->getTimestampBits() > 0 && limits.timestampPeriod > 0.0F;
    capabilities.passTiming = capabilities.gpuTiming;
    capabilities.occlusionQueries = true;
    capabilities.maxAnisotropy = context->getEnabledFeatures().samplerAnisotropy == VK_TRUE ? static_cast<int>(limits.maxSamplerAnisotropy) : 1;
    capabilities.maxLodBias = limits.maxSamplerLodBias;
    capabilities.borderColors = true;

    // Every Vulkan device makes views of ranges of the mip levels and layers of images and fetches the samples of multisampled images, and samples cube arrays on a GPU with the feature that the device turns on for them.
    capabilities.cubeArrays = context->getEnabledFeatures().imageCubeArray == VK_TRUE;
    capabilities.depthLayers = true;
    capabilities.imageViews = true;
    capabilities.multisampledTextures = true;
    capabilities.externalImages = true;
    capabilities.sparseImages = context->hasSparseImages();

    // A device with the extensions of the buffers of the platform samples the video frames of producers in those buffers.
    if (context->hasHardwareBuffers()) {
        capabilities.frameImports = HardwareBuffers::getFrameImports();
        capabilities.frameFormats = HardwareBuffers::getFrameFormats(context->hasYcbcrConversions());
    }

    // The resolves of depth take every depth format by the modes that the GPU reports for them, and transient images take no memory on a GPU with memory that it allocates only as the tiles of a pass need it.
    for (const auto& [name, mode] : core::EnumNames<DepthResolve>::kNames) {
        const auto modeBit = static_cast<VkResolveModeFlags>(Conversions::toResolveMode(mode));
        if ((context->getDepthResolveModes() & modeBit) != 0) {
            capabilities.depthResolves |= static_cast<std::uint8_t>(1U << static_cast<unsigned>(mode));
        }
    }

    const VkPhysicalDeviceMemoryProperties* memory = nullptr;
    vmaGetMemoryProperties(context->getAllocator(), &memory);
    const std::span<const VkMemoryType> memoryTypes = std::span(memory->memoryTypes).first(memory->memoryTypeCount);
    capabilities.memorylessAttachments = std::ranges::any_of(memoryTypes, [](const VkMemoryType& type) { return (type.propertyFlags & VK_MEMORY_PROPERTY_LAZILY_ALLOCATED_BIT) != 0; });
    capabilities.mobileGpu = capabilities.memorylessAttachments;

    capabilities.maxBufferSize = static_cast<std::size_t>(std::min<VkDeviceSize>(context->getMaxBufferSize(), std::numeric_limits<std::size_t>::max()));

    // Every Vulkan device reads at least 4 storage buffers in each stage and the arguments of indirect draws, a storage buffer reads at most the range of one storage buffer descriptor, and a uniform block at most that of one uniform buffer descriptor.
    const int storageBuffers = static_cast<int>(std::min(limits.maxPerStageDescriptorStorageBuffers, static_cast<std::uint32_t>(kMaxStorageBuffers)));
    capabilities.maxVertexStorageBuffers = storageBuffers;
    capabilities.maxFragmentStorageBuffers = storageBuffers;
    capabilities.maxStorageBufferSize = limits.maxStorageBufferRange;
    capabilities.indirectBuffers = true;
    capabilities.multiDrawIndirect = context->getEnabledFeatures().multiDrawIndirect == VK_TRUE;
    capabilities.indirectDrawCount = context->hasDrawIndirectCount();
    capabilities.indirectFirstInstance = context->getEnabledFeatures().drawIndirectFirstInstance == VK_TRUE;
    capabilities.maxUniformBlockSize = limits.maxUniformBufferRange;

    // Every Vulkan device runs compute shaders on the queue that the device draws with, and reads the storage images it writes.
    capabilities.compute = true;
    capabilities.maxComputeStorageBuffers = storageBuffers;
    capabilities.maxStorageImages = static_cast<int>(std::min(limits.maxPerStageDescriptorStorageImages, static_cast<std::uint32_t>(kMaxStorageImages)));
    capabilities.readableStorageImages = true;
    capabilities.maxWorkgroupSize = {static_cast<int>(limits.maxComputeWorkGroupSize[0]), static_cast<int>(limits.maxComputeWorkGroupSize[1]), static_cast<int>(limits.maxComputeWorkGroupSize[2])};
    capabilities.maxWorkgroupInvocations = static_cast<int>(limits.maxComputeWorkGroupInvocations);
    capabilities.maxWorkgroupCount = static_cast<int>(std::min({limits.maxComputeWorkGroupCount[0], limits.maxComputeWorkGroupCount[1], limits.maxComputeWorkGroupCount[2], static_cast<std::uint32_t>(std::numeric_limits<int>::max())}));
    capabilities.subgroups = context->hasSubgroups();
    capabilities.multiview = context->hasMultiview();

    // The foveation of an image of another owner is the map of density that shades every pass into the image, such as the map that an XR runtime keeps for the image of an eye.
    capabilities.foveatedImages = context->hasDensityMaps();
    capabilities.shadingRateTile = dynamicRendering ? context->getShadingRateTile() : 0;
    for (std::size_t index = 0; index < capabilities.formats.size(); ++index) {
        const auto format = static_cast<PixelFormat>(index);
        const VkFormat vulkanFormat = resolveFormat(format);
        const bool depth = ImageInfo::isDepth(format);
        const bool compressed = ImageInfo::isCompressed(format);
        const VkFormatFeatureFlags sampled = VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
        const VkFormatFeatureFlags drawn = depth ? VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT | sampled : VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT | VK_FORMAT_FEATURE_TRANSFER_SRC_BIT | sampled;
        FormatSupport& support = capabilities.formats[index];
        support.sample = isFeatureEnabled(format) && context->hasFormatFeatures(vulkanFormat, sampled);
        support.render = !compressed && context->hasFormatFeatures(vulkanFormat, drawn);
        support.blend = !depth && !compressed && context->hasFormatFeatures(vulkanFormat, VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BLEND_BIT);
        support.filter = !depth && support.sample && context->hasFormatFeatures(vulkanFormat, VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT);
        support.compareFilter = depth && support.sample && context->hasFormatFeatures(vulkanFormat, VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT);
        support.storage = !depth && !compressed && context->hasFormatFeatures(vulkanFormat, VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT);
        support.mipmaps = support.filter && !compressed && context->hasFormatFeatures(vulkanFormat, VK_FORMAT_FEATURE_BLIT_SRC_BIT | VK_FORMAT_FEATURE_BLIT_DST_BIT);
        support.blockCopies = compressed && support.sample;
        support.sampleCounts = support.render ? getSampleCounts(vulkanFormat, depth) : std::uint8_t{0};
        support.render = support.sampleCounts != 0;
        support.sampledCounts = support.render && !depth ? getSampledCounts(vulkanFormat, support.sampleCounts) : std::uint8_t{0};
        support.sparse = capabilities.sparseImages && !depth && support.sample && takesTiles(vulkanFormat);
    }
}

// A block compressed format samples only on a device that was made with the feature of its family.
bool Device::isFeatureEnabled(PixelFormat format) const noexcept {
    const VkPhysicalDeviceFeatures& enabled = context->getEnabledFeatures();
    switch (ImageInfo::getCompression(format)) {
    case ImageInfo::Compression::None:
        return true;
    case ImageInfo::Compression::Bc:
        return enabled.textureCompressionBC == VK_TRUE;
    case ImageInfo::Compression::Etc2:
        return enabled.textureCompressionETC2 == VK_TRUE;
    case ImageInfo::Compression::Astc:
        return enabled.textureCompressionASTC_LDR == VK_TRUE;
    case ImageInfo::Compression::AstcHdr:
        return context->hasAstcHdr();
    }

    return false;
}

// The counts come from the image format properties of an attachment of the format, among the counts of the contract, and a format whose attachments the GPU does not make takes none.
std::uint8_t Device::getSampleCounts(VkFormat format, bool depth) const {
    const VkImageUsageFlags usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | (depth ? VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT : VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT);
    VkImageFormatProperties supported{};
    if (vkGetPhysicalDeviceImageFormatProperties(context->getPhysicalDevice(), format, VK_IMAGE_TYPE_2D, VK_IMAGE_TILING_OPTIMAL, usage, 0, &supported) != VK_SUCCESS) {
        return 0;
    }

    return static_cast<std::uint8_t>(supported.sampleCounts & kContractSampleCounts);
}

// Every GPU takes the counts of its framebuffers in every format of a swapchain and of its depth, whichever format the window takes.
int Device::chooseSamples(int asked) {
    const VkPhysicalDeviceLimits& limits = context->getProperties().limits;
    return windowSamples.choose(asked, static_cast<std::uint8_t>(limits.framebufferColorSampleCounts & limits.framebufferDepthSampleCounts & limits.framebufferStencilSampleCounts & kContractSampleCounts));
}

// The multisampled render targets that programs read take the use of sampling too, at the counts that the GPU samples color images with.
std::uint8_t Device::getSampledCounts(VkFormat format, std::uint8_t sampleCounts) const {
    const VkImageUsageFlags usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    VkImageFormatProperties supported{};
    if (vkGetPhysicalDeviceImageFormatProperties(context->getPhysicalDevice(), format, VK_IMAGE_TYPE_2D, VK_IMAGE_TILING_OPTIMAL, usage, 0, &supported) != VK_SUCCESS) {
        return 0;
    }

    const VkSampleCountFlags sampled = supported.sampleCounts & context->getProperties().limits.sampledImageColorSampleCounts;
    return static_cast<std::uint8_t>(sampled & sampleCounts & ~1U);
}

// The device waits for the GPU and destroys what it made in the order its objects need: the ones that frames used, the frames, and the swapchains before the logical device.
void Device::shutdown() noexcept {
    if (!context) {
        return;
    }

    vk.vkDeviceWaitIdle(context->getDevice());
    prepared->close();
    compiles.close();
    landPipelines();

    const VkDevice device = context->getDevice();
    const VmaAllocator allocator = context->getAllocator();
    buffers.forEach([&](const BufferRecord& record) { vmaDestroyBuffer(allocator, record.buffer, record.allocation); });

    // The views of every image go before the images, a record of a view holds no image, and the images of other owners stay theirs.
    // clang-format off
    images.forEach([&](const ImageRecord& record) {
        for (const AttachmentView& view : record.attachmentViews) {
            vk.vkDestroyImageView(device, view.view, nullptr);
        }

        for (const AttachmentView& view : record.densityViews) {
            vk.vkDestroyImageView(device, view.view, nullptr);
        }

        for (const VkImageView view : record.storageViews) {
            vk.vkDestroyImageView(device, view, nullptr);
        }

        if (record.sampleView != VK_NULL_HANDLE) {
            vk.vkDestroyImageView(device, record.sampleView, nullptr);
        }
    });
    images.forEach([&](const ImageRecord& record) {
        if (!record.description.isView() && !record.description.external) {
            vmaDestroyImage(allocator, record.image, record.allocation);
        }

        if (record.description.frame) {
            vk.vkFreeMemory(device, record.frameMemory, nullptr);
        }
    });
    // clang-format on
    samplers.forEach([&](const SamplerRecord& record) { vk.vkDestroySampler(device, record.sampler, nullptr); });
    // clang-format off
    pipelines.forEach([&](const PipelineRecord& record) {
        vk.vkDestroyPipeline(device, record.pipeline, nullptr);
        vk.vkDestroyPipeline(device, record.foveated, nullptr);
        for (const ConvertedPipeline& converted : record.converted) {
            vk.vkDestroyPipeline(device, converted.pipeline, nullptr);
        }
    });
    // clang-format on
    // clang-format off
    programs.forEach([&](const ProgramRecord& record) {
        vk.vkDestroyShaderModule(device, record.vertex, nullptr);
        vk.vkDestroyShaderModule(device, record.fragment, nullptr);
        vk.vkDestroyShaderModule(device, record.compute, nullptr);
    });
    // clang-format on
    querySets.forEach([&](const QuerySetRecord& record) { vk.vkDestroyQueryPool(device, record.pool, nullptr); });
    buffers.clear();
    images.clear();
    samplers.clear();
    pipelines.clear();
    programs.clear();
    querySets.clear();
    tilePools.clear();

    for (const Frame& frame : frames) {
        vk.vkDestroyQueryPool(device, frame.timestamps, nullptr);
        vk.vkDestroyFence(device, frame.fence, nullptr);
        vk.vkDestroySemaphore(device, frame.tilesIdle, nullptr);
        vk.vkDestroySemaphore(device, frame.tilesBound, nullptr);
        vk.vkDestroyCommandPool(device, frame.pool, nullptr);
    }

    frames = {};
    pipelineCache.reset();
    vk.vkDestroySampler(device, frameSampler, nullptr);
    // clang-format off
    releases.clear([this](Retired::Object& object) {
        Retired::destroy(*context, object);
    });
    // clang-format on
    chains.clear();
}

void Device::releaseRetired(std::uint64_t completed) {
    // clang-format off
    releases.release(completed, [this](Retired::Object& object) {
        Retired::destroy(*context, object);
    });
    // clang-format on
}

gpu::Language Device::getLanguage() const noexcept {
    return Language::Spirv;
}

gpu::Api Device::getApi() const noexcept {
    return Api::Vulkan;
}

const gpu::Device::Capabilities& Device::getCapabilities() const noexcept {
    return capabilities;
}

NativeHandles Device::getNativeHandles() const noexcept {
    return {.api = Api::Vulkan, .instance = Context::toHandle(context->getInstance()), .physicalDevice = Context::toHandle(context->getPhysicalDevice()), .device = Context::toHandle(context->getDevice()), .queue = Context::toHandle(context->getQueue()), .queueFamily = context->getQueueFamily(), .queueIndex = 0, .adapter = adapter};
}

std::string Device::getAdapterName() const {
    return context->getProperties().deviceName;
}

// A view stands for the image it views, whose layout is the one of the whole image.
Device::NativeImage Device::getNativeImage(Image image) const {
    const ImageRecord& viewing = images.get(image.id);
    const ImageRecord& record = viewing.description.isView() ? images.get(viewing.description.viewed.id) : viewing;
    return {.handle = Context::toHandle(record.image), .format = static_cast<std::uint32_t>(viewing.format), .state = static_cast<std::uint32_t>(record.restLayout)};
}

Device::NativeBuffer Device::getNativeBuffer(Buffer buffer) const {
    const BufferRecord& record = buffers.get(buffer.id);
    return {.handle = Context::toHandle(record.buffer), .offset = record.stride * record.current};
}

// Inside a pass the scope records into its rendering. Between passes it records after the rendering of a swapchain pass ends, and buffers and the mip levels of storage images start their accesses again as new ones do, since the barriers around the scope make every write visible.
Device::NativeScope Device::beginNativeScope(std::span<const NativeUse> uses) {
    if (isLost()) {
        return {};
    }

    rules.beginNativeScope(uses, [this](Image image) { return findImage(image); }, [this](Buffer buffer) { return findBuffer(buffer); });
    if (!ensureFrame()) {
        return {};
    }

    const VkCommandBuffer commands = frames[frameIndex].graphics;
    if (rules.isPassOpen()) {
        if (pass.skipped) {
            return {};
        }

        NativeScope inside = pass.native;
        inside.commands = Context::toHandle(commands);
        return inside;
    }

    endSwapchainRendering();
    moveNativeImages(uses, false);
    for (const NativeUse& use : uses) {
        if (use.buffer.isValid()) {
            BufferRecord& buffer = buffers.get(use.buffer.id);
            buffer.access = startAccess(Accesses::readsOf(buffer.description.usage));
            continue;
        }

        const ImageRules::Description& description = images.get(use.image.id).description;
        ImageRecord& record = images.get(description.isView() ? description.viewed.id : use.image.id);
        std::ranges::fill(record.levels, startAccess(Accesses::readsOfStorageImage()));
    }

    return {.commands = Context::toHandle(commands)};
}

void Device::endNativeScope(std::span<const NativeUse> left) {
    if (isLost()) {
        return;
    }

    const bool insidePass = rules.isPassOpen();
    rules.endNativeScope(left);
    if (!ensureFrame()) {
        return;
    }

    if (!insidePass) {
        moveNativeImages(left, true);
        return;
    }

    if (pass.skipped) {
        return;
    }

    resetDrawState();
    applyPassDefaults();
}

void Device::moveNativeImages(std::span<const NativeUse> uses, bool leaving) {
    imageBarriers.clear();
    for (const NativeUse& use : uses) {
        if (!use.image.isValid()) {
            continue;
        }

        const ImageRecord& viewing = images.get(use.image.id);
        const ImageRecord& record = viewing.description.isView() ? images.get(viewing.description.viewed.id) : viewing;
        const auto scoped = static_cast<VkImageLayout>(use.state);
        if (scoped == record.restLayout) {
            continue;
        }

        const ImageRules::Description& description = record.description;
        const VkImageSubresourceRange range{.aspectMask = record.aspects, .baseMipLevel = 0, .levelCount = static_cast<std::uint32_t>(description.mipLevels), .baseArrayLayer = static_cast<std::uint32_t>(record.layer), .layerCount = ImageLayouts::getBarrierLayers(description.type, static_cast<std::uint32_t>(description.layers))};
        const VkImageLayout from = leaving ? scoped : record.restLayout;
        const VkImageLayout to = leaving ? record.restLayout : scoped;
        imageBarriers.push_back({.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, .pNext = nullptr, .srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT, .dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT, .oldLayout = from, .newLayout = to, .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .image = record.image, .subresourceRange = range});
    }

    const VkMemoryBarrier memory{.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .pNext = nullptr, .srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT, .dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT};
    vk.vkCmdPipelineBarrier(frames[frameIndex].graphics, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 1, &memory, 0, nullptr, static_cast<std::uint32_t>(imageBarriers.size()), imageBarriers.data());
}

std::optional<gpu::Device::GpuFrameTime> Device::getGpuFrameTime() const noexcept {
    return gpuFrameTime;
}

void Device::setPassTiming(bool enabled) {
    passTimes.setEnabled(enabled && capabilities.passTiming);
}

std::span<const gpu::Device::PassTime> Device::getPassTimes() const noexcept {
    return passTimes.getTimes();
}

void Device::readPools(std::vector<Pool>& pools) const {
    pools.assign({
        {.name = "images", .used = images.size(), .size = images.capacity()},
        {.name = "buffers", .used = buffers.size(), .size = buffers.capacity()},
        {.name = "samplers", .used = samplers.size(), .size = samplers.capacity()},
        {.name = "programs", .used = programs.size(), .size = programs.capacity()},
        {.name = "pipelines", .used = pipelines.size(), .size = pipelines.capacity()},
        {.name = "querySets", .used = querySets.size(), .size = querySets.capacity()},
        {.name = "descriptorSets", .used = descriptors.getSetCount(), .size = descriptors.getSetCapacity()},
    });
}

bool Device::isLost() const noexcept {
    return lost;
}

bool Device::ensureFrame() {
    if (frameOpen) {
        return true;
    }

    if (lost) {
        return false;
    }

    waitForNextFrame();
    if (lost) {
        return false;
    }

    Frame& frame = frames[frameIndex];
    Context::check(vk.vkResetFences(context->getDevice(), 1, &frame.fence), "reset the fence of a frame");
    releaseRetired(completedSerial);
    if (std::exchange(frame.trim, false)) {
        staging.trim(frameIndex);
        uniforms.trim(frameIndex);
        forgetDestroyedUniforms();
    }

    finishTrim();
    staging.begin(frameIndex);
    uniforms.begin(frameIndex);

    Context::check(vk.vkResetCommandPool(context->getDevice(), frame.pool, 0), "reset the command pool of a frame");
    const VkCommandBufferBeginInfo begin{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .pNext = nullptr, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT, .pInheritanceInfo = nullptr};
    Context::check(vk.vkBeginCommandBuffer(frame.uploads, &begin), "record the uploads of a frame");
    Context::check(vk.vkBeginCommandBuffer(frame.graphics, &begin), "record the passes of a frame");

    if (frame.timestamps != VK_NULL_HANDLE) {
        vk.vkCmdResetQueryPool(frame.uploads, frame.timestamps, 0, kFrameQueries + static_cast<std::uint32_t>(PassTimes::kMaxPasses * 2U));
        vk.vkCmdWriteTimestamp(frame.uploads, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, frame.timestamps, 0);
    }

    frame.serial = nextSerial;
    passTimes.beginFrame(frameIndex, frame.serial);
    frameOpen = true;
    bufferUploads = false;

    for (const std::unique_ptr<SurfaceChain>& chain : chains) {
        if (chain != nullptr) {
            chain->drawn = false;
        }
    }

    bound.uniformBuffers = {};
    bound.uniformMask = 0;
    return true;
}

// The GPU time of a frame runs from the start of its uploads to the end of its passes.
void Device::completeFrame(std::size_t slot) {
    Frame& frame = frames[slot];
    frame.submitted = false;
    completedSerial = std::max(completedSerial, frame.serial);
    collectQueries(slot);

    if (frame.timestamps == VK_NULL_HANDLE) {
        return;
    }

    std::array<std::uint64_t, 2> ticks{};
    if (vk.vkGetQueryPoolResults(context->getDevice(), frame.timestamps, 0, 2, sizeof(ticks), ticks.data(), sizeof(std::uint64_t), VK_QUERY_RESULT_64_BIT) != VK_SUCCESS) {
        return;
    }

    const std::uint32_t bits = context->getTimestampBits();
    const std::uint64_t mask = bits >= 64 ? ~std::uint64_t{0} : (std::uint64_t{1} << bits) - 1;
    const std::uint64_t elapsed = ((ticks[1] & mask) - (ticks[0] & mask)) & mask;
    gpuFrameTime = {.seconds = static_cast<double>(elapsed) * static_cast<double>(context->getProperties().limits.timestampPeriod) * 1e-9, .frame = frame.serial};
    collectPassTimes(slot);
}

// The timestamps of the passes in nanoseconds, of which those of a frame that wraps the counter of the queue run backwards, so that frame gives no times.
void Device::collectPassTimes(std::size_t slot) {
    const std::size_t count = passTimes.getPassCount(slot) * 2U;
    if (count == 0) {
        return;
    }

    std::array<std::uint64_t, PassTimes::kMaxPasses * 2U> times{};
    if (vk.vkGetQueryPoolResults(context->getDevice(), frames[slot].timestamps, kFrameQueries, static_cast<std::uint32_t>(count), sizeof(times), times.data(), sizeof(std::uint64_t), VK_QUERY_RESULT_64_BIT) != VK_SUCCESS) {
        return;
    }

    const std::uint32_t bits = context->getTimestampBits();
    const std::uint64_t mask = bits >= 64 ? ~std::uint64_t{0} : (std::uint64_t{1} << bits) - 1;
    const double period = context->getProperties().limits.timestampPeriod;
    for (std::uint64_t& time : times) {
        time = static_cast<std::uint64_t>(static_cast<double>(time & mask) * period);
    }

    passTimes.finishFrame(slot, std::span<const std::uint64_t>(times).first(count));
}

void Device::collectQueries(std::size_t slot) {
    // clang-format off
    querySets.forEach([this, slot](QuerySetRecord& record) {
        record.results.collect(slot, [this, slot, &record](std::uint32_t index) -> std::optional<bool> {
            std::uint64_t samples = 0;
            const VkResult read = vk.vkGetQueryPoolResults(context->getDevice(), record.pool, record.getQuery(slot, index), 1, sizeof(samples), &samples, sizeof(samples), VK_QUERY_RESULT_64_BIT);
            return read == VK_SUCCESS ? std::optional<bool>(samples != 0) : std::nullopt;
        });
    });
    // clang-format on
}

// The frames complete in the order they were submitted, and the slot of the next frame holds the oldest one.
void Device::pollFrames() {
    for (std::size_t step = 0; step < frames.size(); ++step) {
        const std::size_t slot = (frameIndex + step) % frames.size();
        if (!frames[slot].submitted) {
            continue;
        }

        const VkResult status = vk.vkGetFenceStatus(context->getDevice(), frames[slot].fence);
        if (status == VK_SUCCESS) {
            completeFrame(slot);
        } else if (status != VK_NOT_READY) {
            markLost(status);
            return;
        }
    }
}

void Device::markLost(VkResult result) {
    if (!lost) {
        core::Log::error("The Vulkan device stopped working ({}), so the app goes on with a new device.", Conversions::describe(result));
    }

    lost = true;
}

void Device::waitIdle() {
    const VkResult result = vk.vkDeviceWaitIdle(context->getDevice());
    if (result != VK_SUCCESS) {
        markLost(result);
        return;
    }

    for (std::size_t step = 0; step < frames.size(); ++step) {
        const std::size_t slot = (frameIndex + step) % frames.size();
        if (frames[slot].submitted) {
            completeFrame(slot);
        }
    }
}

// A lost device ends its frame wherever it stood and records nothing.
void Device::commit() {
    if (lost) {
        rules.abandonFrame();
        abandonFrame();
        return;
    }

    rules.commit();
    landPipelines();
    withWindow = false;

    if (!frameOpen) {
        pollFrames();
        releaseRetired(completedSerial);
        finishTrim();
        readbacks.sweep();
        return;
    }

    endSwapchainRendering();
    Frame& frame = frames[frameIndex];
    if (bufferUploads) {
        const VkMemoryBarrier barrier{.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .pNext = nullptr, .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, .dstAccessMask = kBufferAccesses};
        vk.vkCmdPipelineBarrier(frame.uploads, VK_PIPELINE_STAGE_TRANSFER_BIT, kBufferStages, 0, 1, &barrier, 0, nullptr, 0, nullptr);
    }

    // Every image that the frame acquired goes to its presentation, which waits for the semaphore that the submission signals for it. A scaled swapchain first copies its drawable into the image, so its copy waits for the image instead of its passes.
    imageBarriers.clear();
    waitSemaphores.clear();
    waitStages.clear();
    signalSemaphores.clear();
    for (const std::unique_ptr<SurfaceChain>& chain : chains) {
        if (chain == nullptr || !chain->acquired) {
            continue;
        }

        if (chain->transacted) {
            releaseWindowFrame(*chain, frame.graphics);
            continue;
        }

        waitSemaphores.push_back(chain->swapchain->getAcquired(frameIndex));
        signalSemaphores.push_back(chain->swapchain->getFinished(chain->imageIndex));

        if (chain->swapchain->isScaled()) {
            chain->swapchain->recordScale(frame.graphics, chain->imageIndex);
            waitStages.push_back(VK_PIPELINE_STAGE_TRANSFER_BIT);
            continue;
        }

        waitStages.push_back(VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT);
        imageBarriers.push_back({.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, .pNext = nullptr, .srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, .dstAccessMask = 0, .oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, .newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .image = chain->swapchain->getImage(chain->imageIndex), .subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .baseMipLevel = 0, .levelCount = 1, .baseArrayLayer = 0, .layerCount = 1}});
    }

    if (!imageBarriers.empty()) {
        vk.vkCmdPipelineBarrier(frame.graphics, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, nullptr, 0, nullptr, static_cast<std::uint32_t>(imageBarriers.size()), imageBarriers.data());
    }

    if (frame.timestamps != VK_NULL_HANDLE) {
        vk.vkCmdWriteTimestamp(frame.graphics, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, frame.timestamps, 1);
    }

    Context::check(vk.vkEndCommandBuffer(frame.uploads), "record the uploads of a frame");
    Context::check(vk.vkEndCommandBuffer(frame.graphics), "record the passes of a frame");
    stagingMemory.flush(staging);
    uniformMemory.flush(uniforms);

    // The tiles change hands once the frames before this one finished with them and before any command of the frame.
    if (!sparseBinds.isEmpty()) {
        const VkResult changed = sparseBinds.submit(*context, frame.tilesIdle, frame.tilesBound);
        if (changed == VK_ERROR_DEVICE_LOST) {
            markLost(changed);
            abandonFrame();
            return;
        }

        Context::check(changed, "bind the tiles of sparse images");
        waitSemaphores.push_back(frame.tilesBound);
        waitStages.push_back(kFrameWaitStages);
    }

    // The video frames that the frame imported wait for their producers before any command of the frame reads them, a timeline semaphore of a fence of Direct3D for its value, while the values of the binary semaphores are ignored.
    const bool timelines = std::ranges::any_of(frameWaits, [](const HardwareBuffers::Fence& fence) { return fence.timeline; });
    waitValues.assign(waitSemaphores.size(), 0);
    for (const HardwareBuffers::Fence& fence : frameWaits) {
        waitSemaphores.push_back(fence.semaphore);
        waitStages.push_back(kFrameWaitStages);
        waitValues.push_back(fence.value);
    }

    frameWaits.clear();
    const VkTimelineSemaphoreSubmitInfo values{.sType = VK_STRUCTURE_TYPE_TIMELINE_SEMAPHORE_SUBMIT_INFO, .pNext = nullptr, .waitSemaphoreValueCount = static_cast<std::uint32_t>(waitValues.size()), .pWaitSemaphoreValues = waitValues.data(), .signalSemaphoreValueCount = 0, .pSignalSemaphoreValues = nullptr};
    const std::array<VkCommandBuffer, 2> commands{frame.uploads, frame.graphics};
    const VkSubmitInfo submit{
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
        .pNext = timelines ? &values : nullptr,
        .waitSemaphoreCount = static_cast<std::uint32_t>(waitSemaphores.size()),
        .pWaitSemaphores = waitSemaphores.data(),
        .pWaitDstStageMask = waitStages.data(),
        .commandBufferCount = static_cast<std::uint32_t>(commands.size()),
        .pCommandBuffers = commands.data(),
        .signalSemaphoreCount = static_cast<std::uint32_t>(signalSemaphores.size()),
        .pSignalSemaphores = signalSemaphores.data(),
    };
    frameOpen = false;
    const VkResult submitted = vk.vkQueueSubmit(context->getQueue(), 1, &submit, frame.fence);
    if (submitted == VK_ERROR_DEVICE_LOST) {
        markLost(submitted);
        abandonFrame();
        return;
    }

    Context::check(submitted, "submit a frame");
    frame.submitted = true;

    // Every surface presents, and a present that fails for another reason than the ones that make a swapchain again or lose the device fails the commit once the frame is done.
    VkResult failure = VK_SUCCESS;
    for (const std::unique_ptr<SurfaceChain>& chain : chains) {
        if (chain == nullptr || !chain->acquired) {
            continue;
        }

        if (chain->transacted) {
            chain->acquired = false;
            chain->transacted = false;
            presentedSinceWait = true;
            chain->windowFrames->present(chain->imageIndex);
            continue;
        }

        const VkResult presented = chain->swapchain->present(chain->imageIndex);
        presentedSinceWait = presentedSinceWait || presented == VK_SUCCESS || presented == VK_SUBOPTIMAL_KHR;
        if (presented == VK_ERROR_OUT_OF_DATE_KHR || presented == VK_SUBOPTIMAL_KHR || presented == VK_ERROR_SURFACE_LOST_KHR || presented == VK_ERROR_FULL_SCREEN_EXCLUSIVE_MODE_LOST_EXT) {
            chain->dirty = true;
        } else if (presented == VK_ERROR_DEVICE_LOST) {
            markLost(presented);
        } else if (presented != VK_SUCCESS && failure == VK_SUCCESS) {
            failure = presented;
        }

        chain->acquired = false;
    }

    ++nextSerial;
    frameIndex = (frameIndex + 1) % frames.size();
    pollFrames();
    releaseRetired(completedSerial);
    descriptors.trim(completedSerial);
    finishTrim();
    readbacks.sweep();
    Context::check(failure, "present the swapchain of a surface");
}

// The swapchain of Vulkan joins no transaction of the window, so the frame draws into a buffer that the transactions of the window show, where the platform offers them and the GPU draws into its buffers, and presents through the swapchain elsewhere.
void Device::presentWithWindow() {
    withWindow = true;
}

bool Device::paceWindow(int, std::function<void()>) {
    rules.requireNoPass();
    return false;
}

// The swapchains note the moment the wait ends, when the next frame reads its input, for the age of that input.
void Device::waitForDisplay() {
    rules.requireNoPass();

    if (std::exchange(presentedSinceWait, false) && !lost) {
        waitForSurfaces();
    }

    for (const std::unique_ptr<SurfaceChain>& chain : chains) {
        if (chain != nullptr && chain->swapchain) {
            chain->swapchain->readTimings();
            chain->swapchain->markInput();
        }
    }
}

// The device waits for its frames in flight on their fences as it opens a frame.
bool Device::canTakeFrame() const noexcept {
    return true;
}

// The age of the input is the one of the window, whose frames the input of the app reaches.
std::optional<double> Device::getInputAge() const noexcept {
    const std::unique_ptr<SurfaceChain>& window = chains.front();
    if (window == nullptr || !window->swapchain) {
        return std::nullopt;
    }

    return window->swapchain->getInputAge();
}

// A device whose presents carry ids waits until the display showed the frames that presented, and any other one until the GPU finished the frame before the last, the frame whose slot the next frame takes, so one frame stays on the GPU while the next one records.
void Device::waitForSurfaces() {
    if (context->hasPresentWait()) {
        waitForPresents();
        return;
    }

    waitForNextFrame();
}

// A window system that holds the presents of a surface, such as a compositor whose outputs sleep, shows nothing for as long as it holds them, so a wait that runs out after the time that counts as holding lets the next frame go on, and the swapchain then keeps the frames from running ahead.
void Device::waitForPresents() {
    const auto timeout = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::duration<double>(Surface::kHeldPresentSeconds));
    for (const std::unique_ptr<SurfaceChain>& chain : chains) {
        if (chain == nullptr || !chain->swapchain) {
            continue;
        }

        const VkResult waited = chain->swapchain->waitForDisplay(static_cast<std::uint64_t>(timeout.count()));
        if (waited == VK_ERROR_OUT_OF_DATE_KHR || waited == VK_ERROR_SURFACE_LOST_KHR || waited == VK_ERROR_FULL_SCREEN_EXCLUSIVE_MODE_LOST_EXT) {
            chain->dirty = true;
        } else if (waited == VK_ERROR_DEVICE_LOST) {
            markLost(waited);
            return;
        } else if (waited != VK_TIMEOUT) {
            Context::check(waited, "wait for the display to show a frame");
        }
    }
}

void Device::waitForNextFrame() {
    Frame& frame = frames[frameIndex];
    if (!frame.submitted) {
        return;
    }

    const VkResult waited = vk.vkWaitForFences(context->getDevice(), 1, &frame.fence, VK_TRUE, UINT64_MAX);
    if (waited != VK_SUCCESS) {
        markLost(waited);
        return;
    }

    completeFrame(frameIndex);
}

// The frame of a lost device submits nothing, so it lets go of the images it acquired, and the surfaces go and come back without a frame that holds them.
void Device::abandonFrame() noexcept {
    frameOpen = false;
    sparseBinds.clear();
    withWindow = false;
    for (const std::unique_ptr<SurfaceChain>& chain : chains) {
        if (chain == nullptr) {
            continue;
        }

        if (chain->transacted) {
            chain->windowFrames->abandon(chain->imageIndex);
            chain->transacted = false;
        }

        chain->acquired = false;
    }
}

// What the GPU finished goes at once, and the rest goes as the frames in flight finish, so a trim never waits for the GPU. Between frames, once every frame and every readback finished, the objects released since then carry the serial of a frame that no GPU work reads yet, so they go at once too.
void Device::trim() {
    rules.requireNoPass();

    if (lost) {
        return;
    }

    pollFrames();
    const bool idle = !frameOpen && std::ranges::none_of(frames, [](const Frame& frame) { return frame.submitted; }) && !readbacks.isCopying();
    releaseRetired(idle ? nextSerial : completedSerial);

    for (std::size_t index = 0; index < frames.size(); ++index) {
        Frame& frame = frames[index];
        if (frame.submitted || (frameOpen && index == frameIndex)) {
            frame.trim = true;
            continue;
        }

        staging.trim(index);
        uniforms.trim(index);
        forgetDestroyedUniforms();
    }

    trimSerial = idle ? completedSerial : nextSerial;
    finishTrim();
}

// The uniform sets name their buffers by their handles, which Vulkan may give to the buffers made after a chunk of the uniform arena went, whose frames finished.
void Device::forgetDestroyedUniforms() noexcept {
    for (const VkBuffer buffer : uniformMemory.getDestroyed()) {
        descriptors.forgetUniformBuffer(buffer, completedSerial);
    }

    uniformMemory.clearDestroyed();
}

// The allocator keeps an empty block of each memory type for the next allocation, which the trim gives back once every object released before it and every chunk it let go of left its block.
void Device::finishTrim() {
    if (!trimSerial || completedSerial < *trimSerial || std::ranges::any_of(frames, [](const Frame& frame) { return frame.trim; })) {
        return;
    }

    vmaFreeEmptyBlocks(context->getAllocator());
    trimSerial.reset();
}

// The bytes of the memory blocks that hold no object, with the free room of the blocks that do, and the chunks of the rings that the last frames left empty.
std::size_t Device::getSpareBytes() const noexcept {
    const VkPhysicalDeviceMemoryProperties* memory = nullptr;
    vmaGetMemoryProperties(context->getAllocator(), &memory);
    std::array<VmaBudget, VK_MAX_MEMORY_HEAPS> budgets{};
    vmaGetHeapBudgets(context->getAllocator(), budgets.data());

    VkDeviceSize spare = staging.getSpareBytes() + uniforms.getSpareBytes();
    for (std::uint32_t heap = 0; heap < memory->memoryHeapCount; ++heap) {
        spare += budgets[heap].statistics.blockBytes - budgets[heap].statistics.allocationBytes;
    }

    return static_cast<std::size_t>(spare);
}

void Device::resizeSurface(const Surface::Size& size) {
    rules.requireNoPass();
    SurfaceChain& window = *chains.front();
    if (window.settings.size == size) {
        return;
    }

    window.settings.size = size;
    window.dirty = true;
}

// A swapchain keeps its present mode, so the next frame makes a new one.
void Device::setVsync(bool value) {
    rules.requireNoPass();
    for (const std::unique_ptr<SurfaceChain>& chain : chains) {
        if (chain != nullptr && chain->settings.vsync != value) {
            chain->settings.vsync = value;
            chain->dirty = true;
        }
    }
}

void Device::detachSurface() {
    rules.releaseSurface(0);
    SurfaceChain& window = *chains.front();
    if (!window.swapchain) {
        return;
    }

    waitIdle();
    forgetViews(window.swapchain->getViews());
    if (window.windowFrames) {
        forgetViews(window.windowFrames->getViews());
        window.windowFrames.reset();
    }

    releaseRetired(completedSerial);
    window.swapchain.reset();
}

void Device::attachSurface(const Surface& surface) {
    rules.requireNoPass();
    detachSurface();
    auto made = std::make_unique<Swapchain>(instance->getHandle(), instance->createSurface(surface));
    made->attach(*context, frames.size(), getDrawnFormat(), colorSpace);
    SurfaceChain& window = *chains.front();
    window.swapchain = std::move(made);
    window.settings = {.size = surface.size, .sampleCount = chooseSamples(surface.sampleCount), .vsync = surface.vsync, .transparent = surface.transparent};
    window.transactions = surface.transactions;
    window.dirty = true;
}

// A surface beyond the window draws through the pipelines of the swapchains, so its swapchain takes the sample count of the window and must take the color format of the other swapchains. While no other swapchain exists, such as for an app without a window, its format is the one that the swapchains draw with. It may come between the passes of a frame, whose later swapchain passes draw into it.
int Device::addSurface(const Surface& surface) {
    rules.requireNoPass();

    const VkFormat drawn = getDrawnFormat();
    auto chain = std::make_unique<SurfaceChain>();
    chain->swapchain = std::make_unique<Swapchain>(instance->getHandle(), instance->createSurface(surface));
    chain->swapchain->attach(*context, frames.size(), drawn, colorSpace);

    if (drawn != VK_FORMAT_UNDEFINED && chain->swapchain->getFormat() != drawn) {
        throw std::runtime_error("The surface takes another color format than the other surfaces of the app, whose pipelines the Vulkan device draws every surface with.");
    }

    chain->settings = {.size = surface.size, .sampleCount = chains.front()->settings.sampleCount, .vsync = surface.vsync, .transparent = surface.transparent};
    chain->dirty = true;

    const auto free = std::find(chains.begin() + 1, chains.end(), nullptr);
    if (free != chains.end()) {
        *free = std::move(chain);
        return static_cast<int>(free - chains.begin());
    }

    chains.push_back(std::move(chain));
    return static_cast<int>(chains.size()) - 1;
}

void Device::resizeSurface(int number, const Surface::Size& size) {
    rules.requireNoPass();
    SurfaceChain& chain = requireAddedChain(number);
    if (chain.settings.size == size) {
        return;
    }

    chain.settings.size = size;
    chain.dirty = true;
}

// The frames in flight may still draw into the swapchain, so the device waits for them before it destroys it.
void Device::removeSurface(int number) {
    rules.releaseSurface(number);
    SurfaceChain& chain = requireAddedChain(number);

    waitIdle();
    forgetViews(chain.swapchain->getViews());
    releaseRetired(completedSerial);
    chains[static_cast<std::size_t>(number)].reset();
}

Device::SurfaceChain* Device::findChain(int surface) const noexcept {
    if (surface < 0 || static_cast<std::size_t>(surface) >= chains.size()) {
        return nullptr;
    }

    return chains[static_cast<std::size_t>(surface)].get();
}

Device::SurfaceChain& Device::requireChain(int surface) const {
    return SurfaceRules::require(findChain(surface));
}

std::optional<VkPresentModeKHR> Device::getPresentMode(int surface) const {
    const SurfaceChain& chain = requireChain(surface);
    if (!chain.swapchain || !chain.swapchain->hasImages()) {
        return std::nullopt;
    }

    return chain.swapchain->getPresentMode();
}

Device::SurfaceChain& Device::requireAddedChain(int surface) const {
    return SurfaceRules::require(surface == 0 ? nullptr : findChain(surface));
}

void Device::forgetViews(std::span<const VkImageView> views) {
    for (VkImageView view : views) {
        renderPasses.forgetView(view, completedSerial);
    }
}

// The frames in flight may still draw into the old swapchain, so the device waits for them before it makes the new one. A surface without pixels, such as a minimized window of Windows, gets its pixels back at the size it had, which no resize tells, so the device asks it again in every frame that draws into it, without a wait for the frames of the other surfaces.
void Device::reconfigureSwapchain(SurfaceChain& chain) {
    if (chain.swapchain->hasImages()) {
        releaseSwapchainViews(chain);
    }

    if (lost) {
        return;
    }

    chain.swapchain->configure(chain.settings);
    configureWindowFrames(chain);
    chain.dirty = !chain.swapchain->hasImages();
    updateSwapchainTarget();
}

void Device::releaseSwapchainViews(SurfaceChain& chain) {
    waitIdle();

    if (lost) {
        return;
    }

    forgetViews(chain.swapchain->getViews());
    if (chain.windowFrames) {
        forgetViews(chain.windowFrames->getViews());
    }

    releaseRetired(completedSerial);
}

// The frames that present with the window take the size, the turns and the formats of the images of the swapchain, so the passes and the pipelines of the swapchain draw into them alike.
void Device::configureWindowFrames(SurfaceChain& chain) {
    if (chain.transactions == nullptr || !context->hasHardwareBuffers()) {
        return;
    }

    if (!chain.windowFrames) {
        chain.windowFrames = std::make_unique<WindowFrames>(*context, *chain.transactions);
    }

    const Swapchain& swapchain = *chain.swapchain;
    if (!swapchain.hasImages()) {
        chain.windowFrames->destroyImages();
        return;
    }

    chain.windowFrames->configure({.extent = swapchain.getExtent(), .format = swapchain.getFormat(), .colorSpace = swapchain.getColorSpace(), .turns = swapchain.getTurns(), .transparent = chain.settings.transparent});
}

// A frame that moves native views presents with the window where the window takes such frames, and so does every frame while the window has not shown the last frame that it took, so the frames keep their order.
bool Device::presentsWithWindow(SurfaceChain& chain) {
    WindowFrames* windowFrames = chain.windowFrames.get();
    if (windowFrames == nullptr) {
        return false;
    }

    if (!withWindow && windowFrames->getWindow().preparePlainPresent()) {
        return false;
    }

    return windowFrames->isAvailable() && windowFrames->makeImages();
}

// A window that keeps every frame that long leaves this frame without an image, as a swapchain that keeps every image does, and the next frame asks again.
bool Device::acquireWindowFrame(SurfaceChain& chain) {
    if (!chain.windowFrames->acquire(Swapchain::kAcquireTimeout, chain.imageIndex)) {
        return false;
    }

    chain.acquired = true;
    chain.transacted = true;
    chain.refusedSerial = 0;
    return true;
}

// The submission waits until the window let go of the image and signals once it drew it, and the image goes to the compositor of the window, which reads it in the general layout.
void Device::releaseWindowFrame(SurfaceChain& chain, VkCommandBuffer commands) {
    WindowFrames& windowFrames = *chain.windowFrames;
    const VkSemaphore released = windowFrames.takeReleased(chain.imageIndex);
    if (released != VK_NULL_HANDLE) {
        waitSemaphores.push_back(released);
        waitStages.push_back(VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT);
    }

    signalSemaphores.push_back(windowFrames.getDrawn(chain.imageIndex));
    const VkImageMemoryBarrier barrier{.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, .pNext = nullptr, .srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, .dstAccessMask = 0, .oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, .newLayout = VK_IMAGE_LAYOUT_GENERAL, .srcQueueFamilyIndex = context->getQueueFamily(), .dstQueueFamilyIndex = VK_QUEUE_FAMILY_FOREIGN_EXT, .image = chain.getImage(), .subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .baseMipLevel = 0, .levelCount = 1, .baseArrayLayer = 0, .layerCount = 1}};
    vk.vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);
}

// The swapchain whose formats the pipelines of swapchain passes take: the one of the window, or while the window has none, such as for an app without a window, the first surface beyond it.
const Swapchain* Device::findTargetSwapchain() const noexcept {
    for (const std::unique_ptr<SurfaceChain>& chain : chains) {
        if (chain && chain->swapchain) {
            return chain->swapchain.get();
        }
    }

    return nullptr;
}

VkFormat Device::getDrawnFormat() const noexcept {
    const Swapchain* target = findTargetSwapchain();
    return target != nullptr ? target->getFormat() : VK_FORMAT_UNDEFINED;
}

void Device::updateSwapchainTarget() {
    const Swapchain* target = findTargetSwapchain();
    if (target == nullptr || !target->hasImages()) {
        return;
    }

    const SwapchainTarget next{.color = target->getFormat(), .depth = target->getDepthFormat(), .samples = target->getSamples(), .generation = swapchainTarget.generation};
    if (next.color != swapchainTarget.color || next.depth != swapchainTarget.depth || next.samples != swapchainTarget.samples) {
        swapchainTarget = next;
        ++swapchainTarget.generation;
    }
}

// A swapchain that went out of date is made again once, and a surface without pixels or a lost surface draws no frame.
bool Device::acquireSwapchainImage(SurfaceChain& chain) {
    if (chain.acquired) {
        return true;
    }

    if (!chain.swapchain || chain.refusedSerial == nextSerial) {
        return false;
    }

    chain.refusedSerial = nextSerial;

    if (chain.dirty) {
        reconfigureSwapchain(chain);
    }

    if (lost || !chain.swapchain->hasImages()) {
        return false;
    }

    if (presentsWithWindow(chain)) {
        return acquireWindowFrame(chain);
    }

    VkResult result = chain.swapchain->acquire(frameIndex, acquireTimeout, chain.imageIndex);
    if (result == VK_ERROR_OUT_OF_DATE_KHR) {
        reconfigureSwapchain(chain);

        if (lost || !chain.swapchain->hasImages()) {
            return false;
        }

        result = chain.swapchain->acquire(frameIndex, acquireTimeout, chain.imageIndex);
    }

    // A window system that keeps every image, such as the compositor of a hidden window, leaves this frame without an image of the swapchain, and the next frame asks again.
    if (result == VK_TIMEOUT || result == VK_NOT_READY) {
        return false;
    }

    if (result == VK_SUBOPTIMAL_KHR) {
        chain.dirty = true;
    } else if (result == VK_ERROR_DEVICE_LOST) {
        markLost(result);
        return false;
    } else if (result != VK_SUCCESS) {
        chain.dirty = true;
        return false;
    }

    chain.acquired = true;
    chain.refusedSerial = 0;
    return true;
}

VkFormat Device::resolveFormat(PixelFormat format) const noexcept {
    return format == PixelFormat::Depth24Stencil8 ? context->getDepthStencilFormat() : Conversions::toFormat(format);
}

// A stream buffer stays mapped with one copy for each frame in flight. An immutable or dynamic one lives where the GPU reads fastest, and takes its first data directly when the CPU sees that memory and through the staging arena otherwise, while the writes into a dynamic buffer copy from the staging arena among the passes of the frame.
gpu::Device::Buffer Device::makeBuffer(const BufferDesc& desc) {
    if (isLost()) {
        return {buffers.reserve()};
    }

    const BufferRules::Description description = BufferRules::check(desc, capabilities);
    const bool stream = description.update == BufferUpdate::Stream;
    const VkDeviceSize size = description.size;
    BufferRecord record{.copies = stream ? static_cast<std::uint32_t>(kFramesInFlight) : 1U, .description = description, .access = startAccess(Accesses::readsOf(description.usage))};
    record.stride = stream ? (size + kStreamBufferAlignment - 1) / kStreamBufferAlignment * kStreamBufferAlignment : size;
    VkBufferUsageFlags usage = Conversions::toBufferUsage(description.usage);
    if (!stream) {
        usage |= VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    }

    const VkBufferCreateInfo info{.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .pNext = nullptr, .flags = 0, .size = record.stride * record.copies, .usage = usage, .sharingMode = VK_SHARING_MODE_EXCLUSIVE, .queueFamilyIndexCount = 0, .pQueueFamilyIndices = nullptr};
    VmaAllocationCreateInfo memory{.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT, .usage = VMA_MEMORY_USAGE_AUTO, .requiredFlags = 0, .preferredFlags = 0, .memoryTypeBits = 0, .pool = VK_NULL_HANDLE, .pUserData = nullptr, .priority = 0.0F, .minAlignment = 0};
    if (!stream) {
        memory.flags |= VMA_ALLOCATION_CREATE_HOST_ACCESS_ALLOW_TRANSFER_INSTEAD_BIT;
    }

    VmaAllocationInfo allocated{};
    Retired::Queue::Hold room = releases.hold();
    Context::check(vmaCreateBuffer(context->getAllocator(), &info, &memory, &record.buffer, &record.allocation, &allocated), std::format("make a buffer of {} bytes", size));
    room.keep();
    record.mapped = static_cast<std::byte*>(allocated.pMappedData);
    context->setName(VK_OBJECT_TYPE_BUFFER, record.buffer, desc.label);

    try {
        if (!desc.data.empty()) {
            uploadBuffer(record, desc.data);
        }

        return {buffers.add(std::move(record), desc.kept.id)};
    } catch (...) {
        releases.retire(Retired::Buffer{.buffer = record.buffer, .allocation = record.allocation}, nextSerial);
        throw;
    }
}

// The draws and dispatches read a new buffer or image without a barrier, since its upload made its contents visible to them all, so its first write waits for every read that its uses allow.
AccessState Device::startAccess(Accesses reads) noexcept {
    AccessState state;
    static_cast<void>(state.read(reads));
    return state;
}

void Device::uploadBuffer(const BufferRecord& record, std::span<const std::byte> data) {
    if (record.mapped != nullptr) {
        for (std::uint32_t copy = 0; copy < record.copies; ++copy) {
            std::memcpy(record.mapped + record.stride * copy, data.data(), data.size());
        }

        Context::check(vmaFlushAllocation(context->getAllocator(), record.allocation, 0, VK_WHOLE_SIZE), "write a buffer");
        return;
    }

    // A buffer that a device lost while it made it stays inert, since no frame of that device draws again.
    if (!ensureFrame()) {
        return;
    }

    const UploadMemory::Arena::Allocation source = staging.allocate(data.size(), 16);
    std::memcpy(source.data, data.data(), data.size());
    const VkBufferCopy region{.srcOffset = source.offset, .dstOffset = 0, .size = data.size()};
    vk.vkCmdCopyBuffer(frames[frameIndex].uploads, source.memory->buffer, record.buffer, 1, &region);
    bufferUploads = true;
}

// The GPU holds images of a format and a usage only up to the extent, the mip levels and the layers that it reports for them, which may stay below the capabilities of the device for some formats, so an image within the capabilities that the format cannot hold finds no room on the GPU.
void Device::checkImageLimits(const ImageDesc& desc, const VkImageCreateInfo& info, const VkImageFormatProperties& supported) {
    const VkExtent3D& extent = info.extent;
    const VkExtent3D& largest = supported.maxExtent;
    const bool fits = extent.width <= largest.width && extent.height <= largest.height && extent.depth <= largest.depth;
    if (!fits || info.mipLevels > supported.maxMipLevels || info.arrayLayers > supported.maxArrayLayers) {
        throw std::runtime_error(std::format("The GPU of the Vulkan device has no room for the image \"{}\" of {} by {} pixels with {} layers and {} mip levels in its format.", desc.label, desc.width, desc.height, desc.layers, desc.mipLevels));
    }
}

gpu::Device::Image Device::makeImage(const ImageDesc& desc) {
    if (isLost()) {
        return {images.reserve()};
    }

    const ImageRules::Description description = ImageRules::check(desc, capabilities);
    if (desc.kind == ImageKind::Sparse) {
        return makeSparseImage(desc, description);
    }

    const bool shadingRates = desc.kind == ImageKind::ShadingRate;
    const VkFormat format = shadingRates ? VK_FORMAT_R8_UINT : resolveFormat(desc.format);
    const bool depth = ImageInfo::isDepth(desc.format);
    const VkSampleCountFlagBits samples = Conversions::toSampleCount(desc.sampleCount);
    const bool attachment = desc.kind == ImageKind::RenderTarget || desc.kind == ImageKind::DepthStencil;
    const bool sampled = !desc.transient && !shadingRates && (samples == VK_SAMPLE_COUNT_1_BIT || (capabilities.getFormat(desc.format).sampledCounts & static_cast<unsigned>(desc.sampleCount)) != 0);

    // A transient image is an attachment alone, which Vulkan allows to live in memory that the GPU allocates only as its tiles need it, so it takes no use of copies or sampling. Every other image is copied into as it starts.
    VkImageUsageFlags usage = desc.transient ? VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT : VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    if (sampled) {
        usage |= VK_IMAGE_USAGE_SAMPLED_BIT;
    }

    if (desc.kind == ImageKind::RenderTarget) {
        usage |= desc.transient ? VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT : VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    } else if (desc.kind == ImageKind::DepthStencil) {
        usage |= VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    } else if (desc.kind == ImageKind::Storage) {
        usage |= VK_IMAGE_USAGE_STORAGE_BIT;
    } else if (shadingRates) {
        usage |= VK_IMAGE_USAGE_FRAGMENT_SHADING_RATE_ATTACHMENT_BIT_KHR;
    }

    // The blits that generate the mip levels of a dynamic image, a render target or a storage image read each level as a copy source.
    const bool generatesMipmaps = (desc.kind == ImageKind::Dynamic || desc.kind == ImageKind::RenderTarget || desc.kind == ImageKind::Storage) && desc.mipLevels > 1 && capabilities.getFormat(desc.format).mipmaps;
    if (generatesMipmaps) {
        usage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    }

    // Cubes and cube arrays are cube compatible, so cube views read them, and a volume that passes draw into is array compatible, so flat views reach its slices.
    const bool volume = desc.type == TextureType::Volume;
    VkImageCreateFlags flags = 0;
    if (desc.type == TextureType::Cube || desc.type == TextureType::CubeArray) {
        flags |= VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT;
    } else if (volume && attachment) {
        flags |= VK_IMAGE_CREATE_2D_ARRAY_COMPATIBLE_BIT;
    }

    const VkImageCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .pNext = nullptr,
        .flags = flags,
        .imageType = volume ? VK_IMAGE_TYPE_3D : VK_IMAGE_TYPE_2D,
        .format = format,
        .extent = {static_cast<std::uint32_t>(desc.width), static_cast<std::uint32_t>(desc.height), volume ? static_cast<std::uint32_t>(desc.layers) : 1U},
        .mipLevels = static_cast<std::uint32_t>(desc.mipLevels),
        .arrayLayers = volume ? 1U : static_cast<std::uint32_t>(desc.layers),
        .samples = samples,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .queueFamilyIndexCount = 0,
        .pQueueFamilyIndices = nullptr,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };
    VkImageFormatProperties supported{};
    if (vkGetPhysicalDeviceImageFormatProperties(context->getPhysicalDevice(), format, info.imageType, info.tiling, usage, flags, &supported) != VK_SUCCESS || (supported.sampleCounts & static_cast<VkSampleCountFlags>(samples)) == 0) {
        throw std::runtime_error(std::format("The GPU of the Vulkan device cannot make the image \"{}\" in its format with {} samples.", desc.label, desc.sampleCount));
    }

    checkImageLimits(desc, info, supported);

    // A storage image rests in the general layout, where compute programs write it and every stage samples it, so no dispatch moves it between layouts.
    ImageRecord record{.format = format, .samples = samples, .aspects = Conversions::getAspects(format), .description = description};
    if (shadingRates) {
        record.restLayout = VK_IMAGE_LAYOUT_FRAGMENT_SHADING_RATE_ATTACHMENT_OPTIMAL_KHR;
    } else if (!sampled) {
        record.restLayout = depth ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    } else if (desc.kind == ImageKind::Storage) {
        record.restLayout = VK_IMAGE_LAYOUT_GENERAL;
        record.levels.assign(static_cast<std::size_t>(desc.mipLevels), startAccess(Accesses::readsOfStorageImage()));
    }

    const VmaMemoryUsage placement = desc.transient && capabilities.memorylessAttachments ? VMA_MEMORY_USAGE_GPU_LAZILY_ALLOCATED : VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
    const VmaAllocationCreateInfo memory{.flags = 0, .usage = placement, .requiredFlags = 0, .preferredFlags = 0, .memoryTypeBits = 0, .pool = VK_NULL_HANDLE, .pUserData = nullptr, .priority = 0.0F, .minAlignment = 0};
    Retired::Queue::Hold imageRoom = releases.hold();
    Context::check(vmaCreateImage(context->getAllocator(), &info, &memory, &record.image, &record.allocation, nullptr), std::format("make the image \"{}\"", desc.label));
    imageRoom.keep();
    context->setName(VK_OBJECT_TYPE_IMAGE, record.image, desc.label);

    try {
        if (sampled) {
            Retired::Queue::Hold viewRoom = releases.hold();
            record.sampleView = makeSampleView(record, {.type = desc.type, .baseMipLevel = 0, .mipLevels = desc.mipLevels, .baseLayer = 0, .layers = desc.layers, .label = desc.label});
            viewRoom.keep();
        }

        for (int level = 0; desc.kind == ImageKind::Storage && level < desc.mipLevels; ++level) {
            Retired::Queue::Hold viewRoom = releases.hold();
            record.storageViews.push_back(makeSampleView(record, {.type = desc.type, .baseMipLevel = level, .mipLevels = 1, .baseLayer = 0, .layers = desc.layers, .label = desc.label}));
            viewRoom.keep();
        }

        // A transient image holds nothing between passes, so it stays undefined until a pass clears it or draws into it from undefined contents. An image that a device lost while it made it stays inert, since no frame of that device draws again.
        if (desc.transient || !ensureFrame()) {
            return {images.add(std::move(record), desc.kept.id)};
        }

        if (desc.kind == ImageKind::Texture && !desc.levels.empty()) {
            uploadLevels(record, desc.levels);
        } else if (ImageInfo::isCompressed(desc.format)) {
            restImage(record);
        } else {
            clearImage(record);
        }

        return {images.add(std::move(record), desc.kept.id)};
    } catch (...) {
        releaseImage(record, nextSerial);
        throw;
    }
}

// An image of another owner is a `VkImage` that this device made through the runtime of an XR session, which hands it in the layout of an attachment and takes it back in that layout, so the image rests there between the passes that draw into it. A face of a cube is its own record, whose passes draw into the layer of that face. Its foveation is the `VkImage` of a map of density, which its owner hands in the layout of maps and moves itself, so the passes read it in that layout and leave it there, as the samples of the XR runtimes do.
gpu::Device::Image Device::importImage(const ExternalImage& desc) {
    if (isLost()) {
        return {images.reserve()};
    }

    const ImageRules::Description description = ImageRules::checkExternal(desc, capabilities);
    const bool depth = ImageInfo::isDepth(desc.format);
    const VkFormat format = resolveFormat(desc.format);
    ImageRecord record{.image = std::bit_cast<VkImage>(desc.handle), .format = format, .aspects = Conversions::getAspects(format), .description = description, .layer = desc.layer};
    record.restLayout = depth ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    record.densityMap = std::bit_cast<VkImage>(desc.foveation);
    context->setName(VK_OBJECT_TYPE_IMAGE, record.image, desc.label);
    return {images.add(std::move(record), desc.kept.id)};
}

// A video frame in a buffer of the platform becomes an image over the memory of the buffer. The uploads of the open frame take it from its producer, a queue outside Vulkan, into the layout that programs sample, after the fence of the producer, which the submission waits for, and the release of the frame runs once the GPU read it last.
gpu::Device::Image Device::importFrame(ExternalFrame&& desc) {
    FrameHold hold(std::move(desc.release));
    const ImageRules::Description description = ImageRules::checkFrame(desc, capabilities);
    if (!ensureFrame()) {
        return {images.reserve()};
    }

    Retired::Queue::Hold imageRoom = releases.hold();
    const std::optional<HardwareBuffers::Image> made = HardwareBuffers::importFrame(*context, desc, conversions);
    if (!made) {
        ImageRules::refuseFrame();
    }

    imageRoom.keep();
    ImageRecord record{.image = made->image, .format = made->format, .description = description, .frameMemory = made->memory, .frameHold = std::move(hold), .conversion = made->conversion};
    context->setName(VK_OBJECT_TYPE_IMAGE, record.image, desc.label);
    try {
        Retired::Queue::Hold viewRoom = releases.hold();
        record.sampleView = makeSampleView(record, {.type = TextureType::Flat, .baseMipLevel = 0, .mipLevels = 1, .baseLayer = 0, .layers = 1, .label = desc.label});
        viewRoom.keep();
        if (desc.fence >= 0) {
            Retired::Queue::Hold fenceRoom = releases.hold();
            const HardwareBuffers::Fence fence = HardwareBuffers::importFence(*context, desc);
            fenceRoom.keep();
            frameWaits.push_back(fence);
            releases.retire(Retired::Semaphore{.semaphore = fence.semaphore}, nextSerial);
        }
    } catch (...) {
        releaseImage(record, nextSerial);
        throw;
    }

    const VkImageSubresourceRange range{.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .baseMipLevel = 0, .levelCount = 1, .baseArrayLayer = 0, .layerCount = 1};
    const HardwareBuffers::Acquire producer = HardwareBuffers::getAcquire();
    const VkImageMemoryBarrier acquire{.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, .pNext = nullptr, .srcAccessMask = 0, .dstAccessMask = VK_ACCESS_SHADER_READ_BIT, .oldLayout = producer.layout, .newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, .srcQueueFamilyIndex = producer.queueFamily, .dstQueueFamilyIndex = context->getQueueFamily(), .image = record.image, .subresourceRange = range};
    vk.vkCmdPipelineBarrier(frames[frameIndex].uploads, kFrameWaitStages, ImageLayouts::getStages(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL), 0, 0, nullptr, 0, nullptr, 1, &acquire);
    return {images.add(std::move(record), desc.kept.id)};
}

// A view samples its range of the image as an image of its own type. Array views of the faces of cubes need nothing of their image, and cube views of the cubes of a cube array need the cube compatible image that `makeImage` makes of every cube array.
gpu::Device::Image Device::makeView(const ViewDesc& desc) {
    if (isLost()) {
        return {images.reserve()};
    }

    ImageRecord& image = images.get(desc.image.id);
    const ImageRules::Description description = ImageRules::checkView(image.description, desc, capabilities);
    ImageRecord record{.format = image.format, .restLayout = image.restLayout, .aspects = image.aspects, .description = description};
    image.views.reserve(image.views.size() + 1);

    Retired::Queue::Hold room = releases.hold();
    record.sampleView = makeSampleView(image, desc);
    try {
        const std::uint64_t id = images.add(std::move(record), desc.kept.id);
        image.views.push_back(id);
        room.keep();
        return {id};
    } catch (...) {
        vk.vkDestroyImageView(context->getDevice(), record.sampleView, nullptr);
        throw;
    }
}

// A view that shaders sample reads the depth of a depth and stencil image, a view of a volume reads every slice of its mip levels and a view of a frame of video reads its colors through the conversion of the frame.
VkImageView Device::makeSampleView(const ImageRecord& image, const ViewDesc& range) {
    const bool volume = range.type == TextureType::Volume;
    const VkImageAspectFlags aspect = (image.aspects & VK_IMAGE_ASPECT_DEPTH_BIT) != 0 ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
    const VkImageSubresourceRange subresources{
        .aspectMask = aspect,
        .baseMipLevel = static_cast<std::uint32_t>(range.baseMipLevel),
        .levelCount = static_cast<std::uint32_t>(range.mipLevels),
        .baseArrayLayer = volume ? 0U : static_cast<std::uint32_t>(range.baseLayer),
        .layerCount = volume ? 1U : static_cast<std::uint32_t>(range.layers),
    };
    const VkSamplerYcbcrConversionInfo conversion{.sType = VK_STRUCTURE_TYPE_SAMPLER_YCBCR_CONVERSION_INFO, .pNext = nullptr, .conversion = image.conversion.conversion};
    const VkImageViewCreateInfo info{.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .pNext = image.conversion.conversion != VK_NULL_HANDLE ? &conversion : nullptr, .flags = 0, .image = image.image, .viewType = Conversions::toViewType(range.type), .format = image.format, .components = {}, .subresourceRange = subresources};
    VkImageView view = VK_NULL_HANDLE;
    Context::check(vk.vkCreateImageView(context->getDevice(), &info, nullptr, &view), "make the view of an image");
    context->setName(VK_OBJECT_TYPE_IMAGE_VIEW, view, range.label);
    return view;
}

// Each mip level holds every layer of its level, and a volume every slice, packed row after row.
void Device::uploadLevels(const ImageRecord& record, std::span<const std::span<const std::byte>> levels) {
    const ImageRules::Description& description = record.description;
    const bool volume = description.type == TextureType::Volume;
    copyRegions.clear();
    for (std::size_t level = 0; level < levels.size(); ++level) {
        const auto width = static_cast<std::uint32_t>(std::max(description.width >> level, 1));
        const auto height = static_cast<std::uint32_t>(std::max(description.height >> level, 1));
        const auto depth = volume ? static_cast<std::uint32_t>(std::max(description.layers >> level, 1)) : 1U;
        const auto layers = volume ? 1U : static_cast<std::uint32_t>(description.layers);
        const std::size_t bytes = ImageInfo::getRegionBytes(description.format, static_cast<int>(width), static_cast<int>(height)) * depth * layers;
        const UploadMemory::Arena::Allocation source = staging.allocate(bytes, 16);
        std::memcpy(source.data, levels[level].data(), bytes);
        copyRegions.push_back({.bufferOffset = source.offset, .bufferRowLength = 0, .bufferImageHeight = 0, .imageSubresource = {.aspectMask = record.aspects, .mipLevel = static_cast<std::uint32_t>(level), .baseArrayLayer = 0, .layerCount = layers}, .imageOffset = {}, .imageExtent = {width, height, depth}});

        // The ring may move to another chunk between levels, so each level copies from its own buffer.
        const VkCommandBuffer commands = frames[frameIndex].uploads;
        if (level == 0) {
            const VkImageMemoryBarrier toDestination{.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, .pNext = nullptr, .srcAccessMask = 0, .dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED, .newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .image = record.image, .subresourceRange = {.aspectMask = record.aspects, .baseMipLevel = 0, .levelCount = VK_REMAINING_MIP_LEVELS, .baseArrayLayer = 0, .layerCount = VK_REMAINING_ARRAY_LAYERS}};
            vk.vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &toDestination);
        }

        vk.vkCmdCopyBufferToImage(commands, source.memory->buffer, record.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copyRegions.back());
    }

    // Mip levels without pixels start cleared.
    const VkCommandBuffer commands = frames[frameIndex].uploads;
    if (levels.size() < static_cast<std::size_t>(description.mipLevels)) {
        const VkClearColorValue clear{};
        const VkImageSubresourceRange rest{.aspectMask = record.aspects, .baseMipLevel = static_cast<std::uint32_t>(levels.size()), .levelCount = VK_REMAINING_MIP_LEVELS, .baseArrayLayer = 0, .layerCount = VK_REMAINING_ARRAY_LAYERS};
        vk.vkCmdClearColorImage(commands, record.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &clear, 1, &rest);
    }

    const VkImageSubresourceRange range{.aspectMask = record.aspects, .baseMipLevel = 0, .levelCount = VK_REMAINING_MIP_LEVELS, .baseArrayLayer = 0, .layerCount = VK_REMAINING_ARRAY_LAYERS};
    const VkImageMemoryBarrier toRest = ImageLayouts::makeBarrier(record.image, range, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, record.restLayout);
    vk.vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT, ImageLayouts::getStages(record.restLayout), 0, 0, nullptr, 0, nullptr, 1, &toRest);
}

// Images without pixels start transparent, and depth and stencil images at the far depth and a stencil of 0, so every device starts them alike.
void Device::clearImage(const ImageRecord& record) {
    const VkCommandBuffer commands = frames[frameIndex].uploads;
    const VkImageSubresourceRange range{.aspectMask = record.aspects, .baseMipLevel = 0, .levelCount = VK_REMAINING_MIP_LEVELS, .baseArrayLayer = 0, .layerCount = VK_REMAINING_ARRAY_LAYERS};
    const VkImageMemoryBarrier toDestination{.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, .pNext = nullptr, .srcAccessMask = 0, .dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED, .newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .image = record.image, .subresourceRange = range};
    vk.vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &toDestination);

    if ((record.aspects & VK_IMAGE_ASPECT_COLOR_BIT) != 0) {
        const VkClearColorValue clear{};
        vk.vkCmdClearColorImage(commands, record.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &clear, 1, &range);
    } else {
        const VkClearDepthStencilValue clear{.depth = 1.0F, .stencil = 0};
        vk.vkCmdClearDepthStencilImage(commands, record.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &clear, 1, &range);
    }

    const VkImageMemoryBarrier toRest = ImageLayouts::makeBarrier(record.image, range, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, record.restLayout);
    vk.vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT, ImageLayouts::getStages(record.restLayout), 0, 0, nullptr, 0, nullptr, 1, &toRest);
}

// Vulkan clears no block compressed image, whose mip levels and layers hold no value until `copyBlocks` writes them, so the image only enters its resting layout.
void Device::restImage(const ImageRecord& record) {
    const VkImageSubresourceRange range{.aspectMask = record.aspects, .baseMipLevel = 0, .levelCount = VK_REMAINING_MIP_LEVELS, .baseArrayLayer = 0, .layerCount = VK_REMAINING_ARRAY_LAYERS};
    const VkImageMemoryBarrier toRest = ImageLayouts::makeBarrier(record.image, range, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_UNDEFINED, record.restLayout);
    vk.vkCmdPipelineBarrier(frames[frameIndex].uploads, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, ImageLayouts::getStages(record.restLayout), 0, 0, nullptr, 0, nullptr, 1, &toRest);
}

gpu::Device::Sampler Device::makeSampler(const SamplerDesc& desc) {
    if (isLost()) {
        return {samplers.reserve()};
    }

    const SamplerRules::Description description = SamplerRules::check(desc, capabilities);
    const bool anisotropic = desc.maxAnisotropy > 1;
    const VkSamplerCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .magFilter = Conversions::toFilter(desc.magnification),
        .minFilter = Conversions::toFilter(desc.minification),
        .mipmapMode = Conversions::toMipmapMode(desc.mipmap),
        .addressModeU = Conversions::toAddressMode(desc.wrapU),
        .addressModeV = Conversions::toAddressMode(desc.wrapV),
        .addressModeW = Conversions::toAddressMode(desc.wrapW),
        .mipLodBias = desc.lodBias,
        .anisotropyEnable = anisotropic ? VK_TRUE : VK_FALSE,
        .maxAnisotropy = static_cast<float>(desc.maxAnisotropy),
        .compareEnable = desc.compare ? VK_TRUE : VK_FALSE,
        .compareOp = desc.compare ? Conversions::toCompare(*desc.compare) : VK_COMPARE_OP_ALWAYS,
        .minLod = desc.minLod,
        .maxLod = desc.maxLod,
        .borderColor = Conversions::toBorderColor(desc.borderColor),
        .unnormalizedCoordinates = VK_FALSE,
    };
    SamplerRecord record{.description = description};
    Retired::Queue::Hold room = releases.hold();
    Context::check(vk.vkCreateSampler(context->getDevice(), &info, nullptr, &record.sampler), "make a sampler");
    context->setName(VK_OBJECT_TYPE_SAMPLER, record.sampler, desc.label);
    try {
        const Sampler made{samplers.add(std::move(record), desc.kept.id)};
        room.keep();
        return made;
    } catch (...) {
        vk.vkDestroySampler(context->getDevice(), record.sampler, nullptr);
        throw;
    }
}

// The blocks of a program take one set of dynamic uniform buffers, and its storage buffers, storage images, textures and samplers another, at the sets and bindings of the SPIR-V of its package. The layouts that a program skips are empty.
gpu::Device::Program Device::makeProgram(const ProgramDesc& desc) {
    if (isLost()) {
        return {programs.reserve()};
    }

    const ProgramSlots::Description slots = ProgramSlots::check(desc, capabilities, Language::Spirv);
    const ProgramSlots::Sets programSets = ProgramSlots::findSets(desc);

    ProgramRecord record;
    record.slots = slots;
    record.uniformSet = programSets.uniforms ? static_cast<std::uint32_t>(*programSets.uniforms) : kNoSet;
    record.resourceSet = programSets.resources ? static_cast<std::uint32_t>(*programSets.resources) : kNoSet;
    record.label = desc.label;
    record.vertexEntry = desc.vertex.entry.empty() ? "main" : std::string(desc.vertex.entry);
    record.fragmentEntry = desc.fragment.entry.empty() ? "main" : std::string(desc.fragment.entry);
    record.computeEntry = desc.compute.entry.empty() ? "main" : std::string(desc.compute.entry);
    record.blockIndices.fill(-1);

    std::vector<LayoutCache::Binding> uniformBindings;
    for (const BlockBinding& block : desc.blocks) {
        uniformBindings.push_back({.binding = static_cast<std::uint32_t>(block.binding), .type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, .stages = Conversions::toStages(block.stages)});
        record.uniformBlocks.push_back({.binding = static_cast<std::uint32_t>(block.binding), .size = block.size});
    }

    std::ranges::sort(uniformBindings);
    std::ranges::sort(record.uniformBlocks, {}, &DescriptorCache::UniformBlock::binding);
    for (const BlockBinding& block : desc.blocks) {
        const auto found = std::ranges::find(record.uniformBlocks, static_cast<std::uint32_t>(block.binding), &DescriptorCache::UniformBlock::binding);
        record.blockIndices[static_cast<std::size_t>(block.slot)] = static_cast<int>(found - record.uniformBlocks.begin());
    }

    std::vector<LayoutCache::Binding> resourceBindings;
    // clang-format off
    const auto addResource = [&resourceBindings](int binding, VkDescriptorType type, Stage stage) {
        resourceBindings.push_back({.binding = static_cast<std::uint32_t>(binding), .type = type, .stages = Conversions::toStage(stage)});
    };
    // clang-format on
    for (const StorageBinding& storage : desc.storageBuffers) {
        addResource(storage.binding, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, storage.stage);
        record.storageBuffers.push_back(storage);
    }

    for (const TextureBinding& texture : desc.textures) {
        const bool combined = (record.slots.frameTextures & (1U << static_cast<unsigned>(texture.slot))) != 0;
        addResource(texture.binding, combined ? VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, texture.stage);
        record.textures.push_back({.slot = texture.slot, .binding = static_cast<std::uint32_t>(texture.binding), .combined = combined});
    }

    for (const SamplerBinding& sampler : desc.samplers) {
        addResource(sampler.binding, VK_DESCRIPTOR_TYPE_SAMPLER, sampler.stage);
        record.samplers.push_back({.slot = sampler.slot, .binding = static_cast<std::uint32_t>(sampler.binding)});
    }

    for (const StorageImageBinding& image : desc.storageImages) {
        addResource(image.binding, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, Stage::Compute);
        record.storageImages.push_back({.slot = image.slot, .binding = static_cast<std::uint32_t>(image.binding)});
    }

    std::ranges::sort(resourceBindings);

    // The constants that the program leaves out keep the false that the code gives them.
    for (std::uint32_t id = 0; id < std::numeric_limits<std::uint64_t>::digits; ++id) {
        if (((desc.constants >> id) & 1U) != 0) {
            record.constants.push_back({.constantID = id, .offset = static_cast<std::uint32_t>(record.constants.size() * sizeof(VkBool32)), .size = sizeof(VkBool32)});
        }
    }

    record.constantValues.assign(record.constants.size(), VK_TRUE);

    if (record.uniformSet != kNoSet) {
        record.uniformLayout = layouts.getSetLayout(uniformBindings);
    }

    if (record.resourceSet != kNoSet) {
        record.resourceLayout = layouts.getSetLayout(resourceBindings);
    }

    const std::uint32_t setCount = std::max(record.uniformSet == kNoSet ? 0U : record.uniformSet + 1, record.resourceSet == kNoSet ? 0U : record.resourceSet + 1);
    std::vector<VkDescriptorSetLayout> sets(setCount, layouts.getSetLayout({}));
    if (record.uniformSet != kNoSet) {
        sets[record.uniformSet] = record.uniformLayout;
    }

    if (record.resourceSet != kNoSet) {
        sets[record.resourceSet] = record.resourceLayout;
    }

    record.layout = layouts.getPipelineLayout(sets);
    if (slots.frameTextures != 0) {
        record.resourceBindings = std::move(resourceBindings);
        record.setLayouts = std::move(sets);
    }

    if (desc.isCompute()) {
        Retired::Queue::Hold room = releases.hold();
        record.compute = makeModule(desc.compute.bytecode, desc.label);
        try {
            const Program made{programs.add(std::move(record), desc.kept.id)};
            room.keep();
            return made;
        } catch (...) {
            vk.vkDestroyShaderModule(context->getDevice(), record.compute, nullptr);
            throw;
        }
    }

    Retired::Queue::Hold vertexRoom = releases.hold();
    Retired::Queue::Hold fragmentRoom = releases.hold();
    record.vertex = makeModule(desc.vertex.bytecode, desc.label);
    try {
        record.fragment = makeModule(desc.fragment.bytecode, desc.label);
        const Program made{programs.add(std::move(record), desc.kept.id)};
        vertexRoom.keep();
        fragmentRoom.keep();
        return made;
    } catch (...) {
        vk.vkDestroyShaderModule(context->getDevice(), record.vertex, nullptr);
        vk.vkDestroyShaderModule(context->getDevice(), record.fragment, nullptr);
        throw;
    }
}

// The bytes of a module may lie anywhere, while Vulkan reads it as aligned words, and a module that the queue of preparations made ahead is taken as it is.
VkShaderModule Device::makeModule(std::span<const std::byte> bytecode, std::string_view label) {
    std::vector<std::uint32_t> words(bytecode.size() / 4);
    std::memcpy(words.data(), bytecode.data(), bytecode.size());
    VkShaderModule module = prepared->take(words);
    if (module != VK_NULL_HANDLE) {
        return module;
    }

    const VkShaderModuleCreateInfo info{.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .pNext = nullptr, .flags = 0, .codeSize = bytecode.size(), .pCode = words.data()};
    Context::check(vk.vkCreateShaderModule(context->getDevice(), &info, nullptr, &module), std::format("make the shader modules of the program \"{}\"", label));
    context->setName(VK_OBJECT_TYPE_SHADER_MODULE, module, label);
    return module;
}

// Vulkan compiles the stages when a pipeline is made, so the queue of preparations makes only their modules ahead.
gpu::Device::Preparation Device::prepareProgram(const ProgramDesc& desc, core::SerialQueue& preparations) {
    if (isLost()) {
        return {};
    }

    // clang-format off
    const auto copyWords = [](std::span<const std::byte> bytecode) {
        std::vector<std::uint32_t> words(bytecode.size() / 4);
        std::memcpy(words.data(), bytecode.data(), words.size() * 4);
        return words;
    };
    if (desc.isCompute()) {
        core::TaskHandle compute = preparations.post([modules = prepared, code = copyWords(desc.compute.bytecode)] { modules->prepare(code); });
        return Preparation([compute = std::move(compute)] { return compute.isDone(); });
    }

    core::TaskHandle stages = preparations.post([modules = prepared, vertex = copyWords(desc.vertex.bytecode), fragment = copyWords(desc.fragment.bytecode)] {
        modules->prepare(vertex);
        modules->prepare(fragment);
    });
    return Preparation([stages = std::move(stages)] { return stages.isDone(); });
    // clang-format on
}

gpu::Device::Pipeline Device::makePipeline(const PipelineDesc& desc) {
    if (isLost()) {
        return {pipelines.reserve()};
    }

    // A program that its destroy keeps for the pipelines made from it takes no new pipeline.
    ProgramRecord* found = programs.find(desc.program.id);
    ProgramRecord& program = ObjectRules::require(found != nullptr && !found->destroyed ? found : nullptr);
    PipelineRecord record{.program = desc.program.id, .layout = program.layout, .description = PipelineRules::check(desc, program.slots, capabilities), .generation = swapchainTarget.generation};
    const auto stored = std::make_shared<const StoredPipeline>(desc);

    // A pipeline keeps its description to make itself again for a swapchain of other formats, to make its twin for passes that a map of density shades, or to make the pipelines of the conversions of the frames its program samples.
    if (desc.swapchain || capabilities.foveatedImages || program.slots.frameTextures != 0) {
        record.stored = stored;
    }

    Retired::Queue::Hold room = releases.hold();
    if (desc.compileQueue != nullptr) {
        PipelineBuild build = prepareBuild(stored, program, program.layout);
        record.progress = PipelineState::Compiling;
        const std::uint64_t id = pipelines.add(std::move(record), desc.kept.id);
        ++program.pipelines;
        room.keep();
        compiles.start(*desc.compileQueue, {.pipeline = id, .program = desc.program.id, .label = std::string(desc.label)}, [this, build = std::move(build)] { return build.create(*pipelineCache); });
        return {id};
    }

    record.pipeline = buildPipeline(stored, program, program.layout);
    try {
        const std::uint64_t id = pipelines.add(std::move(record), desc.kept.id);
        ++program.pipelines;
        room.keep();
        return {id};
    } catch (...) {
        vk.vkDestroyPipeline(context->getDevice(), record.pipeline, nullptr);
        throw;
    }
}

gpu::Device::Pipeline Device::makeComputePipeline(const ComputePipelineDesc& desc) {
    if (isLost()) {
        return {pipelines.reserve()};
    }

    ProgramRecord* found = programs.find(desc.program.id);
    ProgramRecord& program = ObjectRules::require(found != nullptr && !found->destroyed ? found : nullptr);
    PipelineRecord record{.program = desc.program.id, .layout = program.layout, .description = PipelineRules::checkCompute(program.slots)};

    Retired::Queue::Hold room = releases.hold();
    ComputeBuild build({.module = program.compute, .entry = program.computeEntry, .constants = program.constants, .constantValues = program.constantValues}, program.layout, std::string(desc.label));
    if (desc.compileQueue != nullptr) {
        record.progress = PipelineState::Compiling;
        const std::uint64_t id = pipelines.add(std::move(record), desc.kept.id);
        ++program.pipelines;
        room.keep();
        compiles.start(*desc.compileQueue, {.pipeline = id, .program = desc.program.id, .label = std::string(desc.label)}, [this, build = std::move(build)] { return build.create(*pipelineCache); });
        return {id};
    }

    record.pipeline = build.create(*pipelineCache);
    context->setName(VK_OBJECT_TYPE_PIPELINE, record.pipeline, desc.label);
    try {
        const std::uint64_t id = pipelines.add(std::move(record), desc.kept.id);
        ++program.pipelines;
        room.keep();
        return {id};
    } catch (...) {
        vk.vkDestroyPipeline(context->getDevice(), record.pipeline, nullptr);
        throw;
    }
}

// A pipeline that draws into the swapchain takes its formats and sample count, and the others the formats and sample count that they name.
PipelineBuild Device::prepareBuild(std::shared_ptr<const StoredPipeline> stored, const ProgramRecord& program, VkPipelineLayout layout, bool foveated) {
    const PipelineDesc& desc = stored->getDescription();
    PipelineBuild::Targets targets{.colorCount = desc.swapchain ? 1U : static_cast<std::uint32_t>(desc.colors.size()), .viewMask = getViewMask(program.slots.views), .foveated = foveated, .shadingRates = capabilities.shadingRateTile > 0 && !desc.swapchain && program.slots.views == 1};
    targets.samples = desc.swapchain ? swapchainTarget.samples : Conversions::toSampleCount(desc.sampleCount);
    if (desc.swapchain) {
        targets.colors.front() = swapchainTarget.color;
        targets.depth = swapchainTarget.depth;
    } else {
        for (std::size_t index = 0; index < desc.colors.size(); ++index) {
            targets.colors[index] = resolveFormat(desc.colors[index].format);
        }

        targets.depth = desc.depthStencil.format ? resolveFormat(*desc.depthStencil.format) : VK_FORMAT_UNDEFINED;
    }

    if (!dynamicRendering) {
        RenderPassCache::PassKey key{.colorCount = targets.colorCount, .viewMask = targets.viewMask, .densityMap = foveated};
        for (std::uint32_t index = 0; index < targets.colorCount; ++index) {
            key.colors[index] = {.format = targets.colors[index], .samples = targets.samples};
        }

        if (targets.depth != VK_FORMAT_UNDEFINED) {
            key.depth = {.format = targets.depth, .samples = targets.samples};
        }

        targets.renderPass = renderPasses.getRenderPass(key);
    }

    PipelineBuild::Stages stages{.vertex = program.vertex, .fragment = program.fragment, .vertexEntry = program.vertexEntry, .fragmentEntry = program.fragmentEntry, .constants = program.constants, .constantValues = program.constantValues};
    return {std::move(stored), std::move(stages), targets, layout, capabilities.independentBlend};
}

VkPipeline Device::buildPipeline(const std::shared_ptr<const StoredPipeline>& stored, const ProgramRecord& program, VkPipelineLayout layout, bool foveated) {
    const VkPipeline pipeline = prepareBuild(stored, program, layout, foveated).create(*pipelineCache);
    context->setName(VK_OBJECT_TYPE_PIPELINE, pipeline, stored->getDescription().label);
    return pipeline;
}

// A pipeline that was destroyed while it compiled waits for the frames in flight as the others do, and only then lets go of the modules of its program, which its compilation read.
void Device::landPipelines() {
    // clang-format off
    compiles.land([this](Compiles::Compiled& compiled) {
        const VkPipeline pipeline = compiled.state.value_or(VK_NULL_HANDLE);
        PipelineRecord* record = pipelines.find(compiled.subject.pipeline);
        if (record == nullptr) {
            releases.retire(Retired::Pipeline{.pipeline = pipeline}, nextSerial);
            forgetProgramUse(compiled.subject.program, nextSerial);
            return;
        }

        record->pipeline = pipeline;
        record->progress = pipeline != VK_NULL_HANDLE ? PipelineState::Ready : PipelineState::Failed;
        if (!compiled.error.empty()) {
            core::Log::error("{}", compiled.error);
        }

        if (pipeline != VK_NULL_HANDLE) {
            context->setName(VK_OBJECT_TYPE_PIPELINE, pipeline, compiled.subject.label);
        }
    });
    // clang-format on
}

// A lost device makes empty pipelines, which compile nothing.
gpu::Device::PipelineState Device::getPipelineState(Pipeline pipeline) const {
    if (isLost()) {
        return PipelineState::Ready;
    }

    return pipelines.get(pipeline.id).progress;
}

gpu::Device::PipelineCounts Device::getPipelineCounts() const noexcept {
    return pipelineCache->getCounts();
}

void Device::keepPipelines(core::SerialQueue& queue) {
    if (!isLost()) {
        pipelineCache->keep(queue);
    }
}

// The twin is made from the description that the pipeline keeps, the first time a pass that a map of density shades applies the pipeline.
VkPipeline Device::getFoveatedPipeline(PipelineRecord& record) {
    if (record.foveated == VK_NULL_HANDLE) {
        Retired::Queue::Hold room = releases.hold();
        const ProgramRecord& program = *programs.find(record.program);
        record.foveated = buildPipeline(record.stored, program, program.layout, true);
        room.keep();
    }

    return record.foveated;
}

// The frames in flight may still draw with the old pipeline, which waits for them.
void Device::rebuildPipeline(PipelineRecord& record) {
    const ProgramRecord& program = *programs.find(record.program);
    Retired::Queue::Hold room = releases.hold();
    const VkPipeline rebuilt = buildPipeline(record.stored, program, program.layout);
    room.keep();
    releases.retire(Retired::Pipeline{.pipeline = record.pipeline}, nextSerial);
    record.pipeline = rebuilt;
    record.generation = swapchainTarget.generation;
    retireConvertedPipelines(record);
}

// The layout of a conversion names the sampler of the conversion of each frame of video at its frame slot, and its pipeline takes the description that the pipeline of the program keeps.
const Device::ConvertedPipeline& Device::getConvertedPipeline(PipelineRecord& record, const ProgramRecord& program, const std::array<VkSampler, kMaxTextures>& immutables, bool foveated) {
    for (const ConvertedPipeline& converted : record.converted) {
        if (converted.samplers == immutables && converted.foveated == foveated) {
            return converted;
        }
    }

    std::vector<LayoutCache::Binding> bindings = program.resourceBindings;
    for (const SlotBinding& texture : program.textures) {
        const VkSampler immutable = immutables[static_cast<std::size_t>(texture.slot)];
        if (immutable != VK_NULL_HANDLE) {
            std::ranges::find(bindings, texture.binding, &LayoutCache::Binding::binding)->immutable = immutable;
        }
    }

    ConvertedPipeline made{.samplers = immutables, .foveated = foveated, .resourceLayout = layouts.getSetLayout(bindings)};
    std::vector<VkDescriptorSetLayout> sets = program.setLayouts;
    sets[program.resourceSet] = made.resourceLayout;
    made.layout = layouts.getPipelineLayout(sets);

    record.converted.reserve(record.converted.size() + 1);
    Retired::Queue::Hold room = releases.hold();
    made.pipeline = buildPipeline(record.stored, program, made.layout, foveated);
    room.keep();
    record.converted.push_back(made);
    return record.converted.back();
}

// The frames in flight may still draw with the pipelines of the conversions, which wait for them.
void Device::retireConvertedPipelines(PipelineRecord& record) noexcept {
    for (const ConvertedPipeline& converted : record.converted) {
        releases.retire(Retired::Pipeline{.pipeline = converted.pipeline}, nextSerial);
    }

    record.converted.clear();
}

// Vulkan tells the layout only of an image, so the device makes one without memory.
gpu::Device::TileLayout Device::getTileLayout(const ImageDesc& desc) const {
    if (isLost() || desc.type != TextureType::Flat || !capabilities.getFormat(desc.format).sparse) {
        return {};
    }

    const VkImageCreateInfo info = describeSparse(desc);
    VkImage image = VK_NULL_HANDLE;
    Context::check(vk.vkCreateImage(context->getDevice(), &info, nullptr, &image), "lay out a sparse image");
    const std::optional<SparseLayout> layout = readSparseLayout(image, desc);
    vk.vkDestroyImage(context->getDevice(), image, nullptr);
    return layout ? layout->tiles : TileLayout{};
}

// Every sparse image of a color format takes the same types of memory, so the ones of any of them serve the pool.
gpu::Device::TilePool Device::makeTilePool(const TilePoolDesc& desc) {
    if (isLost()) {
        return {tilePools.reserve()};
    }

    SparseTiles::checkPool(desc, capabilities);
    const VkImageCreateInfo info = describeSparse({.width = 256, .height = 256});
    VkImage image = VK_NULL_HANDLE;
    Context::check(vk.vkCreateImage(context->getDevice(), &info, nullptr, &image), "find the memory of sparse images");
    VkMemoryRequirements requirements{};
    vk.vkGetImageMemoryRequirements(context->getDevice(), image, &requirements);
    vk.vkDestroyImage(context->getDevice(), image, nullptr);
    return {tilePools.add(std::make_shared<TileMemory>(*context, desc.tiles, requirements.memoryTypeBits, desc.label), desc.kept.id)};
}

// The images of the pool and the frames in flight hold on to its memory.
void Device::destroy(TilePool pool) noexcept {
    tilePools.remove(pool.id).reset();
}

VkImageCreateInfo Device::describeSparse(const ImageDesc& desc) const {
    return {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .pNext = nullptr,
        .flags = VK_IMAGE_CREATE_SPARSE_BINDING_BIT | VK_IMAGE_CREATE_SPARSE_RESIDENCY_BIT,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = resolveFormat(desc.format),
        .extent = {static_cast<std::uint32_t>(desc.width), static_cast<std::uint32_t>(desc.height), 1U},
        .mipLevels = static_cast<std::uint32_t>(desc.mipLevels),
        .arrayLayers = 1,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .queueFamilyIndexCount = 0,
        .pQueueFamilyIndices = nullptr,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };
}

// A format takes tiles where the GPU gives it the standard ones and asks for no memory of its own besides them.
bool Device::takesTiles(VkFormat format) const {
    constexpr VkImageUsageFlags kUsage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    std::uint32_t count = 0;
    vkGetPhysicalDeviceSparseImageFormatProperties(context->getPhysicalDevice(), format, VK_IMAGE_TYPE_2D, VK_SAMPLE_COUNT_1_BIT, kUsage, VK_IMAGE_TILING_OPTIMAL, &count, nullptr);
    std::vector<VkSparseImageFormatProperties> found(count);
    vkGetPhysicalDeviceSparseImageFormatProperties(context->getPhysicalDevice(), format, VK_IMAGE_TYPE_2D, VK_SAMPLE_COUNT_1_BIT, kUsage, VK_IMAGE_TILING_OPTIMAL, &count, found.data());
    return count == 1 && found.front().aspectMask == VK_IMAGE_ASPECT_COLOR_BIT && (found.front().flags & VK_SPARSE_IMAGE_FORMAT_NONSTANDARD_BLOCK_SIZE_BIT) == 0;
}

// The tiles are the standard ones of the format, while the driver places the tail.
std::optional<Device::SparseLayout> Device::readSparseLayout(VkImage image, const ImageDesc& desc) const {
    VkMemoryRequirements memory{};
    vk.vkGetImageMemoryRequirements(context->getDevice(), image, &memory);
    std::uint32_t count = 1;
    VkSparseImageMemoryRequirements found{};
    vk.vkGetImageSparseMemoryRequirements(context->getDevice(), image, &count, &found);
    if (count != 1 || memory.alignment != kTileBytes) {
        return std::nullopt;
    }

    TileLayout tiles = SparseTiles::getStandardLayout(desc);
    tiles.tailLevel = static_cast<int>(std::min(found.imageMipTailFirstLod, static_cast<std::uint32_t>(desc.mipLevels)));
    tiles.tailTiles = tiles.tailLevel < desc.mipLevels ? static_cast<int>((found.imageMipTailSize + kTileBytes - 1) / kTileBytes) : 0;
    return SparseLayout{.tiles = tiles, .tailOffset = found.imageMipTailOffset};
}

gpu::Device::Image Device::makeSparseImage(const ImageDesc& desc, const ImageRules::Description& description) {
    const VkImageCreateInfo info = describeSparse(desc);
    VkImageFormatProperties supported{};
    if (vkGetPhysicalDeviceImageFormatProperties(context->getPhysicalDevice(), info.format, info.imageType, info.tiling, info.usage, info.flags, &supported) != VK_SUCCESS) {
        throw std::runtime_error(std::format("The GPU of the Vulkan device cannot make the sparse image \"{}\" in its format.", desc.label));
    }

    checkImageLimits(desc, info, supported);
    ImageRecord record{.format = info.format, .description = description, .pool = tilePools.get(desc.tilePool.id)};
    Retired::Queue::Hold imageRoom = releases.hold();
    Context::check(vk.vkCreateImage(context->getDevice(), &info, nullptr, &record.image), std::format("make the sparse image \"{}\"", desc.label));
    imageRoom.keep();
    context->setName(VK_OBJECT_TYPE_IMAGE, record.image, desc.label);

    try {
        const std::optional<SparseLayout> layout = readSparseLayout(record.image, desc);
        if (!layout) {
            throw std::runtime_error(std::format("The GPU of the Vulkan device lays the sparse image \"{}\" out in other tiles than the standard ones.", desc.label));
        }

        record.tiles.emplace(description, layout->tiles);
        record.slots.resize(record.tiles->getTileCount());
        record.tailOffset = layout->tailOffset;
        Retired::Queue::Hold viewRoom = releases.hold();
        record.sampleView = makeSampleView(record, {.type = desc.type, .baseMipLevel = 0, .mipLevels = desc.mipLevels, .baseLayer = 0, .layers = 1, .label = desc.label});
        viewRoom.keep();
        if (ensureFrame()) {
            restImage(record);
        }

        return {images.add(std::move(record), desc.kept.id)};
    } catch (...) {
        releaseImage(record, nextSerial);
        throw;
    }
}

// Each frame in flight runs the queries of a set in a part of the pool of its own, so the answers of a frame stay readable while the next one runs the same queries.
gpu::Device::QuerySet Device::makeQuerySet(const QuerySetDesc& desc) {
    if (isLost()) {
        return {querySets.reserve()};
    }

    QueryResults::check(desc, capabilities);
    QuerySetRecord record{.results = QueryResults(desc.count, kFramesInFlight)};
    const VkQueryPoolCreateInfo info{.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO, .pNext = nullptr, .flags = 0, .queryType = VK_QUERY_TYPE_OCCLUSION, .queryCount = static_cast<std::uint32_t>(desc.count) * static_cast<std::uint32_t>(kFramesInFlight), .pipelineStatistics = 0};
    Retired::Queue::Hold room = releases.hold();
    Context::check(vk.vkCreateQueryPool(context->getDevice(), &info, nullptr, &record.pool), "make a set of occlusion queries");
    room.keep();
    return {querySets.add(std::move(record), desc.kept.id)};
}

std::optional<bool> Device::getOcclusionResult(QuerySet queries, int index) const {
    if (isLost()) {
        return std::nullopt;
    }

    return querySets.get(queries.id).results.getResult(index);
}

void Device::destroy(QuerySet queries) noexcept {
    if (const std::optional<QuerySetRecord> record = querySets.remove(queries.id)) {
        releases.retire(Retired::QueryPool{.pool = record->pool}, nextSerial);
    }
}

void Device::continueHandles(std::uint32_t losses, std::size_t slots) noexcept {
    buffers.continueAfter(losses, slots);
    images.continueAfter(losses, slots);
    samplers.continueAfter(losses, slots);
    programs.continueAfter(losses, slots);
    pipelines.continueAfter(losses, slots);
    querySets.continueAfter(losses, slots);
    tilePools.continueAfter(losses, slots);
    bundles.continueAfter(losses, slots);
}

std::size_t Device::getLastSlot() const noexcept {
    return std::max({buffers.getLastSlot(), images.getLastSlot(), samplers.getLastSlot(), programs.getLastSlot(), pipelines.getLastSlot(), querySets.getLastSlot(), tilePools.getLastSlot(), bundles.getLastSlot()});
}

void Device::destroy(Buffer buffer) noexcept {
    std::optional<BufferRecord> record = buffers.remove(buffer.id);
    if (!record) {
        return;
    }

    if (record->description.usage.uniform) {
        descriptors.forgetUniformBuffer(record->buffer, nextSerial);
    }

    if (record->description.usage.storage) {
        descriptors.forgetStorageBuffer(buffer.id, nextSerial);
    }

    releases.retire(Retired::Buffer{.buffer = record->buffer, .allocation = record->allocation}, nextSerial);
}

// An image takes its views with it at the same serial, and a view leaves its image, which lives as long as the view does.
void Device::destroy(Image image) noexcept {
    std::optional<ImageRecord> record = images.remove(image.id);
    if (!record) {
        return;
    }

    if (record->description.isView()) {
        std::erase(images.find(record->description.viewed.id)->views, image.id);
    }

    for (const std::uint64_t view : record->views) {
        std::optional<ImageRecord> viewRecord = images.remove(view);
        descriptors.forgetImage(view, nextSerial);
        releaseImage(*viewRecord, nextSerial);
    }

    descriptors.forgetImage(image.id, nextSerial);
    releaseImage(*record, nextSerial);
}

void Device::releaseImage(ImageRecord& record, std::uint64_t serial) {
    for (const AttachmentView& view : record.attachmentViews) {
        renderPasses.forgetView(view.view, serial);
        releases.retire(Retired::ImageView{.view = view.view}, serial);
    }

    for (const AttachmentView& view : record.densityViews) {
        renderPasses.forgetView(view.view, serial);
        releases.retire(Retired::ImageView{.view = view.view}, serial);
    }

    if (record.sampleView != VK_NULL_HANDLE) {
        releases.retire(Retired::ImageView{.view = record.sampleView}, serial);
    }

    for (const VkImageView view : record.storageViews) {
        releases.retire(Retired::ImageView{.view = view}, serial);
    }

    if (record.description.frame) {
        releases.retire(Retired::Frame{.image = record.image, .memory = record.frameMemory, .hold = std::move(record.frameHold)}, serial);
    } else if (!record.description.isView() && !record.description.external) {
        if (record.tiles) {
            TileSlots& slots = record.pool->getSlots();
            record.tiles->visitHeld([&](std::size_t tile) { slots.give(record.slots[tile]); });
        }

        releases.retire(Retired::Image{.image = record.image, .allocation = record.allocation, .pool = std::move(record.pool)}, serial);
    }
}

void Device::destroy(Sampler sampler) noexcept {
    std::optional<SamplerRecord> record = samplers.remove(sampler.id);
    if (!record) {
        return;
    }

    descriptors.forgetSampler(sampler.id, nextSerial);
    releases.retire(Retired::Sampler{.sampler = record->sampler}, nextSerial);
}

// The modules of a program stay while pipelines that draw into the swapchain may need them to make themselves again.
void Device::destroy(Program program) noexcept {
    ProgramRecord* record = programs.find(program.id);
    if (record == nullptr || record->destroyed) {
        return;
    }

    record->destroyed = true;
    if (record->pipelines == 0) {
        releaseProgram(*record, nextSerial);
        programs.remove(program.id).reset();
    }
}

void Device::releaseProgram(ProgramRecord& record, std::uint64_t serial) {
    if (record.compute != VK_NULL_HANDLE) {
        releases.retire(Retired::ShaderModule{.module = record.compute}, serial);
        return;
    }

    releases.retire(Retired::ShaderModule{.module = record.vertex}, serial);
    releases.retire(Retired::ShaderModule{.module = record.fragment}, serial);
}

void Device::forgetProgramUse(std::uint64_t program, std::uint64_t serial) noexcept {
    ProgramRecord* record = programs.find(program);
    if (record == nullptr) {
        return;
    }

    --record->pipelines;
    if (record->destroyed && record->pipelines == 0) {
        releaseProgram(*record, serial);
        programs.remove(program).reset();
    }
}

void Device::destroy(Pipeline pipeline) noexcept {
    rules.destroy(pipeline);
    PipelineRecord* found = pipelines.find(pipeline.id);
    if (found == nullptr) {
        return;
    }

    if (bound.pipeline == found) {
        bound.pipeline = nullptr;
        bound.program = nullptr;
        bound.layout = VK_NULL_HANDLE;
        bound.resourceLayout = VK_NULL_HANDLE;
        bound.uniformSet = VK_NULL_HANDLE;
    }

    if (computePipeline == found) {
        computePipeline = nullptr;
        computeProgram = nullptr;
    }

    const std::optional<PipelineRecord> record = pipelines.remove(pipeline.id);
    if (record->progress == PipelineState::Compiling) {
        return;
    }

    releases.retire(Retired::Pipeline{.pipeline = record->pipeline}, nextSerial);
    if (record->foveated != VK_NULL_HANDLE) {
        releases.retire(Retired::Pipeline{.pipeline = record->foveated}, nextSerial);
    }

    for (const ConvertedPipeline& converted : record->converted) {
        releases.retire(Retired::Pipeline{.pipeline = converted.pipeline}, nextSerial);
    }

    forgetProgramUse(record->program, nextSerial);
}

void Device::destroy(Bundle bundle) noexcept {
    bundles.destroy(bundle);
}

// A dynamic buffer takes the bytes through the staging arena, in a copy among the passes of the frame.
void Device::writeBuffer(Buffer buffer, std::size_t offset, std::span<const std::byte> data) {
    if (isLost()) {
        return;
    }

    rules.requireNoPass(ContractError::Rule::BufferWrite);
    BufferRecord& record = buffers.get(buffer.id);
    BufferRules::checkWrite(record.description, offset, data.size());
    rules.writeBuffer(buffer, record.description.update);
    if (data.empty() || !ensureFrame()) {
        return;
    }

    if (record.description.update == BufferUpdate::Stream) {
        writeStream(record, offset, data);
        return;
    }

    const UploadMemory::Arena::Allocation source = staging.allocate(data.size(), 16);
    std::memcpy(source.data, data.data(), data.size());
    recordBufferCopy(source.memory->buffer, source.offset, record, offset, data.size(), {});
}

// The first write of a frame moves a stream buffer to its next copy, which the GPU finished reading once the frame waited for the fence of the frame before the last, since a frame in flight reads every other copy at most.
void Device::writeStream(BufferRecord& record, std::size_t offset, std::span<const std::byte> data) {
    if (record.writtenSerial != nextSerial) {
        record.writtenSerial = nextSerial;
        record.current = (record.current + 1) % record.copies;
    }

    const VkDeviceSize start = record.stride * record.current + offset;
    std::memcpy(record.mapped + start, data.data(), data.size());
    vmaFlushAllocation(context->getAllocator(), record.allocation, start, data.size());
}

void Device::copyBuffer(Buffer source, std::size_t sourceOffset, Buffer destination, std::size_t destinationOffset, std::size_t size) {
    if (isLost()) {
        return;
    }

    rules.requireNoPass(ContractError::Rule::BufferWrite);
    BufferRecord& from = buffers.get(source.id);
    BufferRecord& to = buffers.get(destination.id);
    BufferRules::checkCopy(source, from.description, sourceOffset, destination, to.description, destinationOffset, size);
    rules.copyBuffer(destination);
    if (!ensureFrame()) {
        return;
    }

    recordBufferCopy(from.buffer, sourceOffset, to, destinationOffset, size, from.access.read(Accesses::of(Accesses::Kind::CopyRead)));
}

// The mip level and the layer leave their resting layout without their contents, which the copy replaces whole, and return to it for the passes after the copy.
void Device::copyBlocks(Buffer source, std::size_t offset, Image destination, int mipLevel, int layer) {
    if (isLost()) {
        return;
    }

    rules.requireNoPass(ContractError::Rule::ImageWrite);
    BufferRecord& from = buffers.get(source.id);
    const ImageRecord& image = images.get(destination.id);
    ImageRules::checkBlocks(from.description, offset, image.description, mipLevel, layer, capabilities);
    rules.copyBlocks();
    if (!ensureFrame()) {
        return;
    }

    endSwapchainRendering();
    recordBarrier(from.access.read(Accesses::of(Accesses::Kind::CopyRead)));

    const PixelFormat format = image.description.format;
    const ImageInfo::Extent level = image.description.getLevelExtent(mipLevel);
    const ImageInfo::Block block = ImageInfo::getBlock(format);
    const std::size_t rowBlocks = ImageInfo::getBlockRowPitch(format, level.width) / block.bytes;
    const VkCommandBuffer commands = frames[frameIndex].graphics;
    const VkImageSubresourceRange range{.aspectMask = image.aspects, .baseMipLevel = static_cast<std::uint32_t>(mipLevel), .levelCount = 1, .baseArrayLayer = static_cast<std::uint32_t>(layer), .layerCount = 1};
    const VkImageMemoryBarrier toCopy = ImageLayouts::makeBarrier(image.image, range, image.restLayout, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    vk.vkCmdPipelineBarrier(commands, ImageLayouts::getStages(image.restLayout), VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &toCopy);

    // The row length counts texels, and the size of the copy reaches the edges of the level, which may lie inside its last blocks.
    const VkBufferImageCopy copy{.bufferOffset = offset, .bufferRowLength = static_cast<std::uint32_t>(rowBlocks) * static_cast<std::uint32_t>(block.width), .bufferImageHeight = 0, .imageSubresource = {.aspectMask = image.aspects, .mipLevel = range.baseMipLevel, .baseArrayLayer = range.baseArrayLayer, .layerCount = 1}, .imageOffset = {0, 0, 0}, .imageExtent = {static_cast<std::uint32_t>(level.width), static_cast<std::uint32_t>(level.height), 1U}};
    vk.vkCmdCopyBufferToImage(commands, from.buffer, image.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);

    const VkImageMemoryBarrier toRest = ImageLayouts::makeBarrier(image.image, range, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, image.restLayout);
    vk.vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT, ImageLayouts::getStages(image.restLayout), 0, 0, nullptr, 0, nullptr, 1, &toRest);
}

// A copy into a buffer runs outside rendering, so it ends the rendering that a swapchain pass left open. It waits for what the states of its source and its destination ask, and makes its write visible to every read that the usages of the destination allow, since a pass that reads it may follow.
void Device::recordBufferCopy(VkBuffer source, VkDeviceSize sourceOffset, BufferRecord& destination, VkDeviceSize destinationOffset, VkDeviceSize size, AccessState::Barrier sourceBarrier) {
    endSwapchainRendering();
    sourceBarrier.merge(destination.access.write(Accesses::of(Accesses::Kind::CopyWrite)));
    recordBarrier(sourceBarrier);

    const VkBufferCopy region{.srcOffset = sourceOffset, .dstOffset = destinationOffset, .size = size};
    vk.vkCmdCopyBuffer(frames[frameIndex].graphics, source, destination.buffer, 1, &region);
    recordBarrier(destination.access.publish(Accesses::readsOf(destination.description.usage)));
}

// The binds wait for the end of the frame, which hands them to the queue before its commands. A binding that breaks the contract keeps the ones before it.
void Device::bindTiles(std::span<const TileBinding> bindings) {
    if (isLost()) {
        return;
    }

    rules.bindTiles();
    if (bindings.empty() || !ensureFrame()) {
        return;
    }

    for (const TileBinding& binding : bindings) {
        ImageRecord& record = images.get(binding.image.id);
        if (!record.tiles) {
            SparseTiles::refuse();
        }

        static_cast<void>(record.tiles->change(binding, record.pool->getSlots().getFreeCount()));
        bindTile(record, binding);
    }
}

void Device::bindTile(ImageRecord& record, const TileBinding& binding) {
    const TileLayout& layout = record.tiles->getLayout();
    const std::size_t first = record.tiles->getTile(binding.mipLevel, binding.x, binding.y);
    const bool tail = binding.mipLevel == layout.tailLevel;
    TileSlots& slots = record.pool->getSlots();
    for (std::size_t index = 0; index < static_cast<std::size_t>(tail ? layout.tailTiles : 1); ++index) {
        std::uint32_t& slot = record.slots[first + index];
        if (binding.bound) {
            slot = slots.take();
        }

        const VkDeviceMemory memory = binding.bound ? record.pool->getMemory() : VK_NULL_HANDLE;
        const VkDeviceSize offset = binding.bound ? record.pool->getOffset(slot) : 0;
        if (tail) {
            sparseBinds.add(record.image, first + index, VkSparseMemoryBind{.resourceOffset = record.tailOffset + static_cast<VkDeviceSize>(index) * kTileBytes, .size = kTileBytes, .memory = memory, .memoryOffset = offset, .flags = 0});
        } else {
            const ImageInfo::Extent extent = record.tiles->getTileExtent(binding.mipLevel, binding.x, binding.y);
            sparseBinds.add(record.image, first, VkSparseImageMemoryBind{.subresource = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = static_cast<std::uint32_t>(binding.mipLevel), .arrayLayer = 0}, .offset = {binding.x * layout.tileWidth, binding.y * layout.tileHeight, 0}, .extent = {static_cast<std::uint32_t>(extent.width), static_cast<std::uint32_t>(extent.height), 1U}, .memory = memory, .memoryOffset = offset, .flags = 0});
        }

        if (!binding.bound) {
            slots.give(slot);
        }
    }
}

// The pixels of every write go into the staging arena first, and the copies wait for the frames in flight that sample the images. A write keeps the pixels outside its region, so the mip level and the layer it reaches leave their resting layout with their contents, and the writes into slices of one mip level of a volume share the barrier of that level.
void Device::writeImages(std::span<const ImageWrite> writes) {
    if (isLost()) {
        return;
    }

    rules.writeImages();
    for (const ImageWrite& write : writes) {
        const ImageRecord& record = images.get(write.image.id);
        ImageRules::checkWrite(record.description, write);
        if (record.tiles) {
            record.tiles->checkWrite(write);
        }
    }

    rules.checkDistinctWrites(writes, [this](Image image) -> const ImageRules::Description& { return images.get(image.id).description; });
    if (writes.empty() || !ensureFrame()) {
        return;
    }

    imageCopies.clear();
    imageBarriers.clear();
    VkPipelineStageFlags restStages = 0;
    for (const ImageWrite& write : writes) {
        const ImageRecord& record = images.get(write.image.id);
        const bool volume = record.description.type == TextureType::Volume;
        const auto mipLevel = static_cast<std::uint32_t>(write.mipLevel);
        const std::uint32_t layer = volume ? 0U : static_cast<std::uint32_t>(write.layer);
        const Region& region = write.region;
        const UploadMemory::Arena::Allocation source = staging.allocate(write.pixels.size(), 16);
        std::memcpy(source.data, write.pixels.data(), write.pixels.size());

        const VkBufferImageCopy copy{.bufferOffset = source.offset, .bufferRowLength = 0, .bufferImageHeight = 0, .imageSubresource = {.aspectMask = record.aspects, .mipLevel = mipLevel, .baseArrayLayer = layer, .layerCount = 1}, .imageOffset = {region.x, region.y, volume ? write.layer : 0}, .imageExtent = {static_cast<std::uint32_t>(region.width), static_cast<std::uint32_t>(region.height), 1U}};
        imageCopies.push_back({.source = source.memory->buffer, .destination = record.image, .region = copy});

        const bool shared = std::ranges::any_of(imageBarriers, [&record, mipLevel, layer](const VkImageMemoryBarrier& barrier) { return barrier.image == record.image && barrier.subresourceRange.baseMipLevel == mipLevel && barrier.subresourceRange.baseArrayLayer == layer; });
        if (!shared) {
            const VkImageSubresourceRange range{.aspectMask = record.aspects, .baseMipLevel = mipLevel, .levelCount = 1, .baseArrayLayer = layer, .layerCount = ImageLayouts::getBarrierLayers(record.description.type, 1)};
            imageBarriers.push_back(ImageLayouts::makeBarrier(record.image, range, record.restLayout, record.restLayout, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL));
            restStages |= ImageLayouts::getStages(record.restLayout);
        }
    }

    const VkCommandBuffer commands = frames[frameIndex].uploads;
    vk.vkCmdPipelineBarrier(commands, restStages, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, static_cast<std::uint32_t>(imageBarriers.size()), imageBarriers.data());

    for (const ImageCopy& copy : imageCopies) {
        vk.vkCmdCopyBufferToImage(commands, copy.source, copy.destination, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy.region);
    }

    // Each part goes back to the resting layout that its barrier moved it out of.
    for (VkImageMemoryBarrier& barrier : imageBarriers) {
        const VkImageLayout rest = barrier.oldLayout;
        barrier = ImageLayouts::makeBarrier(barrier.image, barrier.subresourceRange, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, rest);
    }

    vk.vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT, restStages, 0, 0, nullptr, 0, nullptr, static_cast<std::uint32_t>(imageBarriers.size()), imageBarriers.data());
}

// Each smaller level is a linear blit of the whole level above it, which averages the two texels of each axis that halves, a box filter, and the sRGB formats blit through linear values. The first level leaves its resting layout with its contents as the source of the second, the smaller levels leave it without theirs, and each one becomes the source of the next once its blit wrote it. The blits run outside rendering among the passes of the frame, so they end the rendering that a swapchain pass left open.
void Device::generateMipmaps(Image image) {
    if (isLost()) {
        return;
    }

    rules.requireNoPass(ContractError::Rule::Mipmaps);
    const ImageRecord& record = images.get(image.id);
    const ImageRules::Description& description = record.description;
    ImageRules::checkMipmaps(description, capabilities);
    rules.generateMipmaps();
    if (!ensureFrame()) {
        return;
    }

    endSwapchainRendering();
    const VkCommandBuffer commands = frames[frameIndex].graphics;
    const bool volume = description.type == TextureType::Volume;
    const std::uint32_t layers = volume ? 1U : static_cast<std::uint32_t>(description.layers);
    const std::uint32_t barrierLayers = ImageLayouts::getBarrierLayers(description.type, layers);
    const auto levels = static_cast<std::uint32_t>(description.mipLevels);
    const VkImageSubresourceRange first{.aspectMask = record.aspects, .baseMipLevel = 0, .levelCount = 1, .baseArrayLayer = 0, .layerCount = barrierLayers};
    const VkImageSubresourceRange smaller{.aspectMask = record.aspects, .baseMipLevel = 1, .levelCount = levels - 1, .baseArrayLayer = 0, .layerCount = barrierLayers};
    const std::array<VkImageMemoryBarrier, 2> toTransfer{
        ImageLayouts::makeBarrier(record.image, first, record.restLayout, record.restLayout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL),
        ImageLayouts::makeBarrier(record.image, smaller, record.restLayout, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL),
    };
    vk.vkCmdPipelineBarrier(commands, ImageLayouts::getStages(record.restLayout), VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, static_cast<std::uint32_t>(toTransfer.size()), toTransfer.data());

    for (std::uint32_t level = 1; level < levels; ++level) {
        const ImageInfo::Extent above = description.getLevelExtent(static_cast<int>(level) - 1);
        const ImageInfo::Extent below = description.getLevelExtent(static_cast<int>(level));
        const VkImageBlit blit{
            .srcSubresource = {.aspectMask = record.aspects, .mipLevel = level - 1, .baseArrayLayer = 0, .layerCount = layers},
            .srcOffsets = {{0, 0, 0}, {above.width, above.height, volume ? above.depth : 1}},
            .dstSubresource = {.aspectMask = record.aspects, .mipLevel = level, .baseArrayLayer = 0, .layerCount = layers},
            .dstOffsets = {{0, 0, 0}, {below.width, below.height, volume ? below.depth : 1}},
        };
        vk.vkCmdBlitImage(commands, record.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, record.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit, VK_FILTER_LINEAR);

        const VkImageSubresourceRange written{.aspectMask = record.aspects, .baseMipLevel = level, .levelCount = 1, .baseArrayLayer = 0, .layerCount = barrierLayers};
        const VkImageMemoryBarrier toSource = ImageLayouts::makeBarrier(record.image, written, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        vk.vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &toSource);
    }

    const VkImageSubresourceRange every{.aspectMask = record.aspects, .baseMipLevel = 0, .levelCount = levels, .baseArrayLayer = 0, .layerCount = barrierLayers};
    const VkImageMemoryBarrier toRest = ImageLayouts::makeBarrier(record.image, every, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, record.restLayout);
    vk.vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT, ImageLayouts::getStages(record.restLayout), 0, 0, nullptr, 0, nullptr, 1, &toRest);
}

// The rules check the pass before the device records anything, and a pass whose recording fails closes again, so it leaves no pass open.
void Device::beginPass(const PassDesc& desc) {
    if (isLost()) {
        return;
    }

    const SurfaceChain* chain = findChain(desc.surface);
    const std::optional<int> samples = chain != nullptr ? std::optional<int>(chain->settings.sampleCount) : std::nullopt;
    const PassRules::Extent extent = rules.beginPass(desc, capabilities, samples, [this](Image image) { return findImage(image); });
    try {
        landPipelines();
        recordPass(desc, extent);
    } catch (...) {
        rules.abandonPass();
        throw;
    }
}

const BufferRules::Description* Device::findBuffer(Buffer buffer) const noexcept {
    const BufferRecord* record = buffers.find(buffer.id);
    return record == nullptr ? nullptr : &record->description;
}

const SamplerRules::Description* Device::findSampler(Sampler sampler) const noexcept {
    const SamplerRecord* record = samplers.find(sampler.id);
    return record == nullptr ? nullptr : &record->description;
}

const ImageRules::Description* Device::findImage(Image image) const noexcept {
    const ImageRecord* record = images.find(image.id);
    return record == nullptr ? nullptr : &record->description;
}

// A swapchain pass that keeps the contents of the swapchain pass right before it goes on drawing in the same rendering, so its depth, stencil and multisampled color stay. Labels name the commands inside the rendering of their pass.
void Device::recordPass(const PassDesc& desc, const PassRules::Extent& extent) {
    const bool toSwapchain = desc.colors.empty() && !desc.depthStencil;
    pass.skipped = false;
    pass.labeled = false;
    pass.transitionCount = 0;
    pass.foveated = false;
    if (!ensureFrame()) {
        pass.skipped = true;
        return;
    }

    resetDrawState();

    pass.swapchain = toSwapchain;
    const bool continues = toSwapchain && swapchainRendering && renderingSurface == desc.surface && desc.load == Load::Keep;
    if (!continues) {
        endSwapchainRendering();
    }

    if (toSwapchain && !continues) {
        beginSwapchainPass(desc);
    } else if (!toSwapchain) {
        pass.turns = 0;
        beginOffscreenPass(desc, extent);
    }

    swapchainRendering = false;
    if (pass.skipped) {
        return;
    }

    const VkCommandBuffer commands = frames[frameIndex].graphics;
    if (labels && !desc.label.empty()) {
        labelText.assign(desc.label);
        const VkDebugUtilsLabelEXT label{.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_LABEL_EXT, .pNext = nullptr, .pLabelName = labelText.c_str(), .color = {}};
        vkCmdBeginDebugUtilsLabelEXT(commands, &label);
        pass.labeled = true;
    }

    applyPassDefaults();
}

void Device::applyPassDefaults() {
    const VkCommandBuffer commands = frames[frameIndex].graphics;
    const VkViewport viewport{.x = 0.0F, .y = static_cast<float>(pass.extent.height), .width = static_cast<float>(pass.extent.width), .height = -static_cast<float>(pass.extent.height), .minDepth = 0.0F, .maxDepth = 1.0F};
    const VkRect2D scissor{.offset = {0, 0}, .extent = pass.extent};
    const std::array<float, 4> blendColor{};
    vk.vkCmdSetViewport(commands, 0, 1, &viewport);
    vk.vkCmdSetScissor(commands, 0, 1, &scissor);
    vk.vkCmdSetBlendConstants(commands, blendColor.data());
    vk.vkCmdSetStencilReference(commands, VK_STENCIL_FACE_FRONT_AND_BACK, 0);
}

// The depth and stencil and the multisampled color of the swapchain last while swapchain passes that keep them follow each other, while its image keeps what the passes of the frame drew until it is presented.
void Device::beginSwapchainPass(const PassDesc& desc) {
    SurfaceChain& chain = requireChain(desc.surface);
    if (!acquireSwapchainImage(chain)) {
        pass.skipped = true;
        return;
    }

    const Swapchain& swapchain = *chain.swapchain;
    pass.turns = swapchain.getTurns();
    pass.window = swapchain.getWindowExtent();
    const VkCommandBuffer commands = frames[frameIndex].graphics;
    const bool multisampled = swapchain.getSamples() != VK_SAMPLE_COUNT_1_BIT;
    const VkAttachmentLoadOp load = Conversions::toLoad(desc.load);
    const VkImageLayout previous = chain.drawn && desc.load == Load::Keep ? VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED;

    // The image of the swapchain keeps what earlier passes of the frame drew when the pass keeps it, while the attachments that last for one pass start anew.
    imageBarriers.clear();
    const VkImageSubresourceRange colorRange{.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .baseMipLevel = 0, .levelCount = 1, .baseArrayLayer = 0, .layerCount = 1};
    const VkImageLayout colorLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    const VkImageLayout depthLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    imageBarriers.push_back(ImageLayouts::makeBarrier(chain.getImage(), colorRange, chain.drawn ? colorLayout : VK_IMAGE_LAYOUT_UNDEFINED, previous, colorLayout));
    if (multisampled) {
        imageBarriers.push_back(ImageLayouts::makeBarrier(swapchain.getColorImage(), colorRange, colorLayout, VK_IMAGE_LAYOUT_UNDEFINED, colorLayout));
    }

    imageBarriers.push_back(ImageLayouts::makeBarrier(swapchain.getDepthImage(), {.aspectMask = Conversions::getAspects(swapchain.getDepthFormat()), .baseMipLevel = 0, .levelCount = 1, .baseArrayLayer = 0, .layerCount = 1}, depthLayout, VK_IMAGE_LAYOUT_UNDEFINED, depthLayout));
    const VkPipelineStageFlags stages = ImageLayouts::getStages(colorLayout) | ImageLayouts::getStages(depthLayout);
    vk.vkCmdPipelineBarrier(commands, stages, stages, 0, 0, nullptr, 0, nullptr, static_cast<std::uint32_t>(imageBarriers.size()), imageBarriers.data());
    chain.drawn = true;
    renderingSurface = desc.surface;

    PassTarget target{.colorCount = 1, .hasDepth = true, .extent = swapchain.getExtent()};
    AttachmentTarget& color = target.colors[0];
    color = {.view = multisampled ? swapchain.getColorView() : chain.getView(), .format = swapchain.getFormat(), .samples = swapchain.getSamples(), .load = load, .store = multisampled ? VK_ATTACHMENT_STORE_OP_DONT_CARE : VK_ATTACHMENT_STORE_OP_STORE};
    color.clear.color = {{desc.clear.r, desc.clear.g, desc.clear.b, desc.clear.a}};
    if (multisampled) {
        color.resolveView = chain.getView();
        color.resolveFormat = swapchain.getFormat();
        color.resolveMode = VK_RESOLVE_MODE_AVERAGE_BIT;
    }

    target.depth = {.view = swapchain.getDepthView(), .format = swapchain.getDepthFormat(), .samples = swapchain.getSamples(), .load = load, .store = VK_ATTACHMENT_STORE_OP_DONT_CARE, .stencilLoad = load, .stencilStore = VK_ATTACHMENT_STORE_OP_DONT_CARE};
    target.depth.clear.depthStencil = {.depth = desc.clearDepth, .stencil = desc.clearStencil};
    beginRendering(target, desc.label);
}

void Device::beginOffscreenPass(const PassDesc& desc, const PassRules::Extent& extent) {
    const int views = extent.views;
    PassTarget target{.colorCount = static_cast<std::uint32_t>(desc.colors.size()), .extent = {static_cast<std::uint32_t>(extent.width), static_cast<std::uint32_t>(extent.height)}, .viewMask = getViewMask(views), .densityMap = findDensityView(desc, views)};
    pass.foveated = target.densityMap != VK_NULL_HANDLE;
    if (desc.shadingRates.isValid()) {
        target.shadingRates = getAttachmentView(images.get(desc.shadingRates.id), 0, 0, 1);
    }

    for (std::size_t index = 0; index < desc.colors.size(); ++index) {
        const ColorAttachment& attachment = desc.colors[index];
        ImageRecord& record = images.get(attachment.image.id);
        AttachmentTarget& color = target.colors[index];
        color = {.view = getAttachmentView(record, attachment.mipLevel, attachment.layer, views), .format = record.format, .samples = record.samples, .load = Conversions::toLoad(attachment.load), .store = Conversions::toStore(attachment.store)};
        color.clear.color = {{attachment.clear.r, attachment.clear.g, attachment.clear.b, attachment.clear.a}};
        addTransition(record, attachment.mipLevel, attachment.layer, views, attachment.load == Load::Keep, false);

        if (attachment.resolve.isValid()) {
            ImageRecord& resolve = images.get(attachment.resolve.id);
            color.resolveView = getAttachmentView(resolve, attachment.resolveMipLevel, attachment.resolveLayer, 1);
            color.resolveFormat = resolve.format;
            color.resolveMode = VK_RESOLVE_MODE_AVERAGE_BIT;
            addTransition(resolve, attachment.resolveMipLevel, attachment.resolveLayer, 1, false, false);
        }
    }

    if (desc.depthStencil) {
        const DepthStencilAttachment& attachment = *desc.depthStencil;
        ImageRecord& record = images.get(attachment.image.id);
        target.hasDepth = true;
        target.depth = {.view = getAttachmentView(record, attachment.mipLevel, attachment.layer, views), .format = record.format, .samples = record.samples, .load = Conversions::toLoad(attachment.depthLoad), .store = Conversions::toStore(attachment.depthStore), .stencilLoad = Conversions::toLoad(attachment.stencilLoad), .stencilStore = Conversions::toStore(attachment.stencilStore)};
        target.depth.clear.depthStencil = {.depth = attachment.clearDepth, .stencil = attachment.clearStencil};
        if (storeKeptDepth && attachment.depthLoad == Load::Keep && !Conversions::hasStencil(record.format)) {
            target.depth.store = VK_ATTACHMENT_STORE_OP_STORE;
            target.depth.stencilLoad = VK_ATTACHMENT_LOAD_OP_LOAD;
            target.depth.stencilStore = VK_ATTACHMENT_STORE_OP_STORE;
        }

        const bool keeps = attachment.depthLoad == Load::Keep || attachment.stencilLoad == Load::Keep;
        const bool resolves = attachment.resolve.isValid();
        addTransition(record, attachment.mipLevel, attachment.layer, views, keeps, resolves);

        // The depth resolves into its image when the pass ends, whatever the pass keeps of the multisampled depth.
        if (resolves) {
            ImageRecord& resolve = images.get(attachment.resolve.id);
            target.depth.resolveView = getAttachmentView(resolve, attachment.resolveMipLevel, attachment.resolveLayer, 1);
            target.depth.resolveFormat = resolve.format;
            target.depth.resolveMode = Conversions::toResolveMode(attachment.resolveMode);
            addTransition(resolve, attachment.resolveMipLevel, attachment.resolveLayer, 1, false, true);
        }
    }

    // Each attachment waits for what earlier passes and copies wrote into it and read from it.
    imageBarriers.clear();
    VkPipelineStageFlags before = 0;
    VkPipelineStageFlags after = 0;
    for (std::size_t index = 0; index < pass.transitionCount; ++index) {
        const Transition& transition = pass.transitions[index];
        VkImageMemoryBarrier& barrier = imageBarriers.emplace_back(ImageLayouts::makeBarrier(transition.image, transition.range, transition.restLayout, transition.fromLayout, transition.attachmentLayout));
        barrier.dstAccessMask = transition.access;
        before |= ImageLayouts::getStages(transition.restLayout);
        after |= transition.stages;
    }

    vk.vkCmdPipelineBarrier(frames[frameIndex].graphics, before, after, 0, 0, nullptr, 0, nullptr, static_cast<std::uint32_t>(imageBarriers.size()), imageBarriers.data());
    beginRendering(target, desc.label);
}

// An attachment whose contents the pass discards leaves its resting layout as undefined, which spares the GPU keeping them. Only the mip level and the layers that the views of the pass draw into leave it, so the pass samples the others where they rest. A volume leaves it with every slice of the mip level, so it keeps its layout whatever the pass discards, since the slices that the pass does not draw keep their contents. A depth attachment that the pass resolves, or resolves into, is used in the stage of color attachments too, where Vulkan runs every resolve.
void Device::addTransition(const ImageRecord& record, int mipLevel, int layer, int views, bool keeps, bool resolvesDepth) {
    const bool depth = (record.aspects & VK_IMAGE_ASPECT_DEPTH_BIT) != 0;
    const bool volume = record.description.type == TextureType::Volume;
    const VkImageLayout attachmentLayout = depth ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    const VkPipelineStageFlags resolveStages = resolvesDepth ? ImageLayouts::kResolveStages : 0U;
    const VkAccessFlags resolveAccesses = resolvesDepth ? ImageLayouts::kResolveAccesses : 0U;
    pass.transitions[pass.transitionCount++] = {
        .image = record.image,
        .range = {.aspectMask = record.aspects, .baseMipLevel = static_cast<std::uint32_t>(mipLevel), .levelCount = 1, .baseArrayLayer = volume ? 0U : static_cast<std::uint32_t>(layer + record.layer), .layerCount = ImageLayouts::getBarrierLayers(record.description.type, static_cast<std::uint32_t>(views))},
        .attachmentLayout = attachmentLayout,
        .fromLayout = keeps || volume ? record.restLayout : VK_IMAGE_LAYOUT_UNDEFINED,
        .restLayout = record.restLayout,
        .stages = ImageLayouts::getStages(attachmentLayout) | resolveStages,
        .access = ImageLayouts::getAccess(attachmentLayout) | resolveAccesses,
    };
}

// The attachment of a pass of several views is an array view of a layer for each view.
VkImageView Device::getAttachmentView(ImageRecord& record, int mipLevel, int layer, int views) {
    const auto found = std::ranges::find_if(record.attachmentViews, [mipLevel, layer, views](const AttachmentView& view) { return view.mipLevel == mipLevel && view.layer == layer && view.views == views; });
    if (found != record.attachmentViews.end()) {
        return found->view;
    }

    record.attachmentViews.reserve(record.attachmentViews.size() + 1);
    const VkImageView view = makeLayerView(record.image, record.format, record.aspects, mipLevel, layer + record.layer, views);
    record.attachmentViews.push_back({.mipLevel = mipLevel, .layer = layer, .views = views, .view = view});
    return view;
}

// A pass is shaded by the map of density of the image it draws into, its first color attachment or else its depth, whose map covers every attachment of the pass. The map holds a layer for each layer of its image, and the view of the map takes the layers that the views of the pass draw.
VkImageView Device::findDensityView(const PassDesc& desc, int views) {
    const ColorAttachment* color = desc.colors.empty() ? nullptr : &desc.colors.front();
    const Image image = color != nullptr ? color->image : desc.depthStencil->image;
    const int layer = color != nullptr ? color->layer : desc.depthStencil->layer;
    ImageRecord& record = images.get(image.id);
    if (record.densityMap == VK_NULL_HANDLE) {
        return VK_NULL_HANDLE;
    }

    const auto found = std::ranges::find_if(record.densityViews, [layer, views](const AttachmentView& view) { return view.layer == layer && view.views == views; });
    if (found != record.densityViews.end()) {
        return found->view;
    }

    record.densityViews.reserve(record.densityViews.size() + 1);
    const VkImageView view = makeLayerView(record.densityMap, RenderPassCache::kDensityFormat, VK_IMAGE_ASPECT_COLOR_BIT, 0, layer + record.layer, views);
    record.densityViews.push_back({.mipLevel = 0, .layer = layer, .views = views, .view = view});
    return view;
}

VkImageView Device::makeLayerView(VkImage image, VkFormat format, VkImageAspectFlags aspects, int mipLevel, int layer, int views) {
    const VkImageViewType type = views == 1 ? VK_IMAGE_VIEW_TYPE_2D : VK_IMAGE_VIEW_TYPE_2D_ARRAY;
    const VkImageViewCreateInfo info{.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .pNext = nullptr, .flags = 0, .image = image, .viewType = type, .format = format, .components = {}, .subresourceRange = {.aspectMask = aspects, .baseMipLevel = static_cast<std::uint32_t>(mipLevel), .levelCount = 1, .baseArrayLayer = static_cast<std::uint32_t>(layer), .layerCount = static_cast<std::uint32_t>(views)}};
    VkImageView view = VK_NULL_HANDLE;
    Retired::Queue::Hold room = releases.hold();
    Context::check(vk.vkCreateImageView(context->getDevice(), &info, nullptr, &view), "make the view of an attachment");
    room.keep();
    return view;
}

std::uint32_t Device::getViewMask(int views) noexcept {
    return views == 1 ? 0U : (1U << static_cast<unsigned>(views)) - 1U;
}

void Device::beginRendering(const PassTarget& target, std::string_view label) {
    beginPassTime(label, false);
    const VkCommandBuffer commands = frames[frameIndex].graphics;
    const VkRect2D area{.offset = {0, 0}, .extent = target.extent};
    pass.extent = target.extent;
    pass.native = {.colorFormat = target.colorCount > 0 ? static_cast<std::uint32_t>(target.colors[0].format) : 0U, .depthFormat = target.hasDepth ? static_cast<std::uint32_t>(target.depth.format) : 0U, .samples = static_cast<int>(target.colorCount > 0 ? target.colors[0].samples : target.depth.samples)};

    if (dynamicRendering) {
        std::array<VkRenderingAttachmentInfo, kMaxColorTargets> colors{};
        for (std::uint32_t index = 0; index < target.colorCount; ++index) {
            const AttachmentTarget& color = target.colors[index];
            colors[index] = {.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .pNext = nullptr, .imageView = color.view, .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, .resolveMode = color.resolveMode, .resolveImageView = color.resolveView, .resolveImageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, .loadOp = color.load, .storeOp = color.store, .clearValue = color.clear};
        }

        // The depth resolves by its mode, and the stencil by none, since a pass resolves the depth of formats without stencil alone.
        const AttachmentTarget& depth = target.depth;
        const VkImageLayout depthResolveLayout = depth.resolveView != VK_NULL_HANDLE ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED;
        const VkRenderingAttachmentInfo depthInfo{.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .pNext = nullptr, .imageView = depth.view, .imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, .resolveMode = depth.resolveMode, .resolveImageView = depth.resolveView, .resolveImageLayout = depthResolveLayout, .loadOp = depth.load, .storeOp = depth.store, .clearValue = depth.clear};
        const VkRenderingAttachmentInfo stencilInfo{.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO, .pNext = nullptr, .imageView = depth.view, .imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, .resolveMode = VK_RESOLVE_MODE_NONE, .resolveImageView = VK_NULL_HANDLE, .resolveImageLayout = VK_IMAGE_LAYOUT_UNDEFINED, .loadOp = depth.stencilLoad, .storeOp = depth.stencilStore, .clearValue = depth.clear};
        const bool stencil = target.hasDepth && Conversions::hasStencil(depth.format);
        const VkRenderingFragmentDensityMapAttachmentInfoEXT densityInfo{.sType = VK_STRUCTURE_TYPE_RENDERING_FRAGMENT_DENSITY_MAP_ATTACHMENT_INFO_EXT, .pNext = nullptr, .imageView = target.densityMap, .imageLayout = VK_IMAGE_LAYOUT_FRAGMENT_DENSITY_MAP_OPTIMAL_EXT};
        const auto tile = static_cast<std::uint32_t>(capabilities.shadingRateTile);
        const VkRenderingFragmentShadingRateAttachmentInfoKHR shadingInfo{.sType = VK_STRUCTURE_TYPE_RENDERING_FRAGMENT_SHADING_RATE_ATTACHMENT_INFO_KHR, .pNext = nullptr, .imageView = target.shadingRates, .imageLayout = VK_IMAGE_LAYOUT_FRAGMENT_SHADING_RATE_ATTACHMENT_OPTIMAL_KHR, .shadingRateAttachmentTexelSize = {.width = tile, .height = tile}};

        // A device has the maps of density or the images of rates, so a pass brings one of them at most.
        const void* shading = nullptr;
        if (target.densityMap != VK_NULL_HANDLE) {
            shading = &densityInfo;
        } else if (target.shadingRates != VK_NULL_HANDLE) {
            shading = &shadingInfo;
        }

        const VkRenderingInfo info{.sType = VK_STRUCTURE_TYPE_RENDERING_INFO, .pNext = shading, .flags = 0, .renderArea = area, .layerCount = 1, .viewMask = target.viewMask, .colorAttachmentCount = target.colorCount, .pColorAttachments = colors.data(), .pDepthAttachment = target.hasDepth ? &depthInfo : nullptr, .pStencilAttachment = stencil ? &stencilInfo : nullptr};
        beginRenderingCommand(commands, &info);
        return;
    }

    // The attachments of a render pass come in the order of its creation: the colors, the images that resolve them, the depth and stencil image, the image that resolves its depth and the map of density.
    RenderPassCache::PassKey key{.colorCount = target.colorCount, .viewMask = target.viewMask, .densityMap = target.densityMap != VK_NULL_HANDLE};
    std::array<VkImageView, RenderPassCache::kMaxViews> views{};
    std::array<VkClearValue, RenderPassCache::kMaxViews> clears{};
    std::uint32_t count = 0;
    for (std::uint32_t index = 0; index < target.colorCount; ++index) {
        const AttachmentTarget& color = target.colors[index];
        key.colors[index] = {.format = color.format, .samples = color.samples, .load = color.load, .store = color.store};
        views[count] = color.view;
        clears[count++] = color.clear;
    }

    for (std::uint32_t index = 0; index < target.colorCount; ++index) {
        const AttachmentTarget& color = target.colors[index];
        if (color.resolveView != VK_NULL_HANDLE) {
            key.resolves[index] = color.resolveFormat;
            views[count++] = color.resolveView;
        }
    }

    if (target.hasDepth) {
        const AttachmentTarget& depth = target.depth;
        key.depth = {.format = depth.format, .samples = depth.samples, .load = depth.load, .store = depth.store, .stencilLoad = depth.stencilLoad, .stencilStore = depth.stencilStore};
        views[count] = depth.view;
        clears[count++] = depth.clear;
        if (depth.resolveView != VK_NULL_HANDLE) {
            key.depthResolve = depth.resolveFormat;
            key.depthResolveMode = depth.resolveMode;
            views[count++] = depth.resolveView;
        }
    }

    if (key.densityMap) {
        views[count] = target.densityMap;
        clears[count++] = {};
    }

    const VkRenderPass renderPass = renderPasses.getRenderPass(key);
    pass.native.target = Context::toHandle(renderPass);
    const VkFramebuffer framebuffer = renderPasses.getFramebuffer(renderPass, std::span(views.data(), count), target.extent);
    const VkRenderPassBeginInfo info{.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO, .pNext = nullptr, .renderPass = renderPass, .framebuffer = framebuffer, .renderArea = area, .clearValueCount = count, .pClearValues = clears.data()};
    vk.vkCmdBeginRenderPass(commands, &info, VK_SUBPASS_CONTENTS_INLINE);
}

// The attachments go back to their resting layouts, where later passes sample them and readbacks copy them.
// The rendering of a swapchain pass stays open until another pass, a debug group outside passes or the commit, so a swapchain pass that keeps it goes on in it.
void Device::endPass() {
    if (isLost()) {
        return;
    }

    rules.endPass();
    if (pass.skipped) {
        return;
    }

    const VkCommandBuffer commands = frames[frameIndex].graphics;
    if (pass.labeled) {
        vkCmdEndDebugUtilsLabelEXT(commands);
    }

    if (pass.swapchain) {
        swapchainRendering = true;
        return;
    }

    endRendering();

    imageBarriers.clear();
    VkPipelineStageFlags before = 0;
    VkPipelineStageFlags after = 0;
    for (std::size_t index = 0; index < pass.transitionCount; ++index) {
        const Transition& transition = pass.transitions[index];
        VkImageMemoryBarrier& barrier = imageBarriers.emplace_back(ImageLayouts::makeBarrier(transition.image, transition.range, transition.attachmentLayout, transition.attachmentLayout, transition.restLayout));
        barrier.srcAccessMask = transition.access & ImageLayouts::kWrites;
        before |= transition.stages;
        after |= ImageLayouts::getStages(transition.restLayout);
    }

    vk.vkCmdPipelineBarrier(commands, before, after, 0, 0, nullptr, 0, nullptr, static_cast<std::uint32_t>(imageBarriers.size()), imageBarriers.data());
}

// The first query of a set in a frame resets the queries of the slot, among the uploads that run before the passes.
void Device::beginOcclusionQuery(int index) {
    if (isLost()) {
        return;
    }

    // clang-format off
    const FrameRules::OcclusionQuery query = rules.beginOcclusionQuery(index, [this](QuerySet queries) {
        QuerySetRecord* record = querySets.find(queries.id);
        return record == nullptr ? nullptr : &record->results;
    });
    // clang-format on
    if (pass.skipped) {
        return;
    }

    const Frame& frame = frames[frameIndex];
    QuerySetRecord& record = querySets.get(query.queries.id);
    if (record.resetSerial != frame.serial) {
        vk.vkCmdResetQueryPool(frame.uploads, record.pool, record.getQuery(frameIndex, 0), static_cast<std::uint32_t>(record.results.getCount()));
        record.resetSerial = frame.serial;
    }

    openQuery = {.pool = record.pool, .index = record.getQuery(frameIndex, static_cast<std::uint32_t>(index))};
    vk.vkCmdBeginQuery(frame.graphics, openQuery.pool, openQuery.index, 0);
    record.results.run(frameIndex, index);
}

void Device::endOcclusionQuery() {
    if (isLost()) {
        return;
    }

    static_cast<void>(rules.endOcclusionQuery());
    if (!pass.skipped) {
        vk.vkCmdEndQuery(frames[frameIndex].graphics, openQuery.pool, openQuery.index);
    }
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
    return bundles.end(targets);
}

void Device::runBundle(Bundle bundle) {
    if (isLost()) {
        return;
    }

    const RecordedBundles::Bundle& recorded = bundles.get(bundle);
    rules.runBundle(recorded.targets, [this, &recorded] { RecordedBundles::replay(*this, recorded); });
}

void Device::endRendering() {
    const VkCommandBuffer commands = frames[frameIndex].graphics;
    if (dynamicRendering) {
        endRenderingCommand(commands);
    } else {
        vk.vkCmdEndRenderPass(commands);
    }

    endPassTime();
}

// The timestamps stand around the rendering of a pass, since a GPU that draws in tiles measures nothing useful inside it.
void Device::beginPassTime(std::string_view label, bool compute) {
    timedPass = passTimes.addPass(frameIndex, label, compute);
    if (timedPass) {
        const Frame& frame = frames[frameIndex];
        vk.vkCmdWriteTimestamp(frame.graphics, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, frame.timestamps, kFrameQueries + static_cast<std::uint32_t>(*timedPass * 2U));
    }
}

void Device::endPassTime() {
    if (const std::optional<std::size_t> timed = std::exchange(timedPass, std::nullopt)) {
        const Frame& frame = frames[frameIndex];
        vk.vkCmdWriteTimestamp(frame.graphics, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, frame.timestamps, kFrameQueries + static_cast<std::uint32_t>(*timed * 2U) + 1U);
    }
}

void Device::endSwapchainRendering() {
    if (swapchainRendering) {
        endRendering();
        swapchainRendering = false;
    }
}

void Device::applyViewport(const math::Rect2D& window) {
    if (isLost()) {
        return;
    }

    rules.applyRectangle(window);
    if (pass.skipped) {
        return;
    }

    const math::Rect2D pixels = getPassPixels(window);
    const VkViewport viewport{.x = pixels.x, .y = pixels.y + pixels.height, .width = pixels.width, .height = -pixels.height, .minDepth = 0.0F, .maxDepth = 1.0F};
    vk.vkCmdSetViewport(frames[frameIndex].graphics, 0, 1, &viewport);
}

// Vulkan takes a scissor inside the attachments with a positive origin, so the rectangle is rounded to pixels and clipped to them.
void Device::applyScissor(const math::Rect2D& window) {
    if (isLost()) {
        return;
    }

    rules.applyRectangle(window);
    if (pass.skipped) {
        return;
    }

    const math::Rect2D pixels = getPassPixels(window);
    const auto width = static_cast<long>(pass.extent.width);
    const auto height = static_cast<long>(pass.extent.height);
    const long left = std::clamp(std::lround(pixels.x), 0L, width);
    const long top = std::clamp(std::lround(pixels.y), 0L, height);
    const long right = std::clamp(std::lround(pixels.x + pixels.width), left, width);
    const long bottom = std::clamp(std::lround(pixels.y + pixels.height), top, height);
    const VkRect2D scissor{.offset = {static_cast<std::int32_t>(left), static_cast<std::int32_t>(top)}, .extent = {static_cast<std::uint32_t>(right - left), static_cast<std::uint32_t>(bottom - top)}};
    vk.vkCmdSetScissor(frames[frameIndex].graphics, 0, 1, &scissor);
}

// The renderer gives viewports and scissors in the pixels of the window, which the turned images of a swapchain pass hold turned.
math::Rect2D Device::getPassPixels(const math::Rect2D& window) const noexcept {
    const math::Vec2 size{static_cast<float>(pass.window.width), static_cast<float>(pass.window.height)};
    return pass.turns != 0 ? SurfaceTurn::turnPixels(window, size, pass.turns) : window;
}

void Device::applyPipeline(Pipeline pipeline) {
    if (isLost()) {
        return;
    }

    rules.requirePass();
    PipelineRecord* record = &pipelines.get(pipeline.id);
    PipelineRules::requireReady(record->progress);
    rules.applyPipeline(pipeline, record->description);
    if (bundles.record(pipeline)) {
        return;
    }

    if (pass.skipped) {
        return;
    }

    if (record->stored && record->stored->getDescription().swapchain && record->generation != swapchainTarget.generation) {
        rebuildPipeline(*record);
    }

    const VkPipeline chosen = pass.foveated ? getFoveatedPipeline(*record) : record->pipeline;
    if (bound.pipeline == record && bound.boundPipeline == chosen) {
        return;
    }

    ProgramRecord* program = programs.find(record->program);
    vk.vkCmdBindPipeline(frames[frameIndex].graphics, VK_PIPELINE_BIND_POINT_GRAPHICS, chosen);

    if (bound.layout != program->layout) {
        bound.resourcesDirty = true;
        bound.uniformsDirty = true;
    }

    if (bound.program == nullptr || !sharesUniforms(*bound.program, *program)) {
        bound.uniformMask = 0;
        bound.uniformSet = VK_NULL_HANDLE;
    }

    bound.vertexDirty = true;
    bound.indexDirty = true;
    bound.pipeline = record;
    bound.program = program;
    bound.boundPipeline = chosen;
    bound.layout = program->layout;
    bound.resourceLayout = program->resourceLayout;
}

void Device::applyBindings(const Bindings& bindings) {
    if (isLost()) {
        return;
    }

    rules.applyBindings(bindings, capabilities, [this](Buffer buffer) { return findBuffer(buffer); }, [this](Image image) { return findImage(image); }, [this](Sampler sampler) { return findSampler(sampler); });
    if (bundles.record(bindings)) {
        return;
    }

    if (pass.skipped) {
        return;
    }

    feedUniformBlocks(bindings);

    Bindings& current = bound.bindings;
    if (current.vertexBuffers != bindings.vertexBuffers || current.vertexOffsets != bindings.vertexOffsets) {
        bound.vertexDirty = true;
    }

    if (current.indexBuffer != bindings.indexBuffer || current.indexOffset != bindings.indexOffset) {
        bound.indexDirty = true;
    }

    if (current.storageBuffers != bindings.storageBuffers || current.textures != bindings.textures || current.samplers != bindings.samplers) {
        bound.resourcesDirty = true;
    }

    current = bindings;
    if (bound.program->slots.frameTextures != 0) {
        applyConversions();
    }
}

// A frame of video samples through the immutable sampler of its conversion, so a program whose frame slots hold such frames draws with a pipeline whose layout names those samplers, and other frames take the pipeline of the program again. The sets of a layout that changes are bound again for the next draw.
void Device::applyConversions() {
    const ProgramRecord& program = *bound.program;
    std::array<VkSampler, kMaxTextures> immutables{};
    bool converts = false;
    for (const SlotBinding& texture : program.textures) {
        const ImageRecord* image = texture.combined ? images.find(bound.bindings.textures[static_cast<std::size_t>(texture.slot)].id) : nullptr;
        if (image != nullptr && image->conversion.sampler != VK_NULL_HANDLE) {
            immutables[static_cast<std::size_t>(texture.slot)] = image->conversion.sampler;
            converts = true;
        }
    }

    VkPipeline chosen = pass.foveated ? getFoveatedPipeline(*bound.pipeline) : bound.pipeline->pipeline;
    VkPipelineLayout layout = program.layout;
    VkDescriptorSetLayout resourceLayout = program.resourceLayout;
    if (converts) {
        const ConvertedPipeline& converted = getConvertedPipeline(*bound.pipeline, program, immutables, pass.foveated);
        chosen = converted.pipeline;
        layout = converted.layout;
        resourceLayout = converted.resourceLayout;
    }

    if (chosen == bound.boundPipeline) {
        return;
    }

    vk.vkCmdBindPipeline(frames[frameIndex].graphics, VK_PIPELINE_BIND_POINT_GRAPHICS, chosen);
    bound.boundPipeline = chosen;
    if (layout != bound.layout) {
        bound.layout = layout;
        bound.resourceLayout = resourceLayout;
        bound.resourcesDirty = true;
        bound.uniformsDirty = true;
    }
}

// A block whose slot the bindings name a uniform buffer for reads the buffer from the offset, within the copy of the frame of a stream buffer, and the other blocks read what `applyUniforms` gives them.
void Device::feedUniformBlocks(const Bindings& bindings) {
    const ProgramRecord& program = *bound.program;
    for (std::size_t slot = 0; slot < kMaxBlocks; ++slot) {
        const int index = program.blockIndices[slot];
        const BufferRange& range = bindings.uniformBuffers[slot];
        if (index < 0 || !range.buffer.isValid()) {
            continue;
        }

        const BufferRecord& record = buffers.get(range.buffer.id);
        setUniformBlock(static_cast<std::size_t>(index), record.buffer, record.stride * record.current + range.offset);
    }
}

void Device::applyUniforms(int slot, std::span<const std::byte> data) {
    if (isLost()) {
        return;
    }

    rules.applyUniforms(slot, data.size());
    if (pass.skipped) {
        return;
    }

    const auto index = static_cast<std::size_t>(bound.program->blockIndices[static_cast<std::size_t>(slot)]);
    const UploadMemory::Arena::Allocation allocation = allocateUniform(index, bound.program->uniformBlocks[index].size);
    std::memcpy(allocation.data, data.data(), data.size());
}

// Each block names the buffer of the ring that holds its bytes, so the blocks applied before the ring moved to another buffer stay where they are.
UploadMemory::Arena::Allocation Device::allocateUniform(std::size_t index, std::size_t size) {
    const UploadMemory::Arena::Allocation allocation = uniforms.allocate(size, uniformAlignment);
    setUniformBlock(index, allocation.memory->buffer, allocation.offset);
    return allocation;
}

// A block that keeps its buffer and its offset leaves the uniform set of the draws bound as it is.
void Device::setUniformBlock(std::size_t index, VkBuffer buffer, VkDeviceSize offset) noexcept {
    const std::uint32_t bit = 1U << index;
    const auto dynamicOffset = static_cast<std::uint32_t>(offset);
    if ((bound.uniformMask & bit) != 0 && bound.uniformBuffers[index] == buffer && bound.uniformOffsets[index] == dynamicOffset) {
        return;
    }

    if (bound.uniformBuffers[index] != buffer) {
        bound.uniformBuffers[index] = buffer;
        bound.uniformSet = VK_NULL_HANDLE;
    }

    bound.uniformOffsets[index] = dynamicOffset;
    bound.uniformMask |= bit;
    bound.uniformsDirty = true;
}

void Device::applyStencilReference(std::uint8_t value) {
    if (isLost()) {
        return;
    }

    rules.applyPassState();
    if (pass.skipped) {
        return;
    }

    vk.vkCmdSetStencilReference(frames[frameIndex].graphics, VK_STENCIL_FACE_FRONT_AND_BACK, value);
}

void Device::applyBlendColor(math::Color value) {
    if (isLost()) {
        return;
    }

    rules.applyPassState();
    if (pass.skipped) {
        return;
    }

    const std::array<float, 4> constants{value.r, value.g, value.b, value.a};
    vk.vkCmdSetBlendConstants(frames[frameIndex].graphics, constants.data());
}

void Device::draw(int first, int count, int instances) {
    if (isLost()) {
        return;
    }

    rules.draw(first, count, instances);
    if (bundles.record(RecordedBundles::Draw{.first = first, .count = count, .instances = instances})) {
        return;
    }

    if (pass.skipped || count == 0 || instances == 0) {
        return;
    }

    const bool indexed = bound.pipeline->description.indexType != IndexType::None;
    bindDrawState(indexed);
    const VkCommandBuffer commands = frames[frameIndex].graphics;
    if (indexed) {
        vk.vkCmdDrawIndexed(commands, static_cast<std::uint32_t>(count), static_cast<std::uint32_t>(instances), static_cast<std::uint32_t>(first), 0, 0);
    } else {
        vk.vkCmdDraw(commands, static_cast<std::uint32_t>(count), static_cast<std::uint32_t>(instances), static_cast<std::uint32_t>(first), 0);
    }
}

// A count that the GPU wrote draws its records in one command, and so does a GPU with `multiDrawIndirect`, while another one draws each record through a command of its own.
void Device::drawIndirect(const IndirectDraws& indirect) {
    if (isLost()) {
        return;
    }

    const BufferRecord& arguments = buffers.get(indirect.arguments.id);
    const BufferRecord* count = indirect.countBuffer.isValid() ? &buffers.get(indirect.countBuffer.id) : nullptr;
    rules.drawIndirect(indirect, arguments.description, count != nullptr ? &count->description : nullptr, capabilities);
    if (bundles.record(indirect)) {
        return;
    }

    if (pass.skipped || indirect.count == 0) {
        return;
    }

    const bool indexed = bound.pipeline->description.indexType != IndexType::None;
    bindDrawState(indexed);
    const VkCommandBuffer commands = frames[frameIndex].graphics;
    const auto stride = static_cast<std::uint32_t>(BufferRules::getDrawStride(indirect, indexed));
    const auto drawCount = static_cast<std::uint32_t>(indirect.count);
    const VkDeviceSize offset = (arguments.stride * arguments.current) + indirect.offset;
    if (count != nullptr) {
        const VkDeviceSize countOffset = (count->stride * count->current) + indirect.countOffset;
        const PFN_vkCmdDrawIndirectCount command = indexed ? drawIndexedIndirectCountCommand : drawIndirectCountCommand;
        command(commands, arguments.buffer, offset, count->buffer, countOffset, drawCount, stride);
        return;
    }

    const PFN_vkCmdDrawIndirect command = indexed ? vk.vkCmdDrawIndexedIndirect : vk.vkCmdDrawIndirect;
    if (capabilities.multiDrawIndirect) {
        command(commands, arguments.buffer, offset, drawCount, stride);
        return;
    }

    for (std::uint32_t index = 0; index < drawCount; ++index) {
        command(commands, arguments.buffer, offset + (VkDeviceSize{index} * stride), 1, stride);
    }
}

// The vertex buffers, the index buffer, the resources and the uniforms that changed since the last draw bind before the next one.
void Device::bindDrawState(bool indexed) {
    if (bound.vertexDirty) {
        bindVertexBuffers();
    }

    if (bound.indexDirty && indexed) {
        bindIndexBuffer();
    }

    if (bound.resourcesDirty) {
        bindResources();
    }

    if (bound.uniformsDirty) {
        bindUniforms();
    }
}

void Device::resetDrawState() noexcept {
    bound.pipeline = nullptr;
    bound.program = nullptr;
    bound.boundPipeline = VK_NULL_HANDLE;
    bound.layout = VK_NULL_HANDLE;
    bound.resourceLayout = VK_NULL_HANDLE;
    bound.bindings = {};
    bound.vertexDirty = true;
    bound.indexDirty = true;
    bound.resourcesDirty = true;
    bound.uniformsDirty = true;
    bound.uniformSet = VK_NULL_HANDLE;
    bound.uniformMask = 0;
}

// Programs share the uniform blocks of a draw when they read blocks of the same sizes at the same bindings, the ranges that their descriptor sets give the blocks.
bool Device::sharesUniforms(const ProgramRecord& first, const ProgramRecord& second) noexcept {
    return first.uniformLayout == second.uniformLayout && first.uniformBlocks == second.uniformBlocks;
}

void Device::bindVertexBuffers() {
    const auto count = static_cast<std::uint32_t>(bound.pipeline->description.bufferCount);
    std::array<VkBuffer, kMaxVertexBuffers> handles{};
    std::array<VkDeviceSize, kMaxVertexBuffers> offsets{};
    for (std::uint32_t index = 0; index < count; ++index) {
        const BufferRecord& record = buffers.get(bound.bindings.vertexBuffers[index].id);
        handles[index] = record.buffer;
        offsets[index] = record.stride * record.current + static_cast<VkDeviceSize>(bound.bindings.vertexOffsets[index]);
    }

    if (count > 0) {
        vk.vkCmdBindVertexBuffers(frames[frameIndex].graphics, 0, count, handles.data(), offsets.data());
    }

    bound.vertexDirty = false;
}

void Device::bindIndexBuffer() {
    const BufferRecord& record = buffers.get(bound.bindings.indexBuffer.id);
    const VkDeviceSize offset = record.stride * record.current + static_cast<VkDeviceSize>(bound.bindings.indexOffset);
    vk.vkCmdBindIndexBuffer(frames[frameIndex].graphics, record.buffer, offset, Conversions::toIndexType(bound.pipeline->description.indexType));
    bound.indexDirty = false;
}

void Device::bindResources() {
    const ProgramRecord& program = *bound.program;
    bound.resourcesDirty = false;
    if (program.resourceLayout == VK_NULL_HANDLE) {
        return;
    }

    const VkDescriptorSet set = getResourceSet(program, bound.resourceLayout, bound.bindings.storageBuffers, bound.bindings.textures, bound.bindings.samplers, {});
    vk.vkCmdBindDescriptorSets(frames[frameIndex].graphics, VK_PIPELINE_BIND_POINT_GRAPHICS, bound.layout, program.resourceSet, 1, &set, 0, nullptr);
}

// A set of storage buffers, storage images, textures and samplers is written once for its choice of them, and later draws and dispatches find it in the cache. A storage buffer is never a stream, so it holds one copy, which the set reads whole, a storage image slot writes the view of its mip level, and a texture reads its image in the layout that the image rests in.
VkDescriptorSet Device::getResourceSet(const ProgramRecord& program, VkDescriptorSetLayout layout, const std::array<Buffer, kMaxStorageBuffers>& boundBuffers, const std::array<Image, kMaxTextures>& boundTextures, const std::array<Sampler, kMaxSamplers>& boundSamplers, std::span<const StorageImage> boundImages) {
    DescriptorCache::ResourceKey key{.layout = layout};
    for (const StorageBinding& storage : program.storageBuffers) {
        key.buffers[static_cast<std::size_t>(storage.slot)] = boundBuffers[static_cast<std::size_t>(storage.slot)].id;
    }

    for (const SlotBinding& texture : program.textures) {
        key.images[static_cast<std::size_t>(texture.slot)] = boundTextures[static_cast<std::size_t>(texture.slot)].id;
    }

    for (const SlotBinding& sampler : program.samplers) {
        key.samplers[static_cast<std::size_t>(sampler.slot)] = boundSamplers[static_cast<std::size_t>(sampler.slot)].id;
    }

    for (const SlotBinding& image : program.storageImages) {
        const StorageImage& storage = boundImages[static_cast<std::size_t>(image.slot)];
        key.storageImages[static_cast<std::size_t>(image.slot)] = storage.image.id;
        key.storageLevels[static_cast<std::size_t>(image.slot)] = storage.mipLevel;
    }

    if (const VkDescriptorSet found = descriptors.findResourceSet(key, nextSerial); found != VK_NULL_HANDLE) {
        return found;
    }

    descriptorImages.resize(program.textures.size() + program.samplers.size() + program.storageImages.size());
    descriptorBuffers.resize(program.storageBuffers.size());
    descriptorWrites.clear();
    for (std::size_t index = 0; index < program.storageBuffers.size(); ++index) {
        const StorageBinding& storage = program.storageBuffers[index];
        const BufferRecord& buffer = ObjectRules::requireBound(buffers.find(key.buffers[static_cast<std::size_t>(storage.slot)]));
        descriptorBuffers[index] = {.buffer = buffer.buffer, .offset = 0, .range = VK_WHOLE_SIZE};
        descriptorWrites.push_back({.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .pNext = nullptr, .dstSet = VK_NULL_HANDLE, .dstBinding = static_cast<std::uint32_t>(storage.binding), .dstArrayElement = 0, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, .pImageInfo = nullptr, .pBufferInfo = &descriptorBuffers[index], .pTexelBufferView = nullptr});
    }

    std::size_t next = 0;
    for (const SlotBinding& texture : program.textures) {
        const ImageRecord& image = ObjectRules::requireBound(images.find(key.images[static_cast<std::size_t>(texture.slot)]));
        const VkDescriptorType type = texture.combined ? VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
        descriptorImages[next] = {.sampler = texture.combined ? frameSampler : VK_NULL_HANDLE, .imageView = image.sampleView, .imageLayout = image.restLayout};
        descriptorWrites.push_back({.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .pNext = nullptr, .dstSet = VK_NULL_HANDLE, .dstBinding = texture.binding, .dstArrayElement = 0, .descriptorCount = 1, .descriptorType = type, .pImageInfo = &descriptorImages[next++], .pBufferInfo = nullptr, .pTexelBufferView = nullptr});
    }

    for (const SlotBinding& sampler : program.samplers) {
        const SamplerRecord& record = ObjectRules::requireBound(samplers.find(key.samplers[static_cast<std::size_t>(sampler.slot)]));
        descriptorImages[next] = {.sampler = record.sampler, .imageView = VK_NULL_HANDLE, .imageLayout = VK_IMAGE_LAYOUT_UNDEFINED};
        descriptorWrites.push_back({.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .pNext = nullptr, .dstSet = VK_NULL_HANDLE, .dstBinding = sampler.binding, .dstArrayElement = 0, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER, .pImageInfo = &descriptorImages[next++], .pBufferInfo = nullptr, .pTexelBufferView = nullptr});
    }

    for (const SlotBinding& storage : program.storageImages) {
        const auto slot = static_cast<std::size_t>(storage.slot);
        const ImageRecord& image = ObjectRules::requireBound(images.find(key.storageImages[slot]));
        descriptorImages[next] = {.sampler = VK_NULL_HANDLE, .imageView = image.storageViews[static_cast<std::size_t>(key.storageLevels[slot])], .imageLayout = VK_IMAGE_LAYOUT_GENERAL};
        descriptorWrites.push_back({.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .pNext = nullptr, .dstSet = VK_NULL_HANDLE, .dstBinding = storage.binding, .dstArrayElement = 0, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, .pImageInfo = &descriptorImages[next++], .pBufferInfo = nullptr, .pTexelBufferView = nullptr});
    }

    return descriptors.addResourceSet(key, descriptorWrites, nextSerial);
}

// Blocks that no draw of the frame applied read zeros rather than another frame's data.
void Device::bindUniforms() {
    const ProgramRecord& program = *bound.program;
    bound.uniformsDirty = false;

    if (program.uniformLayout == VK_NULL_HANDLE) {
        return;
    }

    for (std::size_t index = 0; index < program.uniformBlocks.size(); ++index) {
        if ((bound.uniformMask & (1U << index)) == 0) {
            const UploadMemory::Arena::Allocation allocation = allocateUniform(index, program.uniformBlocks[index].size);
            std::memset(allocation.data, 0, program.uniformBlocks[index].size);
        }
    }

    if (bound.uniformSet == VK_NULL_HANDLE) {
        bound.uniformSet = descriptors.getUniformSet(program.uniformLayout, program.uniformBlocks, std::span(bound.uniformBuffers).first(program.uniformBlocks.size()));
    }

    bound.uniformsDirty = false;
    vk.vkCmdBindDescriptorSets(frames[frameIndex].graphics, VK_PIPELINE_BIND_POINT_GRAPHICS, bound.layout, program.uniformSet, 1, &bound.uniformSet, static_cast<std::uint32_t>(program.uniformBlocks.size()), bound.uniformOffsets.data());
}

// A compute pass records outside rendering, so it ends the rendering that a swapchain pass left open, and its dispatches wait for every write before it, such as the copies, the passes and the dispatches of earlier compute passes.
void Device::beginComputePass(std::string_view label) {
    if (isLost()) {
        return;
    }

    rules.beginComputePass(label, capabilities);
    computePipeline = nullptr;
    computeProgram = nullptr;
    computeLabeled = false;
    if (!ensureFrame()) {
        return;
    }

    endSwapchainRendering();
    beginPassTime(label, true);
    if (labels && !label.empty()) {
        labelText.assign(label);
        const VkDebugUtilsLabelEXT named{.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_LABEL_EXT, .pNext = nullptr, .pLabelName = labelText.c_str(), .color = {}};
        vkCmdBeginDebugUtilsLabelEXT(frames[frameIndex].graphics, &named);
        computeLabeled = true;
    }
}

void Device::applyComputePipeline(Pipeline pipeline) {
    if (isLost()) {
        return;
    }

    const PipelineRecord& record = pipelines.get(pipeline.id);
    PipelineRules::requireReady(record.progress);
    rules.applyComputePipeline(pipeline, record.description);
    computePipeline = &record;
    computeProgram = &programs.get(record.program);
    vk.vkCmdBindPipeline(frames[frameIndex].graphics, VK_PIPELINE_BIND_POINT_COMPUTE, record.pipeline);
}

// Every uniform block of a compute program reads a uniform buffer of the bindings, from the offset within the copy of the frame of a stream buffer.
void Device::applyComputeBindings(const ComputeBindings& bindings) {
    if (isLost()) {
        return;
    }

    rules.applyComputeBindings(bindings, capabilities, [this](Buffer buffer) { return findBuffer(buffer); }, [this](Image image) { return findImage(image); }, [this](Sampler sampler) { return findSampler(sampler); });
    computeBindings = bindings;
    const ProgramRecord& program = *computeProgram;
    const VkCommandBuffer commands = frames[frameIndex].graphics;
    if (program.uniformLayout != VK_NULL_HANDLE) {
        std::array<VkBuffer, kMaxBlocks> blockBuffers{};
        std::array<std::uint32_t, kMaxBlocks> blockOffsets{};
        for (std::size_t slot = 0; slot < kMaxBlocks; ++slot) {
            const int index = program.blockIndices[slot];
            if (index >= 0) {
                const BufferRange& range = bindings.uniformBuffers[slot];
                const BufferRecord& record = buffers.get(range.buffer.id);
                blockBuffers[static_cast<std::size_t>(index)] = record.buffer;
                blockOffsets[static_cast<std::size_t>(index)] = static_cast<std::uint32_t>(record.stride * record.current + range.offset);
            }
        }

        const std::size_t blocks = program.uniformBlocks.size();
        const VkDescriptorSet set = descriptors.getUniformSet(program.uniformLayout, program.uniformBlocks, std::span(blockBuffers).first(blocks));
        vk.vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_COMPUTE, program.layout, program.uniformSet, 1, &set, static_cast<std::uint32_t>(blocks), blockOffsets.data());
    }

    if (program.resourceLayout != VK_NULL_HANDLE) {
        const VkDescriptorSet set = getResourceSet(program, program.resourceLayout, bindings.storageBuffers, bindings.textures, bindings.samplers, bindings.storageImages);
        vk.vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_COMPUTE, program.layout, program.resourceSet, 1, &set, 0, nullptr);
    }
}

void Device::dispatch(int x, int y, int z) {
    if (isLost()) {
        return;
    }

    rules.dispatch(x, y, z, capabilities);
    prepareDispatch({});
    vk.vkCmdDispatch(frames[frameIndex].graphics, static_cast<std::uint32_t>(x), static_cast<std::uint32_t>(y), static_cast<std::uint32_t>(z));
}

void Device::dispatchIndirect(Buffer buffer, std::size_t offset) {
    if (isLost()) {
        return;
    }

    BufferRecord& record = buffers.get(buffer.id);
    rules.dispatchIndirect(buffer, record.description, offset);
    prepareDispatch(record.access.read(Accesses::of(Accesses::Kind::Indirect)));
    vk.vkCmdDispatchIndirect(frames[frameIndex].graphics, record.buffer, record.stride * record.current + offset);
}

// A dispatch waits, in one barrier, for the writes before it of what it reads or writes and for the reads before it of what it writes, as the states of its buffers and of the mip levels of its storage images ask, so a dispatch that touches nothing that an earlier one wrote runs beside it. It keeps what it writes for the end of the pass.
void Device::prepareDispatch(AccessState::Barrier barrier) {
    const ProgramSlots::Description& program = computePipeline->description.program;
    // clang-format off
    BindingAccesses::forDispatch(computeBindings, program,
        [this, &barrier](Buffer buffer, Accesses access) {
            BufferRecord& record = buffers.get(buffer.id);
            if (record.description.update == BufferUpdate::Stream) {
                return;
            }

            barrier.merge(access.hasWrites() ? record.access.write(access) : record.access.read(access));
            if (access.hasWrites() && std::ranges::find(computeBuffers, buffer.id) == computeBuffers.end()) {
                computeBuffers.push_back(buffer.id);
            }
        },
        [this, &barrier](Image image, int mipLevel, Accesses access) { useImage(image, mipLevel, access, barrier); });
    // clang-format on
    recordBarrier(barrier);
}

// A view reaches the mip levels of its image from the first one of its range, and only the levels of storage images keep a state. A level that a dispatch writes waits for the end of the pass to become visible to what reads it after.
void Device::useImage(Image image, int mipLevel, Accesses access, AccessState::Barrier& barrier) {
    const ImageRules::Description& description = images.get(image.id).description;
    const std::uint64_t id = description.isView() ? description.viewed.id : image.id;
    ImageRecord& record = images.get(id);
    if (record.levels.empty()) {
        return;
    }

    const int first = mipLevel >= 0 ? mipLevel : description.baseMipLevel;
    const int count = mipLevel >= 0 ? 1 : description.mipLevels;
    for (int level = first; level < first + count; ++level) {
        AccessState& state = record.levels[static_cast<std::size_t>(level)];
        barrier.merge(access.hasWrites() ? state.write(access) : state.read(access));
        const bool kept = std::ranges::any_of(computeLevels, [id, level](const StoredLevel& stored) { return stored.image == id && stored.mipLevel == level; });
        if (access.hasWrites() && !kept) {
            computeLevels.push_back({.image = id, .mipLevel = level});
        }
    }
}

// The writes of the pass become visible to every read that the usages of what they wrote allow, since Vulkan places no barrier inside the passes that read them.
void Device::endComputePass() {
    if (isLost()) {
        return;
    }

    rules.endComputePass();
    const VkCommandBuffer commands = frames[frameIndex].graphics;
    if (std::exchange(computeLabeled, false)) {
        vkCmdEndDebugUtilsLabelEXT(commands);
    }

    endPassTime();

    AccessState::Barrier published;
    for (const std::uint64_t id : computeBuffers) {
        BufferRecord* record = buffers.find(id);
        if (record != nullptr) {
            published.merge(record->access.publish(Accesses::readsOf(record->description.usage)));
        }
    }

    for (const StoredLevel& level : computeLevels) {
        ImageRecord* record = images.find(level.image);
        if (record != nullptr) {
            published.merge(record->levels[static_cast<std::size_t>(level.mipLevel)].publish(Accesses::readsOfStorageImage()));
        }
    }

    recordBarrier(published);
    computeBuffers.clear();
    computeLevels.clear();
    computePipeline = nullptr;
    computeProgram = nullptr;
}

// One global barrier with the stages and accesses that the states ask for serves every buffer and mip level of a use, which costs the GPU no more than a barrier for each of them.
void Device::recordBarrier(const AccessState::Barrier& barrier) {
    if (barrier.isEmpty()) {
        return;
    }

    const VkMemoryBarrier memory{.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .pNext = nullptr, .srcAccessMask = Conversions::toAccessFlags(barrier.before) & ImageLayouts::kWrites, .dstAccessMask = Conversions::toAccessFlags(barrier.after)};
    vk.vkCmdPipelineBarrier(frames[frameIndex].graphics, Conversions::toStages(barrier.before), Conversions::toStages(barrier.after), 0, 1, &memory, 0, nullptr, 0, nullptr);
}

void Device::pushDebugGroup(std::string_view name) {
    if (isLost()) {
        return;
    }

    rules.pushDebugGroup(name);
    if (!labels || !ensureFrame()) {
        return;
    }

    if (!rules.isPassOpen()) {
        endSwapchainRendering();
    }

    labelText.assign(name);
    const VkDebugUtilsLabelEXT label{.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_LABEL_EXT, .pNext = nullptr, .pLabelName = labelText.c_str(), .color = {}};
    vkCmdBeginDebugUtilsLabelEXT(frames[frameIndex].graphics, &label);
}

void Device::popDebugGroup() {
    if (isLost()) {
        return;
    }

    rules.popDebugGroup();
    if (!labels || !frameOpen) {
        return;
    }

    if (!rules.isPassOpen()) {
        endSwapchainRendering();
    }

    vkCmdEndDebugUtilsLabelEXT(frames[frameIndex].graphics);
}

std::unique_ptr<gpu::Device::Readback> Device::readImage(Image image, int width, int height, ReadbackLayout layout) {
    if (isLost()) {
        return MappedReadback::lostImage();
    }

    const ImageRecord& record = images.get(image.id);
    rules.readImage(image, record.description);
    ImageRules::checkReadback(record.description, width, height);
    const PixelFormat format = record.description.format;
    auto copy = std::make_unique<Staging>(readbacks.start(ReadbackQueue::ImageSource{.image = record.image, .type = record.description.type, .layout = record.restLayout, .width = width, .height = height, .format = format}));
    return std::make_unique<MappedReadback>(std::move(copy), MappedReadback::Pixels{.format = format, .layout = layout, .width = width, .height = height});
}

// The copy goes to the queue after the frames that the device committed, so it reads what they left in the buffer.
std::unique_ptr<gpu::Device::Readback> Device::readBuffer(Buffer buffer, std::size_t offset, std::size_t size) {
    if (isLost()) {
        return MappedReadback::lostBuffer();
    }

    const BufferRecord& record = buffers.get(buffer.id);
    rules.readBuffer(buffer, record.description);
    BufferRules::checkRead(record.description, offset, size);
    auto copy = std::make_unique<Staging>(readbacks.start(ReadbackQueue::BufferSource{.buffer = record.buffer, .offset = offset, .size = size}));
    return std::make_unique<MappedReadback>(std::move(copy), size);
}

// RenderDoc names a Vulkan device by the dispatch table of its instance.
void* Device::getRenderDocDevice() const noexcept {
    return *reinterpret_cast<void**>(instance->getHandle());
}

gpu::Device::CaptureSupport Device::getCaptureSupport() const {
    return capture.getSupport();
}

// The window tells the range of every swapchain, since the swapchains beyond it take its color format.
gpu::Device::DynamicRange Device::getDynamicRange() const {
    const std::unique_ptr<Swapchain>& window = chains.front()->swapchain;
    if (window && window->getColorSpace() == VK_COLOR_SPACE_EXTENDED_SRGB_NONLINEAR_EXT) {
        return {.extended = true};
    }

    if (!extendedRange) {
        return {};
    }

    if (!instance->hasSwapchainColorSpaces()) {
        return {.missing = "The Vulkan loader of this system offers no color space of swapchains beyond standard sRGB, so the windows of the Vulkan device show standard range."};
    }

    return {.missing = "The Vulkan driver offers the window no swapchain of half floats in the extended sRGB color space, so it shows standard range."};
}

// A swapchain of extended sRGB holds the colors of Display P3 below 0 and above 1, so a device of extended range shows them through the window of either space that the window took.
gpu::Device::Gamut Device::getGamut() const {
    if (!displayP3) {
        return {};
    }

    const std::unique_ptr<Swapchain>& window = chains.front()->swapchain;
    const VkColorSpaceKHR shown = window ? window->getColorSpace() : colorSpace;
    if (shown == VK_COLOR_SPACE_EXTENDED_SRGB_NONLINEAR_EXT || shown == VK_COLOR_SPACE_DISPLAY_P3_NONLINEAR_EXT) {
        return {.displayP3 = true};
    }

    if (!instance->hasSwapchainColorSpaces()) {
        return {.missing = "The Vulkan loader of this system offers no color space of swapchains beyond standard sRGB, so the windows of the Vulkan device show the colors of sRGB."};
    }

    if (extendedRange) {
        return {.missing = "The Vulkan driver offers the window no swapchain of extended range, whose extended sRGB holds the colors of Display P3, so it shows the colors of sRGB."};
    }

    return {.missing = "The Vulkan driver offers the window no swapchain in the color space of Display P3, so it shows the colors of sRGB."};
}

// The color space that the swapchains ask for, which needs the extension of the color spaces of swapchains beyond standard sRGB.
VkColorSpaceKHR Device::chooseColorSpace() const noexcept {
    if (!instance->hasSwapchainColorSpaces()) {
        return VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
    }

    if (extendedRange) {
        return VK_COLOR_SPACE_EXTENDED_SRGB_NONLINEAR_EXT;
    }

    return displayP3 ? VK_COLOR_SPACE_DISPLAY_P3_NONLINEAR_EXT : VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
}

void Device::beginCapture(const std::filesystem::path& path) {
    capture.begin(rules, path);
}

std::filesystem::path Device::endCapture() {
    return capture.end(rules);
}

} // namespace haylen::gpu::vulkan
