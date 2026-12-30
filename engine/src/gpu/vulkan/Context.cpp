#include "gpu/vulkan/Context.hpp"

#include <algorithm>
#include <bit>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/DriverIssues.hpp"
#include "gpu/GpuWait.hpp"
#include "gpu/vulkan/Conversions.hpp"
#include "gpu/vulkan/HardwareBuffers.hpp"
#include "gpu/vulkan/Instance.hpp"
#include "gpu/vulkan/RequestedFeatures.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Log.hpp"

namespace haylen::gpu::vulkan {

Context::Context(const Instance& owner, VkSurfaceKHR surface, DeviceOptions::Adapter preference, DeviceRequestList& requests) : instance(owner.getHandle()) {
    const Candidate best = choose(surface, preference, requests);
    physicalDevice = best.device;
    queueFamily = best.queueFamily;
    vkGetPhysicalDeviceProperties(physicalDevice, &properties);
    apiVersion = std::min(properties.apiVersion, owner.getApiVersion());

    const DriverIssues::Driver driver{.api = gpu::Api::Vulkan, .renderer = properties.deviceName, .versionNumber = properties.driverVersion};
    const std::optional<std::string_view> unnamed = DriverIssues::find(driver, DriverIssues::Issue::NoObjectNames);
    if (owner.hasDebugUtils() && unnamed) {
        core::Log::info("The Vulkan device works around its driver. {}", *unnamed);
    }

    namesObjects = owner.hasDebugUtils() && !unnamed;

    createDevice(requests);
    createAllocator();
}

Context::~Context() {
    vmaDestroyAllocator(allocator);
    functions.vkDestroyDevice(device, nullptr);
}

// The owner of a request that makes the objects of Vulkan names its GPU, which must still draw and present, and otherwise the device rates every GPU.
Context::Candidate Context::choose(VkSurfaceKHR surface, DeviceOptions::Adapter preference, DeviceRequestList& requests) const {
    const DeviceRequest::Vulkan* creator = requests.findVulkanCreator();
    if (creator != nullptr && creator->getPhysicalDevice) {
        const auto named = static_cast<VkPhysicalDevice>(creator->getPhysicalDevice(instance));
        const Candidate rated = rate(named, surface, preference);
        if (rated.score < 0) {
            throw std::runtime_error(rated.avoided.empty() ? "The GPU that makes the Vulkan device does not run Vulkan 1.1 or present to the window." : std::string(rated.avoided));
        }

        return rated;
    }

    std::uint32_t count = 0;
    vkEnumeratePhysicalDevices(instance, &count, nullptr);
    std::vector<VkPhysicalDevice> devices(count);
    vkEnumeratePhysicalDevices(instance, &count, devices.data());

    Candidate best;
    std::string_view avoided;
    for (VkPhysicalDevice candidate : devices) {
        const Candidate rated = rate(candidate, surface, preference);
        avoided = rated.avoided.empty() ? avoided : rated.avoided;

        if (rated.score > best.score) {
            best = rated;
        }
    }

    if (best.score < 0 && !avoided.empty()) {
        throw std::runtime_error(std::string(avoided));
    }

    if (best.score < 0) {
        throw std::runtime_error(surface == VK_NULL_HANDLE ? "No GPU of this machine runs Vulkan 1.1." : "No GPU of this machine runs Vulkan 1.1 and presents to the window.");
    }

    return best;
}

// A GPU needs Vulkan 1.1, a driver without a known issue that rules Vulkan out and a queue that draws, and presents to the surface when there is one.
Context::Candidate Context::rate(VkPhysicalDevice candidate, VkSurfaceKHR surface, DeviceOptions::Adapter preference) {
    VkPhysicalDeviceProperties described{};
    vkGetPhysicalDeviceProperties(candidate, &described);
    if (described.apiVersion < VK_API_VERSION_1_1) {
        return {};
    }

    const DriverIssues::Driver driver{.api = gpu::Api::Vulkan, .renderer = described.deviceName, .versionNumber = described.driverVersion};
    if (const std::optional<std::string_view> reason = DriverIssues::find(driver, DriverIssues::Issue::AvoidApi)) {
        return {.avoided = *reason};
    }

    std::uint32_t count = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(candidate, &count, nullptr);
    std::vector<VkQueueFamilyProperties> families(count);
    vkGetPhysicalDeviceQueueFamilyProperties(candidate, &count, families.data());
    // Vulkan guarantees a queue family with graphics and compute on every GPU with graphics, so the passes and the compute passes of a frame share one queue.
    const VkQueueFlags needed = VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT;
    for (std::uint32_t family = 0; family < count; ++family) {
        if ((families[family].queueFlags & needed) != needed) {
            continue;
        }

        VkBool32 presents = VK_TRUE;
        if (surface != VK_NULL_HANDLE && vkGetPhysicalDeviceSurfaceSupportKHR(candidate, family, surface, &presents) != VK_SUCCESS) {
            presents = VK_FALSE;
        }

        if (presents == VK_FALSE) {
            continue;
        }

        return {.device = candidate, .queueFamily = family, .score = score(described.deviceType, preference)};
    }

    return {};
}

// Discrete GPUs come first, then integrated, virtual and software ones, while a preference for low power puts integrated GPUs first and one for software puts the rasterizers that run on the CPU first.
int Context::score(VkPhysicalDeviceType type, DeviceOptions::Adapter preference) noexcept {
    const bool lowPower = preference == DeviceOptions::Adapter::LowPower;
    switch (type) {
    case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:
        return lowPower ? 3 : 4;
    case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:
        return lowPower ? 4 : 3;
    case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:
        return 2;
    case VK_PHYSICAL_DEVICE_TYPE_CPU:
        return preference == DeviceOptions::Adapter::Software ? 5 : 1;
    default:
        return 0;
    }
}

void Context::readMaxBufferSize() {
    VkPhysicalDeviceMaintenance3Properties allocations{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_3_PROPERTIES, .pNext = nullptr, .maxPerSetDescriptors = 0, .maxMemoryAllocationSize = 0};
    VkPhysicalDeviceMaintenance4Properties buffers{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MAINTENANCE_4_PROPERTIES, .pNext = nullptr, .maxBufferSize = 0};
    const bool named = apiVersion >= VK_API_VERSION_1_3;
    if (named) {
        allocations.pNext = &buffers;
    }

    VkPhysicalDeviceProperties2 described{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &allocations, .properties = {}};
    vkGetPhysicalDeviceProperties2(physicalDevice, &described);
    maxBufferSize = named ? std::min(allocations.maxMemoryAllocationSize, buffers.maxBufferSize) : allocations.maxMemoryAllocationSize;
}

void Context::createDevice(DeviceRequestList& requests) {
    std::uint32_t count = 0;
    vkEnumerateDeviceExtensionProperties(physicalDevice, nullptr, &count, nullptr);
    std::vector<VkExtensionProperties> available(count);
    vkEnumerateDeviceExtensionProperties(physicalDevice, nullptr, &count, available.data());
    // clang-format off
    const auto has = [&](const char* name) {
        return std::ranges::any_of(available, [name](const VkExtensionProperties& extension) { return std::strcmp(extension.extensionName, name) == 0; });
    };
    // clang-format on

    std::vector<const char*> extensions;
    swapchain = has(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    if (swapchain) {
        extensions.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    }

    // The subgroups of Vulkan 1.1 serve the programs that require them where the fragment stage runs every kind of function that the shader language offers.
    VkPhysicalDeviceSubgroupProperties subgroupProperties{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_PROPERTIES, .pNext = nullptr, .subgroupSize = 0, .supportedStages = 0, .supportedOperations = 0, .quadOperationsInAllStages = VK_FALSE};
    VkPhysicalDeviceProperties2 subgroupDescription{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &subgroupProperties, .properties = {}};
    vkGetPhysicalDeviceProperties2(physicalDevice, &subgroupDescription);
    const VkSubgroupFeatureFlags operations = VK_SUBGROUP_FEATURE_BASIC_BIT | VK_SUBGROUP_FEATURE_VOTE_BIT | VK_SUBGROUP_FEATURE_ARITHMETIC_BIT | VK_SUBGROUP_FEATURE_BALLOT_BIT | VK_SUBGROUP_FEATURE_SHUFFLE_BIT;
    const bool fragment = (subgroupProperties.supportedStages & VK_SHADER_STAGE_FRAGMENT_BIT) != 0;
    subgroups = fragment && (subgroupProperties.supportedOperations & operations) == operations;

    readMaxBufferSize();

    // The resolves of depth and the second version of render passes that they need are part of Vulkan 1.2, and extensions before it.
    const bool before12 = apiVersion < VK_API_VERSION_1_2;
    const bool resolveExtensions = before12 && has(VK_KHR_DEPTH_STENCIL_RESOLVE_EXTENSION_NAME) && has(VK_KHR_CREATE_RENDERPASS_2_EXTENSION_NAME);
    if (resolveExtensions) {
        extensions.push_back(VK_KHR_CREATE_RENDERPASS_2_EXTENSION_NAME);
        extensions.push_back(VK_KHR_DEPTH_STENCIL_RESOLVE_EXTENSION_NAME);
    }

    const bool canResolveDepth = !before12 || resolveExtensions;
    if (canResolveDepth) {
        VkPhysicalDeviceDepthStencilResolveProperties resolveProperties{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEPTH_STENCIL_RESOLVE_PROPERTIES, .pNext = nullptr, .supportedDepthResolveModes = 0, .supportedStencilResolveModes = 0, .independentResolveNone = VK_FALSE, .independentResolve = VK_FALSE};
        VkPhysicalDeviceProperties2 described{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &resolveProperties, .properties = {}};
        vkGetPhysicalDeviceProperties2(physicalDevice, &described);
        depthResolveModes = resolveProperties.supportedDepthResolveModes;
    }

    // Dynamic rendering is part of Vulkan 1.3, and before it an extension that needs the resolve of depth.
    const bool renderingExtension = apiVersion < VK_API_VERSION_1_3 && canResolveDepth && has(VK_KHR_DYNAMIC_RENDERING_EXTENSION_NAME);
    if (renderingExtension) {
        extensions.push_back(VK_KHR_DYNAMIC_RENDERING_EXTENSION_NAME);
    }

    // The display timing of a swapchain tells when the display showed each present on the monotonic clock, which is the steady clock of the engine on Linux and Android alone.
#if defined(__linux__)
    displayTiming = swapchain && has(VK_GOOGLE_DISPLAY_TIMING_EXTENSION_NAME);
    if (displayTiming) {
        extensions.push_back(VK_GOOGLE_DISPLAY_TIMING_EXTENSION_NAME);
    }
#endif

    memoryBudget = has(VK_EXT_MEMORY_BUDGET_EXTENSION_NAME);
    if (memoryBudget) {
        extensions.push_back(VK_EXT_MEMORY_BUDGET_EXTENSION_NAME);
    }

    const bool feedbackExtension = apiVersion < VK_API_VERSION_1_3 && has(VK_EXT_PIPELINE_CREATION_FEEDBACK_EXTENSION_NAME);
    pipelineFeedback = apiVersion >= VK_API_VERSION_1_3 || feedbackExtension;
    if (feedbackExtension) {
        extensions.push_back(VK_EXT_PIPELINE_CREATION_FEEDBACK_EXTENSION_NAME);
    }

    // The HDR profile of ASTC is part of Vulkan 1.3, and before it an extension.
    const bool astcHdrExtension = apiVersion < VK_API_VERSION_1_3 && has(VK_EXT_TEXTURE_COMPRESSION_ASTC_HDR_EXTENSION_NAME);
    const bool canAstcHdr = apiVersion >= VK_API_VERSION_1_3 || astcHdrExtension;

    // A driver that runs Vulkan over another API names the parts of Vulkan it lacks through this extension, which it then requires.
    if (has("VK_KHR_portability_subset")) {
        extensions.push_back("VK_KHR_portability_subset");
    }

    // The frames that present with the transactions of the window and the video frames of producers live in buffers of the platform, which every extension that draws into them, imports them and hands over their fences brings together.
    const std::span<const char* const> bufferExtensions = HardwareBuffers::getExtensions();
    const bool bufferExtensionsPresent = !bufferExtensions.empty() && std::ranges::all_of(bufferExtensions, has);

    // A present that carries an id lets the device wait until the display shows it, which both extensions bring together.
    const bool presentWaitExtensions = swapchain && has(VK_KHR_PRESENT_ID_EXTENSION_NAME) && has(VK_KHR_PRESENT_WAIT_EXTENSION_NAME);

    // The maps of the density of fragments shade the images of the eyes that an XR runtime foveates, whose maps are images of two channels of eight bits.
    const bool densityMapExtension = has(VK_EXT_FRAGMENT_DENSITY_MAP_EXTENSION_NAME) && hasFormatFeatures(VK_FORMAT_R8G8_UNORM, VK_FORMAT_FEATURE_FRAGMENT_DENSITY_MAP_BIT_EXT);

    // The draws whose count the GPU writes are a feature of Vulkan 1.2, and before it an extension without a feature of its own.
    const bool core12 = apiVersion >= VK_API_VERSION_1_2;

    // A Vulkan device shades by maps of density or by images of shading rates and never by both, so the device that an XR runtime creates takes the maps, which foveate the images of its eyes, and every other device the rates.
    const bool foveates = requests.findVulkanCreator() != nullptr;
    const bool shadingRateExtension = !foveates && core12 && has(VK_KHR_FRAGMENT_SHADING_RATE_EXTENSION_NAME) && hasFormatFeatures(VK_FORMAT_R8_UINT, VK_FORMAT_FEATURE_FRAGMENT_SHADING_RATE_ATTACHMENT_BIT_KHR | VK_FORMAT_FEATURE_TRANSFER_DST_BIT);
    const bool drawCountExtension = !core12 && has(VK_KHR_DRAW_INDIRECT_COUNT_EXTENSION_NAME);
    VkPhysicalDeviceVulkan12Features vulkan12Features{};
    vulkan12Features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;

    VkPhysicalDeviceTextureCompressionASTCHDRFeatures astcHdrFeatures{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TEXTURE_COMPRESSION_ASTC_HDR_FEATURES, .pNext = nullptr, .textureCompressionASTC_HDR = VK_FALSE};
    VkPhysicalDevicePresentWaitFeaturesKHR presentWaitFeatures{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_WAIT_FEATURES_KHR, .pNext = nullptr, .presentWait = VK_FALSE};
    VkPhysicalDevicePresentIdFeaturesKHR presentIdFeatures{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_ID_FEATURES_KHR, .pNext = &presentWaitFeatures, .presentId = VK_FALSE};
    VkPhysicalDeviceDynamicRenderingFeatures renderingFeatures{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES, .pNext = nullptr, .dynamicRendering = VK_FALSE};
    VkPhysicalDeviceMultiviewFeatures multiviewFeatures{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MULTIVIEW_FEATURES, .pNext = nullptr, .multiview = VK_FALSE, .multiviewGeometryShader = VK_FALSE, .multiviewTessellationShader = VK_FALSE};
    VkPhysicalDeviceFragmentDensityMapFeaturesEXT densityMapFeatures{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_DENSITY_MAP_FEATURES_EXT, .pNext = nullptr, .fragmentDensityMap = VK_FALSE, .fragmentDensityMapDynamic = VK_FALSE, .fragmentDensityMapNonSubsampledImages = VK_FALSE};
    VkPhysicalDeviceFragmentShadingRateFeaturesKHR shadingRateFeatures{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_FEATURES_KHR, .pNext = nullptr, .pipelineFragmentShadingRate = VK_FALSE, .primitiveFragmentShadingRate = VK_FALSE, .attachmentFragmentShadingRate = VK_FALSE};
    VkPhysicalDeviceSamplerYcbcrConversionFeatures ycbcrFeatures{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SAMPLER_YCBCR_CONVERSION_FEATURES, .pNext = nullptr, .samplerYcbcrConversion = VK_FALSE};
    VkPhysicalDeviceFeatures2 supported{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &multiviewFeatures, .features = {}};
    const bool canRender = apiVersion >= VK_API_VERSION_1_3 || renderingExtension;
    multiviewFeatures.pNext = &ycbcrFeatures;
    void** supportedTail = &ycbcrFeatures.pNext;
    if (canRender) {
        *supportedTail = &renderingFeatures;
        supportedTail = &renderingFeatures.pNext;
    }

    if (canAstcHdr) {
        *supportedTail = &astcHdrFeatures;
        supportedTail = &astcHdrFeatures.pNext;
    }

    if (densityMapExtension) {
        *supportedTail = &densityMapFeatures;
        supportedTail = &densityMapFeatures.pNext;
    }

    if (shadingRateExtension) {
        *supportedTail = &shadingRateFeatures;
        supportedTail = &shadingRateFeatures.pNext;
    }

    if (core12) {
        *supportedTail = &vulkan12Features;
        supportedTail = &vulkan12Features.pNext;
    }

    if (presentWaitExtensions) {
        *supportedTail = &presentIdFeatures;
    }

    vkGetPhysicalDeviceFeatures2(physicalDevice, &supported);
    dynamicRendering = canRender && renderingFeatures.dynamicRendering == VK_TRUE;
    if (canRender && !dynamicRendering && renderingExtension) {
        std::erase_if(extensions, [](const char* name) { return std::strcmp(name, VK_KHR_DYNAMIC_RENDERING_EXTENSION_NAME) == 0; });
    }

    // The passes of several views of Vulkan 1.1 draw every view of a draw at once where the GPU has them.
    multiview = multiviewFeatures.multiview == VK_TRUE;

    // The frames of video in planes of YCbCr convert into colors as programs sample them through the conversions of Vulkan 1.1, where the GPU has them.
    ycbcrConversions = ycbcrFeatures.samplerYcbcrConversion == VK_TRUE;

    // Only the passes of dynamic rendering take the image of their rates, and a GPU whose drivers have the extension has dynamic rendering too.
    const bool shadesByRates = shadingRateExtension && dynamicRendering && shadingRateFeatures.attachmentFragmentShadingRate == VK_TRUE;
    shadingRateTile = shadesByRates ? readShadingRateTile() : 0;
    if (shadingRateTile > 0) {
        extensions.push_back(VK_KHR_FRAGMENT_SHADING_RATE_EXTENSION_NAME);
    }

    // A pass that a map shades draws into the images of the runtime and into the images of the device, which are no subsampled images, so the device takes the maps only with those.
    densityMaps = shadingRateTile == 0 && densityMapExtension && densityMapFeatures.fragmentDensityMap == VK_TRUE && densityMapFeatures.fragmentDensityMapNonSubsampledImages == VK_TRUE;
    if (densityMaps) {
        extensions.push_back(VK_EXT_FRAGMENT_DENSITY_MAP_EXTENSION_NAME);
    }
    drawIndirectCount = drawCountExtension || (core12 && vulkan12Features.drawIndirectCount == VK_TRUE);
    if (drawCountExtension) {
        extensions.push_back(VK_KHR_DRAW_INDIRECT_COUNT_EXTENSION_NAME);
    }

    astcHdr = canAstcHdr && astcHdrFeatures.textureCompressionASTC_HDR == VK_TRUE;
    if (astcHdr && astcHdrExtension) {
        extensions.push_back(VK_EXT_TEXTURE_COMPRESSION_ASTC_HDR_EXTENSION_NAME);
    }

    // The GPU takes the buffers of the platform only where it also waits for the fences that their producers hand over with them.
    const bool timelines = core12 && vulkan12Features.timelineSemaphore == VK_TRUE;
    hardwareBuffers = bufferExtensionsPresent && HardwareBuffers::importsFences(physicalDevice, timelines);
    if (hardwareBuffers) {
        extensions.insert(extensions.end(), bufferExtensions.begin(), bufferExtensions.end());
    }

    presentWait = presentWaitExtensions && presentIdFeatures.presentId == VK_TRUE && presentWaitFeatures.presentWait == VK_TRUE;
    if (presentWait) {
        extensions.push_back(VK_KHR_PRESENT_ID_EXTENSION_NAME);
        extensions.push_back(VK_KHR_PRESENT_WAIT_EXTENSION_NAME);
    }

    // The block compressed formats of each family sample only on a device made with its feature, and so do cube arrays.
    enabledFeatures.samplerAnisotropy = supported.features.samplerAnisotropy;
    enabledFeatures.imageCubeArray = supported.features.imageCubeArray;
    enabledFeatures.independentBlend = supported.features.independentBlend;
    enabledFeatures.textureCompressionBC = supported.features.textureCompressionBC;
    enabledFeatures.textureCompressionETC2 = supported.features.textureCompressionETC2;
    enabledFeatures.textureCompressionASTC_LDR = supported.features.textureCompressionASTC_LDR;
    enabledFeatures.multiDrawIndirect = supported.features.multiDrawIndirect;
    enabledFeatures.drawIndirectFirstInstance = supported.features.drawIndirectFirstInstance;
    VkPhysicalDeviceVulkan12Features enabledVulkan12{};
    enabledVulkan12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
    enabledVulkan12.drawIndirectCount = drawIndirectCount ? VK_TRUE : VK_FALSE;
    enabledVulkan12.timelineSemaphore = hardwareBuffers && timelines ? VK_TRUE : VK_FALSE;
    VkPhysicalDeviceTextureCompressionASTCHDRFeatures enabledAstcHdr{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TEXTURE_COMPRESSION_ASTC_HDR_FEATURES, .pNext = nullptr, .textureCompressionASTC_HDR = VK_TRUE};
    VkPhysicalDevicePresentWaitFeaturesKHR enabledPresentWait{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_WAIT_FEATURES_KHR, .pNext = nullptr, .presentWait = VK_TRUE};
    VkPhysicalDevicePresentIdFeaturesKHR enabledPresentId{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_ID_FEATURES_KHR, .pNext = &enabledPresentWait, .presentId = VK_TRUE};
    VkPhysicalDeviceDynamicRenderingFeatures enabledRendering{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES, .pNext = nullptr, .dynamicRendering = VK_TRUE};
    VkPhysicalDeviceMultiviewFeatures enabledMultiview{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MULTIVIEW_FEATURES, .pNext = nullptr, .multiview = VK_TRUE, .multiviewGeometryShader = VK_FALSE, .multiviewTessellationShader = VK_FALSE};
    VkPhysicalDeviceFragmentDensityMapFeaturesEXT enabledDensityMaps{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_DENSITY_MAP_FEATURES_EXT, .pNext = nullptr, .fragmentDensityMap = VK_TRUE, .fragmentDensityMapDynamic = VK_FALSE, .fragmentDensityMapNonSubsampledImages = VK_TRUE};
    VkPhysicalDeviceFragmentShadingRateFeaturesKHR enabledShadingRate{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_FEATURES_KHR, .pNext = nullptr, .pipelineFragmentShadingRate = VK_FALSE, .primitiveFragmentShadingRate = VK_FALSE, .attachmentFragmentShadingRate = VK_TRUE};
    VkPhysicalDeviceSamplerYcbcrConversionFeatures enabledYcbcr{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SAMPLER_YCBCR_CONVERSION_FEATURES, .pNext = nullptr, .samplerYcbcrConversion = VK_TRUE};
    VkPhysicalDeviceFeatures2 enabled{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = nullptr, .features = enabledFeatures};
    void** enabledTail = &enabled.pNext;
    if (ycbcrConversions) {
        *enabledTail = &enabledYcbcr;
        enabledTail = &enabledYcbcr.pNext;
    }

    if (multiview) {
        *enabledTail = &enabledMultiview;
        enabledTail = &enabledMultiview.pNext;
    }

    if (dynamicRendering) {
        *enabledTail = &enabledRendering;
        enabledTail = &enabledRendering.pNext;
    }

    if (densityMaps) {
        *enabledTail = &enabledDensityMaps;
        enabledTail = &enabledDensityMaps.pNext;
    }

    if (shadingRateTile > 0) {
        *enabledTail = &enabledShadingRate;
        enabledTail = &enabledShadingRate.pNext;
    }

    if (core12 && (drawIndirectCount || enabledVulkan12.timelineSemaphore == VK_TRUE)) {
        *enabledTail = &enabledVulkan12;
        enabledTail = &enabledVulkan12.pNext;
    }

    if (astcHdr) {
        *enabledTail = &enabledAstcHdr;
        enabledTail = &enabledAstcHdr.pNext;
    }

    if (presentWait) {
        *enabledTail = &enabledPresentId;
    }

    addRequestedExtensions(requests, available, extensions);
    RequestedFeatures requested(physicalDevice, requests);
    requested.apply(enabled);

    const float priority = 1.0F;
    const VkDeviceQueueCreateInfo queueInfo{.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .pNext = nullptr, .flags = 0, .queueFamilyIndex = queueFamily, .queueCount = 1, .pQueuePriorities = &priority};
    const VkDeviceCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .pNext = &enabled,
        .flags = 0,
        .queueCreateInfoCount = 1,
        .pQueueCreateInfos = &queueInfo,
        .enabledLayerCount = 0,
        .ppEnabledLayerNames = nullptr,
        .enabledExtensionCount = static_cast<std::uint32_t>(extensions.size()),
        .ppEnabledExtensionNames = extensions.data(),
        .pEnabledFeatures = nullptr,
    };
    check(create(info, requests.findVulkanCreator()), "create its logical device");
    volkLoadDeviceTable(&functions, device);
    functions.vkGetDeviceQueue(device, queueFamily, 0, &queue);

    std::vector<VkQueueFamilyProperties> families(queueFamily + 1);
    std::uint32_t familyCount = queueFamily + 1;
    vkGetPhysicalDeviceQueueFamilyProperties(physicalDevice, &familyCount, families.data());
    timestampBits = families[queueFamily].timestampValidBits;

    depthStencilFormat = hasFormatFeatures(VK_FORMAT_D24_UNORM_S8_UINT, VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) ? VK_FORMAT_D24_UNORM_S8_UINT : VK_FORMAT_D32_SFLOAT_S8_UINT;
}

VkResult Context::create(const VkDeviceCreateInfo& info, const DeviceRequest::Vulkan* creator) {
    if (creator == nullptr || !creator->createDevice) {
        return vkCreateDevice(physicalDevice, &info, nullptr, &device);
    }

    void* made = nullptr;
    const std::int32_t result = creator->createDevice(physicalDevice, &info, reinterpret_cast<DeviceRequest::Vulkan::Function>(vkGetInstanceProcAddr), &made);
    device = static_cast<VkDevice>(made);
    return static_cast<VkResult>(result);
}

// A request whose device extensions the GPU lacks is refused before its features are checked, so an optional one adds neither, and the extensions that the device already turns on join once.
void Context::addRequestedExtensions(DeviceRequestList& requests, std::span<const VkExtensionProperties> available, std::vector<const char*>& extensions) {
    for (std::size_t index = 0; index < requests.size(); ++index) {
        const DeviceRequest& request = requests.get(index);
        if (!requests.isActive(index) || !request.vulkan) {
            continue;
        }

        // clang-format off
        const auto offered = [available](const std::string& name) {
            return std::ranges::any_of(available, [&name](const VkExtensionProperties& extension) { return name == extension.extensionName; });
        };
        // clang-format on
        const auto missing = std::ranges::find_if_not(request.vulkan->deviceExtensions, offered);
        if (missing != request.vulkan->deviceExtensions.end()) {
            requests.refuse(index, std::format("{} needs the extension \"{}\" of the Vulkan device, which this GPU does not offer.", request.owner, *missing));
            continue;
        }

        for (const std::string& name : request.vulkan->deviceExtensions) {
            if (std::ranges::none_of(extensions, [&name](const char* added) { return name == added; })) {
                extensions.push_back(name.c_str());
            }
        }
    }
}

// A phone shares one memory between the system, the apps and the GPU, so blocks sized for the memory of a graphics card would keep hundreds of megabytes of it empty.
VkDeviceSize Context::getBlockSize(VkDeviceSize memory) noexcept {
    return std::clamp(std::bit_floor(memory / kBlocksInMemory), kSmallestBlock, kLargestBlock);
}

// The memory of the largest heap of the GPU, or the part of it that the system lets the app take where the driver tells it.
VkDeviceSize Context::readAppMemory() const {
    VkPhysicalDeviceMemoryBudgetPropertiesEXT budgets{};
    budgets.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_BUDGET_PROPERTIES_EXT;
    VkPhysicalDeviceMemoryProperties2 memory{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2, .pNext = memoryBudget ? &budgets : nullptr, .memoryProperties = {}};
    vkGetPhysicalDeviceMemoryProperties2(physicalDevice, &memory);

    VkDeviceSize largest = 0;
    for (std::uint32_t heap = 0; heap < memory.memoryProperties.memoryHeapCount; ++heap) {
        const VkMemoryHeap& described = memory.memoryProperties.memoryHeaps[heap];
        if ((described.flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) != 0) {
            const VkDeviceSize budget = budgets.heapBudget[heap];
            largest = std::max(largest, budget != 0 ? std::min(budget, described.size) : described.size);
        }
    }

    return largest;
}

// The allocator finds the functions of Vulkan itself through the two entry points of the loader.
void Context::createAllocator() {
    VmaVulkanFunctions entryPoints{};
    entryPoints.vkGetInstanceProcAddr = vkGetInstanceProcAddr;
    entryPoints.vkGetDeviceProcAddr = vkGetDeviceProcAddr;
    const VmaAllocatorCreateInfo info{
        .flags = memoryBudget ? static_cast<VmaAllocatorCreateFlags>(VMA_ALLOCATOR_CREATE_EXT_MEMORY_BUDGET_BIT) : 0U,
        .physicalDevice = physicalDevice,
        .device = device,
        .preferredLargeHeapBlockSize = getBlockSize(readAppMemory()),
        .pAllocationCallbacks = nullptr,
        .pDeviceMemoryCallbacks = nullptr,
        .pHeapSizeLimit = nullptr,
        .pVulkanFunctions = &entryPoints,
        .instance = instance,
        .vulkanApiVersion = apiVersion,
        .pTypeExternalMemoryHandleTypes = nullptr,
    };
    check(vmaCreateAllocator(&info, &allocator), "create its memory allocator");
}

bool Context::canPresent(VkSurfaceKHR surface) const {
    VkBool32 presents = VK_FALSE;
    return vkGetPhysicalDeviceSurfaceSupportKHR(physicalDevice, queueFamily, surface, &presents) == VK_SUCCESS && presents == VK_TRUE;
}

// The smallest square tile that the GPU takes, since a smaller tile follows the image closer, or 0 where its tiles are never square.
int Context::readShadingRateTile() const {
    VkPhysicalDeviceFragmentShadingRatePropertiesKHR rates{};
    rates.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_PROPERTIES_KHR;
    VkPhysicalDeviceProperties2 described{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &rates, .properties = {}};
    vkGetPhysicalDeviceProperties2(physicalDevice, &described);

    const VkExtent2D& smallest = rates.minFragmentShadingRateAttachmentTexelSize;
    const VkExtent2D& largest = rates.maxFragmentShadingRateAttachmentTexelSize;
    const std::uint32_t side = std::max(smallest.width, smallest.height);
    return side <= std::min(largest.width, largest.height) ? static_cast<int>(side) : 0;
}

bool Context::hasFormatFeatures(VkFormat format, VkFormatFeatureFlags features) const {
    VkFormatProperties formatProperties{};
    vkGetPhysicalDeviceFormatProperties(physicalDevice, format, &formatProperties);
    return (formatProperties.optimalTilingFeatures & features) == features;
}

VkResult Context::waitForFence(VkFence fence) const {
    VkResult result = VK_TIMEOUT;
    // clang-format off
    static_cast<void>(GpuWait(properties.deviceName).until([&](std::chrono::nanoseconds slice) {
        result = getFunctions().vkWaitForFences(getDevice(), 1, &fence, VK_TRUE, static_cast<std::uint64_t>(slice.count()));
        return result != VK_TIMEOUT;
    }));
    // clang-format on
    return result;
}

void Context::check(VkResult result, std::string_view action) {
    if (result == VK_SUCCESS) {
        return;
    }

    const std::string sentence = std::format("The Vulkan device could not {} ({}).", action, Conversions::describe(result));
    if (result == VK_ERROR_OUT_OF_HOST_MEMORY || result == VK_ERROR_OUT_OF_DEVICE_MEMORY) {
        throw core::ContractError(HAYLEN_RESULT_OUT_OF_MEMORY, sentence);
    }

    throw std::runtime_error(sentence);
}

} // namespace haylen::gpu::vulkan
