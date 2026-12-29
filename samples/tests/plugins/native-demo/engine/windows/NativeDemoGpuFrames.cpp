#include "NativeDemoGpuFrames.hpp"

#include <d3d11_4.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <stdexcept>

namespace native_demo_plugin {

// Shared textures of Direct3D 11 in BGRA8 that a device of Direct3D 11 of the part fills, with one shared fence whose value grows with every frame, as a video decoder of Windows hands its textures over.
struct NativeDemoGpuFrames::Native {
    struct Buffer {
        Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
        HANDLE handle = nullptr;
    };

    Native() = default;
    Native(const Native&) = delete;
    Native& operator=(const Native&) = delete;

    ~Native() {
        for (const Buffer& buffer : buffers) {
            if (buffer.handle != nullptr) {
                CloseHandle(buffer.handle);
            }
        }

        if (fenceHandle != nullptr) {
            CloseHandle(fenceHandle);
        }
    }

    Microsoft::WRL::ComPtr<ID3D11Device5> device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext4> context;
    Microsoft::WRL::ComPtr<ID3D11Fence> fence;
    HANDLE fenceHandle = nullptr;
    std::uint64_t fenceValue = 0;
    std::array<Buffer, kBuffers> buffers{};
    std::uint32_t width = 0;
    std::uint32_t height = 0;

    static void check(HRESULT result, const char* message) {
        if (FAILED(result)) {
            throw std::runtime_error(message);
        }
    }
};

std::uint32_t NativeDemoGpuFrames::getKind() const noexcept {
    return HAYLEN_GPU_FRAME_KIND_SHARED_HANDLE;
}

// The textures share the GPU of the app, whose LUID the adapter holds, since Windows shares textures only between devices of one GPU.
std::shared_ptr<NativeDemoGpuFrames::Native> NativeDemoGpuFrames::open(std::uint64_t adapter, std::uint32_t width, std::uint32_t height) {
    if (adapter == 0) {
        throw std::runtime_error("The graphics device of the app names no adapter of Windows to share textures with.");
    }

    auto made = std::make_shared<Native>();
    made->width = width;
    made->height = height;
    Microsoft::WRL::ComPtr<IDXGIFactory4> factory;
    Microsoft::WRL::ComPtr<IDXGIAdapter1> gpu;
    const LUID luid{.LowPart = static_cast<DWORD>(adapter & 0xFFFFFFFFU), .HighPart = static_cast<LONG>(adapter >> 32U)};
    Native::check(CreateDXGIFactory1(IID_PPV_ARGS(factory.GetAddressOf())), "Windows made no DXGI factory for the video.");
    Native::check(factory->EnumAdapterByLuid(luid, IID_PPV_ARGS(gpu.GetAddressOf())), "Windows found no GPU of the app for the video.");

    Microsoft::WRL::ComPtr<ID3D11Device> device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
    Native::check(D3D11CreateDevice(gpu.Get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, device.GetAddressOf(), nullptr, context.GetAddressOf()), "Windows made no device of Direct3D 11 for the video.");
    Native::check(device.As(&made->device), "The device of Direct3D 11 of the video lacks Direct3D 11.4.");
    Native::check(context.As(&made->context), "The context of Direct3D 11 of the video lacks Direct3D 11.4.");

    D3D11_TEXTURE2D_DESC description{};
    description.Width = width;
    description.Height = height;
    description.MipLevels = 1;
    description.ArraySize = 1;
    description.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    description.SampleDesc.Count = 1;
    description.Usage = D3D11_USAGE_DEFAULT;
    description.BindFlags = static_cast<UINT>(D3D11_BIND_SHADER_RESOURCE) | static_cast<UINT>(D3D11_BIND_RENDER_TARGET);
    description.MiscFlags = static_cast<UINT>(D3D11_RESOURCE_MISC_SHARED) | static_cast<UINT>(D3D11_RESOURCE_MISC_SHARED_NTHANDLE);
    for (Native::Buffer& buffer : made->buffers) {
        Microsoft::WRL::ComPtr<IDXGIResource1> resource;
        Native::check(made->device->CreateTexture2D(&description, nullptr, buffer.texture.GetAddressOf()), "Direct3D 11 made no shared texture for the video.");
        Native::check(buffer.texture.As(&resource), "The shared texture of the video is no DXGI resource.");
        Native::check(resource->CreateSharedHandle(nullptr, DXGI_SHARED_RESOURCE_READ | DXGI_SHARED_RESOURCE_WRITE, nullptr, &buffer.handle), "Direct3D 11 shared no texture for the video.");
    }

    Native::check(made->device->CreateFence(0, D3D11_FENCE_FLAG_SHARED, IID_PPV_ARGS(made->fence.GetAddressOf())), "Direct3D 11 made no shared fence for the video.");
    Native::check(made->fence->CreateSharedHandle(nullptr, GENERIC_ALL, nullptr, &made->fenceHandle), "Direct3D 11 shared no fence for the video.");
    return made;
}

// The context copies the pixels into the texture on the GPU and signals the next value of the fence once the copy is done.
void NativeDemoGpuFrames::fill(Native& native, std::size_t index, std::span<const std::uint8_t> pixels, HaylenGpuPlatformFrame& frame) {
    const Native::Buffer& buffer = native.buffers[index];
    native.context->UpdateSubresource(buffer.texture.Get(), 0, nullptr, pixels.data(), native.width * 4, 0);
    ++native.fenceValue;
    Native::check(native.context->Signal(native.fence.Get(), native.fenceValue), "Direct3D 11 signaled no fence for the video.");
    native.context->Flush();

    frame.handle = static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(buffer.handle));
    frame.width = native.width;
    frame.height = native.height;
    frame.hasFence = true;
    frame.fence = static_cast<std::int64_t>(reinterpret_cast<std::uintptr_t>(native.fenceHandle));
    frame.fenceValue = native.fenceValue;
}

} // namespace native_demo_plugin
