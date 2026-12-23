#pragma once

#include <d3d12.h>
#include <wrl/client.h>

#include <string>
#include <vector>

#include "haylen/gpu/Device.hpp"

namespace haylen::gpu::d3d12 {

// What a graphics pipeline of Direct3D 12 is made from: the description of its state with the code, the root signature and the vertex elements that the description points to. It holds a copy of all it reads, so any thread makes the pipeline, and a pipeline of the swapchain is made again when the window takes another sample count.
class PipelineSource final {
  public:
    // The code of the program with its root signature and the views that its vertex stage draws.
    struct Program {
        Microsoft::WRL::ComPtr<ID3D12RootSignature> signature;
        Microsoft::WRL::ComPtr<ID3DBlob> vertexCode;
        Microsoft::WRL::ComPtr<ID3DBlob> fragmentCode;
        int views = 1;
    };

    // The color format and the sample count of the swapchain, which a pipeline that draws into it takes.
    struct Swapchain {
        DXGI_FORMAT color = DXGI_FORMAT_UNKNOWN;
        int samples = 1;
    };

    PipelineSource(const Device::PipelineDesc& desc, Program made, const Swapchain& swapchain);
    PipelineSource(const PipelineSource&) = delete;
    PipelineSource& operator=(const PipelineSource&) = delete;

    void setSampleCount(int value) noexcept;

    // Makes the pipeline and names it for the tools of the graphics API. Throws `std::runtime_error` when the driver refuses it.
    [[nodiscard]] Microsoft::WRL::ComPtr<ID3D12PipelineState> make(ID3D12Device& device) const;

  private:
    Program program;
    std::string label;
    std::vector<D3D12_INPUT_ELEMENT_DESC> elements;
    D3D12_GRAPHICS_PIPELINE_STATE_DESC description{};
};

} // namespace haylen::gpu::d3d12
