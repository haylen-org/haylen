#include "gpu/support/ReadableSurface.hpp"

#include "gpu/support/android/ImageWindow.hpp"
#include "haylen/gpu/Devices.hpp"

namespace haylen::test {

// The window that the device presents into, the way a plugin hands the engine the surface of a car display or of an image reader.
class ReadableSurface::Native final {
  public:
    Native(int width, int height) : window(width, height, ImageWindow::Alpha::Stored) {}

    ImageWindow window;
};

ReadableSurface::ReadableSurface(const gpu::Device& device, OffscreenSurface& offscreen, int width, int height) : native(std::make_unique<Native>(width, height)) {
    if (gpu::Devices::usesGlContext(device.getApi())) {
        drawable = offscreen.makeWindowDrawable(native->window.getNative());
        surface = {.kind = gpu::SurfaceKind::Gl, .gl = drawable.get()};
    } else {
        surface = {.kind = gpu::SurfaceKind::Android, .window = native->window.getNative()};
    }

    surface.size = {.width = width, .height = height, .windowWidth = width, .windowHeight = height};
}

// The drawable lets go of the window before the reader that owns it.
ReadableSurface::~ReadableSurface() {
    drawable.reset();
}

std::optional<math::Color> ReadableSurface::readMiddle() {
    return native->window.readMiddle();
}

} // namespace haylen::test
