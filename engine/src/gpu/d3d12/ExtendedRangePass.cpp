#include "gpu/d3d12/ExtendedRangePass.hpp"

#include <array>
#include <bit>
#include <climits>
#include <format>
#include <stdexcept>
#include <string>

#include "gpu/d3d12/StateDescriptions.hpp"
#include "gpu/direct3d/ExtendedRange.hpp"
#include "gpu/direct3d/HResult.hpp"
#include "gpu/direct3d/ShaderCompiler.hpp"

namespace haylen::gpu::d3d12 {

using direct3d::ExtendedRange;
using direct3d::HResult;
using Microsoft::WRL::ComPtr;

ExtendedRangePass::ExtendedRangePass(ID3D12Device& owner, direct3d::ShaderCompiler& compiler) : device(owner) {
    makeRootSignature();
    makePipeline(compiler);
}

// The draw reads the scale of the white from root constants and the drawn image through a table of one view, which it loads texel by texel without a sampler.
void ExtendedRangePass::makeRootSignature() {
    const D3D12_DESCRIPTOR_RANGE1 range{.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV, .NumDescriptors = 1, .BaseShaderRegister = 0, .RegisterSpace = 0, .Flags = D3D12_DESCRIPTOR_RANGE_FLAG_NONE, .OffsetInDescriptorsFromTableStart = 0};
    std::array<D3D12_ROOT_PARAMETER1, 2> parameters{};
    parameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    parameters[0].Constants = {.ShaderRegister = 0, .RegisterSpace = 0, .Num32BitValues = ExtendedRange::kConstants};
    parameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    parameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    parameters[1].DescriptorTable = {.NumDescriptorRanges = 1, .pDescriptorRanges = &range};
    parameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    D3D12_VERSIONED_ROOT_SIGNATURE_DESC description{};
    description.Version = D3D_ROOT_SIGNATURE_VERSION_1_1;
    description.Desc_1_1.NumParameters = static_cast<UINT>(parameters.size());
    description.Desc_1_1.pParameters = parameters.data();
    description.Desc_1_1.Flags = D3D12_ROOT_SIGNATURE_FLAG_DENY_VERTEX_SHADER_ROOT_ACCESS | D3D12_ROOT_SIGNATURE_FLAG_DENY_HULL_SHADER_ROOT_ACCESS | D3D12_ROOT_SIGNATURE_FLAG_DENY_DOMAIN_SHADER_ROOT_ACCESS | D3D12_ROOT_SIGNATURE_FLAG_DENY_GEOMETRY_SHADER_ROOT_ACCESS;

    ComPtr<ID3DBlob> serialized;
    ComPtr<ID3DBlob> errors;
    if (FAILED(D3D12SerializeVersionedRootSignature(&description, serialized.GetAddressOf(), errors.GetAddressOf()))) {
        const std::string reason = errors != nullptr ? std::string(static_cast<const char*>(errors->GetBufferPointer()), errors->GetBufferSize()) : "Direct3D 12 refused it.";
        throw std::runtime_error(std::format("The root signature of the pass of extended range could not be built: {}", reason));
    }

    HResult::check(device.CreateRootSignature(0, serialized->GetBufferPointer(), serialized->GetBufferSize(), IID_PPV_ARGS(signature.GetAddressOf())), "create the root signature of the pass of extended range");
    signature->SetName(L"haylen-extended-range");
}

// A pipeline of the defaults of a description draws without blending, culling or depth, into the one buffer of the swapchain.
void ExtendedRangePass::makePipeline(direct3d::ShaderCompiler& compiler) {
    const ComPtr<ID3DBlob> vertexCode = compiler.compile(ExtendedRange::getVertexStage(), ExtendedRange::kLabel);
    const ComPtr<ID3DBlob> fragmentCode = compiler.compile(ExtendedRange::getFragmentStage(), ExtendedRange::kLabel);

    const gpu::Device::PipelineDesc plain{};
    D3D12_GRAPHICS_PIPELINE_STATE_DESC state{};
    state.pRootSignature = signature.Get();
    state.VS = {.pShaderBytecode = vertexCode->GetBufferPointer(), .BytecodeLength = vertexCode->GetBufferSize()};
    state.PS = {.pShaderBytecode = fragmentCode->GetBufferPointer(), .BytecodeLength = fragmentCode->GetBufferSize()};
    state.BlendState = StateDescriptions::makeBlend(plain);
    state.SampleMask = UINT_MAX;
    state.RasterizerState = StateDescriptions::makeRasterizer(plain);
    state.DepthStencilState = StateDescriptions::makeDepthStencil(plain);
    state.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    state.NumRenderTargets = 1;
    state.RTVFormats[0] = ExtendedRange::kColor;
    state.SampleDesc.Count = 1;

    HResult::check(device.CreateGraphicsPipelineState(&state, IID_PPV_ARGS(pipeline.GetAddressOf())), "create the pipeline of the pass of extended range");
    pipeline->SetName(L"haylen-extended-range");
}

// The draw covers the whole buffer, so its render pass discards what the buffer held before.
void ExtendedRangePass::draw(ID3D12GraphicsCommandList4& list, const Target& target) const {
    list.SetGraphicsRootSignature(signature.Get());
    list.SetPipelineState(pipeline.Get());
    list.IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    D3D12_RENDER_PASS_RENDER_TARGET_DESC color{};
    color.cpuDescriptor = target.view;
    color.BeginningAccess.Type = D3D12_RENDER_PASS_BEGINNING_ACCESS_TYPE_DISCARD;
    color.EndingAccess.Type = D3D12_RENDER_PASS_ENDING_ACCESS_TYPE_PRESERVE;
    list.BeginRenderPass(1, &color, nullptr, D3D12_RENDER_PASS_FLAG_NONE);

    const D3D12_VIEWPORT viewport{.TopLeftX = 0.0F, .TopLeftY = 0.0F, .Width = static_cast<float>(target.width), .Height = static_cast<float>(target.height), .MinDepth = 0.0F, .MaxDepth = 1.0F};
    const D3D12_RECT scissor{.left = 0, .top = 0, .right = static_cast<LONG>(target.width), .bottom = static_cast<LONG>(target.height)};
    list.RSSetViewports(1, &viewport);
    list.RSSetScissorRects(1, &scissor);

    const std::array<UINT, ExtendedRange::kConstants> constants{std::bit_cast<UINT>(target.whiteScale), 0, 0, 0};
    list.SetGraphicsRoot32BitConstants(0, ExtendedRange::kConstants, constants.data(), 0);
    list.SetGraphicsRootDescriptorTable(1, target.source);
    list.DrawInstanced(3, 1, 0, 0);
    list.EndRenderPass();
}

} // namespace haylen::gpu::d3d12
