#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include <volk.h>

#include <vk_mem_alloc.h>

#include "gpu/DeviceRequestList.hpp"
#include "haylen/gpu/DeviceOptions.hpp"

namespace haylen::gpu::vulkan {

class Instance;

// The GPU that a Vulkan device draws with: the physical device it picked, the logical device with its one queue for graphics, transfers and presentation, the table of its functions, the memory allocator, and what the GPU and its driver offer.
class Context final {
  public:
    // Picks the GPU that the adapter of the options asks for among those that run Vulkan 1.1 and present to the surface when one is given, or the GPU that the owner of a request that makes the objects of Vulkan names, and makes the device with the extensions and the features that the requests ask for.
    Context(const Instance& instance, VkSurfaceKHR surface, DeviceOptions::Adapter preference, DeviceRequestList& requests);
    ~Context();
    Context(const Context&) = delete;
    Context& operator=(const Context&) = delete;

    [[nodiscard]] VkInstance getInstance() const noexcept {
        return instance;
    }

    [[nodiscard]] VkPhysicalDevice getPhysicalDevice() const noexcept {
        return physicalDevice;
    }

    [[nodiscard]] VkDevice getDevice() const noexcept {
        return device;
    }

    [[nodiscard]] VkQueue getQueue() const noexcept {
        return queue;
    }

    [[nodiscard]] std::uint32_t getQueueFamily() const noexcept {
        return queueFamily;
    }

    // The size of the memory blocks that the allocator takes from a GPU whose apps have the bytes of memory, a small share of them, so blocks that are half empty cost a phone little and a graphics card still takes few of them. An object that fills a large part of a block gets memory of its own.
    [[nodiscard]] static VkDeviceSize getBlockSize(VkDeviceSize memory) noexcept;

    [[nodiscard]] VmaAllocator getAllocator() const noexcept {
        return allocator;
    }

    [[nodiscard]] const VolkDeviceTable& getFunctions() const noexcept {
        return functions;
    }

    [[nodiscard]] const VkPhysicalDeviceProperties& getProperties() const noexcept {
        return properties;
    }

    [[nodiscard]] const VkPhysicalDeviceFeatures& getEnabledFeatures() const noexcept {
        return enabledFeatures;
    }

    [[nodiscard]] std::uint32_t getApiVersion() const noexcept {
        return apiVersion;
    }

    [[nodiscard]] bool hasDynamicRendering() const noexcept {
        return dynamicRendering;
    }

    // Whether the device samples the formats of the HDR profile of ASTC.
    [[nodiscard]] bool hasAstcHdr() const noexcept {
        return astcHdr;
    }

    // The modes that the GPU resolves multisampled depth by, through the resolves of depth of Vulkan 1.2 or their extension with the second version of render passes, or none without them.
    [[nodiscard]] VkResolveModeFlags getDepthResolveModes() const noexcept {
        return depthResolveModes;
    }

    // Whether the fragment stages of the GPU run the basic, vote, arithmetic, ballot and shuffle functions of subgroups, which Vulkan 1.1 reports.
    [[nodiscard]] bool hasSubgroups() const noexcept {
        return subgroups;
    }

    // Whether passes draw several views at once, through the multiview of Vulkan 1.1.
    [[nodiscard]] bool hasMultiview() const noexcept {
        return multiview;
    }

    // Whether passes shade the regions of their attachments at the densities of a map, through `VK_EXT_fragment_density_map`, with attachments that are no subsampled images among them.
    [[nodiscard]] bool hasDensityMaps() const noexcept {
        return densityMaps;
    }

    // The side in pixels of the square tiles whose shading rate passes read from an image, through `VK_KHR_fragment_shading_rate`, or 0 without it.
    [[nodiscard]] int getShadingRateTile() const noexcept {
        return shadingRateTile;
    }

    // The most bytes of a buffer, which one allocation holds, through Vulkan 1.1 and, where the GPU names a limit of its buffers alone, Vulkan 1.3.
    [[nodiscard]] VkDeviceSize getMaxBufferSize() const noexcept {
        return maxBufferSize;
    }

    // Whether draws take their count from a buffer that the GPU wrote, through Vulkan 1.2 or `VK_KHR_draw_indirect_count`.
    [[nodiscard]] bool hasDrawIndirectCount() const noexcept {
        return drawIndirectCount;
    }

    // Whether the driver tells which pipelines it took from the cache instead of compiling them, through Vulkan 1.3 or `VK_EXT_pipeline_creation_feedback`.
    [[nodiscard]] bool hasPipelineFeedback() const noexcept {
        return pipelineFeedback;
    }

    [[nodiscard]] bool hasSwapchain() const noexcept {
        return swapchain;
    }

    // Whether presents carry ids that the device waits for until the display shows them, through `VK_KHR_present_id` and `VK_KHR_present_wait`.
    [[nodiscard]] bool hasPresentWait() const noexcept {
        return presentWait;
    }

    // Whether swapchains report when the display showed each present, through `VK_GOOGLE_display_timing`.
    [[nodiscard]] bool hasDisplayTiming() const noexcept {
        return displayTiming;
    }

    // Whether the device has the extensions of the buffers of the platform, which the frames that present with the transactions of the window draw into and the video frames of producers come in.
    [[nodiscard]] bool hasHardwareBuffers() const noexcept {
        return hardwareBuffers;
    }

    // Whether programs sample the frames of video in planes of YCbCr through the conversions of Vulkan into colors.
    [[nodiscard]] bool hasYcbcrConversions() const noexcept {
        return ycbcrConversions;
    }

    // How many bits of a timestamp of the queue count, or none where the queue measures no time.
    [[nodiscard]] std::uint32_t getTimestampBits() const noexcept {
        return timestampBits;
    }

    // The depth and stencil format of Vulkan that takes the place of `Depth24Stencil8`, which some GPUs lack.
    [[nodiscard]] VkFormat getDepthStencilFormat() const noexcept {
        return depthStencilFormat;
    }

    [[nodiscard]] bool canPresent(VkSurfaceKHR surface) const;
    [[nodiscard]] bool hasFormatFeatures(VkFormat format, VkFormatFeatureFlags features) const;

    // Names an object in the captures of GPU debuggers and in the messages of the validation layers.
    template <typename Handle> void setName(VkObjectType type, Handle handle, std::string_view name) const {
        if (!namesObjects || name.empty()) {
            return;
        }

        nameText.assign(name);
        const VkDebugUtilsObjectNameInfoEXT info{.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT, .pNext = nullptr, .objectType = type, .objectHandle = toHandle(handle), .pObjectName = nameText.c_str()};
        vkSetDebugUtilsObjectNameEXT(device, &info);
    }

    // The value of a handle of Vulkan as the 64 bits that debuggers and caches read, since the non-dispatchable handles are pointers on 64-bit systems and integers on 32-bit ones.
    template <typename Handle> [[nodiscard]] static std::uint64_t toHandle(Handle handle) noexcept {
        if constexpr (std::is_pointer_v<Handle>) {
            return static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(handle));
        } else {
            return static_cast<std::uint64_t>(handle);
        }
    }

    // Throws the failure of a call of Vulkan as a sentence that names what failed.
    static void check(VkResult result, std::string_view action);

    // Waits for the fence, and gives `VK_TIMEOUT` for a GPU that went silent.
    [[nodiscard]] VkResult waitForFence(VkFence fence) const;

  private:
    struct Candidate {
        VkPhysicalDevice device = VK_NULL_HANDLE;
        std::uint32_t queueFamily = 0;
        int score = -1;
        // The reason of the driver issue that rules the GPU out, when one does.
        std::string_view avoided{};
    };

    static constexpr VkDeviceSize kSmallestBlock = VkDeviceSize{16} * 1024 * 1024;
    static constexpr VkDeviceSize kLargestBlock = VkDeviceSize{256} * 1024 * 1024;
    static constexpr VkDeviceSize kBlocksInMemory = 64;

    [[nodiscard]] static Candidate rate(VkPhysicalDevice candidate, VkSurfaceKHR surface, DeviceOptions::Adapter preference);
    [[nodiscard]] static int score(VkPhysicalDeviceType type, DeviceOptions::Adapter preference) noexcept;
    [[nodiscard]] Candidate choose(VkSurfaceKHR surface, DeviceOptions::Adapter preference, DeviceRequestList& requests) const;
    void readMaxBufferSize();
    void createDevice(DeviceRequestList& requests);
    [[nodiscard]] int readShadingRateTile() const;
    [[nodiscard]] VkResult create(const VkDeviceCreateInfo& info, const DeviceRequest::Vulkan* creator);
    static void addRequestedExtensions(DeviceRequestList& requests, std::span<const VkExtensionProperties> available, std::vector<const char*>& extensions);
    [[nodiscard]] VkDeviceSize readAppMemory() const;
    void createAllocator();

    VkInstance instance = VK_NULL_HANDLE;
    VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkQueue queue = VK_NULL_HANDLE;
    std::uint32_t queueFamily = 0;
    VmaAllocator allocator = VK_NULL_HANDLE;
    VolkDeviceTable functions{};
    VkPhysicalDeviceProperties properties{};
    VkPhysicalDeviceFeatures enabledFeatures{};
    std::uint32_t apiVersion = VK_API_VERSION_1_1;
    std::uint32_t timestampBits = 0;
    VkFormat depthStencilFormat = VK_FORMAT_D24_UNORM_S8_UINT;
    VkResolveModeFlags depthResolveModes = 0;
    bool dynamicRendering = false;
    bool astcHdr = false;
    bool subgroups = false;
    VkDeviceSize maxBufferSize = 0;
    bool multiview = false;
    bool densityMaps = false;
    int shadingRateTile = 0;
    bool drawIndirectCount = false;
    bool swapchain = false;
    bool presentWait = false;
    bool displayTiming = false;
    bool pipelineFeedback = false;
    bool memoryBudget = false;
    bool hardwareBuffers = false;
    bool ycbcrConversions = false;
    bool namesObjects = false;
    // The text of the last name given to an object, kept so naming never allocates once it holds the longest name.
    mutable std::string nameText;
};

} // namespace haylen::gpu::vulkan
