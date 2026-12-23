#include "gpu/vulkan/ComputeBuild.hpp"

#include <cstdint>
#include <format>

#include "gpu/vulkan/Context.hpp"
#include "gpu/vulkan/PipelineCache.hpp"

namespace haylen::gpu::vulkan {

VkPipeline ComputeBuild::create(PipelineCache& cache) const {
    const VkSpecializationInfo specialization{.mapEntryCount = static_cast<std::uint32_t>(stage.constants.size()), .pMapEntries = stage.constants.data(), .dataSize = stage.constantValues.size() * sizeof(VkBool32), .pData = stage.constantValues.data()};
    const VkSpecializationInfo* specialized = stage.constants.empty() ? nullptr : &specialization;
    const VkComputePipelineCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,
        .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .pNext = nullptr, .flags = 0, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = stage.module, .pName = stage.entry.c_str(), .pSpecializationInfo = specialized},
        .layout = layout,
        .basePipelineHandle = VK_NULL_HANDLE,
        .basePipelineIndex = -1,
    };
    VkPipeline pipeline = VK_NULL_HANDLE;
    Context::check(cache.make(info, pipeline), std::format("make the compute pipeline \"{}\"", label));
    return pipeline;
}

} // namespace haylen::gpu::vulkan
