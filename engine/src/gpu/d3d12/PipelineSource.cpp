#include "gpu/d3d12/PipelineSource.hpp"

#include <algorithm>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <utility>

#include "core/WideText.hpp"
#include "gpu/d3d12/PipelineLibrary.hpp"
#include "gpu/d3d12/StateDescriptions.hpp"
#include "gpu/d3d12/ViewInstancing.hpp"
#include "gpu/direct3d/Formats.hpp"

namespace haylen::gpu::d3d12 {

using direct3d::Formats;
using Microsoft::WRL::ComPtr;

PipelineSource::PipelineSource(const Device::PipelineDesc& desc, Program made, const Swapchain& swapchain) : program(std::move(made)), key(PipelineKey::ofPipeline(program.key, desc)), label(desc.label) {
    for (const Device::VertexAttribute& attribute : desc.attributes) {
        const bool instanced = desc.buffers[static_cast<std::size_t>(attribute.buffer)].perInstance;
        elements.push_back({.SemanticName = "TEXCOORD", .SemanticIndex = static_cast<UINT>(attribute.location), .Format = Formats::getVertexFormat(attribute.format), .InputSlot = static_cast<UINT>(attribute.buffer), .AlignedByteOffset = static_cast<UINT>(attribute.offset), .InputSlotClass = instanced ? D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA : D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, .InstanceDataStepRate = instanced ? 1U : 0U});
    }

    description.pRootSignature = program.signature.Get();
    description.VS = {.pShaderBytecode = program.vertexCode.getData(), .BytecodeLength = program.vertexCode.getSize()};
    description.PS = {.pShaderBytecode = program.fragmentCode.getData(), .BytecodeLength = program.fragmentCode.getSize()};
    description.BlendState = StateDescriptions::makeBlend(desc);
    description.SampleMask = UINT_MAX;
    description.RasterizerState = StateDescriptions::makeRasterizer(desc);
    description.DepthStencilState = StateDescriptions::makeDepthStencil(desc);
    description.InputLayout = {.pInputElementDescs = elements.data(), .NumElements = static_cast<UINT>(elements.size())};
    description.PrimitiveTopologyType = StateDescriptions::toTopologyType(desc.primitive);

    // Strips restart at the largest index, as on every other device.
    const bool strip = desc.primitive == Device::Primitive::TriangleStrip || desc.primitive == Device::Primitive::LineStrip;
    if (strip && desc.indexType != Device::IndexType::None) {
        description.IBStripCutValue = desc.indexType == Device::IndexType::Uint16 ? D3D12_INDEX_BUFFER_STRIP_CUT_VALUE_0xFFFF : D3D12_INDEX_BUFFER_STRIP_CUT_VALUE_0xFFFFFFFF;
    }

    if (desc.swapchain) {
        description.NumRenderTargets = 1;
        description.RTVFormats[0] = swapchain.color;
        description.DSVFormat = swapchain.depth ? Formats::getDepthFormat(Formats::kSwapchainDepthFormat) : DXGI_FORMAT_UNKNOWN;
        setSampleCount(swapchain.samples);
        return;
    }

    description.NumRenderTargets = static_cast<UINT>(desc.colors.size());
    for (std::size_t index = 0; index < desc.colors.size(); ++index) {
        description.RTVFormats[index] = Formats::getViewFormat(desc.colors[index].format);
    }

    description.DSVFormat = desc.depthStencil.format ? Formats::getDepthFormat(*desc.depthStencil.format) : DXGI_FORMAT_UNKNOWN;
    setSampleCount(std::max(1, desc.sampleCount));
}

void PipelineSource::setSampleCount(int value) noexcept {
    description.SampleDesc.Count = static_cast<UINT>(value);
}

// The key of the description leaves out what the swapchain settles, so the format and the sample count join it here.
ComPtr<ID3D12PipelineState> PipelineSource::make(PipelineLibrary& library) const {
    PipelineKey resolved = key;
    resolved.mix(static_cast<std::uint64_t>(description.RTVFormats[0]));
    resolved.mix(static_cast<std::uint64_t>(description.SampleDesc.Count));
    const ComPtr<ID3D12PipelineState> state = program.views == 1 ? library.make(resolved, description, label) : ViewInstancing::makePipeline(library, resolved, description, label);
    if (!label.empty()) {
        state->SetName(core::WideText::toWide(label).c_str());
    }

    return state;
}

} // namespace haylen::gpu::d3d12
