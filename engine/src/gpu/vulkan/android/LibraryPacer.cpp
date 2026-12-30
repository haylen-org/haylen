#include "gpu/vulkan/android/LibraryPacer.hpp"

#include <jni.h>

#include <array>
#include <cstring>

#include <swappy/swappyVk.h>

#include "gpu/vulkan/Context.hpp"
#include "haylen/core/Log.hpp"

namespace haylen::gpu::vulkan {

// Every frame aims at the next refresh of the display, whose changes the library follows. Its automatic interval stays off, since one heavy moment moves it to every second refresh, where a single late frame in two seconds keeps it, long after the frames fit one refresh again.
LibraryPacer::LibraryPacer(const Context& owner, const Surface::Pacing& pacing, VkSwapchainKHR target) : context(owner), swapchain(target) {
    JNIEnv* environment = nullptr;
    if (static_cast<JavaVM*>(pacing.vm)->GetEnv(reinterpret_cast<void**>(&environment), JNI_VERSION_1_6) != JNI_OK) {
        return;
    }

    describeDevice();
    SwappyVk_setQueueFamilyIndex(context.getDevice(), context.getQueue(), context.getQueueFamily());

    std::uint64_t shown = 0;
    running = SwappyVk_initAndGetRefreshCycleDuration(environment, static_cast<jobject>(pacing.activity), context.getPhysicalDevice(), context.getDevice(), swapchain, &shown);
    if (!running) {
        core::Log::info("Android does not pace the frames of the window on this device, so each frame shows as soon as it is ready.");
        return;
    }

    SwappyVk_setAutoSwapInterval(false);
    SwappyVk_setSwapIntervalNS(context.getDevice(), swapchain, pacing.refreshNanoseconds);
}

LibraryPacer::~LibraryPacer() {
    SwappyVk_destroySwapchain(context.getDevice(), swapchain);
    SwappyVk_destroyDevice(context.getDevice());
}

void LibraryPacer::describeDevice() const {
    VkExtensionProperties timing{};
    std::strncpy(timing.extensionName, VK_GOOGLE_DISPLAY_TIMING_EXTENSION_NAME, sizeof(timing.extensionName) - 1);

    std::array<char, VK_MAX_EXTENSION_NAME_SIZE> name{};
    std::array<char*, 1> names{name.data()};
    std::uint32_t count = 1;
    SwappyVk_determineDeviceExtensions(context.getPhysicalDevice(), context.hasDisplayTiming() ? 1 : 0, &timing, &count, names.data());
}

VkResult LibraryPacer::present(const VkPresentInfoKHR& info) {
    return SwappyVk_queuePresent(context.getQueue(), &info);
}

} // namespace haylen::gpu::vulkan
