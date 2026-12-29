#include "runtime/sdl/Window.hpp"

#include <cmath>
#include <cstdint>
#include <functional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_properties.h>

#include "haylen/core/Log.hpp"
#include "haylen/platform/PixelDensityCap.hpp"

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

namespace haylen::platform::sdl {

Window::Window(CanvasPixels value) : canvas(std::move(value)) {}

Window::~Window() {
    close();
}

void Window::open(const core::AppConfig::Window& options, gpu::Api value) {
    close();
    api = value;
    sampleCount = options.sampleCount;
    vsync = options.vsync;
    transparent = options.transparent;
    window = create(options);

    // A window of OpenGL takes its samples from the pixel format that it opens with, and the window system tells a count that the GPU lacks only by refusing the window.
    const bool drawsGl = (getFlags(options, api) & SDL_WINDOW_OPENGL) != 0;
    while (window == nullptr && drawsGl && sampleCount > 1) {
        sampleCount /= 2;
        window = create(options);
    }

    if (window == nullptr) {
        throw std::runtime_error("The window could not open, since the window system refused its size, its place or its graphics API.");
    }

    if (sampleCount != options.sampleCount) {
        core::Log::info("The window asks for {} samples in each pixel, and OpenGL opens it here with {}.", options.sampleCount, sampleCount);
    }

    // Desktops whose window coordinates are pixels, as on Windows and X11, open the window as large in points as on the others.
    const float points = SDL_GetWindowDisplayScale(window) / SDL_GetWindowPixelDensity(window);
    if (points != 1.0F) {
        SDL_SetWindowSize(window, static_cast<int>(std::lround(static_cast<float>(options.width) * points)), static_cast<int>(std::lround(static_cast<float>(options.height) * points)));
    }

    try {
        attachApi();
    } catch (...) {
        close();
        throw;
    }

    readHandles();
    refresh();
    opened.store(true);
}

SDL_Window* Window::create(const core::AppConfig::Window& options) const {
    describeGl(options, api, sampleCount);
    const SDL_PropertiesID properties = SDL_CreateProperties();
    SDL_SetStringProperty(properties, SDL_PROP_WINDOW_CREATE_TITLE_STRING, options.title.c_str());
    SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, options.width);
    SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, options.height);
    SDL_SetNumberProperty(properties, SDL_PROP_WINDOW_CREATE_FLAGS_NUMBER, static_cast<std::int64_t>(getFlags(options, api)));
    SDL_Window* created = SDL_CreateWindowWithProperties(properties);
    SDL_DestroyProperties(properties);
    return created;
}

void Window::close() noexcept {
    if (window == nullptr) {
        return;
    }

    opened.store(false);
    handle.store(nullptr);
    display.store(nullptr);
    gl.reset();

    if (metalView != nullptr) {
        SDL_Metal_DestroyView(metalView);
        metalView = nullptr;
        metalLayer = nullptr;
    }

    SDL_DestroyWindow(window);
    window = nullptr;
    api = gpu::Api::None;
}

void Window::show() {
    SDL_ShowWindow(window);
}

bool Window::canComeForward() const noexcept {
    return (SDL_GetWindowFlags(window) & (SDL_WINDOW_HIDDEN | SDL_WINDOW_NOT_FOCUSABLE)) == 0;
}

gpu::Surface Window::getSurface() const {
    gpu::Surface surface = getNativeSurface();
    surface.size = getSurfaceSize();
    surface.sampleCount = sampleCount;
    surface.vsync = vsync;
    surface.transparent = transparent;
    return surface;
}

bool Window::isGlContextLost() const {
#if defined(__EMSCRIPTEN__)
    return gl != nullptr && gl->isLost();
#else
    return false;
#endif
}

void Window::renewGlContext() {
    if (gl == nullptr) {
        return;
    }

#if defined(__EMSCRIPTEN__)
    gl->restore();
#else
    gl.reset();
    gl = std::make_unique<GlContext>(window);
#endif
}

void Window::renewMetalLayer(const std::function<void*(SDL_MetalView view)>& renew) {
    if (void* const layer = renew(metalView)) {
        metalLayer = layer;
    }
}

// The window always takes every pixel of its display, so its pixels per point are the scale of the display, and the drawable shrinks from there to the cap, with the scales after it. SDL measures the scales from the size of the window, so a window without pixels, such as a canvas that its page hides, keeps the scales it last had until it has pixels again. The points of SDL are whole, so a page counts the pixels of its canvas itself.
void Window::refresh() noexcept {
    int pixelWidth = 0;
    int pixelHeight = 0;
    float displayScale = 1.0F;
    float density = 1.0F;
    if (canvas.getPixels) {
        int points = 0;
        SDL_GetWindowSize(window, &points, nullptr);
        const CanvasPixels::Count pixels = canvas.getPixels();
        pixelWidth = pixels.width;
        pixelHeight = pixels.height;
        displayScale = pixels.density;
        density = points > 0 ? static_cast<float>(pixelWidth) / static_cast<float>(points) : displayScale;
    } else {
        SDL_GetWindowSizeInPixels(window, &pixelWidth, &pixelHeight);
        displayScale = SDL_GetWindowDisplayScale(window);
        density = SDL_GetWindowPixelDensity(window);
    }

    const gpu::Surface::Size drawable = PixelDensityCap::apply(pixelWidth, pixelHeight, displayScale, maxPixelDensity);
    const gpu::Surface::Size size = canvas.resize ? CanvasPixels::fill(drawable) : drawable;

    windowWidth.store(size.windowWidth);
    windowHeight.store(size.windowHeight);
    width.store(size.width);
    height.store(size.height);
    if (canvas.resize) {
        canvas.resize(size);
    }

    if (pixelWidth <= 0 || pixelHeight <= 0) {
        return;
    }

    const float share = PixelDensityCap::getShare(drawable);
    scale.store(density * share);
    pixelDensity.store(displayScale * share);
}

math::Vec2 Window::getPixelSize() const noexcept {
    return {static_cast<float>(width.load()), static_cast<float>(height.load())};
}

float Window::getCoordinateScale() const noexcept {
    return scale.load();
}

float Window::getPixelDensity() const noexcept {
    return pixelDensity.load();
}

gpu::Surface::Size Window::getSurfaceSize() const noexcept {
    return {.width = width.load(), .height = height.load(), .windowWidth = windowWidth.load(), .windowHeight = windowHeight.load()};
}

bool Window::queryOpen() const noexcept {
    return opened.load();
}

void* Window::queryHandle() const noexcept {
    return handle.load();
}

void* Window::queryDisplay() const noexcept {
    return display.load();
}

math::Vec2 Window::queryFramebufferSize() const noexcept {
    return getPixelSize();
}

float Window::queryScale() const noexcept {
    return scale.load();
}

// The window opens hidden, so it first shows with the style that the app gives it as it starts, and UIKit replaces the root view controller of a window that SDL gives its Metal view without a transition of its appearance.
SDL_WindowFlags Window::getFlags(const core::AppConfig::Window& options, gpu::Api api) noexcept {
    SDL_WindowFlags flags = SDL_WINDOW_HIDDEN | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (options.fullscreen) {
        flags |= SDL_WINDOW_FULLSCREEN;
    }

    // The page decides the size of the canvas, so the window of a page follows it whatever `window.resizable` says, as the windows that always fill the screen of a phone do, and SDL follows the size of the page only for a window that it may resize.
#if defined(__EMSCRIPTEN__)
    flags |= SDL_WINDOW_RESIZABLE;
#else
    if (options.resizable) {
        flags |= SDL_WINDOW_RESIZABLE;
    }
#endif

    if (!options.decorated) {
        flags |= SDL_WINDOW_BORDERLESS;
    }

    if (options.transparent) {
        flags |= SDL_WINDOW_TRANSPARENT;
    }

    if (options.alwaysOnTop) {
        flags |= SDL_WINDOW_ALWAYS_ON_TOP;
    }

    if (!options.focusable) {
        flags |= SDL_WINDOW_NOT_FOCUSABLE;
    }

    switch (api) {
    case gpu::Api::Metal:
        return flags | SDL_WINDOW_METAL;
    case gpu::Api::Vulkan:
        return flags | SDL_WINDOW_VULKAN;
    case gpu::Api::OpenGl:
    case gpu::Api::OpenGlEs:
    case gpu::Api::WebGl2:
        return flags | SDL_WINDOW_OPENGL;
    default:
        return flags;
    }
}

// The pixel format of a window of OpenGL is chosen before it opens: the version of the context, the samples of the window and the depth, stencil and alpha of its framebuffer, which the swapchain passes of the device draw into.
void Window::describeGl(const core::AppConfig::Window& options, gpu::Api api, int samples) {
    SDL_GL_ResetAttributes();

    if (api == gpu::Api::OpenGl) {
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    } else if (api == gpu::Api::OpenGlEs || api == gpu::Api::WebGl2) {
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    } else {
        return;
    }

    // A robust context reports a reset of the GPU as a lost context, which the device answers with isLost.
#if defined(NDEBUG)
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_ROBUST_ACCESS_FLAG);
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_ROBUST_ACCESS_FLAG | SDL_GL_CONTEXT_DEBUG_FLAG);
#endif
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_RESET_NOTIFICATION, SDL_GL_CONTEXT_RESET_LOSE_CONTEXT);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
    // A WebGL2 canvas keeps an alpha channel, so the native views that the page places under the canvas show through the shapes that a frame erases.
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, options.transparent || api == gpu::Api::WebGl2 ? 8 : 0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, samples > 1 ? 1 : 0);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, samples > 1 ? samples : 0);
}

void Window::attachApi() {
    switch (api) {
    case gpu::Api::Metal:
        metalView = SDL_Metal_CreateView(window);
        if (metalView == nullptr) {
            throw std::runtime_error("The window could not create the Metal layer that the GPU device draws into.");
        }

        break;
    case gpu::Api::OpenGl:
    case gpu::Api::OpenGlEs:
    case gpu::Api::WebGl2:
        gl = std::make_unique<GlContext>(window);
        break;
    default:
        break;
    }
}

// Services read the window of the system: an `NSWindow` on macOS, a `UIWindow` on the other Apple platforms, an `HWND` on Windows and an X11 window with its display on Linux. A Wayland window and the canvas of the web have no handle that they read.
void Window::readHandles() noexcept {
    handle.store(getSystemHandle(window));
#if defined(__linux__)
    if (std::string_view(SDL_GetCurrentVideoDriver()) == "x11") {
        display.store(SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr));
    }
#endif
}

#if defined(__APPLE__) && TARGET_OS_OSX
void* Window::getSystemHandle(SDL_Window* target) noexcept {
    return SDL_GetPointerProperty(SDL_GetWindowProperties(target), SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);
}
#elif defined(__APPLE__)
void* Window::getSystemHandle(SDL_Window* target) noexcept {
    return SDL_GetPointerProperty(SDL_GetWindowProperties(target), SDL_PROP_WINDOW_UIKIT_WINDOW_POINTER, nullptr);
}
#elif defined(_WIN32)
void* Window::getSystemHandle(SDL_Window* target) noexcept {
    return SDL_GetPointerProperty(SDL_GetWindowProperties(target), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
}
#elif defined(__linux__)
void* Window::getSystemHandle(SDL_Window* target) noexcept {
    if (std::string_view(SDL_GetCurrentVideoDriver()) == "x11") {
        return reinterpret_cast<void*>(static_cast<std::uintptr_t>(SDL_GetNumberProperty(SDL_GetWindowProperties(target), SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0)));
    }

    return nullptr;
}
#else
void* Window::getSystemHandle(SDL_Window*) noexcept {
    return nullptr;
}
#endif

// The window system of a desktop of Linux is the video driver of SDL, whose other drivers have no window of a system, and the web page names the canvas that SDL draws into.
NativeHandlesClient::Handles Window::describeHandles() const {
    if (window == nullptr) {
        return {.system = NativeHandlesClient::System::None, .frameOnMain = true};
    }

#if defined(__APPLE__) && TARGET_OS_OSX
    return {.system = NativeHandlesClient::System::AppKit, .window = reinterpret_cast<std::uint64_t>(handle.load()), .frameOnMain = true};
#elif defined(__APPLE__)
    return {.system = NativeHandlesClient::System::UiKit, .window = reinterpret_cast<std::uint64_t>(handle.load()), .frameOnMain = true};
#elif defined(_WIN32)
    return {.system = NativeHandlesClient::System::Win32, .window = reinterpret_cast<std::uint64_t>(handle.load()), .frameOnMain = true};
#elif defined(__linux__)
    const std::string_view driver = SDL_GetCurrentVideoDriver();
    if (driver == "x11") {
        return {.system = NativeHandlesClient::System::X11, .window = reinterpret_cast<std::uint64_t>(handle.load()), .display = reinterpret_cast<std::uint64_t>(display.load()), .frameOnMain = true};
    }

    if (driver == "wayland") {
        const SDL_PropertiesID properties = SDL_GetWindowProperties(window);
        const auto surface = reinterpret_cast<std::uint64_t>(SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr));
        const auto connection = reinterpret_cast<std::uint64_t>(SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, nullptr));
        return {.system = NativeHandlesClient::System::Wayland, .window = surface, .display = connection, .frameOnMain = true};
    }

    return {.system = NativeHandlesClient::System::None, .frameOnMain = true};
#elif defined(__EMSCRIPTEN__)
    return {.system = NativeHandlesClient::System::Web, .frameOnMain = true};
#endif
}

gpu::Surface Window::getNativeSurface() const {
    if (gl != nullptr) {
        return {.kind = gpu::SurfaceKind::Gl, .gl = gl.get()};
    }

    if (metalLayer != nullptr) {
        return {.kind = gpu::SurfaceKind::MetalLayer, .layer = metalLayer};
    }

    return describe(window, metalView);
}

gpu::Surface Window::describe(SDL_Window* described, SDL_MetalView view) {
    if (view != nullptr) {
        return {.kind = gpu::SurfaceKind::MetalLayer, .layer = SDL_Metal_GetLayer(view)};
    }

    return describeSystem(described);
}

#if defined(_WIN32)
gpu::Surface Window::describeSystem(SDL_Window* described) {
    const SDL_PropertiesID properties = SDL_GetWindowProperties(described);
    return {.kind = gpu::SurfaceKind::Win32, .window = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr), .display = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WIN32_INSTANCE_POINTER, nullptr)};
}
#elif defined(__EMSCRIPTEN__)
gpu::Surface Window::describeSystem(SDL_Window* described) {
    const SDL_PropertiesID properties = SDL_GetWindowProperties(described);
    return {.kind = gpu::SurfaceKind::WebCanvas, .canvas = SDL_GetStringProperty(properties, SDL_PROP_WINDOW_EMSCRIPTEN_CANVAS_ID_STRING, "")};
}
#elif defined(__linux__)
gpu::Surface Window::describeSystem(SDL_Window* described) {
    const SDL_PropertiesID properties = SDL_GetWindowProperties(described);
    if (std::string_view(SDL_GetCurrentVideoDriver()) == "wayland") {
        return {.kind = gpu::SurfaceKind::Wayland, .window = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr), .display = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, nullptr)};
    }

    return {.kind = gpu::SurfaceKind::Xlib, .window = reinterpret_cast<void*>(static_cast<std::uintptr_t>(SDL_GetNumberProperty(properties, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0))), .display = SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr)};
}
#else
gpu::Surface Window::describeSystem(SDL_Window*) {
    throw std::runtime_error("The window has no surface for the graphics API.");
}
#endif

Display::Mode Window::describeMode(const SDL_DisplayMode& mode) noexcept {
    const auto width = static_cast<int>(std::lround(static_cast<float>(mode.w) * mode.pixel_density));
    const auto height = static_cast<int>(std::lround(static_cast<float>(mode.h) * mode.pixel_density));
    return {.width = width, .height = height, .refreshRate = mode.refresh_rate, .pixelDensity = mode.pixel_density};
}

// SDL counts the desktop of macOS in points, like the engine, and the desktops of Windows and X11 in pixels, which are desktop points times the scale of the primary display.
SDL_DisplayID Window::findDisplay(const Display& display) {
#if defined(__APPLE__)
    const float units = 1.0F;
#else
    const float units = SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());
#endif
    const math::Vec2 center = display.bounds.getCenter() * units;
    const SDL_Point point{.x = static_cast<int>(std::lround(center.x)), .y = static_cast<int>(std::lround(center.y))};
    const SDL_DisplayID found = SDL_GetDisplayForPoint(&point);
    if (found == 0) {
        throw std::runtime_error("The window system knows no display at the place of the display \"" + display.id + "\".");
    }

    return found;
}

} // namespace haylen::platform::sdl
