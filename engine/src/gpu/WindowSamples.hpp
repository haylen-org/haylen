#pragma once

#include <cstdint>

#include "haylen/gpu/Device.hpp"

namespace haylen::gpu {

// The samples that a device draws its window with: the most that both the color and the depth of its swapchain take, up to the ones that the app asks for in `window.sampleCount`, so no graphics API is left out for a count that its GPU lacks.
class WindowSamples final {
  public:
    // The sample counts, as the bits of `Device::FormatSupport::sampleCounts`, that the swapchain takes for both its color and its depth and stencil.
    [[nodiscard]] static std::uint8_t getCounts(const Device::Capabilities& capabilities, Device::PixelFormat color, Device::PixelFormat depth) noexcept;

    // Returns the count that a window which asks for one draws with, and logs a count that the device lowers once, however often the window comes back. Throws `ContractError` of the rule `Surface` for a count below one.
    [[nodiscard]] int choose(int asked, std::uint8_t counts);

  private:
    int lowered = 0;
};

} // namespace haylen::gpu
