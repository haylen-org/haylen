#include "gpu/openxr/Direct3D12Binding.hpp"

#include <d3d12.h>

#include <openxr/openxr_platform.h>

#include <string>

namespace haylen::gpu::openxr {

Api Direct3D12Binding::getApi() const noexcept {
    return Api::Direct3D12;
}

const char* Direct3D12Binding::getExtension() const noexcept {
    return XR_KHR_D3D12_ENABLE_EXTENSION_NAME;
}

// The runtime composes on the adapter of its headset, so the device draws there, at the oldest feature level that the runtime takes or a newer one.
DeviceRequirements Direct3D12Binding::require(XrInstance instance, XrSystemId system) {
    const auto getRequirements = load<PFN_xrGetD3D12GraphicsRequirementsKHR>(instance, "xrGetD3D12GraphicsRequirementsKHR");
    XrGraphicsRequirementsD3D12KHR needs{.type = XR_TYPE_GRAPHICS_REQUIREMENTS_D3D12_KHR, .next = nullptr, .adapterLuid = {}, .minFeatureLevel = {}};
    Results::check(getRequirements(instance, system, &needs), "tell the adapter and the feature level of Direct3D 12 that it takes");
    const auto level = static_cast<unsigned>(needs.minFeatureLevel);
    const DeviceRequirements::Version oldest{.major = static_cast<int>((level >> 12U) & 0xFU), .minor = static_cast<int>((level >> 8U) & 0xFU)};
    const std::uint64_t adapter = (static_cast<std::uint64_t>(static_cast<std::uint32_t>(needs.adapterLuid.HighPart)) << 32U) | needs.adapterLuid.LowPart;
    return {.owner = std::string(kOwner), .oldest = oldest, .adapter = adapter};
}

XrSession Direct3D12Binding::createSession(XrInstance instance, XrSystemId system, const NativeHandles& handles, const void* next) {
    const XrGraphicsBindingD3D12KHR binding{.type = XR_TYPE_GRAPHICS_BINDING_D3D12_KHR, .next = next, .device = toPointer<ID3D12Device*>(handles.device), .queue = toPointer<ID3D12CommandQueue*>(handles.queue)};
    return create(instance, system, &binding);
}

std::int64_t Direct3D12Binding::toFormat(Device::PixelFormat format) const noexcept {
    switch (format) {
    case Device::PixelFormat::Rgba8Srgb:
        return DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    case Device::PixelFormat::Rgba16Float:
        return DXGI_FORMAT_R16G16B16A16_FLOAT;
    default:
        return 0;
    }
}

std::vector<std::uint64_t> Direct3D12Binding::readImages(XrSwapchain swapchain) {
    const std::vector<XrSwapchainImageD3D12KHR> images = enumerate<XrSwapchainImageD3D12KHR>(swapchain, XR_TYPE_SWAPCHAIN_IMAGE_D3D12_KHR);
    std::vector<std::uint64_t> handles;
    handles.reserve(images.size());
    for (const XrSwapchainImageD3D12KHR& image : images) {
        handles.push_back(toHandle(image.texture));
    }

    return handles;
}

} // namespace haylen::gpu::openxr
