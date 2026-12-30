#include "gpu/PipelineRules.hpp"

#include <format>
#include <stdexcept>

#include "gpu/ImageInfo.hpp"
#include "haylen/gpu/ContractError.hpp"

namespace haylen::gpu {

PipelineRules::Description PipelineRules::check(const Device::PipelineDesc& desc, const ProgramSlots::Description& program, const Device::Capabilities& capabilities) {
    if (program.compute) {
        throw ContractError(ContractError::Rule::Pipeline);
    }

    checkColorTargets(desc, capabilities);
    checkDepthStencil(desc, capabilities);
    checkVertexLayout(desc);
    checkSamples(desc, capabilities);
    if (desc.swapchain && desc.compileQueue != nullptr) {
        throw ContractError(ContractError::Rule::Pipeline);
    }

    // A program of several views draws only into the layers of offscreen attachments of one sample.
    if (program.views != 1 && (desc.swapchain || desc.sampleCount != 1)) {
        throw ContractError(ContractError::Rule::Pipeline);
    }

    Description description{.program = program, .bufferCount = desc.buffers.size(), .indexType = desc.indexType, .coarseShading = desc.coarseShading};
    for (std::size_t index = 0; index < desc.buffers.size(); ++index) {
        description.buffers[index] = desc.buffers[index];
    }

    Targets& targets = description.targets;
    targets.swapchain = desc.swapchain;
    if (desc.swapchain) {
        return description;
    }

    for (const Device::ColorTarget& color : desc.colors) {
        targets.colors[targets.colorCount++] = color.format;
    }

    targets.depthStencil = desc.depthStencil.format;
    targets.sampleCount = desc.sampleCount;
    targets.views = program.views;
    return description;
}

PipelineRules::Description PipelineRules::checkCompute(const ProgramSlots::Description& program) {
    if (!program.compute) {
        throw ContractError(ContractError::Rule::Pipeline);
    }

    return {.program = program};
}

// The attachments of a bundle take the formats, the samples and the views that the attachments of a pass take.
PipelineRules::Targets PipelineRules::checkBundle(const Device::BundleDesc& desc, const Device::Capabilities& capabilities) {
    if (desc.swapchain) {
        return {.swapchain = true};
    }

    if (desc.colors.size() > Device::kMaxColorTargets || (desc.colors.empty() && !desc.depthStencil)) {
        throw ContractError(ContractError::Rule::Bundle);
    }

    Targets targets{.depthStencil = desc.depthStencil, .sampleCount = desc.sampleCount, .views = desc.views};
    for (const Device::PixelFormat format : desc.colors) {
        if (ImageInfo::isDepth(format) || !capabilities.getFormat(format).render || !capabilities.takesSamples(format, desc.sampleCount)) {
            throw ContractError(ContractError::Rule::Bundle);
        }

        targets.colors[targets.colorCount++] = format;
    }

    if (desc.depthStencil && (!ImageInfo::isDepth(*desc.depthStencil) || !capabilities.takesSamples(*desc.depthStencil, desc.sampleCount))) {
        throw ContractError(ContractError::Rule::Bundle);
    }

    const bool multiview = desc.views == Device::kMultiviewViews && capabilities.multiview && desc.sampleCount == 1;
    if (desc.views != 1 && !multiview) {
        throw ContractError(ContractError::Rule::Bundle);
    }

    return targets;
}

void PipelineRules::requireReady(Device::PipelineState state) {
    if (state != Device::PipelineState::Ready) {
        throw ContractError(ContractError::Rule::PipelineCompile);
    }
}

// A device without independent blending applies the blend and the write mask of the first color to every color, so the engine never asks it for different ones.
void PipelineRules::checkColorTargets(const Device::PipelineDesc& desc, const Device::Capabilities& capabilities) {
    if (desc.colors.size() > Device::kMaxColorTargets || (desc.colors.empty() && !desc.depthStencil.format)) {
        throw ContractError(ContractError::Rule::Pipeline);
    }

    for (const Device::ColorTarget& color : desc.colors) {
        if (!capabilities.independentBlend && (color.blend != desc.colors.front().blend || color.writeMask != desc.colors.front().writeMask)) {
            throw ContractError(ContractError::Rule::Pipeline);
        }

        if (desc.swapchain) {
            continue;
        }

        if (ImageInfo::isDepth(color.format) || !capabilities.getFormat(color.format).render) {
            throw ContractError(ContractError::Rule::Pipeline);
        }

        if (color.blend.enabled && !capabilities.getFormat(color.format).blend) {
            throw ContractError(ContractError::Rule::Pipeline);
        }
    }
}

void PipelineRules::checkDepthStencil(const Device::PipelineDesc& desc, const Device::Capabilities& capabilities) {
    const Device::DepthStencil& state = desc.depthStencil;
    const bool tests = state.depthWrite || state.depthCompare != Device::CompareFunction::Always || state.stencilEnabled;
    if (state.format && !ImageInfo::isDepth(*state.format)) {
        throw ContractError(ContractError::Rule::Pipeline);
    }

    if (!state.format && tests) {
        throw ContractError(ContractError::Rule::Pipeline);
    }

    if (desc.swapchain && tests && !capabilities.windowDepth) {
        throw std::invalid_argument(std::format("The pipeline \"{}\" tests the depth or the stencil of the window, which carries none. Set \"window.depthStencil\" to \"true\" in \"haylen.json\", or draw into a render target with a depth of its own.", desc.label));
    }

    if (state.stencilEnabled && state.format && !ImageInfo::hasStencil(*state.format)) {
        throw ContractError(ContractError::Rule::Pipeline);
    }
}

void PipelineRules::checkVertexLayout(const Device::PipelineDesc& desc) {
    if (desc.buffers.size() > Device::kMaxVertexBuffers || desc.attributes.size() > Device::kMaxAttributes) {
        throw ContractError(ContractError::Rule::Pipeline);
    }

    for (const Device::VertexBufferLayout& layout : desc.buffers) {
        if (layout.stride <= 0 || layout.stride % 4 != 0) {
            throw ContractError(ContractError::Rule::Pipeline);
        }
    }

    for (const Device::VertexAttribute& attribute : desc.attributes) {
        if (attribute.buffer < 0 || attribute.buffer >= static_cast<int>(desc.buffers.size())) {
            throw ContractError(ContractError::Rule::Pipeline);
        }

        if (attribute.location < 0 || attribute.location >= static_cast<int>(Device::kMaxAttributes)) {
            throw ContractError(ContractError::Rule::Pipeline);
        }

        const int stride = desc.buffers[static_cast<std::size_t>(attribute.buffer)].stride;
        if (attribute.offset < 0 || attribute.offset % 4 != 0 || attribute.offset + Device::getSize(attribute.format) > stride) {
            throw ContractError(ContractError::Rule::Pipeline);
        }
    }
}

// An offscreen pipeline draws with the samples that every one of its attachments takes, while a pipeline of the swapchain takes the samples of the swapchain.
void PipelineRules::checkSamples(const Device::PipelineDesc& desc, const Device::Capabilities& capabilities) {
    if (desc.swapchain) {
        return;
    }

    if (desc.alphaToCoverage && desc.sampleCount == 1) {
        throw ContractError(ContractError::Rule::Pipeline);
    }

    for (const Device::ColorTarget& color : desc.colors) {
        if (!capabilities.takesSamples(color.format, desc.sampleCount)) {
            throw ContractError(ContractError::Rule::Pipeline);
        }
    }

    if (desc.depthStencil.format && !capabilities.takesSamples(*desc.depthStencil.format, desc.sampleCount)) {
        throw ContractError(ContractError::Rule::Pipeline);
    }
}

} // namespace haylen::gpu
