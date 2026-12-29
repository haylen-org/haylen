#pragma once

#include <atomic>
#include <functional>
#include <memory>

#include <SDL3/SDL_metal.h>
#include <SDL3/SDL_video.h>

#include "haylen/core/AppConfig.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/Surface.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/NativeHandlesClient.hpp"
#include "runtime/NativeWindow.hpp"
#include "runtime/sdl/GlContext.hpp"

namespace haylen::platform::sdl {

// The window that SDL opens for the app, made for the graphics API that draws into it, as the system of each platform sees it. One object stands for the window of the process, which opens again whenever the runtime tries another graphics API whose window needs other flags.
class Window final : public platform::NativeWindow {
  public:
    // Takes what hears the width of the drawable whenever the window sizes it, which a platform without such a listener leaves empty.
    explicit Window(std::function<void(int width)> listener);
    ~Window() override;

    // Opens the window hidden, with the options of the app and what the graphics API draws through: a Metal layer, a Vulkan surface or a context of OpenGL. Throws `std::runtime_error` when the system cannot make such a window, so the runtime tries the next graphics API.
    void open(const core::AppConfig::Window& options, gpu::Api api);
    void close() noexcept;
    void show();

    // Whether the window may come above the others with the keyboard, since a hidden window stays hidden and one that takes no focus keeps its place.
    [[nodiscard]] bool canComeForward() const noexcept;

    [[nodiscard]] SDL_Window* get() const noexcept {
        return window;
    }

    [[nodiscard]] gpu::Api getApi() const noexcept {
        return api;
    }

    [[nodiscard]] gpu::Surface getSurface() const;

    // The context of OpenGL, OpenGL ES or WebGL2 of the window, which only a window of those APIs has.
    [[nodiscard]] const GlContext* getGlContext() const noexcept {
        return gl.get();
    }

    // Whether the window waits for its context to come back before a device can replace a lost one, which only a page does while the browser holds the WebGL2 context of its canvas lost.
    [[nodiscard]] bool isGlContextLost() const;

    // Readies the context of OpenGL, OpenGL ES or WebGL2 that the GPU lost for the device that replaces the lost one: a new context on a desktop, and on a page the one context of the canvas, which the browser restored. Windows of the other graphics APIs keep what they have.
    void renewGlContext();

    // Draws into the Metal layer that the platform puts in the place of the one before, or goes on with that one where it puts none.
    void renewMetalLayer(const std::function<void*(SDL_MetalView view)>& renew);

    // Reads the size of the window and the scale again once SDL reported that they changed, and sizes the drawable after them and the pixel density cap, for the services that read them on other threads.
    void refresh() noexcept;

    // Caps the framebuffer pixels in each point of the window, or lets the drawable take every pixel of the window for 0, from the next `refresh`.
    void setMaxPixelDensity(float value) noexcept {
        maxPixelDensity = value;
    }

    // The size of the drawable in pixels, the framebuffer pixels per unit of the coordinates SDL gives the window, which turns the positions of the mouse into framebuffer pixels, and the framebuffer pixels per point.
    [[nodiscard]] math::Vec2 getPixelSize() const noexcept;
    [[nodiscard]] float getPixelDensity() const noexcept;
    [[nodiscard]] float getDpiScale() const noexcept;

    // The size of the drawable and of the window in pixels, which the GPU device takes.
    [[nodiscard]] gpu::Surface::Size getSurfaceSize() const noexcept;

    [[nodiscard]] int getSampleCount() const noexcept {
        return sampleCount;
    }

    // Whether the surfaces that the window describes from now on wait for the refresh of the display.
    void setVsync(bool value) noexcept {
        vsync = value;
    }
    [[nodiscard]] bool isVsync() const noexcept {
        return vsync;
    }

    // The handles of the window that SDL opened as its window system knows them, for `haylen.platform.NativeHandles`, without the views of UIKit and AppKit, which the platform of Apple adds, and without the canvas of a page, which the page names, with no window before it opens.
    [[nodiscard]] NativeHandlesClient::Handles describeHandles() const;

    // The surface of the window of the system that SDL opened, with the layer of its Metal view where it has one, for the graphics APIs that draw into the window itself.
    [[nodiscard]] static gpu::Surface describe(SDL_Window* described, SDL_MetalView view);

    // The window of the system of a window of SDL, as `NativeWindow::getHandle` names the one of the app, or null where the system has none that services read.
    [[nodiscard]] static void* getSystemHandle(SDL_Window* target) noexcept;

    // Returns the display of SDL at the place of a display of the desktop. Throws `std::runtime_error` when SDL knows no display there.
    [[nodiscard]] static SDL_DisplayID findDisplay(const Display& display);

    // The mode of exclusive fullscreen in pixels, from a mode of SDL in the points of its display at its density.
    [[nodiscard]] static Display::Mode describeMode(const SDL_DisplayMode& mode) noexcept;

  protected:
    [[nodiscard]] bool queryOpen() const noexcept override;
    [[nodiscard]] void* queryHandle() const noexcept override;
    [[nodiscard]] void* queryDisplay() const noexcept override;
    [[nodiscard]] math::Vec2 queryFramebufferSize() const noexcept override;
    [[nodiscard]] float queryScale() const noexcept override;

  private:
    [[nodiscard]] static SDL_WindowFlags getFlags(const core::AppConfig::Window& options, gpu::Api api) noexcept;
    static void describeGl(const core::AppConfig::Window& options, gpu::Api api, int samples);
    [[nodiscard]] SDL_Window* create(const core::AppConfig::Window& options) const;
    [[nodiscard]] static gpu::Surface describeSystem(SDL_Window* described);
    void attachApi();
    void readHandles() noexcept;
    [[nodiscard]] gpu::Surface getNativeSurface() const;

    std::function<void(int width)> drawableWidthListener;
    SDL_Window* window = nullptr;
    gpu::Api api = gpu::Api::None;
    SDL_MetalView metalView = nullptr;

    // The Metal layer that took the place of the one of the view, or null while the window draws into that one.
    void* metalLayer = nullptr;
    std::unique_ptr<GlContext> gl;
    int sampleCount = 1;
    bool vsync = true;
    bool transparent = false;
    float maxPixelDensity = 0.0F;

    // What other threads read: the native handles of the window, the size of the window and of its drawable in pixels, and its scales.
    std::atomic<bool> opened = false;
    std::atomic<void*> handle = nullptr;
    std::atomic<void*> display = nullptr;
    std::atomic<int> windowWidth = 0;
    std::atomic<int> windowHeight = 0;
    std::atomic<int> width = 0;
    std::atomic<int> height = 0;
    std::atomic<float> scale = 1.0F;
    std::atomic<float> dpiScale = 1.0F;
};

} // namespace haylen::platform::sdl
