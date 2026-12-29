#pragma once

namespace haylen::gpu {

// Tells whether the app runs on a page of a phone, a tablet or a headset. No browser names the kind of its GPU, so the devices of WebGPU and WebGL2 both take `mobileGpu` from here, by the main input of the page.
class MobilePage final {
  public:
    // Whether a finger is the main input of the page, which tells the kind of device and not how fast it is, and `false` outside a page.
    [[nodiscard]] static bool isShowing() noexcept;
};

} // namespace haylen::gpu
