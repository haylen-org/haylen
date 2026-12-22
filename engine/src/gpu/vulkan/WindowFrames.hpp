#pragma once

#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <vector>

#include <volk.h>

#include "gpu/vulkan/HardwareBuffers.hpp"
#include "haylen/gpu/WindowTransactions.hpp"

namespace haylen::gpu::vulkan {

class Context;

// The frames of a window that present with its transactions: a few images in buffers of the platform that the device draws the frames that move native views into in place of the images of the swapchain, which it makes the first time a frame needs them, so an app that moves no native view keeps no such memory. Each image has a semaphore that the GPU signals once it drew the image, whose fence the window waits for before it shows it, and one that the next frame that draws into the image waits for until the window let go of it. The window holds the image that it shows until the next frame replaces it, and takes a frame only once it showed the one before, so no frame overwrites another before the window showed it.
class WindowFrames final : public WindowTransactions::Listener {
  public:
    static constexpr std::uint32_t kImages = 3;

    // The images of the frames: the size and turns of the images of the swapchain, their color format and space, and whether the window is transparent.
    struct Settings {
        VkExtent2D extent{};
        VkFormat format = VK_FORMAT_UNDEFINED;
        VkColorSpaceKHR colorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
        int turns = 0;
        bool transparent = false;
    };

    WindowFrames(const Context& owner, WindowTransactions& transactions);
    ~WindowFrames() override;

    WindowFrames(const WindowFrames&) = delete;
    WindowFrames& operator=(const WindowFrames&) = delete;

    // Takes the settings of the images once the GPU finished every frame, and destroys the images of the settings before.
    void configure(const Settings& settings);

    // Makes the images for the settings when they do not exist, and gives whether they do. A format that no buffer of the platform holds makes none, and the window then presents every frame through the swapchain. Throws `std::runtime_error` when the platform or Vulkan refuses a buffer.
    [[nodiscard]] bool makeImages();

    // Destroys the images once the GPU finished every frame.
    void destroyImages() noexcept;

    // Whether the window takes a frame now, for settings whose format a buffer of the platform may hold.
    [[nodiscard]] bool isAvailable() const {
        return !refused && window.isAvailable();
    }

    [[nodiscard]] WindowTransactions& getWindow() const noexcept {
        return window;
    }

    // Takes an image that the window let go of, once the window showed the frame before, waiting at most `timeout` nanoseconds, and gives false when none came that long.
    [[nodiscard]] bool acquire(std::uint64_t timeout, std::uint32_t& index);

    // Gives back the image of a frame that submitted nothing.
    void abandon(std::uint32_t index) noexcept;

    [[nodiscard]] VkImage getImage(std::uint32_t index) const noexcept {
        return images[index].made.image;
    }

    [[nodiscard]] VkImageView getView(std::uint32_t index) const noexcept {
        return images[index].view;
    }

    // The views of the images, which framebuffers hold.
    [[nodiscard]] std::vector<VkImageView> getViews() const;

    // The semaphore that the submission of the frame waits for until the window let go of the image, or `VK_NULL_HANDLE` when it already did. Throws `std::runtime_error` when Vulkan refuses the fence of the window.
    [[nodiscard]] VkSemaphore takeReleased(std::uint32_t index);

    // The semaphore that the submission of the frame signals once the GPU drew the image.
    [[nodiscard]] VkSemaphore getDrawn(std::uint32_t index) const noexcept {
        return images[index].drawn;
    }

    // Hands the window the image that the frame drew, with the fence of the semaphore that the submission signals. Throws `std::runtime_error` when Vulkan gives no fence.
    void present(std::uint32_t index);

    void released(std::uint32_t id, int fence) noexcept override;
    void committed() noexcept override;

  private:
    struct Image {
        HardwareBuffers::Image made;
        VkImageView view = VK_NULL_HANDLE;
        VkSemaphore drawn = VK_NULL_HANDLE;
        VkSemaphore released = VK_NULL_HANDLE;
        // The fence with which the window let go of the image, and whether the image is free for a frame.
        int fence = -1;
        bool free = true;
    };

    [[nodiscard]] Image makeImage() const;
    void destroyImage(Image& image) const noexcept;
    [[nodiscard]] VkSemaphore makeSemaphore(bool exported) const;
    [[nodiscard]] static WindowTransactions::ColorSpace toColorSpace(VkColorSpaceKHR space) noexcept;

    const Context& context;
    WindowTransactions& window;
    std::vector<Image> images;
    Settings current;
    bool refused = false;

    // The images carry ids of their generation, so the window letting go of an image that the images of a new size replaced frees none of these.
    std::uint32_t generation = 0;

    // The window tells the images it let go of from another thread.
    std::mutex lock;
    std::condition_variable changed;
};

} // namespace haylen::gpu::vulkan
