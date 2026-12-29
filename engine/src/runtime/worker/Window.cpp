#include "runtime/worker/Window.hpp"

#include <emscripten/em_macros.h>
#include <emscripten/emscripten.h>

#include "haylen/platform/PixelDensityCap.hpp"
#include "runtime/web/Page.hpp"

// clang-format off
EM_JS_DEPS(haylen_worker_window, "$specialHTMLTargets");

// A worker has no document whose selector finds the canvas, so the canvas of the module answers to the selector `#canvas` through the targets of Emscripten.
EM_JS(void, haylen_js_name_canvas, (), {
    specialHTMLTargets["#canvas"] = Module.canvas;
});

// clang-format on

namespace haylen::platform::worker {

Window::~Window() {
    close();
}

void Window::open(const core::AppConfig::Window& value, gpu::Api graphicsApi) {
    close();
    options = value;
    api = graphicsApi;
    sampleCount = value.sampleCount;
    vsync = value.vsync;
    transparent = value.transparent;
    haylen_js_name_canvas();

    if (api == gpu::Api::WebGl2) {
        gl = std::make_unique<GlContext>(options);
    }

    refresh();
    opened = true;
}

void Window::close() noexcept {
    opened = false;
    gl.reset();
    api = gpu::Api::None;
}

// A WebGPU device draws into the canvas through the selector of the canvas of the module, and a WebGL2 device through the context of the canvas.
gpu::Surface Window::getSurface() const {
    gpu::Surface surface;
    if (gl != nullptr) {
        surface.kind = gpu::SurfaceKind::Gl;
        surface.gl = gl.get();
    } else {
        surface.kind = gpu::SurfaceKind::WebCanvas;
        surface.canvas = "#canvas";
    }

    surface.size = size;
    surface.sampleCount = sampleCount;
    surface.vsync = vsync;
    surface.transparent = transparent;
    return surface;
}

bool Window::isGlContextLost() const {
    return gl != nullptr && gl->isLost();
}

void Window::renewGlContext() {
    if (gl != nullptr) {
        gl->restore();
    }
}

// The canvas takes every pixel of the screen under its box, as the canvas of a page does, and the drawable shrinks from there to the cap, with the scale after it. A box without area, such as the one of a canvas that the page hides, gives a drawable without area.
void Window::refresh() {
    const CanvasPixels::Count pixels = platform::web::Page::getCanvasPixels();
    size = PixelDensityCap::apply(pixels.width, pixels.height, pixels.density, maxPixelDensity);
    scale = pixels.density * PixelDensityCap::getShare(size);
    size = CanvasPixels::fill(size);
    platform::web::Page::resizeCanvas(size);
}

math::Vec2 Window::getPixelSize() const noexcept {
    return {static_cast<float>(size.width), static_cast<float>(size.height)};
}

bool Window::queryOpen() const noexcept {
    return opened;
}

void* Window::queryHandle() const noexcept {
    return nullptr;
}

void* Window::queryDisplay() const noexcept {
    return nullptr;
}

math::Vec2 Window::queryFramebufferSize() const noexcept {
    return getPixelSize();
}

float Window::queryScale() const noexcept {
    return scale;
}

} // namespace haylen::platform::worker
