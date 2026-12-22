#include "gpu/vulkan/WindowFrames.hpp"

#include <algorithm>
#include <chrono>
#include <ranges>
#include <utility>

#include "gpu/vulkan/Context.hpp"

namespace haylen::gpu::vulkan {

WindowFrames::WindowFrames(const Context& owner, WindowTransactions& transactions) : context(owner), window(transactions) {
    window.listen(this);
}

WindowFrames::~WindowFrames() {
    window.listen(nullptr);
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
        for (std::uint32_t index = 0; index < kImages; ++index) {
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
    if (made.size() < kImages) {
        for (Image& image : made) {
            destroyImage(image);
        }

        refused = true;
        return false;
    }

    const std::scoped_lock guard(lock);
    ++generation;
    images = std::move(made);
    return true;
}

void WindowFrames::destroyImages() noexcept {
    std::vector<Image> destroyed;
    {
        const std::scoped_lock guard(lock);
        destroyed = std::exchange(images, {});
    }

    for (Image& image : destroyed) {
        destroyImage(image);
    }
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
    HardwareBuffers::closeFence(std::exchange(image.fence, -1));
}

// The semaphore that the GPU signals hands the window a fence of the platform, while the one that the GPU waits for takes such a fence for one wait.
VkSemaphore WindowFrames::makeSemaphore(bool exported) const {
    const VkExportSemaphoreCreateInfo exporting{.sType = VK_STRUCTURE_TYPE_EXPORT_SEMAPHORE_CREATE_INFO, .pNext = nullptr, .handleTypes = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_SYNC_FD_BIT};
    const VkSemaphoreCreateInfo info{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO, .pNext = exported ? &exporting : nullptr, .flags = 0};
    VkSemaphore semaphore = VK_NULL_HANDLE;
    Context::check(context.getFunctions().vkCreateSemaphore(context.getDevice(), &info, nullptr, &semaphore), "make a semaphore of a buffer of the window");
    return semaphore;
}

bool WindowFrames::acquire(std::uint64_t timeout, std::uint32_t& index) {
    std::unique_lock guard(lock);
    // clang-format off
    const auto ready = [this] {
        return window.isCommitted() && std::ranges::any_of(images, [](const Image& image) { return image.free; });
    };
    // clang-format on
    if (!changed.wait_for(guard, std::chrono::nanoseconds(timeout), ready)) {
        return false;
    }

    const auto found = std::ranges::find_if(images, [](const Image& image) { return image.free; });
    found->free = false;
    index = static_cast<std::uint32_t>(found - images.begin());
    return true;
}

void WindowFrames::abandon(std::uint32_t index) noexcept {
    const std::scoped_lock guard(lock);
    images[index].free = true;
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
    Image& image = images[index];
    int fence = -1;
    {
        const std::scoped_lock guard(lock);
        fence = std::exchange(image.fence, -1);
    }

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

    const WindowTransactions::Frame frame{.id = generation * kImages + index, .buffer = image.made.buffer, .fence = fence, .turns = current.turns, .width = static_cast<int>(current.extent.width), .height = static_cast<int>(current.extent.height), .colorSpace = toColorSpace(current.colorSpace), .opaque = !current.transparent};
    window.present(frame);
}

// An image of an older generation went with its buffers, so only its fence remains to close.
void WindowFrames::released(std::uint32_t id, int fence) noexcept {
    {
        const std::scoped_lock guard(lock);
        const std::uint32_t index = id % kImages;
        if (id / kImages == generation && index < images.size()) {
            Image& image = images[index];
            HardwareBuffers::closeFence(std::exchange(image.fence, fence));
            image.free = true;
            fence = -1;
        }
    }

    HardwareBuffers::closeFence(fence);
    changed.notify_all();
}

// The lock orders the notice after a wait that read the state of the window before it changed, so that wait hears it.
void WindowFrames::committed() noexcept {
    { const std::scoped_lock guard(lock); }

    changed.notify_all();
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
