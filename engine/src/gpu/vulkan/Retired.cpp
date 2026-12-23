#include "gpu/vulkan/Retired.hpp"

#include "gpu/vulkan/Context.hpp"

namespace haylen::gpu::vulkan {

void Retired::destroy(const Context& context, Object& object) noexcept {
    const VkDevice device = context.getDevice();
    const VolkDeviceTable& vk = context.getFunctions();
    if (const auto* buffer = std::get_if<Buffer>(&object)) {
        vmaDestroyBuffer(context.getAllocator(), buffer->buffer, buffer->allocation);
    } else if (const auto* image = std::get_if<Image>(&object)) {
        vmaDestroyImage(context.getAllocator(), image->image, image->allocation);
    } else if (const auto* view = std::get_if<ImageView>(&object)) {
        vk.vkDestroyImageView(device, view->view, nullptr);
    } else if (const auto* sampler = std::get_if<Sampler>(&object)) {
        vk.vkDestroySampler(device, sampler->sampler, nullptr);
    } else if (const auto* module = std::get_if<ShaderModule>(&object)) {
        vk.vkDestroyShaderModule(device, module->module, nullptr);
    } else if (const auto* pipeline = std::get_if<Pipeline>(&object)) {
        vk.vkDestroyPipeline(device, pipeline->pipeline, nullptr);
    } else if (const auto* framebuffer = std::get_if<Framebuffer>(&object)) {
        vk.vkDestroyFramebuffer(device, framebuffer->framebuffer, nullptr);
    } else if (const auto* set = std::get_if<DescriptorSet>(&object)) {
        vk.vkFreeDescriptorSets(device, set->pool, 1, &set->set);
    } else if (const auto* semaphore = std::get_if<Semaphore>(&object)) {
        vk.vkDestroySemaphore(device, semaphore->semaphore, nullptr);
    } else if (const auto* queries = std::get_if<QueryPool>(&object)) {
        vk.vkDestroyQueryPool(device, queries->pool, nullptr);
    } else if (auto* frame = std::get_if<Frame>(&object)) {
        vk.vkDestroyImage(device, frame->image, nullptr);
        vk.vkFreeMemory(device, frame->memory, nullptr);
        frame->hold.end();
    }
}

} // namespace haylen::gpu::vulkan
