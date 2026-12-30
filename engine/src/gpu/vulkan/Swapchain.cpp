#include "gpu/vulkan/Swapchain.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <format>
#include <stdexcept>
#include <utility>

#include "gpu/Desktop.hpp"
#include "gpu/vulkan/Context.hpp"
#include "gpu/vulkan/Conversions.hpp"
#include "haylen/core/Log.hpp"

namespace haylen::gpu::vulkan {

void Swapchain::attach(const Context& owner, std::size_t frames, VkFormat drawn, VkColorSpaceKHR space, VkFormat depthStencil) {
    if (!owner.hasSwapchain() || !owner.canPresent(surface)) {
        throw std::runtime_error("The queue of the Vulkan device cannot present to the surface.");
    }

    context = &owner;
    depthFormat = depthStencil;

    const VkSemaphoreCreateInfo semaphoreInfo{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO, .pNext = nullptr, .flags = 0};
    acquired.resize(frames, VK_NULL_HANDLE);
    for (VkSemaphore& semaphore : acquired) {
        Context::check(owner.getFunctions().vkCreateSemaphore(owner.getDevice(), &semaphoreInfo, nullptr, &semaphore), "make a semaphore of the swapchain");
    }

    chooseColors(drawn, space);
}

void Swapchain::chooseColors(VkFormat drawn, VkColorSpaceKHR space) {
    std::vector<VkSurfaceFormatKHR> formats;
    const VkResult read = watchSurface(readFormats(formats));
    if (surfaceLost) {
        return;
    }

    Context::check(read, "read the formats of the surface");
    if (formats.empty()) {
        throw std::runtime_error("The surface of the window offers the Vulkan device no color format.");
    }

    const VkSurfaceFormatKHR chosen = chooseFormat(formats, drawn, space);
    format = chosen.format;
    colorSpace = chosen.colorSpace;
}

VkResult Swapchain::readFormats(std::vector<VkSurfaceFormatKHR>& formats) const {
    std::uint32_t count = 0;
    const VkResult counted = vkGetPhysicalDeviceSurfaceFormatsKHR(context->getPhysicalDevice(), surface, &count, nullptr);
    if (counted != VK_SUCCESS) {
        return counted;
    }

    formats.resize(count);
    const VkResult read = vkGetPhysicalDeviceSurfaceFormatsKHR(context->getPhysicalDevice(), surface, &count, formats.data());
    formats.resize(count);
    return read;
}

// Every answer of the window system about the surface goes through here, so no loss passes unseen.
VkResult Swapchain::watchSurface(VkResult result) noexcept {
    surfaceLost = surfaceLost || result == VK_ERROR_SURFACE_LOST_KHR;
    return result;
}

void Swapchain::releaseSurface() {
    destroyImages();
    destroySwapchain();
    vkDestroySurfaceKHR(instance, std::exchange(surface, VK_NULL_HANDLE), nullptr);
}

void Swapchain::takeSurface(VkSurfaceKHR made, VkColorSpaceKHR space) {
    surface = made;
    surfaceLost = !context->canPresent(surface);
    if (!surfaceLost) {
        chooseColors(format, space);
    }
}

// A swapchain exists only once the surface joined a device, so only then is there anything of the device to destroy.
Swapchain::~Swapchain() {
    if (context != nullptr) {
        destroyImages();
        destroySwapchain();

        for (const VkSemaphore semaphore : acquired) {
            context->getFunctions().vkDestroySemaphore(context->getDevice(), semaphore, nullptr);
        }
    }

    vkDestroySurfaceKHR(instance, surface, nullptr);
}

VkSurfaceFormatKHR Swapchain::chooseFormat(std::span<const VkSurfaceFormatKHR> formats, VkFormat drawn, VkColorSpaceKHR space) noexcept {
    if (space == VK_COLOR_SPACE_EXTENDED_SRGB_NONLINEAR_EXT) {
        if (const std::optional<VkSurfaceFormatKHR> found = findFormat(formats, {drawn, VK_FORMAT_R16G16B16A16_SFLOAT}, space)) {
            return *found;
        }
    }

    if (space == VK_COLOR_SPACE_DISPLAY_P3_NONLINEAR_EXT) {
        if (const std::optional<VkSurfaceFormatKHR> found = findFormat(formats, {drawn, VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_R8G8B8A8_UNORM}, space)) {
            return *found;
        }
    }

    const std::optional<VkSurfaceFormatKHR> standard = findFormat(formats, {drawn, VK_FORMAT_B8G8R8A8_UNORM, VK_FORMAT_R8G8B8A8_UNORM}, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR);
    return standard ? *standard : formats.front();
}

// The first format of the list that the surface offers in the color space, where an undefined format of the list stands for none.
std::optional<VkSurfaceFormatKHR> Swapchain::findFormat(std::span<const VkSurfaceFormatKHR> formats, std::initializer_list<VkFormat> preferred, VkColorSpaceKHR space) noexcept {
    for (const VkFormat format : preferred) {
        if (format == VK_FORMAT_UNDEFINED) {
            continue;
        }

        const auto found = std::ranges::find_if(formats, [format, space](const VkSurfaceFormatKHR& offered) { return offered.format == format && offered.colorSpace == space; });
        if (found != formats.end()) {
            return *found;
        }
    }

    return std::nullopt;
}

// Without vsync the frames replace the waiting one without tearing where the surface allows it, and reach the screen at once otherwise. FIFO is the one mode that every surface offers, so a surface with neither shows the frames at the pace of the display.
VkPresentModeKHR Swapchain::choosePresentMode(std::span<const VkPresentModeKHR> modes, bool vsync) noexcept {
    if (vsync) {
        return VK_PRESENT_MODE_FIFO_KHR;
    }

    for (const VkPresentModeKHR preferred : {VK_PRESENT_MODE_MAILBOX_KHR, VK_PRESENT_MODE_IMMEDIATE_KHR}) {
        if (std::ranges::find(modes, preferred) != modes.end()) {
            return preferred;
        }
    }

    return VK_PRESENT_MODE_FIFO_KHR;
}

std::uint32_t Swapchain::chooseImageCount(const VkSurfaceCapabilitiesKHR& capabilities, std::size_t frames, bool holdsImages) noexcept {
    constexpr std::uint32_t kHeldImages = 2;
    std::uint32_t count = capabilities.minImageCount + 1;
    if (holdsImages) {
        count = std::max(count, kHeldImages + static_cast<std::uint32_t>(frames));
    }

    return capabilities.maxImageCount > 0 ? std::min(count, capabilities.maxImageCount) : count;
}

std::vector<VkPresentModeKHR> Swapchain::readPresentModes() const {
    std::uint32_t count = 0;
    Context::check(vkGetPhysicalDeviceSurfacePresentModesKHR(context->getPhysicalDevice(), surface, &count, nullptr), "read the present modes of the surface");
    std::vector<VkPresentModeKHR> modes(count);
    Context::check(vkGetPhysicalDeviceSurfacePresentModesKHR(context->getPhysicalDevice(), surface, &count, modes.data()), "read the present modes of the surface");
    modes.resize(count);
    return modes;
}

VkCompositeAlphaFlagBitsKHR Swapchain::chooseCompositeAlpha(VkCompositeAlphaFlagsKHR supported, bool transparent) noexcept {
    const std::array<VkCompositeAlphaFlagBitsKHR, 4> transparentOrder{VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR, VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR, VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR, VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR};
    const std::array<VkCompositeAlphaFlagBitsKHR, 4> opaqueOrder{VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR, VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR, VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR, VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR};
    for (const VkCompositeAlphaFlagBitsKHR mode : transparent ? transparentOrder : opaqueOrder) {
        if ((supported & static_cast<VkCompositeAlphaFlagsKHR>(mode)) != 0) {
            return mode;
        }
    }

    return VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
}

// The images take the turn of the display, which the window system then shows without turning them itself, so it never composites the window with the GPU and every present matches the surface. A display that mirrors keeps the images as the window shows them.
VkSurfaceTransformFlagBitsKHR Swapchain::chooseTransform(const VkSurfaceCapabilitiesKHR& capabilities) noexcept {
    const VkSurfaceTransformFlagBitsKHR current = capabilities.currentTransform;
    const bool turned = current == VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR || current == VK_SURFACE_TRANSFORM_ROTATE_180_BIT_KHR || current == VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR;
    if (turned || (capabilities.supportedTransforms & VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR) == 0) {
        return current;
    }

    return VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
}

int Swapchain::toTurns(VkSurfaceTransformFlagBitsKHR transform) noexcept {
    switch (transform) {
    case VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR:
        return 1;
    case VK_SURFACE_TRANSFORM_ROTATE_180_BIT_KHR:
        return 2;
    case VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR:
        return 3;
    default:
        return 0;
    }
}

VkExtent2D Swapchain::turnExtent(VkExtent2D size, int quarterTurns) noexcept {
    return (quarterTurns & 1) != 0 ? VkExtent2D{size.height, size.width} : size;
}

// A surface that leaves the size to the swapchain, or that takes images of several sizes, takes the size of the window that the platform told. The surface of Android reports the size of the window as it was when the swapchain before it handed over its last image, so a swapchain made right after the window turned would keep the old size for good, since a present tells only of a turn that changed. A surface of a turned display reports the size of the window as it shows, so the images take it turned.
VkExtent2D Swapchain::chooseExtent(const VkSurfaceCapabilitiesKHR& capabilities, const Settings& settings, int quarterTurns) noexcept {
    VkExtent2D chosen = capabilities.currentExtent;
    const bool free = capabilities.minImageExtent.width != capabilities.maxImageExtent.width || capabilities.minImageExtent.height != capabilities.maxImageExtent.height;
    if (chosen.width == 0xFFFFFFFFU || free) {
        chosen = {static_cast<std::uint32_t>(std::max(settings.size.windowWidth, 0)), static_cast<std::uint32_t>(std::max(settings.size.windowHeight, 0))};
    }

    chosen = turnExtent(chosen, quarterTurns);

    if (chosen.width == 0 || chosen.height == 0) {
        return {};
    }

    chosen.width = std::clamp(chosen.width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
    chosen.height = std::clamp(chosen.height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height);
    return chosen;
}

bool Swapchain::configure(const Settings& settings) {
    const VkPhysicalDevice physicalDevice = context->getPhysicalDevice();
    // A surface that the window system took back gives no swapchain until the device makes a new one on the window, or the platform hands over another window, as after the background of an Android app.
    VkSurfaceCapabilitiesKHR capabilities{};
    const VkResult described = watchSurface(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice, surface, &capabilities));
    if (surfaceLost) {
        destroyImages();
        destroySwapchain();
        return false;
    }

    Context::check(described, "read the surface of the window");

    const VkSurfaceTransformFlagBitsKHR transform = chooseTransform(capabilities);
    const VkExtent2D chosen = chooseExtent(capabilities, settings, toTurns(transform));
    destroyImages();

    if (chosen.width == 0) {
        destroySwapchain();
        return false;
    }

    // Android 10 takes the window away from a swapchain that another one replaced and still turns the timestamps of that window off as the swapchain goes, which ends the app. So a swapchain that measures its display goes before the next one comes, and the GPU finished its frames by now.
    if (context->hasDisplayTiming()) {
        destroySwapchain();
    }

    stopPacing();

    turns = toTurns(transform);
    presentedExtent = chosen;
    extent = chosen;

    // A window that shows a smaller drawable, whose surface fixes the size of the images, takes the drawable through a copy into each image.
    const VkExtent2D wanted = turnExtent({static_cast<std::uint32_t>(std::max(settings.size.width, 1)), static_cast<std::uint32_t>(std::max(settings.size.height, 1))}, turns);
    const bool scaled = settings.size.isScaled() && (wanted.width != chosen.width || wanted.height != chosen.height);
    if (scaled && !canScale(capabilities)) {
        throw std::runtime_error("The Vulkan surface of the window takes no copies into its images, so this GPU cannot draw the window with fewer pixels than it shows. Remove the limit of the pixel density, or draw with another graphics API.");
    }

    VkImageUsageFlags usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    if (scaled) {
        extent = {std::min(wanted.width, chosen.width), std::min(wanted.height, chosen.height)};
        usage |= VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    }

    samples = Conversions::toSampleCount(settings.sampleCount);
    const VkCompositeAlphaFlagBitsKHR alpha = chooseCompositeAlpha(capabilities.supportedCompositeAlpha, settings.transparent);
    if (settings.transparent && alpha != VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR && alpha != VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR && !warnedOpaque) {
        core::Log::warning("The window asks for transparency, which its Vulkan surface does not composite, so it shows opaque.");
        warnedOpaque = true;
    }

    presentMode = choosePresentMode(readPresentModes(), settings.vsync);
    if (!settings.vsync && presentMode == VK_PRESENT_MODE_FIFO_KHR && !warnedVsync) {
        core::Log::warning("The window asks for frames without vertical sync, which its Vulkan surface does not present, so the frames wait for the refresh of the display.");
        warnedVsync = true;
    }

    // Only a pacer keeps the frames from filling one image more, which would show every frame a refresh later.
    const bool pacing = canPace(settings);
    const std::uint32_t imageCount = chooseImageCount(capabilities, acquired.size(), settings.holdsImages && pacing);
    const VkSwapchainKHR old = handle;
    const VkSwapchainCreateInfoKHR info{
        .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .pNext = nullptr,
        .flags = 0,
        .surface = surface,
        .minImageCount = imageCount,
        .imageFormat = format,
        .imageColorSpace = colorSpace,
        .imageExtent = presentedExtent,
        .imageArrayLayers = 1,
        .imageUsage = usage,
        .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .queueFamilyIndexCount = 0,
        .pQueueFamilyIndices = nullptr,
        .preTransform = transform,
        .compositeAlpha = alpha,
        .presentMode = presentMode,
        .clipped = VK_TRUE,
        .oldSwapchain = old,
    };
    const VolkDeviceTable& vk = context->getFunctions();
    VkSwapchainKHR created = VK_NULL_HANDLE;
    VkResult result = watchSurface(vk.vkCreateSwapchainKHR(context->getDevice(), &info, nullptr, &created));
    handle = created;
    queuedPresent = 0;
    pendingPresent = 0;

    if (old != VK_NULL_HANDLE) {
        vk.vkDestroySwapchainKHR(context->getDevice(), old, nullptr);
    }

    if (result == VK_ERROR_SURFACE_LOST_KHR || result == VK_ERROR_NATIVE_WINDOW_IN_USE_KHR) {
        handle = VK_NULL_HANDLE;
        extent = {};
        presentedExtent = {};
        return false;
    }

    // The driver of Intel for Windows reports a success and gives no swapchain to a process without a desktop, and asking it for the images of that swapchain ends the process.
    if (result == VK_SUCCESS && handle == VK_NULL_HANDLE) {
        result = VK_ERROR_INITIALIZATION_FAILED;
    }

    // A process without a desktop gets a surface that takes no swapchain, which Vulkan reports as an error of the formats, so the device names the desktop that is missing.
    if (result != VK_SUCCESS) {
        handle = VK_NULL_HANDLE;
        if (Desktop::isMissing()) {
            throw std::runtime_error(std::format("The Vulkan device could not make the swapchain of the window, because {}.", Desktop::kMissing));
        }

        Context::check(result, "make the swapchain of the window");
    }

    std::uint32_t count = 0;
    Context::check(vk.vkGetSwapchainImagesKHR(context->getDevice(), handle, &count, nullptr), "read the images of the swapchain");
    std::vector<VkImage> made(count);
    Context::check(vk.vkGetSwapchainImagesKHR(context->getDevice(), handle, &count, made.data()), "read the images of the swapchain");

    images.resize(count);
    const VkSemaphoreCreateInfo semaphoreInfo{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO, .pNext = nullptr, .flags = 0};
    for (std::uint32_t index = 0; index < count; ++index) {
        images[index].image = made[index];
        images[index].view = makeView(made[index], format);
        Context::check(vk.vkCreateSemaphore(context->getDevice(), &semaphoreInfo, nullptr, &images[index].finished), "make a semaphore");
        context->setName(VK_OBJECT_TYPE_IMAGE, made[index], "haylen-swapchain-image");
    }

    if (scaled) {
        drawables.resize(count);
        for (Attachment& drawable : drawables) {
            drawable = makeDrawable();
        }
    }

    if (samples != VK_SAMPLE_COUNT_1_BIT) {
        color = makeAttachment(format, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT);
        context->setName(VK_OBJECT_TYPE_IMAGE, color.image, "haylen-swapchain-color");
    }

    if (depthFormat != VK_FORMAT_UNDEFINED) {
        depth = makeAttachment(depthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT);
        context->setName(VK_OBJECT_TYPE_IMAGE, depth.image, "haylen-swapchain-depth");
    }

    if (!pacing) {
        return true;
    }

    // A device whose pacer does not run takes the images of a swapchain without one.
    pacer = SwapPacer::start(*context, settings.pacing, handle);
    if (pacer != nullptr) {
        return true;
    }

    pacerRefused = true;
    return configure(settings);
}

// Frames without vertical sync show as soon as they are ready, so nothing paces them. A paced present carries no id, so the device never waits for the display to show it too.
bool Swapchain::canPace(const Settings& settings) const noexcept {
    return !pacerRefused && settings.pacing.isWanted() && presentMode == VK_PRESENT_MODE_FIFO_KHR && settings.vsync;
}

void Swapchain::stopPacing() noexcept {
    pacer.reset();
    pacedPresents = 0;
    timedPresents = {};
}

// The surface must take copies into its images, and its format must copy between images with the linear filter, which Vulkan requires of the formats that `chooseFormat` prefers.
bool Swapchain::canScale(const VkSurfaceCapabilitiesKHR& capabilities) const {
    if ((capabilities.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_DST_BIT) == 0) {
        return false;
    }

    VkFormatProperties properties{};
    vkGetPhysicalDeviceFormatProperties(context->getPhysicalDevice(), format, &properties);
    const VkFormatFeatureFlags needed = VK_FORMAT_FEATURE_BLIT_SRC_BIT | VK_FORMAT_FEATURE_BLIT_DST_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;
    return (properties.optimalTilingFeatures & needed) == needed;
}

void Swapchain::recordScale(VkCommandBuffer commands, std::uint32_t index) const {
    const VolkDeviceTable& vk = context->getFunctions();
    const VkImageSubresourceRange range{.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .baseMipLevel = 0, .levelCount = 1, .baseArrayLayer = 0, .layerCount = 1};
    const VkImage source = drawables[index].image;
    const VkImage target = images[index].image;

    const std::array<VkImageMemoryBarrier, 2> toCopy{{
        {.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, .pNext = nullptr, .srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, .dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT, .oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, .newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .image = source, .subresourceRange = range},
        {.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, .pNext = nullptr, .srcAccessMask = 0, .dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED, .newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .image = target, .subresourceRange = range},
    }};
    vk.vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, static_cast<std::uint32_t>(toCopy.size()), toCopy.data());

    const VkImageSubresourceLayers layers{.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .mipLevel = 0, .baseArrayLayer = 0, .layerCount = 1};
    const VkImageBlit region{
        .srcSubresource = layers,
        .srcOffsets = {{0, 0, 0}, {static_cast<std::int32_t>(extent.width), static_cast<std::int32_t>(extent.height), 1}},
        .dstSubresource = layers,
        .dstOffsets = {{0, 0, 0}, {static_cast<std::int32_t>(presentedExtent.width), static_cast<std::int32_t>(presentedExtent.height), 1}},
    };
    vk.vkCmdBlitImage(commands, source, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, target, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region, VK_FILTER_LINEAR);

    const VkImageMemoryBarrier toPresent{.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, .pNext = nullptr, .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, .dstAccessMask = 0, .oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, .newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .image = target, .subresourceRange = range};
    vk.vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, nullptr, 0, nullptr, 1, &toPresent);
}

VkResult Swapchain::acquire(std::size_t frame, std::uint64_t timeout, std::uint32_t& index) {
    return watchSurface(context->getFunctions().vkAcquireNextImageKHR(context->getDevice(), handle, timeout, acquired[frame], VK_NULL_HANDLE, &index));
}

// The id of a present that the device waits for and the id of a present that the display timing follows ride on the present as the extensions of its info.
VkResult Swapchain::present(std::uint32_t index) {
    VkPresentInfoKHR info{.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR, .pNext = nullptr, .waitSemaphoreCount = 1, .pWaitSemaphores = &images[index].finished, .swapchainCount = 1, .pSwapchains = &handle, .pImageIndices = &index, .pResults = nullptr};

    if (pacer != nullptr) {
        return presentPaced(info);
    }

    const bool waits = context->hasPresentWait();
    if (waits) {
        ++presentId;
    }

    const VkPresentIdKHR id{.sType = VK_STRUCTURE_TYPE_PRESENT_ID_KHR, .pNext = nullptr, .swapchainCount = 1, .pPresentIds = &presentId};
    if (waits) {
        info.pNext = &id;
    }

    const bool timed = context->hasDisplayTiming() && inputNanoseconds != 0;
    if (timed) {
        ++timingId;
        timedPresents[timingId % kTimedPresents] = {.id = timingId, .inputNanoseconds = std::exchange(inputNanoseconds, 0)};
    }

    const VkPresentTimeGOOGLE time{.presentID = timingId, .desiredPresentTime = 0};
    const VkPresentTimesInfoGOOGLE times{.sType = VK_STRUCTURE_TYPE_PRESENT_TIMES_INFO_GOOGLE, .pNext = info.pNext, .swapchainCount = 1, .pTimes = &time};
    if (timed) {
        info.pNext = &times;
    }

    const VkResult result = watchSurface(context->getFunctions().vkQueuePresentKHR(context->getQueue(), &info));
    const bool queued = result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR;
    const std::uint64_t before = std::exchange(queuedPresent, waits && queued ? presentId : 0);
    pendingPresent = queuedPresent != 0 && presentMode == VK_PRESENT_MODE_FIFO_KHR ? before : 0;
    return result;
}

// The pacer adds the times of the present itself, so the swapchain only keeps the input of the frame under the number that the present takes.
VkResult Swapchain::presentPaced(const VkPresentInfoKHR& info) {
    timedPresents[pacedPresents % kTimedPresents] = {.id = pacedPresents, .inputNanoseconds = std::exchange(inputNanoseconds, 0)};
    ++pacedPresents;
    return pacer->present(info);
}

void Swapchain::markInput() noexcept {
    const auto now = std::chrono::steady_clock::now().time_since_epoch();
    inputNanoseconds = static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(now).count());
}

// The swapchain hands over only the timings of presents that the display showed since the last read, and those beyond the ones the array holds stay for the next read. The loader of Android looks which timings are ready only as it counts them, so the count comes first.
void Swapchain::readTimings() {
    if (handle == VK_NULL_HANDLE || !context->hasDisplayTiming()) {
        return;
    }

    std::uint32_t count = 0;
    const VkResult counted = context->getFunctions().vkGetPastPresentationTimingGOOGLE(context->getDevice(), handle, &count, nullptr);
    if (counted != VK_SUCCESS || count == 0) {
        return;
    }

    count = std::min(count, static_cast<std::uint32_t>(timings.size()));
    const VkResult read = context->getFunctions().vkGetPastPresentationTimingGOOGLE(context->getDevice(), handle, &count, timings.data());
    // A swapchain that reports nothing, such as one out of date, keeps the age it had, and its next acquire or present reports what happened to it.
    if (read != VK_SUCCESS && read != VK_INCOMPLETE) {
        return;
    }

    for (std::uint32_t index = 0; index < count; ++index) {
        const VkPastPresentationTimingGOOGLE& timing = timings[index];
        const TimedPresent& kept = timedPresents[timing.presentID % kTimedPresents];
        if (kept.id == timing.presentID && kept.inputNanoseconds != 0 && timing.actualPresentTime > kept.inputNanoseconds) {
            inputAge = static_cast<double>(timing.actualPresentTime - kept.inputNanoseconds) / 1.0e9;
        }
    }
}

VkResult Swapchain::waitForDisplay(std::uint64_t timeout) {
    const std::uint64_t waited = std::exchange(pendingPresent, 0);
    if (waited == 0 || handle == VK_NULL_HANDLE) {
        return VK_SUCCESS;
    }

    return watchSurface(context->getFunctions().vkWaitForPresentKHR(context->getDevice(), handle, waited, timeout));
}

std::vector<VkImageView> Swapchain::getViews() const {
    std::vector<VkImageView> views;
    for (const SwapchainImage& image : images) {
        views.push_back(image.view);
    }

    for (const Attachment& drawable : drawables) {
        views.push_back(drawable.view);
    }

    for (const VkImageView view : {color.view, depth.view}) {
        if (view != VK_NULL_HANDLE) {
            views.push_back(view);
        }
    }

    return views;
}

VkImageView Swapchain::makeView(VkImage image, VkFormat viewFormat) const {
    const VkImageViewCreateInfo info{.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .pNext = nullptr, .flags = 0, .image = image, .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = viewFormat, .components = {}, .subresourceRange = {.aspectMask = Conversions::getAspects(viewFormat), .baseMipLevel = 0, .levelCount = 1, .baseArrayLayer = 0, .layerCount = 1}};
    VkImageView view = VK_NULL_HANDLE;
    Context::check(context->getFunctions().vkCreateImageView(context->getDevice(), &info, nullptr, &view), "make a view of the swapchain");
    return view;
}

// GPUs without memory that is allocated lazily keep the attachment in ordinary memory of the GPU.
Swapchain::Attachment Swapchain::makeAttachment(VkFormat attachmentFormat, VkImageUsageFlags usage) const {
    const VkImageCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = attachmentFormat,
        .extent = {extent.width, extent.height, 1},
        .mipLevels = 1,
        .arrayLayers = 1,
        .samples = samples,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = usage | VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .queueFamilyIndexCount = 0,
        .pQueueFamilyIndices = nullptr,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };
    Attachment made;
    VmaAllocationCreateInfo memory{.flags = 0, .usage = VMA_MEMORY_USAGE_GPU_LAZILY_ALLOCATED, .requiredFlags = 0, .preferredFlags = 0, .memoryTypeBits = 0, .pool = VK_NULL_HANDLE, .pUserData = nullptr, .priority = 0.0F, .minAlignment = 0};
    if (vmaCreateImage(context->getAllocator(), &info, &memory, &made.image, &made.allocation, nullptr) != VK_SUCCESS) {
        memory.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
        Context::check(vmaCreateImage(context->getAllocator(), &info, &memory, &made.image, &made.allocation, nullptr), "make an attachment of the swapchain");
    }

    made.view = makeView(made.image, attachmentFormat);
    return made;
}

// The drawable of an image of the swapchain keeps what the passes of a frame drew until the frame copies it into that image.
Swapchain::Attachment Swapchain::makeDrawable() const {
    const VkImageCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = format,
        .extent = {extent.width, extent.height, 1},
        .mipLevels = 1,
        .arrayLayers = 1,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .queueFamilyIndexCount = 0,
        .pQueueFamilyIndices = nullptr,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };
    Attachment made;
    const VmaAllocationCreateInfo memory{.flags = 0, .usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE, .requiredFlags = 0, .preferredFlags = 0, .memoryTypeBits = 0, .pool = VK_NULL_HANDLE, .pUserData = nullptr, .priority = 0.0F, .minAlignment = 0};
    Context::check(vmaCreateImage(context->getAllocator(), &info, &memory, &made.image, &made.allocation, nullptr), "make a drawable of the swapchain");
    made.view = makeView(made.image, format);
    context->setName(VK_OBJECT_TYPE_IMAGE, made.image, "haylen-swapchain-drawable");
    return made;
}

void Swapchain::destroyAttachment(Attachment& attachment) const {
    if (attachment.image == VK_NULL_HANDLE) {
        return;
    }

    context->getFunctions().vkDestroyImageView(context->getDevice(), attachment.view, nullptr);
    vmaDestroyImage(context->getAllocator(), attachment.image, attachment.allocation);
    attachment = {};
}

void Swapchain::destroySwapchain() {
    stopPacing();
    queuedPresent = 0;
    pendingPresent = 0;
    if (handle != VK_NULL_HANDLE) {
        context->getFunctions().vkDestroySwapchainKHR(context->getDevice(), handle, nullptr);
        handle = VK_NULL_HANDLE;
    }

    extent = {};
    presentedExtent = {};
}

void Swapchain::destroyImages() {
    const VolkDeviceTable& vk = context->getFunctions();
    for (const SwapchainImage& image : images) {
        vk.vkDestroyImageView(context->getDevice(), image.view, nullptr);
        vk.vkDestroySemaphore(context->getDevice(), image.finished, nullptr);
    }

    images.clear();

    for (Attachment& drawable : drawables) {
        destroyAttachment(drawable);
    }

    drawables.clear();
    destroyAttachment(color);
    destroyAttachment(depth);
}

} // namespace haylen::gpu::vulkan
