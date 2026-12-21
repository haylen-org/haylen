#pragma once

#include <variant>

#include <volk.h>

#include <vk_mem_alloc.h>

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

    using Object = std::variant<Buffer, Image, ImageView, Sampler, ShaderModule, Pipeline, Framebuffer, DescriptorSet>;
    using Queue = RetireQueue<Object>;

    static void destroy(const Context& context, const Object& object) noexcept;
};

} // namespace haylen::gpu::vulkan
