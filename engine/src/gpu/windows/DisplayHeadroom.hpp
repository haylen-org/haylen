#pragma once

#include <windows.h>

namespace haylen::gpu {

// The headroom of a monitor of Windows, the brightest light that it shows as a multiple of the white of standard content, which DXGI tells for each output of the adapters of the machine.
class DisplayHeadroom final {
  public:
    DisplayHeadroom() = delete;

    // Returns the peak brightness of the monitor over the SDR white in nits that the settings of Windows give it, while Windows drives the monitor in high dynamic range, and 1 otherwise or for an SDR white of 0.
    [[nodiscard]] static float find(HMONITOR monitor, float sdrWhite);
};

} // namespace haylen::gpu
