#include "gpu/windows/DisplayHeadroom.hpp"

#include <dxgi1_6.h>
#include <wrl/client.h>

#include <algorithm>

namespace haylen::gpu {

// A monitor shows light above the white of standard content only while Windows drives it in high dynamic range, whose output DXGI describes in the color space of Rec. 2100 with the peak brightness of the monitor in nits, and the headroom is that peak over the SDR white.
float DisplayHeadroom::find(HMONITOR monitor, float sdrWhite) {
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

} // namespace haylen::gpu
