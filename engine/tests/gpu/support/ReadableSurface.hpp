#pragma once

#include <memory>
#include <optional>

#include "gpu/support/OffscreenSurface.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/GlContext.hpp"
#include "haylen/gpu/Surface.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::test {

// A native surface whose presented images the tests read back, as a display of a plugin hands the device a surface of its own: the window of an image reader on Android and a `CAMetalLayer` that keeps its drawables on Apple platforms.
class ReadableSurface final {
  public:
    // Throws `std::runtime_error` with the reason when this platform gives the tests no such surface for the API of the device.
    ReadableSurface(const gpu::Device& device, OffscreenSurface& offscreen, int width, int height);
    ReadableSurface(const ReadableSurface&) = delete;
    ReadableSurface& operator=(const ReadableSurface&) = delete;
    ~ReadableSurface();

    [[nodiscard]] const gpu::Surface& getSurface() const noexcept {
        return surface;
    }

    // The color of the pixel in the middle of the last image that the device presented into the surface, or nothing when no image arrived within the bound of a read.
    [[nodiscard]] std::optional<math::Color> readMiddle();

  private:
    class Native;

    std::unique_ptr<Native> native;
    std::unique_ptr<gpu::GlContext> drawable;
    gpu::Surface surface;
};

} // namespace haylen::test
