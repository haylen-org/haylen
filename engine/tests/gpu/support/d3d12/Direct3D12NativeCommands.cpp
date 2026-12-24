#include "gpu/support/d3d12/Direct3D12NativeCommands.hpp"

#include <cstdint>
#include <stdexcept>

namespace haylen::test {

Direct3D12NativeCommands::Direct3D12NativeCommands(const gpu::NativeHandles& handles) : device(reinterpret_cast<ID3D12Device*>(static_cast<std::uintptr_t>(handles.device))) {
    const D3D12_DESCRIPTOR_HEAP_DESC heap{.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV, .NumDescriptors = 1, .Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE, .NodeMask = 0};
    if (FAILED(device->CreateDescriptorHeap(&heap, IID_PPV_ARGS(views.GetAddressOf())))) {
        throw std::runtime_error("Direct3D 12 made no heap of views for the test.");
    }
}

std::uint32_t Direct3D12NativeCommands::getClearState() const {
    return static_cast<std::uint32_t>(D3D12_RESOURCE_STATE_RENDER_TARGET);
}

// The list reads the render target view as it records the clear, so the one view of the heap serves every clear. A render pass clears to any color, while the debug layer warns of a `ClearRenderTargetView` to a color that the image was not made with.
void Direct3D12NativeCommands::clear(const gpu::Device::NativeScope& scope, const gpu::Device::NativeImage& image, math::Color color) {
    Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> list(reinterpret_cast<ID3D12GraphicsCommandList*>(static_cast<std::uintptr_t>(scope.commands)));
    Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList4> commands;
    if (FAILED(list.As(&commands))) {
        throw std::runtime_error("Direct3D 12 records no render passes for the test.");
    }

    auto* resource = reinterpret_cast<ID3D12Resource*>(static_cast<std::uintptr_t>(image.handle));
    D3D12_RENDER_TARGET_VIEW_DESC description{};
    description.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    description.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
    const D3D12_CPU_DESCRIPTOR_HANDLE view = views->GetCPUDescriptorHandleForHeapStart();
    device->CreateRenderTargetView(resource, &description, view);

    D3D12_RENDER_PASS_RENDER_TARGET_DESC target{};
    target.cpuDescriptor = view;
    target.BeginningAccess.Type = D3D12_RENDER_PASS_BEGINNING_ACCESS_TYPE_CLEAR;
    target.BeginningAccess.Clear.ClearValue = {.Format = description.Format, .Color = {color.r, color.g, color.b, color.a}};
    target.EndingAccess.Type = D3D12_RENDER_PASS_ENDING_ACCESS_TYPE_PRESERVE;
    commands->BeginRenderPass(1, &target, nullptr, D3D12_RENDER_PASS_FLAG_NONE);
    commands->EndRenderPass();
}

bool Direct3D12NativeCommands::takeGpu() {
    Microsoft::WRL::ComPtr<ID3D12Device5> removable;
    if (FAILED(device.As(&removable))) {
        return false;
    }

    removable->RemoveDevice();
    return true;
}

} // namespace haylen::test
