#include "gpu/d3d11/BlockCopier.hpp"

#include <algorithm>

#include "gpu/direct3d/HResult.hpp"
#include "gpu/direct3d/ShaderCompiler.hpp"

namespace haylen::gpu::d3d11 {

using direct3d::HResult;
using Microsoft::WRL::ComPtr;

BlockCopier::BlockCopier(ID3D11Device& owner, direct3d::ShaderCompiler& shaders) : device(owner), compiler(shaders) {
    static_cast<void>(compiler.prepare({.compute = makeStage(), .label = kLabel}));

    D3D11_BUFFER_DESC made{};
    made.ByteWidth = 4 * sizeof(UINT);
    made.Usage = D3D11_USAGE_DEFAULT;
    made.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    HResult::check(device.CreateBuffer(&made, nullptr, constants.GetAddressOf()), "create the constants of the copies of blocks");
}

bool BlockCopier::takes(gpu::Device::PixelFormat format) noexcept {
    switch (format) {
    case gpu::Device::PixelFormat::Bc1:
    case gpu::Device::PixelFormat::Bc1Srgb:
    case gpu::Device::PixelFormat::Bc2:
    case gpu::Device::PixelFormat::Bc2Srgb:
    case gpu::Device::PixelFormat::Bc3:
    case gpu::Device::PixelFormat::Bc3Srgb:
    case gpu::Device::PixelFormat::Bc4:
    case gpu::Device::PixelFormat::Bc4Snorm:
    case gpu::Device::PixelFormat::Bc5:
    case gpu::Device::PixelFormat::Bc5Snorm:
        return true;
    default:
        return false;
    }
}

gpu::Device::StageCode BlockCopier::makeStage() noexcept {
    return {.source = kSource, .entry = "main", .profile = "cs_5_0"};
}

ID3D11ComputeShader& BlockCopier::getProgram() {
    if (program == nullptr) {
        const ComPtr<ID3DBlob> code = compiler.compile(makeStage(), kLabel);
        HResult::check(device.CreateComputeShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, program.GetAddressOf()), "create the compute shader of the copies of blocks");
    }

    return *program.Get();
}

const BlockCopier::Texels& BlockCopier::getTexels(const Region& region) {
    const bool wide = region.blockBytes == 16;
    Texels& held = texels[wide ? 1 : 0];
    if (held.width >= region.columns && held.height >= region.rows) {
        return held;
    }

    Texels grown{.width = std::max(held.width, region.columns), .height = std::max(held.height, region.rows)};
    D3D11_TEXTURE2D_DESC made{};
    made.Width = grown.width;
    made.Height = grown.height;
    made.MipLevels = 1;
    made.ArraySize = 1;
    made.Format = wide ? DXGI_FORMAT_R32G32B32A32_UINT : DXGI_FORMAT_R32G32_UINT;
    made.SampleDesc.Count = 1;
    made.Usage = D3D11_USAGE_DEFAULT;
    made.BindFlags = D3D11_BIND_UNORDERED_ACCESS;
    HResult::check(device.CreateTexture2D(&made, nullptr, grown.texture.GetAddressOf()), "create the texture of the copies of blocks");
    HResult::check(device.CreateUnorderedAccessView(grown.texture.Get(), nullptr, grown.view.GetAddressOf()), "create the unordered access view of the copies of blocks");
    held = grown;
    return held;
}

// The groups cover the last columns and rows whole, and a write past the texture reaches nothing.
void BlockCopier::copy(ID3D11DeviceContext& context, ID3D11ShaderResourceView& blocks, const Region& region, ID3D11Resource& destination, UINT subresource) {
    ID3D11ComputeShader& shader = getProgram();
    const Texels& target = getTexels(region);
    const std::array<UINT, 4> values{region.offset, region.rowPitch, region.blockBytes, 0};
    context.UpdateSubresource(constants.Get(), 0, nullptr, values.data(), 0, 0);

    ID3D11ShaderResourceView* source = &blocks;
    ID3D11UnorderedAccessView* written = target.view.Get();
    context.CSSetShader(&shader, nullptr, 0);
    context.CSSetConstantBuffers(0, 1, constants.GetAddressOf());
    context.CSSetShaderResources(0, 1, &source);
    context.CSSetUnorderedAccessViews(0, 1, &written, nullptr);
    context.Dispatch((region.columns + kGroupSize - 1) / kGroupSize, (region.rows + kGroupSize - 1) / kGroupSize, 1);

    source = nullptr;
    written = nullptr;
    context.CSSetShader(nullptr, nullptr, 0);
    context.CSSetShaderResources(0, 1, &source);
    context.CSSetUnorderedAccessViews(0, 1, &written, nullptr);

    const D3D11_BOX box{.left = 0, .top = 0, .front = 0, .right = region.columns, .bottom = region.rows, .back = 1};
    context.CopySubresourceRegion(&destination, subresource, 0, 0, 0, target.texture.Get(), 0, &box);
}

} // namespace haylen::gpu::d3d11
