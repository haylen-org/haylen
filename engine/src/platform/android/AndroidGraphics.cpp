#include "platform/android/AndroidGraphics.hpp"

#include "gpu/Devices.hpp"

namespace haylen::platform {

void AndroidGraphics::attachWindow(gpu::Device* device) {
    ANativeWindow* native = window.getNative();
    if (egl != nullptr) {
        egl->attachWindow(*native);
    }

    if (device != nullptr) {
        device->attachSurface(describeSurface(device->getApi()));
    }
}

bool AndroidGraphics::isLost(const gpu::Device& device) const noexcept {
    const bool contextLost = gpu::Devices::usesGlContext(device.getApi()) && egl != nullptr && egl->isLost();
    return device.isLost() || contextLost;
}

// A window without area leaves the device with the last surface that had one, since the engine draws nothing until the window has an area again.
void AndroidGraphics::resizeWindow(gpu::Device* device) {
    const gpu::Surface::Size size = window.getSurfaceSize();
    if (device != nullptr && size.hasArea()) {
        device->resizeSurface(size);
    }
}

// The device lets go of its swapchain before the window surface of EGL ends, both before the activity loses the window.
void AndroidGraphics::detachWindow(gpu::Device* device) noexcept {
    if (device != nullptr) {
        device->detachSurface();
    }

    if (egl != nullptr) {
        egl->releaseWindow();
    }
}

void AndroidGraphics::open(gpu::Device::Api value) {
    api = value;
    if (!gpu::Devices::usesGlContext(value)) {
        egl.reset();
        return;
    }

    if (egl == nullptr || egl->isLost()) {
        makeContext();
    }
}

void AndroidGraphics::renewContext() {
    if (gpu::Devices::usesGlContext(api)) {
        makeContext();
    }
}

gpu::Surface AndroidGraphics::describeWindow(bool& detached) const {
    detached = window.getNative() == nullptr;
    return describeSurface(api);
}

// A context made while the activity has no window takes the window once it comes, as `attachWindow` hands it.
void AndroidGraphics::makeContext() {
    egl.reset();
    egl = std::make_unique<AndroidEglContext>(settings.sampleCount, kValidation);
    if (ANativeWindow* native = window.getNative()) {
        egl->attachWindow(*native);
    }
}

gpu::Surface AndroidGraphics::describeOutput(ANativeWindow& native, int width, int height, std::unique_ptr<gpu::GlContext>& drawable) const {
    if (egl != nullptr) {
        drawable = egl->makeDrawable(native);
        return {.kind = gpu::Surface::Kind::Gl, .gl = drawable.get(), .size = {.width = width, .height = height, .windowWidth = width, .windowHeight = height}, .sampleCount = settings.sampleCount, .vsync = settings.vsync};
    }

    return {.kind = gpu::Surface::Kind::Android, .window = &native, .size = {.width = width, .height = height, .windowWidth = width, .windowHeight = height}, .sampleCount = settings.sampleCount, .vsync = settings.vsync};
}

// A device of OpenGL ES always draws through the context, and any other device draws into the window, which is missing while the activity has none.
gpu::Surface AndroidGraphics::describeSurface(gpu::Device::Api value) const {
    const gpu::Surface::Size size = window.getSurfaceSize();
    if (gpu::Devices::usesGlContext(value)) {
        return {.kind = gpu::Surface::Kind::Gl, .gl = egl.get(), .size = size, .sampleCount = settings.sampleCount, .vsync = settings.vsync};
    }

    return {.kind = gpu::Surface::Kind::Android, .window = window.getNative(), .size = size, .sampleCount = settings.sampleCount, .vsync = settings.vsync};
}

} // namespace haylen::platform
