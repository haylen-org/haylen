#include "gpu/Devices.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>

#include "gpu/GpuPreference.hpp"
#include "gpu/NullDevice.hpp"

#if defined(HAYLEN_GPU_PORT)
#include "haylen/port/PortDevice.hpp"
#endif
#if defined(HAYLEN_GPU_METAL)
#include "gpu/metal/Device.hpp"
#endif
#if defined(HAYLEN_GPU_DIRECT3D12)
#include "gpu/d3d12/Device.hpp"
#endif
#if defined(HAYLEN_GPU_DIRECT3D11)
#include "gpu/d3d11/Device.hpp"
#endif
#if defined(HAYLEN_GPU_VULKAN)
#include "gpu/vulkan/Device.hpp"
#endif
#if defined(HAYLEN_GPU_WEBGPU)
#include "gpu/webgpu/Device.hpp"
#endif
#if defined(HAYLEN_GPU_OPENGL) || defined(HAYLEN_GPU_OPENGLES) || defined(HAYLEN_GPU_WEBGL2)
#include "gpu/opengl/Device.hpp"
#endif

namespace haylen::gpu {

std::vector<Devices::Entry>& Devices::entries = *new std::vector<Entry>();

bool Devices::isCompiled(Device::Api api) noexcept {
    switch (api) {
#if defined(HAYLEN_GPU_PORT)
    case Device::Api::Port:
#endif
#if defined(HAYLEN_GPU_METAL)
    case Device::Api::Metal:
#endif
#if defined(HAYLEN_GPU_DIRECT3D12)
    case Device::Api::Direct3D12:
#endif
#if defined(HAYLEN_GPU_DIRECT3D11)
    case Device::Api::Direct3D11:
#endif
#if defined(HAYLEN_GPU_VULKAN)
    case Device::Api::Vulkan:
#endif
#if defined(HAYLEN_GPU_WEBGPU)
    case Device::Api::WebGpu:
#endif
#if defined(HAYLEN_GPU_OPENGL)
    case Device::Api::OpenGl:
#endif
#if defined(HAYLEN_GPU_OPENGLES)
    case Device::Api::OpenGlEs:
#endif
#if defined(HAYLEN_GPU_WEBGL2)
    case Device::Api::WebGl2:
#endif
        return true;
    default:
        return false;
    }
}

// The entries of owners that ended leave before every lookup.
Devices::Provider* Devices::findProvider(Device::Api api) {
    std::erase_if(entries, [](const Entry& entry) { return entry.owner.isEnded(); });
    const auto found = std::ranges::find(entries, api, &Entry::api);
    return found == entries.end() ? nullptr : found->provider.get();
}

std::vector<Device::Api> Devices::getApis() {
    std::vector<Device::Api> apis;
    for (const Device::Api api : kDefaultOrder) {
        if (isCompiled(api) || findProvider(api) != nullptr) {
            apis.push_back(api);
        }
    }

    return apis;
}

std::vector<Device::Api> Devices::order(std::span<const Device::Api> preferred) {
    const std::vector<Device::Api> available = getApis();
    std::vector<Device::Api> ordered;
    ordered.reserve(available.size());
    // clang-format off
    const auto add = [&ordered, &available](Device::Api api) {
        if (std::ranges::find(available, api) != available.end() && std::ranges::find(ordered, api) == ordered.end()) {
            ordered.push_back(api);
        }
    };
    // clang-format on
    std::ranges::for_each(preferred, add);
    std::ranges::for_each(available, add);
    return ordered;
}

void Devices::add(Device::Api api, std::unique_ptr<Provider> provider, core::Lifetime owner) {
    if (api == Device::Api::None) {
        throw std::runtime_error("The graphics API \"none\" names no device, so no provider can make its devices.");
    }

    if (findProvider(api) != nullptr) {
        throw std::runtime_error(std::format("The graphics API \"{}\" already has a provider of its devices. Keep one plugin that provides the devices of that API.", getApiName(api)));
    }

    entries.push_back({.api = api, .provider = std::move(provider), .owner = std::move(owner)});
}

bool Devices::usesGlContext(Device::Api api) noexcept {
    return api == Device::Api::OpenGl || api == Device::Api::OpenGlEs || api == Device::Api::WebGl2;
}

std::string_view Devices::getApiName(Device::Api api) noexcept {
    const auto found = std::ranges::find(Device::kApiNames, api, &std::pair<std::string_view, Device::Api>::second);
    return found == Device::kApiNames.end() ? Device::kApiNames.front().first : found->first;
}

std::optional<Device::Api> Devices::findApi(std::string_view name) noexcept {
    const auto found = std::ranges::find(Device::kApiNames, name, &std::pair<std::string_view, Device::Api>::first);
    if (found == Device::kApiNames.end() || found->second == Device::Api::None) {
        return std::nullopt;
    }

    return found->second;
}

bool Devices::prepare(Device::Api api, const DeviceOptions& options) {
    if (Provider* provider = findProvider(api)) {
        return provider->prepare(options);
    }

    GpuPreference::request(options.lowPower);
#if defined(HAYLEN_GPU_WEBGPU)
    if (api == Device::Api::WebGpu) {
        return webgpu::Connection::request(options) != webgpu::Connection::Status::Pending;
    }
#endif
    return true;
}

std::unique_ptr<Device> Devices::create(Device::Api api, const std::optional<Surface>& surface, const DeviceOptions& options) {
    if (Provider* provider = findProvider(api)) {
        return provider->create(surface, options);
    }

    switch (api) {
#if defined(HAYLEN_GPU_PORT)
    case Device::Api::Port:
        return port::PortDevice::create(surface, options);
#endif
#if defined(HAYLEN_GPU_METAL)
    case Device::Api::Metal:
        return metal::Device::create(surface, options);
#endif
#if defined(HAYLEN_GPU_DIRECT3D12)
    case Device::Api::Direct3D12:
        return d3d12::Device::create(surface, options);
#endif
#if defined(HAYLEN_GPU_DIRECT3D11)
    case Device::Api::Direct3D11:
        return d3d11::Device::create(surface, options);
#endif
#if defined(HAYLEN_GPU_VULKAN)
    case Device::Api::Vulkan:
        return vulkan::Device::create(surface, options);
#endif
#if defined(HAYLEN_GPU_WEBGPU)
    case Device::Api::WebGpu:
        return webgpu::Device::create(surface, options);
#endif
#if defined(HAYLEN_GPU_OPENGL)
    case Device::Api::OpenGl:
        return opengl::Device::create(api, surface, options);
#endif
#if defined(HAYLEN_GPU_OPENGLES)
    case Device::Api::OpenGlEs:
        return opengl::Device::create(api, surface, options);
#endif
#if defined(HAYLEN_GPU_WEBGL2)
    case Device::Api::WebGl2:
        return opengl::Device::create(api, surface, options);
#endif
    default:
        break;
    }

    throw std::runtime_error(std::format("This build has no device of the graphics API \"{}\". Add it to \"HAYLEN_GRAPHICS_APIS\" when the engine is built.", getApiName(api)));
}

std::unique_ptr<Device> Devices::createChecking(Device::Api api, Device::Language language) {
    return std::make_unique<NullDevice>(language, NullDevice::getDefaultCapabilities(), api);
}

} // namespace haylen::gpu
