#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <volk.h>

#include "gpu/vulkan/StoredPipeline.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::gpu::vulkan {

class PipelineCache;

// A graphics pipeline ready to be created: its description and what the device resolved for it on the frame thread, its shader modules, its layout and the attachments it draws into. It holds a copy of all it reads, so any thread creates the pipeline while the device keeps the modules, the layout and the render pass.
class PipelineBuild final {
  public:
    // The modules of the stages with their entry points and the name of their program, and the specialization constants that both take.
    struct Stages {
        VkShaderModule vertex = VK_NULL_HANDLE;
        VkShaderModule fragment = VK_NULL_HANDLE;
        std::string vertexEntry;
        std::string fragmentEntry;
        std::string program;
        std::vector<VkSpecializationMapEntry> constants;
        std::vector<VkBool32> constantValues;
    };

    // The formats, the samples and the views of the attachments, with the compatible render pass of a device without dynamic rendering, whether a map of density shades the passes, and whether the passes may bring an image of shading rates.
    struct Targets {
        std::array<VkFormat, Device::kMaxColorTargets> colors{};
        std::uint32_t colorCount = 0;
        VkFormat depth = VK_FORMAT_UNDEFINED;
        VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
        std::uint32_t viewMask = 0;
        VkRenderPass renderPass = VK_NULL_HANDLE;
        bool foveated = false;
        bool shadingRates = false;
    };

    // A device without independent blending blends every color as the first one.
    PipelineBuild(std::shared_ptr<const StoredPipeline> description, Stages modules, const Targets& attachments, VkPipelineLayout arguments, bool independent) : source(std::move(description)), stages(std::move(modules)), targets(attachments), layout(arguments), independentBlend(independent) {}

    // Creates the pipeline through the cache, which Vulkan guards itself. Throws `std::runtime_error` when the driver refuses it.
    [[nodiscard]] VkPipeline create(PipelineCache& cache) const;

  private:
    std::shared_ptr<const StoredPipeline> source;
    Stages stages;
    Targets targets;
    VkPipelineLayout layout;
    bool independentBlend;
};

} // namespace haylen::gpu::vulkan
