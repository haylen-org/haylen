#pragma once

namespace haylen::gpu {

// Tells whether the app runs on a phone, a tablet, a television, a watch, a car or a headset, which the devices of the graphics APIs that serve several systems take `mobileGpu` from. That is a fact of the system, which no driver tells: Android runs on such devices alone, and a browser names the kind of no device, so a page answers by its main input.
class MobileSystem final {
  public:
    // Whether the system is Android, or the main input of the page is a finger, which tells the kind of device and not how fast it is.
    [[nodiscard]] static bool isRunning() noexcept;
};

} // namespace haylen::gpu
