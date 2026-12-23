#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include <volk.h>

#include "haylen/gpu/Device.hpp"

namespace haylen::gpu::vulkan {

class Context;

// The conversions from YCbCr to RGB of the frames of video that the device samples, each with the sampler that reads through it, which the frame slots of programs take as their immutable sampler. One conversion serves every frame of the same format and colors, and the conversions live as long as the device.
class YcbcrConversions final {
  public:
    // The format of a frame of video and how its colors convert, as the buffer of the platform describes them to Vulkan.
    struct Settings {
        VkFormat format = VK_FORMAT_UNDEFINED;
        // The format of the driver of a buffer whose format Vulkan does not name, which `format` then leaves undefined.
        std::uint64_t externalFormat = 0;
        VkSamplerYcbcrModelConversion model = VK_SAMPLER_YCBCR_MODEL_CONVERSION_YCBCR_709;
        VkSamplerYcbcrRange range = VK_SAMPLER_YCBCR_RANGE_ITU_NARROW;
        std::array<VkComponentSwizzle, 4> components{};
        VkChromaLocation xChromaOffset = VK_CHROMA_LOCATION_COSITED_EVEN;
        VkChromaLocation yChromaOffset = VK_CHROMA_LOCATION_COSITED_EVEN;
        VkFilter filter = VK_FILTER_NEAREST;

        friend bool operator==(const Settings&, const Settings&) = default;
    };

    // A conversion and the sampler that reads through it.
    struct Conversion {
        VkSamplerYcbcrConversion conversion = VK_NULL_HANDLE;
        VkSampler sampler = VK_NULL_HANDLE;
    };

    // The model and the range of Vulkan that convert the colors of a frame of the matrix and the range of the contract, or those that the driver suggests for the buffer where the producer knows none.
    [[nodiscard]] static VkSamplerYcbcrModelConversion toModel(gpu::ColorMatrix matrix, VkSamplerYcbcrModelConversion suggested) noexcept;
    [[nodiscard]] static VkSamplerYcbcrRange toRange(gpu::ColorRange range, VkSamplerYcbcrRange suggested) noexcept;

    explicit YcbcrConversions(const Context& owner) noexcept : context(owner) {}
    ~YcbcrConversions();
    YcbcrConversions(const YcbcrConversions&) = delete;
    YcbcrConversions& operator=(const YcbcrConversions&) = delete;

    // The conversion of the settings, made the first time a frame needs it with the structure that names the external format of the settings, such as the `VkExternalFormatANDROID` of a buffer of Android. Throws `std::runtime_error` when Vulkan refuses it.
    [[nodiscard]] Conversion get(const Settings& settings, const void* externalFormat);

  private:
    struct Entry {
        Settings settings;
        Conversion conversion;
    };

    const Context& context;
    std::vector<Entry> entries;
};

} // namespace haylen::gpu::vulkan
