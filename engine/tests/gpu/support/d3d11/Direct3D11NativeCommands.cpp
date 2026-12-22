#include "gpu/support/d3d11/Direct3D11NativeCommands.hpp"

#include <array>
#include <cstdint>
#include <stdexcept>

namespace haylen::test {

Direct3D11NativeCommands::Direct3D11NativeCommands(const gpu::NativeHandles& handles) : device(reinterpret_cast<ID3D11Device*>(static_cast<std::uintptr_t>(handles.device))) {}

// Direct3D 11 tracks how every resource is used, so a scope asks for no state.
std::uint32_t Direct3D11NativeCommands::getClearState() const {
    return 0;
}

void Direct3D11NativeCommands::clear(const gpu::Device::NativeScope& scope, const gpu::Device::NativeImage& image, math::Color color) {
    auto* context = reinterpret_cast<ID3D11DeviceContext*>(static_cast<std::uintptr_t>(scope.commands));
    auto* resource = reinterpret_cast<ID3D11Resource*>(static_cast<std::uintptr_t>(image.handle));
    D3D11_RENDER_TARGET_VIEW_DESC description{};
    description.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    description.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> view;
    if (FAILED(device->CreateRenderTargetView(resource, &description, view.GetAddressOf()))) {
        throw std::runtime_error("Direct3D 11 made no view that clears the image of the test.");
    }

    const std::array<float, 4> value{color.r, color.g, color.b, color.a};
    context->ClearRenderTargetView(view.Get(), value.data());
}

} // namespace haylen::test
