#include "gpu/support/d3d12/Direct3D12NativeCommands.hpp"

#include <array>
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

// The list reads the render target view as it records the clear, so the one view of the heap serves every clear.
void Direct3D12NativeCommands::clear(const gpu::Device::NativeScope& scope, const gpu::Device::NativeImage& image, math::Color color) {
    auto* commands = reinterpret_cast<ID3D12GraphicsCommandList*>(static_cast<std::uintptr_t>(scope.commands));
    auto* resource = reinterpret_cast<ID3D12Resource*>(static_cast<std::uintptr_t>(image.handle));
    D3D12_RENDER_TARGET_VIEW_DESC description{};
    description.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    description.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
    const D3D12_CPU_DESCRIPTOR_HANDLE view = views->GetCPUDescriptorHandleForHeapStart();
    device->CreateRenderTargetView(resource, &description, view);

    const std::array<float, 4> value{color.r, color.g, color.b, color.a};
    commands->ClearRenderTargetView(view, value.data(), 0, nullptr);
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
