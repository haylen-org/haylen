#include "gpu/vulkan/YcbcrConversions.hpp"

#include <algorithm>

#include "gpu/vulkan/Context.hpp"

namespace haylen::gpu::vulkan {

YcbcrConversions::~YcbcrConversions() {
    const VolkDeviceTable& vk = context.getFunctions();
    for (const Entry& entry : entries) {
        vk.vkDestroySampler(context.getDevice(), entry.conversion.sampler, nullptr);
        vk.vkDestroySamplerYcbcrConversion(context.getDevice(), entry.conversion.conversion, nullptr);
    }
}

// The sampler of a conversion filters as its chroma does and clamps to the edges, as Vulkan asks of every sampler with a conversion.
YcbcrConversions::Conversion YcbcrConversions::get(const Settings& settings, const void* externalFormat) {
    const auto found = std::ranges::find(entries, settings, &Entry::settings);
    if (found != entries.end()) {
        return found->conversion;
    }

    entries.reserve(entries.size() + 1);
    const VolkDeviceTable& vk = context.getFunctions();
    const VkDevice device = context.getDevice();
    const VkSamplerYcbcrConversionCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_SAMPLER_YCBCR_CONVERSION_CREATE_INFO,
        .pNext = externalFormat,
        .format = settings.format,
        .ycbcrModel = settings.model,
        .ycbcrRange = settings.range,
        .components = {settings.components[0], settings.components[1], settings.components[2], settings.components[3]},
        .xChromaOffset = settings.xChromaOffset,
        .yChromaOffset = settings.yChromaOffset,
        .chromaFilter = settings.filter,
        .forceExplicitReconstruction = VK_FALSE,
    };
    Conversion made;
    Context::check(vk.vkCreateSamplerYcbcrConversion(device, &info, nullptr, &made.conversion), "make the conversion of the colors of a video frame");

    const VkSamplerYcbcrConversionInfo chained{.sType = VK_STRUCTURE_TYPE_SAMPLER_YCBCR_CONVERSION_INFO, .pNext = nullptr, .conversion = made.conversion};
    const VkSamplerCreateInfo samplerInfo{
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .pNext = &chained,
        .flags = 0,
        .magFilter = settings.filter,
        .minFilter = settings.filter,
        .mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .mipLodBias = 0.0F,
        .anisotropyEnable = VK_FALSE,
        .maxAnisotropy = 1.0F,
        .compareEnable = VK_FALSE,
        .compareOp = VK_COMPARE_OP_ALWAYS,
        .minLod = 0.0F,
        .maxLod = 0.0F,
        .borderColor = VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK,
        .unnormalizedCoordinates = VK_FALSE,
    };
    const VkResult result = vk.vkCreateSampler(device, &samplerInfo, nullptr, &made.sampler);
    if (result != VK_SUCCESS) {
        vk.vkDestroySamplerYcbcrConversion(device, made.conversion, nullptr);
    }

    Context::check(result, "make the sampler of a video frame");
    context.setName(VK_OBJECT_TYPE_SAMPLER, made.sampler, "haylen-video-frames");
    entries.push_back({.settings = settings, .conversion = made});
    return made;
}

VkSamplerYcbcrModelConversion YcbcrConversions::toModel(gpu::ColorMatrix matrix, VkSamplerYcbcrModelConversion suggested) noexcept {
    switch (matrix) {
    case gpu::ColorMatrix::Unknown:
        return suggested;
    case gpu::ColorMatrix::Bt601:
        return VK_SAMPLER_YCBCR_MODEL_CONVERSION_YCBCR_601;
    case gpu::ColorMatrix::Bt709:
        return VK_SAMPLER_YCBCR_MODEL_CONVERSION_YCBCR_709;
    case gpu::ColorMatrix::Bt2020:
        return VK_SAMPLER_YCBCR_MODEL_CONVERSION_YCBCR_2020;
    }

    return suggested;
}

VkSamplerYcbcrRange YcbcrConversions::toRange(gpu::ColorRange range, VkSamplerYcbcrRange suggested) noexcept {
    switch (range) {
    case gpu::ColorRange::Unknown:
        return suggested;
    case gpu::ColorRange::Video:
        return VK_SAMPLER_YCBCR_RANGE_ITU_NARROW;
    case gpu::ColorRange::Full:
        return VK_SAMPLER_YCBCR_RANGE_ITU_FULL;
    }

    return suggested;
}

} // namespace haylen::gpu::vulkan
