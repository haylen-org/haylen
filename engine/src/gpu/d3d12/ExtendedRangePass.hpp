#pragma once

#include <d3d12.h>
#include <wrl/client.h>

namespace haylen::gpu::direct3d {
class ShaderCompiler;
}

namespace haylen::gpu::d3d12 {

// Draws the pass of `direct3d::ExtendedRange` into a buffer of a swapchain of extended range: one triangle that covers the buffer reads the image that the passes of the swapchain drew through a table of one view and the scale of the white from root constants. It compiles its shaders and makes its pipeline once, when the device that shows extended range is made.
class ExtendedRangePass final {
  public:
    // The buffer of the swapchain that a draw fills, with the table that holds the view of the drawn image, its size in pixels and the scale of the white of its monitor.
    struct Target {
        D3D12_CPU_DESCRIPTOR_HANDLE view{};
        D3D12_GPU_DESCRIPTOR_HANDLE source{};
        UINT width = 0;
        UINT height = 0;
        float whiteScale = 1.0F;
    };

    ExtendedRangePass(ID3D12Device& owner, direct3d::ShaderCompiler& compiler);
    ExtendedRangePass(const ExtendedRangePass&) = delete;
    ExtendedRangePass& operator=(const ExtendedRangePass&) = delete;
    ~ExtendedRangePass() = default;

    // Sets the root signature and the pipeline on the list and draws, so the draws after it set theirs again.
    void draw(ID3D12GraphicsCommandList4& list, const Target& target) const;

  private:
    void makeRootSignature();
    void makePipeline(direct3d::ShaderCompiler& compiler);

    ID3D12Device& device;
    Microsoft::WRL::ComPtr<ID3D12RootSignature> signature;
    Microsoft::WRL::ComPtr<ID3D12PipelineState> pipeline;
};

} // namespace haylen::gpu::d3d12
