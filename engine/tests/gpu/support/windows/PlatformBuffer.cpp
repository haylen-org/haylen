#include "gpu/support/PlatformBuffer.hpp"

#include <d3d11_4.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <vector>

#if defined(HAYLEN_GPU_VULKAN)
#include <volk.h>
#endif

namespace haylen::test {

class PlatformBuffer::Native final {
  public:
    Native() = default;
    Native(const Native&) = delete;
    Native& operator=(const Native&) = delete;

    ~Native() {
        if (textureHandle != nullptr) {
            CloseHandle(textureHandle);
        }

        if (fenceHandle != nullptr) {
            CloseHandle(fenceHandle);
        }
    }

    Microsoft::WRL::ComPtr<ID3D11Device5> device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext4> context;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
    Microsoft::WRL::ComPtr<ID3D11Fence> fence;
    HANDLE textureHandle = nullptr;
    HANDLE fenceHandle = nullptr;

    [[nodiscard]] static std::uint8_t toByte(float value) noexcept {
        return static_cast<std::uint8_t>(std::lround(value * 255.0F));
    }

    // The GPU of the device that imports the buffer, which shares textures only with devices on the same GPU.
    [[nodiscard]] static LUID getAdapterLuid(const gpu::Device& importer) {
        const gpu::NativeHandles handles = importer.getNativeHandles();
        if (handles.api == gpu::Api::Direct3D12) {
            return reinterpret_cast<ID3D12Device*>(static_cast<std::uintptr_t>(handles.device))->GetAdapterLuid();
        }

#if defined(HAYLEN_GPU_VULKAN)
        if (handles.api == gpu::Api::Vulkan) {
            return getVulkanLuid(handles);
        }
#endif

        if (handles.api != gpu::Api::Direct3D11) {
            throw std::runtime_error("The GPU tests share textures of Direct3D 11 only with the devices of Direct3D 11, Direct3D 12 and Vulkan.");
        }

        Microsoft::WRL::ComPtr<IDXGIDevice> dxgiDevice;
        Microsoft::WRL::ComPtr<IDXGIAdapter> adapter;
        DXGI_ADAPTER_DESC description{};
        auto* device = reinterpret_cast<ID3D11Device*>(static_cast<std::uintptr_t>(handles.device));
        if (FAILED(device->QueryInterface(IID_PPV_ARGS(dxgiDevice.GetAddressOf()))) || FAILED(dxgiDevice->GetAdapter(adapter.GetAddressOf())) || FAILED(adapter->GetDesc(&description))) {
            throw std::runtime_error("The GPU tests found no GPU of the device of Direct3D 11.");
        }

        return description.AdapterLuid;
    }

#if defined(HAYLEN_GPU_VULKAN)
    [[nodiscard]] static LUID getVulkanLuid(const gpu::NativeHandles& handles) {
        VkPhysicalDeviceIDProperties identity{};
        identity.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ID_PROPERTIES;
        VkPhysicalDeviceProperties2 properties{};
        properties.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2;
        properties.pNext = &identity;
        vkGetPhysicalDeviceProperties2(reinterpret_cast<VkPhysicalDevice>(static_cast<std::uintptr_t>(handles.physicalDevice)), &properties);
        if (identity.deviceLUIDValid != VK_TRUE) {
            throw std::runtime_error("The GPU of the device of Vulkan names no adapter of Windows.");
        }

        LUID luid{};
        std::memcpy(&luid, identity.deviceLUID, sizeof(luid));
        return luid;
    }
#endif

    static void check(HRESULT result, const char* message) {
        if (FAILED(result)) {
            throw std::runtime_error(message);
        }
    }
};

// The texture is one that shaders sample, shared by an NT handle, and the fence, shared the same way, reaches 1 once the device of the producer finished writing it, as the textures that a video decoder hands over are.
PlatformBuffer::PlatformBuffer(const gpu::Device& importer, gpu::Device::ExternalFrame::Kind kind, int width, int height, math::Color color) : native(std::make_unique<Native>()), bufferKind(kind), bufferWidth(width), bufferHeight(height) {
    if (kind != gpu::Device::ExternalFrame::Kind::SharedHandle) {
        throw std::runtime_error("The GPU tests make only shared textures of Direct3D 11 on Windows.");
    }

    Microsoft::WRL::ComPtr<IDXGIFactory4> factory;
    Microsoft::WRL::ComPtr<IDXGIAdapter1> adapter;
    Native::check(CreateDXGIFactory1(IID_PPV_ARGS(factory.GetAddressOf())), "Windows made no DXGI factory for the test.");
    Native::check(factory->EnumAdapterByLuid(Native::getAdapterLuid(importer), IID_PPV_ARGS(adapter.GetAddressOf())), "Windows found no GPU of the device for the test.");

    Microsoft::WRL::ComPtr<ID3D11Device> made;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> immediate;
    Native::check(D3D11CreateDevice(adapter.Get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, made.GetAddressOf(), nullptr, immediate.GetAddressOf()), "Windows made no device of Direct3D 11 for the test.");
    Native::check(made.As(&native->device), "The device of the test lacks Direct3D 11.4.");
    Native::check(immediate.As(&native->context), "The context of the test lacks Direct3D 11.4.");

    const std::array<std::uint8_t, 4> texel{Native::toByte(color.r), Native::toByte(color.g), Native::toByte(color.b), Native::toByte(color.a)};
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * texel.size());
    for (std::size_t offset = 0; offset < pixels.size(); offset += texel.size()) {
        std::copy(texel.begin(), texel.end(), pixels.begin() + static_cast<std::ptrdiff_t>(offset));
    }

    D3D11_TEXTURE2D_DESC description{};
    description.Width = static_cast<UINT>(width);
    description.Height = static_cast<UINT>(height);
    description.MipLevels = 1;
    description.ArraySize = 1;
    description.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    description.SampleDesc.Count = 1;
    description.Usage = D3D11_USAGE_DEFAULT;
    description.BindFlags = static_cast<UINT>(D3D11_BIND_SHADER_RESOURCE) | static_cast<UINT>(D3D11_BIND_RENDER_TARGET);
    description.MiscFlags = static_cast<UINT>(D3D11_RESOURCE_MISC_SHARED) | static_cast<UINT>(D3D11_RESOURCE_MISC_SHARED_NTHANDLE);
    const D3D11_SUBRESOURCE_DATA initial{.pSysMem = pixels.data(), .SysMemPitch = static_cast<UINT>(width) * static_cast<UINT>(texel.size()), .SysMemSlicePitch = 0};
    Native::check(native->device->CreateTexture2D(&description, &initial, native->texture.GetAddressOf()), "Direct3D 11 made no shared texture for the test.");

    Microsoft::WRL::ComPtr<IDXGIResource1> resource;
    Native::check(native->texture.As(&resource), "The shared texture of the test is no DXGI resource.");
    Native::check(resource->CreateSharedHandle(nullptr, DXGI_SHARED_RESOURCE_READ | DXGI_SHARED_RESOURCE_WRITE, nullptr, &native->textureHandle), "Direct3D 11 shared no texture for the test.");

    Native::check(native->device->CreateFence(0, D3D11_FENCE_FLAG_SHARED, IID_PPV_ARGS(native->fence.GetAddressOf())), "Direct3D 11 made no shared fence for the test.");
    Native::check(native->fence->CreateSharedHandle(nullptr, GENERIC_ALL, nullptr, &native->fenceHandle), "Direct3D 11 shared no fence for the test.");
    Native::check(native->context->Signal(native->fence.Get(), 1), "Direct3D 11 signaled no fence for the test.");
    native->context->Flush();
}

PlatformBuffer::~PlatformBuffer() = default;

// The producer keeps the texture and the fence open while the frame lives, as a producer that hands its textures to the engine does.
gpu::Device::ExternalFrame PlatformBuffer::makeFrame() {
    const auto texture = static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(native->textureHandle));
    const auto fence = static_cast<std::int64_t>(reinterpret_cast<std::uintptr_t>(native->fenceHandle));
    return {.kind = bufferKind, .handle = texture, .width = bufferWidth, .height = bufferHeight, .format = gpu::Device::ExternalFrame::Format::Rgba8, .fence = fence, .fenceValue = 1, .release = [this]() { ++releases; }};
}

} // namespace haylen::test
