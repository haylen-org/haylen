#include "gpu/direct3d/Adapter.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <stdexcept>

#include "core/WideText.hpp"
#include "gpu/direct3d/HResult.hpp"
#include "haylen/core/Log.hpp"

namespace haylen::gpu::direct3d {

using Microsoft::WRL::ComPtr;

ComPtr<IDXGIFactory6> Adapter::createFactory(bool validation) {
    ComPtr<IDXGIFactory6> factory;
    if (validation) {
        const HRESULT result = CreateDXGIFactory2(DXGI_CREATE_FACTORY_DEBUG, IID_PPV_ARGS(factory.GetAddressOf()));
        if (SUCCEEDED(result)) {
            return factory;
        }

        core::Log::warning("The graphics device runs without the debug layer of DXGI, because {}. Add the optional feature \"Graphics Tools\" of Windows to validate it.", HResult::describe(result));
    }

    HResult::check(CreateDXGIFactory2(0, IID_PPV_ARGS(factory.GetAddressOf())), "create the factory of DXGI, which needs Windows 10 version 1803 or later");
    return factory;
}

std::vector<ComPtr<IDXGIAdapter1>> Adapter::list(IDXGIFactory6& factory, bool lowPower) {
    const DXGI_GPU_PREFERENCE preference = lowPower ? DXGI_GPU_PREFERENCE_MINIMUM_POWER : DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE;
    std::vector<ComPtr<IDXGIAdapter1>> adapters;
    for (UINT index = 0;; ++index) {
        ComPtr<IDXGIAdapter1> adapter;
        const HRESULT result = factory.EnumAdapterByGpuPreference(index, preference, IID_PPV_ARGS(adapter.GetAddressOf()));
        if (result == DXGI_ERROR_NOT_FOUND) {
            break;
        }

        HResult::check(result, "list the GPUs of the machine");

        DXGI_ADAPTER_DESC1 desc{};
        adapter->GetDesc1(&desc);
        if ((desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) == 0) {
            adapters.push_back(std::move(adapter));
        }
    }

    ComPtr<IDXGIAdapter1> warp;
    if (SUCCEEDED(factory.EnumWarpAdapter(IID_PPV_ARGS(warp.GetAddressOf())))) {
        adapters.push_back(std::move(warp));
    }

    return adapters;
}

std::vector<ComPtr<IDXGIAdapter1>> Adapter::choose(IDXGIFactory6& factory, const DeviceOptions& options) {
    std::vector<ComPtr<IDXGIAdapter1>> adapters;
    if (options.requirements != nullptr && options.requirements->adapter) {
        const std::uint64_t named = *options.requirements->adapter;
        const LUID luid{.LowPart = static_cast<DWORD>(named & 0xFFFFFFFFU), .HighPart = static_cast<LONG>(named >> 32U)};
        ComPtr<IDXGIAdapter1> adapter;
        if (FAILED(factory.EnumAdapterByLuid(luid, IID_PPV_ARGS(adapter.GetAddressOf())))) {
            throw std::runtime_error(std::format("{} composes with a GPU that Windows does not list.", options.requirements->owner));
        }

        adapters.push_back(std::move(adapter));
        return adapters;
    }

    if (options.adapter != DeviceOptions::Adapter::Software) {
        return list(factory, options.adapter == DeviceOptions::Adapter::LowPower);
    }

    adapters.push_back(getSoftware(factory));
    return adapters;
}

// A feature level is its major version in the fourth hexadecimal digit and its minor version in the third, as `D3D_FEATURE_LEVEL_11_1` is `0xb100`.
D3D_FEATURE_LEVEL Adapter::getOldestLevel(const DeviceOptions& options, D3D_FEATURE_LEVEL oldest) noexcept {
    if (options.requirements == nullptr) {
        return oldest;
    }

    const DeviceRequirements::Version& version = options.requirements->oldest;
    const auto asked = static_cast<D3D_FEATURE_LEVEL>((version.major << 12) | (version.minor << 8));
    return std::max(asked, oldest);
}

ComPtr<IDXGIAdapter1> Adapter::getSoftware(IDXGIFactory6& factory) {
    ComPtr<IDXGIAdapter1> warp;
    HResult::check(factory.EnumWarpAdapter(IID_PPV_ARGS(warp.GetAddressOf())), "find WARP, the software rasterizer of Windows");
    return warp;
}

std::string Adapter::getName(IDXGIAdapter1& adapter) {
    DXGI_ADAPTER_DESC1 desc{};
    adapter.GetDesc1(&desc);
    return core::WideText::toUtf8(desc.Description);
}

std::uint64_t Adapter::getLuid(IDXGIAdapter1& adapter) {
    DXGI_ADAPTER_DESC1 desc{};
    adapter.GetDesc1(&desc);
    const auto high = static_cast<std::uint64_t>(static_cast<std::uint32_t>(desc.AdapterLuid.HighPart));
    return (high << 32U) | desc.AdapterLuid.LowPart;
}

bool Adapter::canTear(IDXGIFactory6& factory) noexcept {
    BOOL allowed = FALSE;
    return SUCCEEDED(factory.CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &allowed, sizeof(allowed))) && allowed == TRUE;
}

} // namespace haylen::gpu::direct3d
