#include "gpu/vulkan/PipelineBuild.hpp"

#include <cstddef>
#include <format>

#include "gpu/vulkan/Context.hpp"
#include "gpu/vulkan/Conversions.hpp"
#include "gpu/vulkan/PipelineCache.hpp"

namespace haylen::gpu::vulkan {

// A render pass that a map of density shades and one without it are incompatible in Vulkan, and so are the pipelines of dynamic rendering, which say that a map shades them.
VkPipeline PipelineBuild::create(PipelineCache& cache) const {
    const Device::PipelineDesc& desc = source->getDescription();
    const VkSpecializationInfo specialization{.mapEntryCount = static_cast<std::uint32_t>(stages.constants.size()), .pMapEntries = stages.constants.data(), .dataSize = stages.constantValues.size() * sizeof(VkBool32), .pData = stages.constantValues.data()};
    const VkSpecializationInfo* specialized = stages.constants.empty() ? nullptr : &specialization;
    const std::array<VkPipelineShaderStageCreateInfo, 2> stageInfos{{
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .pNext = nullptr, .flags = 0, .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = stages.vertex, .pName = stages.vertexEntry.c_str(), .pSpecializationInfo = specialized},
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .pNext = nullptr, .flags = 0, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = stages.fragment, .pName = stages.fragmentEntry.c_str(), .pSpecializationInfo = specialized},
    }};

    std::array<VkVertexInputBindingDescription, Device::kMaxVertexBuffers> bindings{};
    for (std::size_t index = 0; index < desc.buffers.size(); ++index) {
        bindings[index] = {.binding = static_cast<std::uint32_t>(index), .stride = static_cast<std::uint32_t>(desc.buffers[index].stride), .inputRate = desc.buffers[index].perInstance ? VK_VERTEX_INPUT_RATE_INSTANCE : VK_VERTEX_INPUT_RATE_VERTEX};
    }

    std::array<VkVertexInputAttributeDescription, Device::kMaxAttributes> attributes{};
    for (std::size_t index = 0; index < desc.attributes.size(); ++index) {
        const Device::VertexAttribute& attribute = desc.attributes[index];
        attributes[index] = {.location = static_cast<std::uint32_t>(attribute.location), .binding = static_cast<std::uint32_t>(attribute.buffer), .format = Conversions::toFormat(attribute.format), .offset = static_cast<std::uint32_t>(attribute.offset)};
    }

    const VkPipelineVertexInputStateCreateInfo vertexInput{.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO, .pNext = nullptr, .flags = 0, .vertexBindingDescriptionCount = static_cast<std::uint32_t>(desc.buffers.size()), .pVertexBindingDescriptions = bindings.data(), .vertexAttributeDescriptionCount = static_cast<std::uint32_t>(desc.attributes.size()), .pVertexAttributeDescriptions = attributes.data()};

    // Strips restart at the largest index, as on Metal and Direct3D.
    const bool strip = desc.primitive == Device::Primitive::TriangleStrip || desc.primitive == Device::Primitive::LineStrip;
    const VkPipelineInputAssemblyStateCreateInfo inputAssembly{.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, .pNext = nullptr, .flags = 0, .topology = Conversions::toTopology(desc.primitive), .primitiveRestartEnable = strip && desc.indexType != Device::IndexType::None ? VK_TRUE : VK_FALSE};
    const VkPipelineViewportStateCreateInfo viewport{.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .pNext = nullptr, .flags = 0, .viewportCount = 1, .pViewports = nullptr, .scissorCount = 1, .pScissors = nullptr};
    const bool biased = desc.depthStencil.depthBias != 0.0F || desc.depthStencil.depthBiasSlope != 0.0F;
    const VkPipelineRasterizationStateCreateInfo rasterization{.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO, .pNext = nullptr, .flags = 0, .depthClampEnable = VK_FALSE, .rasterizerDiscardEnable = VK_FALSE, .polygonMode = VK_POLYGON_MODE_FILL, .cullMode = Conversions::toCullMode(desc.cullMode), .frontFace = Conversions::toFrontFace(desc.frontFace), .depthBiasEnable = biased ? VK_TRUE : VK_FALSE, .depthBiasConstantFactor = desc.depthStencil.depthBias, .depthBiasClamp = 0.0F, .depthBiasSlopeFactor = desc.depthStencil.depthBiasSlope, .lineWidth = 1.0F};

    const VkPipelineMultisampleStateCreateInfo multisample{.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO, .pNext = nullptr, .flags = 0, .rasterizationSamples = targets.samples, .sampleShadingEnable = VK_FALSE, .minSampleShading = 0.0F, .pSampleMask = nullptr, .alphaToCoverageEnable = desc.alphaToCoverage ? VK_TRUE : VK_FALSE, .alphaToOneEnable = VK_FALSE};

    const Device::DepthStencil& depth = desc.depthStencil;
    // clang-format off
    const auto toStencilFace = [&depth](const Device::StencilFace& face) {
        return VkStencilOpState{.failOp = Conversions::toStencilOperation(face.fail), .passOp = Conversions::toStencilOperation(face.pass), .depthFailOp = Conversions::toStencilOperation(face.depthFail), .compareOp = Conversions::toCompare(face.compare), .compareMask = depth.stencilReadMask, .writeMask = depth.stencilWriteMask, .reference = 0};
    };
    // clang-format on
    const bool depthTested = targets.depth != VK_FORMAT_UNDEFINED && (depth.depthCompare != Device::CompareFunction::Always || depth.depthWrite);
    const VkPipelineDepthStencilStateCreateInfo depthStencil{.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO, .pNext = nullptr, .flags = 0, .depthTestEnable = depthTested ? VK_TRUE : VK_FALSE, .depthWriteEnable = depthTested && depth.depthWrite ? VK_TRUE : VK_FALSE, .depthCompareOp = Conversions::toCompare(depth.depthCompare), .depthBoundsTestEnable = VK_FALSE, .stencilTestEnable = targets.depth != VK_FORMAT_UNDEFINED && depth.stencilEnabled ? VK_TRUE : VK_FALSE, .front = toStencilFace(depth.stencilFront), .back = toStencilFace(depth.stencilBack), .minDepthBounds = 0.0F, .maxDepthBounds = 1.0F};

    std::array<VkPipelineColorBlendAttachmentState, Device::kMaxColorTargets> blends{};
    for (std::uint32_t index = 0; index < targets.colorCount; ++index) {
        const std::size_t blended = independentBlend ? index : 0;
        const Device::ColorTarget target = blended < desc.colors.size() ? desc.colors[blended] : Device::ColorTarget{};
        const Device::Blend& blend = target.blend;
        blends[index] = {.blendEnable = blend.enabled ? VK_TRUE : VK_FALSE, .srcColorBlendFactor = Conversions::toBlendFactor(blend.sourceColor), .dstColorBlendFactor = Conversions::toBlendFactor(blend.destinationColor), .colorBlendOp = Conversions::toBlendOperation(blend.colorOperation), .srcAlphaBlendFactor = Conversions::toBlendFactor(blend.sourceAlpha), .dstAlphaBlendFactor = Conversions::toBlendFactor(blend.destinationAlpha), .alphaBlendOp = Conversions::toBlendOperation(blend.alphaOperation), .colorWriteMask = Conversions::toColorMask(target.writeMask)};
    }

    const VkPipelineColorBlendStateCreateInfo colorBlend{.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, .pNext = nullptr, .flags = 0, .logicOpEnable = VK_FALSE, .logicOp = VK_LOGIC_OP_CLEAR, .attachmentCount = targets.colorCount, .pAttachments = blends.data(), .blendConstants = {}};

    const std::array<VkDynamicState, 4> dynamicStates{VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_BLEND_CONSTANTS, VK_DYNAMIC_STATE_STENCIL_REFERENCE};
    const VkPipelineDynamicStateCreateInfo dynamic{.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, .pNext = nullptr, .flags = 0, .dynamicStateCount = static_cast<std::uint32_t>(dynamicStates.size()), .pDynamicStates = dynamicStates.data()};

    // A device without dynamic rendering names the render pass that the pipeline draws in, and the others name none.
    const bool dynamicRendering = targets.renderPass == VK_NULL_HANDLE;
    const VkPipelineRenderingCreateInfo rendering{.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO, .pNext = nullptr, .viewMask = targets.viewMask, .colorAttachmentCount = targets.colorCount, .pColorAttachmentFormats = targets.colors.data(), .depthAttachmentFormat = targets.depth, .stencilAttachmentFormat = Conversions::hasStencil(targets.depth) ? targets.depth : VK_FORMAT_UNDEFINED};

    // Every pipeline that draws in a pass with an image of shading rates names it, and only a pipeline of coarse shading takes the rate of the image in the place of its own rate of one pixel.
    const VkPipelineFragmentShadingRateStateCreateInfoKHR shadingRate{.sType = VK_STRUCTURE_TYPE_PIPELINE_FRAGMENT_SHADING_RATE_STATE_CREATE_INFO_KHR, .pNext = &rendering, .fragmentSize = {.width = 1, .height = 1}, .combinerOps = {VK_FRAGMENT_SHADING_RATE_COMBINER_OP_KEEP_KHR, VK_FRAGMENT_SHADING_RATE_COMBINER_OP_REPLACE_KHR}};
    const bool coarse = targets.shadingRates && desc.coarseShading;
    const void* attachments = coarse ? static_cast<const void*>(&shadingRate) : &rendering;
    VkPipelineCreateFlags flags = 0;
    if (dynamicRendering && targets.foveated) {
        flags |= VK_PIPELINE_CREATE_RENDERING_FRAGMENT_DENSITY_MAP_ATTACHMENT_BIT_EXT;
    }

    if (targets.shadingRates) {
        flags |= VK_PIPELINE_CREATE_RENDERING_FRAGMENT_SHADING_RATE_ATTACHMENT_BIT_KHR;
    }

    const VkGraphicsPipelineCreateInfo info{
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .pNext = dynamicRendering ? attachments : nullptr,
        .flags = flags,
        .stageCount = static_cast<std::uint32_t>(stageInfos.size()),
        .pStages = stageInfos.data(),
        .pVertexInputState = &vertexInput,
        .pInputAssemblyState = &inputAssembly,
        .pTessellationState = nullptr,
        .pViewportState = &viewport,
        .pRasterizationState = &rasterization,
        .pMultisampleState = &multisample,
        .pDepthStencilState = &depthStencil,
        .pColorBlendState = &colorBlend,
        .pDynamicState = &dynamic,
        .layout = layout,
        .renderPass = targets.renderPass,
        .subpass = 0,
        .basePipelineHandle = VK_NULL_HANDLE,
        .basePipelineIndex = 0,
    };
    VkPipeline pipeline = VK_NULL_HANDLE;
    Context::check(cache.make(info, pipeline), std::format("make the pipeline \"{}\" of the program \"{}\"", desc.label, stages.program));
    return pipeline;
}

} // namespace haylen::gpu::vulkan
