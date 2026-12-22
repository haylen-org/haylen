#include "gpu/vulkan/WindowFrames.hpp"

#include <optional>
#include <utility>

#include "gpu/vulkan/Context.hpp"

namespace haylen::gpu::vulkan {

WindowFrames::WindowFrames(const Context& owner, WindowTransactions& transactions) : context(owner), buffers(transactions, &HardwareBuffers::closeFence) {}

WindowFrames::~WindowFrames() {
    destroyImages();
}

void WindowFrames::configure(const Settings& settings) {
    destroyImages();
    current = settings;
    refused = false;
}

bool WindowFrames::makeImages() {
    if (!images.empty()) {
        return true;
    }

    if (refused) {
        return false;
    }

    std::vector<Image> made;
    try {
        for (std::uint32_t index = 0; index < WindowBuffers::kCount; ++index) {
            Image image = makeImage();
            if (image.made.image == VK_NULL_HANDLE) {
                break;
            }

            made.push_back(image);
        }
    } catch (...) {
        for (Image& image : made) {
            destroyImage(image);
        }

        throw;
    }

    // A format that no buffer holds makes no image, and the window presents through the swapchain alone.
    if (made.size() < WindowBuffers::kCount) {
        for (Image& image : made) {
            destroyImage(image);
        }

        refused = true;
        return false;
    }

    images = std::move(made);
    buffers.start();
    return true;
}

void WindowFrames::destroyImages() noexcept {
    buffers.end();
    for (Image& image : images) {
        destroyImage(image);
    }

    images.clear();
}

WindowFrames::Image WindowFrames::makeImage() const {
    Image image;
    const std::optional<HardwareBuffers::Image> made = HardwareBuffers::make(context, current.extent, current.format);
    if (!made) {
        return image;
    }

    image.made = *made;
    try {
        const VkImageViewCreateInfo info{.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .pNext = nullptr, .flags = 0, .image = image.made.image, .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = current.format, .components = {}, .subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .baseMipLevel = 0, .levelCount = 1, .baseArrayLayer = 0, .layerCount = 1}};
        Context::check(context.getFunctions().vkCreateImageView(context.getDevice(), &info, nullptr, &image.view), "make the view of a buffer of the window");
        image.drawn = makeSemaphore(true);
        image.released = makeSemaphore(false);
    } catch (...) {
        destroyImage(image);
        throw;
    }

    return image;
}

void WindowFrames::destroyImage(Image& image) const noexcept {
    const VolkDeviceTable& vk = context.getFunctions();
    const VkDevice device = context.getDevice();
    vk.vkDestroySemaphore(device, image.released, nullptr);
    vk.vkDestroySemaphore(device, image.drawn, nullptr);
    vk.vkDestroyImageView(device, image.view, nullptr);
    HardwareBuffers::destroy(context, image.made);
}

// The semaphore that the GPU signals hands the window a fence of the platform, while the one that the GPU waits for takes such a fence for one wait.
VkSemaphore WindowFrames::makeSemaphore(bool exported) const {
    const VkExportSemaphoreCreateInfo exporting{.sType = VK_STRUCTURE_TYPE_EXPORT_SEMAPHORE_CREATE_INFO, .pNext = nullptr, .handleTypes = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_SYNC_FD_BIT};
    const VkSemaphoreCreateInfo info{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO, .pNext = exported ? &exporting : nullptr, .flags = 0};
    VkSemaphore semaphore = VK_NULL_HANDLE;
    Context::check(context.getFunctions().vkCreateSemaphore(context.getDevice(), &info, nullptr, &semaphore), "make a semaphore of a buffer of the window");
    return semaphore;
}

std::vector<VkImageView> WindowFrames::getViews() const {
    std::vector<VkImageView> views;
    for (const Image& image : images) {
        views.push_back(image.view);
    }

    return views;
}

// The fence that the window let go of the image with becomes a temporary payload of the semaphore, which the submission consumes as it waits, and a fence that already signaled needs no wait.
VkSemaphore WindowFrames::takeReleased(std::uint32_t index) {
    const Image& image = images[index];
    const int fence = buffers.takeFence(index);
    if (fence < 0) {
        return VK_NULL_HANDLE;
    }

    const VkImportSemaphoreFdInfoKHR info{.sType = VK_STRUCTURE_TYPE_IMPORT_SEMAPHORE_FD_INFO_KHR, .pNext = nullptr, .semaphore = image.released, .flags = VK_SEMAPHORE_IMPORT_TEMPORARY_BIT, .handleType = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_SYNC_FD_BIT, .fd = fence};
    const VkResult imported = context.getFunctions().vkImportSemaphoreFdKHR(context.getDevice(), &info);
    if (imported != VK_SUCCESS) {
        HardwareBuffers::closeFence(fence);
    }

    Context::check(imported, "wait for the window to let go of a buffer");
    return image.released;
}

void WindowFrames::present(std::uint32_t index) {
    const Image& image = images[index];
    const VkSemaphoreGetFdInfoKHR info{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_GET_FD_INFO_KHR, .pNext = nullptr, .semaphore = image.drawn, .handleType = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_SYNC_FD_BIT};
    int fence = -1;
    Context::check(context.getFunctions().vkGetSemaphoreFdKHR(context.getDevice(), &info, &fence), "hand the window the fence of a frame");

    const WindowTransactions::Frame frame{.id = buffers.getId(index), .buffer = image.made.buffer, .fence = fence, .turns = current.turns, .width = static_cast<int>(current.extent.width), .height = static_cast<int>(current.extent.height), .colorSpace = toColorSpace(current.colorSpace), .opaque = !current.transparent};
    buffers.getWindow().present(frame);
}

WindowTransactions::ColorSpace WindowFrames::toColorSpace(VkColorSpaceKHR space) noexcept {
    switch (space) {
    case VK_COLOR_SPACE_DISPLAY_P3_NONLINEAR_EXT:
        return WindowTransactions::ColorSpace::DisplayP3;
    case VK_COLOR_SPACE_EXTENDED_SRGB_LINEAR_EXT:
        return WindowTransactions::ColorSpace::ExtendedLinearSrgb;
    default:
        return WindowTransactions::ColorSpace::Srgb;
    }
}

} // namespace haylen::gpu::vulkan
