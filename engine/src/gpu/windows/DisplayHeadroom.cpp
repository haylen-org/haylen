#include "gpu/windows/DisplayHeadroom.hpp"

#include <dxgi1_6.h>
#include <wrl/client.h>

#include <algorithm>
#include <string_view>
#include <vector>

namespace haylen::gpu {

// A monitor shows light above the white of standard content only while Windows drives it in high dynamic range, whose output DXGI describes in the color space of Rec. 2100 with the peak brightness of the monitor in nits, and the headroom is that peak over the SDR white.
float DisplayHeadroom::find(HMONITOR monitor) {
    const float sdrWhite = findSdrWhite(monitor);
    Microsoft::WRL::ComPtr<IDXGIFactory1> factory;
    if (sdrWhite <= 0.0F || FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) {
        return 1.0F;
    }

    Microsoft::WRL::ComPtr<IDXGIAdapter1> adapter;
    for (UINT adapterIndex = 0; factory->EnumAdapters1(adapterIndex, &adapter) != DXGI_ERROR_NOT_FOUND; ++adapterIndex) {
        Microsoft::WRL::ComPtr<IDXGIOutput> output;
        for (UINT outputIndex = 0; adapter->EnumOutputs(outputIndex, &output) != DXGI_ERROR_NOT_FOUND; ++outputIndex) {
            Microsoft::WRL::ComPtr<IDXGIOutput6> described;
            DXGI_OUTPUT_DESC1 description{};
            if (FAILED(output.As(&described)) || FAILED(described->GetDesc1(&description)) || description.Monitor != monitor) {
                continue;
            }

            if (description.ColorSpace != DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020) {
                return 1.0F;
            }

            return std::max(description.MaxLuminance / sdrWhite, 1.0F);
        }
    }

    return 1.0F;
}

// The paths of the display configuration join the source that a monitor of the desktop draws from to the monitor itself, which holds the SDR white in thousandths of `kLinearWhite`.
float DisplayHeadroom::findSdrWhite(HMONITOR monitor) {
    MONITORINFOEXW info{};
    info.cbSize = sizeof(info);
    if (GetMonitorInfoW(monitor, &info) == FALSE) {
        return 0.0F;
    }

    UINT32 pathCount = 0;
    UINT32 modeCount = 0;
    if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &pathCount, &modeCount) != ERROR_SUCCESS) {
        return 0.0F;
    }

    std::vector<DISPLAYCONFIG_PATH_INFO> paths(pathCount);
    std::vector<DISPLAYCONFIG_MODE_INFO> modes(modeCount);
    if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &pathCount, paths.data(), &modeCount, modes.data(), nullptr) != ERROR_SUCCESS) {
        return 0.0F;
    }

    const std::wstring_view device = info.szDevice;
    for (UINT32 index = 0; index < pathCount; ++index) {
        const DISPLAYCONFIG_PATH_INFO& path = paths[index];
        DISPLAYCONFIG_SOURCE_DEVICE_NAME source{};
        source.header = {.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME, .size = static_cast<UINT32>(sizeof(source)), .adapterId = path.sourceInfo.adapterId, .id = path.sourceInfo.id};
        if (DisplayConfigGetDeviceInfo(&source.header) != ERROR_SUCCESS || device != source.viewGdiDeviceName) {
            continue;
        }

        DISPLAYCONFIG_SDR_WHITE_LEVEL white{};
        white.header = {.type = DISPLAYCONFIG_DEVICE_INFO_GET_SDR_WHITE_LEVEL, .size = static_cast<UINT32>(sizeof(white)), .adapterId = path.targetInfo.adapterId, .id = path.targetInfo.id};
        if (DisplayConfigGetDeviceInfo(&white.header) != ERROR_SUCCESS) {
            return 0.0F;
        }

        return static_cast<float>(white.SDRWhiteLevel) / 1000.0F * kLinearWhite;
    }

    return 0.0F;
}

} // namespace haylen::gpu
