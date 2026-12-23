#include "gpu/d3d12/ViewInstancing.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>

#include "gpu/d3d12/PipelineStateStream.hpp"
#include "gpu/direct3d/HResult.hpp"

namespace haylen::gpu::d3d12 {

using direct3d::HResult;
using Microsoft::WRL::ComPtr;

bool ViewInstancing::isSupported(ID3D12Device& device) {
    D3D12_FEATURE_DATA_D3D12_OPTIONS3 options{};
    const HRESULT result = device.CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS3, &options, sizeof(options));
    return SUCCEEDED(result) && options.ViewInstancingTier != D3D12_VIEW_INSTANCING_TIER_NOT_SUPPORTED;
}

ComPtr<ID3D12PipelineState> ViewInstancing::makePipeline(ID3D12Device& device, const D3D12_GRAPHICS_PIPELINE_STATE_DESC& description, std::string_view label) {
    std::array<D3D12_VIEW_INSTANCE_LOCATION, static_cast<std::size_t>(Device::kMultiviewViews)> locations{};
    for (UINT view = 0; view < locations.size(); ++view) {
        locations[view] = {.ViewportArrayIndex = 0, .RenderTargetArrayIndex = view};
    }

    D3D12_RT_FORMAT_ARRAY colors{.RTFormats = {}, .NumRenderTargets = description.NumRenderTargets};
    std::ranges::copy(description.RTVFormats, colors.RTFormats);
    const D3D12_VIEW_INSTANCING_DESC views{.ViewInstanceCount = static_cast<UINT>(locations.size()), .pViewInstanceLocations = locations.data(), .Flags = D3D12_VIEW_INSTANCING_FLAG_NONE};

    PipelineStateStream stream;
    stream.add(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_ROOT_SIGNATURE, description.pRootSignature);
    stream.add(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_VS, description.VS);
    stream.add(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_PS, description.PS);
    stream.add(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_BLEND, description.BlendState);
    stream.add(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_SAMPLE_MASK, description.SampleMask);
    stream.add(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_RASTERIZER, description.RasterizerState);
    stream.add(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_DEPTH_STENCIL, description.DepthStencilState);
    stream.add(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_INPUT_LAYOUT, description.InputLayout);
    stream.add(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_IB_STRIP_CUT_VALUE, description.IBStripCutValue);
    stream.add(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_PRIMITIVE_TOPOLOGY, description.PrimitiveTopologyType);
    stream.add(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_RENDER_TARGET_FORMATS, colors);
    stream.add(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_DEPTH_STENCIL_FORMAT, description.DSVFormat);
    stream.add(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_SAMPLE_DESC, description.SampleDesc);
    stream.add(D3D12_PIPELINE_STATE_SUBOBJECT_TYPE_VIEW_INSTANCING, views);

    ComPtr<ID3D12Device2> streams;
    HResult::check(device.QueryInterface(IID_PPV_ARGS(streams.GetAddressOf())), "reach the pipelines of several views of Direct3D 12");
    const D3D12_PIPELINE_STATE_STREAM_DESC streamed = stream.getDescription();
    ComPtr<ID3D12PipelineState> state;
    HResult::check(streams->CreatePipelineState(&streamed, IID_PPV_ARGS(state.GetAddressOf())), std::format("create the pipeline \"{}\" of two views", label));
    return state;
}

} // namespace haylen::gpu::d3d12
