#include "runtime/android/Graphics.hpp"

#include "haylen/gpu/Devices.hpp"

namespace haylen::platform::android {

void Graphics::attachWindow(gpu::Device* device) {
    ANativeWindow* native = window.getNative();
    if (egl != nullptr) {
        egl->attachWindow(*native);
    }

    if (device != nullptr) {
        device->attachSurface(describeSurface(device->getApi()));
    }
}

// The device lets go of its swapchain before the window surface of EGL ends, both before the activity loses the window.
void Graphics::detachWindow(gpu::Device* device) noexcept {
    if (device != nullptr) {
        device->detachSurface();
    }

    if (egl != nullptr) {
        egl->releaseWindow();
    }
}

void Graphics::open(gpu::Api value) {
    api = value;
    if (!gpu::Devices::usesGlContext(value)) {
        egl.reset();
        return;
    }

    if (egl == nullptr || egl->isLost()) {
        makeContext();
    }
}

void Graphics::renewContext() {
    if (gpu::Devices::usesGlContext(api)) {
        makeContext();
    }
}

gpu::Surface Graphics::describeWindow(bool& detached) const {
    detached = window.getNative() == nullptr;
    return describeSurface(api);
}

// A context made while the activity has no window takes the window once it comes, as `attachWindow` hands it.
void Graphics::makeContext() {
    egl.reset();
    egl = std::make_unique<EglContext>(settings.sampleCount, kValidation);
    if (ANativeWindow* native = window.getNative()) {
        egl->attachWindow(*native);
    }
}

gpu::Surface Graphics::describeOutput(ANativeWindow& native, int width, int height, std::unique_ptr<gpu::GlContext>& drawable) const {
    if (egl != nullptr) {
        drawable = egl->makeDrawable(native);
        return {.kind = gpu::SurfaceKind::Gl, .gl = drawable.get(), .size = {.width = width, .height = height, .windowWidth = width, .windowHeight = height}, .sampleCount = egl->getSampleCount(), .vsync = settings.vsync};
    }

    return {.kind = gpu::SurfaceKind::Android, .window = &native, .size = {.width = width, .height = height, .windowWidth = width, .windowHeight = height}, .sampleCount = settings.sampleCount, .vsync = settings.vsync};
}

// A device of OpenGL ES always draws through the context, and any other device draws into the window, which is missing while the activity has none, both with the transactions of the window.
gpu::Surface Graphics::describeSurface(gpu::Api value) const {
    const gpu::Surface::Size size = window.getSurfaceSize();
    if (gpu::Devices::usesGlContext(value)) {
        return {.kind = gpu::SurfaceKind::Gl, .gl = egl.get(), .size = size, .sampleCount = egl->getSampleCount(), .vsync = settings.vsync, .transactions = &transactions};
    }

    return {.kind = gpu::SurfaceKind::Android, .window = window.getNative(), .size = size, .sampleCount = settings.sampleCount, .vsync = settings.vsync, .transactions = &transactions, .pacing = pacing};
}

} // namespace haylen::platform::android
