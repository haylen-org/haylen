#include "gpu/support/d3d11/Direct3D11ImageOwner.hpp"

#include <cstddef>
#include <cstring>
#include <stdexcept>

namespace haylen::test {

Direct3D11ImageOwner::Direct3D11ImageOwner(const gpu::NativeHandles& handles, int width, int height) : device(reinterpret_cast<ID3D11Device*>(static_cast<std::uintptr_t>(handles.device))), imageWidth(width), imageHeight(height) {
    device->GetImmediateContext(context.GetAddressOf());

    D3D11_TEXTURE2D_DESC description{};
    description.Width = static_cast<UINT>(width);
    description.Height = static_cast<UINT>(height);
    description.MipLevels = 1;
    description.ArraySize = 1;
    description.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    description.SampleDesc.Count = 1;
    description.Usage = D3D11_USAGE_DEFAULT;
    description.BindFlags = static_cast<UINT>(D3D11_BIND_RENDER_TARGET);
    check(device->CreateTexture2D(&description, nullptr, texture.GetAddressOf()), "Direct3D 11 made no texture for the test.");
}

gpu::Device::ExternalImage Direct3D11ImageOwner::describe() const {
    return {.handle = reinterpret_cast<std::uintptr_t>(texture.Get()), .width = imageWidth, .height = imageHeight, .label = "haylen-test-owned"};
}

// The copy runs after what the device recorded in the immediate context, and mapping the staging texture waits for it.
std::vector<std::uint8_t> Direct3D11ImageOwner::read() {
    D3D11_TEXTURE2D_DESC description{};
    texture->GetDesc(&description);
    description.Usage = D3D11_USAGE_STAGING;
    description.BindFlags = 0;
    description.CPUAccessFlags = static_cast<UINT>(D3D11_CPU_ACCESS_READ);
    Microsoft::WRL::ComPtr<ID3D11Texture2D> staging;
    check(device->CreateTexture2D(&description, nullptr, staging.GetAddressOf()), "Direct3D 11 made no staging texture that the test reads.");
    context->CopyResource(staging.Get(), texture.Get());

    D3D11_MAPPED_SUBRESOURCE mapped{};
    check(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped), "Direct3D 11 mapped no staging texture that the test reads.");
    const std::size_t rowBytes = static_cast<std::size_t>(imageWidth) * 4U;
    std::vector<std::uint8_t> pixels(rowBytes * static_cast<std::size_t>(imageHeight));
    const auto* rows = static_cast<const std::uint8_t*>(mapped.pData);
    for (int row = 0; row < imageHeight; ++row) {
        std::memcpy(pixels.data() + (static_cast<std::size_t>(row) * rowBytes), rows + (static_cast<std::size_t>(row) * mapped.RowPitch), rowBytes);
    }

    context->Unmap(staging.Get(), 0);
    return pixels;
}

// Direct3D counts the references to the texture, so the last reference of its owner is the last one once the device let go of its views.
::testing::AssertionResult Direct3D11ImageOwner::release() {
    const unsigned long remaining = texture.Reset();
    if (remaining != 0) {
        return ::testing::AssertionFailure() << "Something besides its owner still holds " << remaining << " references to the texture.";
    }

    return ::testing::AssertionSuccess();
}

void Direct3D11ImageOwner::check(HRESULT result, const char* message) {
    if (FAILED(result)) {
        throw std::runtime_error(message);
    }
}

} // namespace haylen::test
