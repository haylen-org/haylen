#pragma once

#include <windows.h>

namespace haylen::gpu {

// The light of a monitor of Windows beyond the white of standard content: the headroom that DXGI tells for each output of the adapters of the machine, and the SDR white that the settings of high dynamic range give the monitor, which a swapchain of linear light scales standard content by.
class DisplayHeadroom final {
  public:
    // The brightness in nits of the value 1 of a swapchain of linear light, which Windows shows as the white of standard content on a monitor that it drives in standard range.
    static constexpr float kLinearWhite = 80.0F;

    DisplayHeadroom() = delete;

    // Returns the peak brightness of the monitor over its SDR white, while Windows drives the monitor in high dynamic range, and 1 otherwise or when Windows tells no SDR white.
    [[nodiscard]] static float find(HMONITOR monitor);

    // Returns the brightness in nits that standard content takes on the monitor, which is `kLinearWhite` while Windows drives it in standard range, or 0 when the display configuration of Windows does not tell it.
    [[nodiscard]] static float findSdrWhite(HMONITOR monitor);
};

} // namespace haylen::gpu
