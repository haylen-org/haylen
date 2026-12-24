#pragma once

#include <memory>

#include "gpu/support/OffscreenSurface.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/GlContext.hpp"
#include "haylen/gpu/Surface.hpp"

namespace haylen::test {

// A surface beyond the window for the GPU tests, which a device draws into after `addSurface`: another drawable of the offscreen context for the APIs that draw through a `gpu::GlContext`, a `CAMetalLayer` on Apple platforms, a hidden window of Windows, a window of X11 on Linux while a display server runs, or a canvas of the page on the web. It never shows on the screen, besides a window of Windows that `minimize` puts away and `restore` brings back.
class SecondSurface final {
  public:
    // Throws `std::runtime_error` with the reason when this machine gives the API of the device no such surface.
    SecondSurface(const gpu::Device& device, OffscreenSurface& offscreen, int width, int height);
    SecondSurface(const SecondSurface&) = delete;
    SecondSurface& operator=(const SecondSurface&) = delete;
    ~SecondSurface();

    [[nodiscard]] const gpu::Surface& getSurface() const noexcept {
        return surface;
    }

    // Puts the window away as a person who minimizes it does, which leaves its surface without pixels, and answers `false` where a minimized window keeps them.
    [[nodiscard]] bool minimize() const;

    // Brings the minimized window back at the size it had.
    void restore() const;

  private:
    class Native;

    std::unique_ptr<gpu::GlContext> drawable;
    std::unique_ptr<Native> native;
    gpu::Surface surface;
};

} // namespace haylen::test
