#pragma once

#include <variant>

#include <volk.h>

#include <vk_mem_alloc.h>

#include "gpu/FrameHold.hpp"
#include "gpu/RetireQueue.hpp"

namespace haylen::gpu::vulkan {

class Context;

// The objects of Vulkan that wait in the retire queue of the device for the frames that may still use them before they are destroyed.
class Retired final {
  public:
    struct Buffer {
        VkBuffer buffer = VK_NULL_HANDLE;
        VmaAllocation allocation = VK_NULL_HANDLE;
    };

    struct Image {
        VkImage image = VK_NULL_HANDLE;
        VmaAllocation allocation = VK_NULL_HANDLE;
    };

    struct ImageView {
        VkImageView view = VK_NULL_HANDLE;
    };

    struct Sampler {
        VkSampler sampler = VK_NULL_HANDLE;
    };

    struct ShaderModule {
        VkShaderModule module = VK_NULL_HANDLE;
    };

    struct Pipeline {
        VkPipeline pipeline = VK_NULL_HANDLE;
    };

    struct Framebuffer {
        VkFramebuffer framebuffer = VK_NULL_HANDLE;
    };

    struct DescriptorSet {
        VkDescriptorPool pool = VK_NULL_HANDLE;
        VkDescriptorSet set = VK_NULL_HANDLE;
    };

    struct Semaphore {
        VkSemaphore semaphore = VK_NULL_HANDLE;
    };

    struct QueryPool {
        VkQueryPool pool = VK_NULL_HANDLE;
    };

    // An image over a frame of a buffer of the platform with the memory that holds the buffer, whose producer hears through the hold that the device let go of it once both are gone.
    struct Frame {
        VkImage image = VK_NULL_HANDLE;
        VkDeviceMemory memory = VK_NULL_HANDLE;
        FrameHold hold{};
    };

    using Object = std::variant<Buffer, Image, ImageView, Sampler, ShaderModule, Pipeline, Framebuffer, DescriptorSet, Semaphore, QueryPool, Frame>;
    using Queue = RetireQueue<Object>;

    static void destroy(const Context& context, Object& object) noexcept;
};

} // namespace haylen::gpu::vulkan
