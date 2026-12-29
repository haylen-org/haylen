#pragma once

#include <memory>

#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/Surface.hpp"
#include "haylen/gpu/WindowTransactions.hpp"
#include "runtime/android/EglContext.hpp"
#include "runtime/android/Window.hpp"

namespace haylen::platform::android {

// The graphics of an Android activity, which `WindowService` opens for each graphics API that the player tries, and which hands the device of the running app the window of the activity as it comes and goes. Vulkan draws into the `ANativeWindow` itself, and OpenGL ES through an EGL context that lasts while the activity lives, whose window surface comes and goes with the window, until the GPU loses it. It runs on the frame thread.
class Graphics final {
  public:
    // How the window shows the frames.
    struct Settings {
        int sampleCount = 1;
        bool vsync = true;
    };

    // Takes the window of the activity and the transactions of that window, which the devices of Vulkan and OpenGL ES present the frames that move native views through.
    Graphics(const Window& activityWindow, gpu::WindowTransactions& windowTransactions) noexcept : window(activityWindow), transactions(windowTransactions) {}

    // Takes the settings of the window, before the first device.
    void configure(Settings value) noexcept {
        settings = value;
    }

    // Paces the frames that Vulkan draws into the window through the activity and the display that shows it from the next window on, or shows each one as soon as it is ready without an activity.
    void setPacing(const gpu::Surface::Pacing& value) noexcept {
        pacing = value;
    }

    // Whether the surfaces that the graphics describe from now on wait for the refresh of the display.
    void setVsync(bool value) noexcept {
        settings.vsync = value;
    }

    [[nodiscard]] gpu::Api getApi() const noexcept {
        return api;
    }

    // Opens the window for the graphics API. The window takes the frames of one graphics API at a time, so a device that draws into it directly first ends the context of OpenGL ES that an earlier app drew through, and OpenGL ES draws through the context of the activity, which a new one replaces once the GPU lost it. Throws `std::runtime_error` when EGL cannot start.
    void open(gpu::Api value);

    // Makes a new EGL context for the device that replaces a lost one of OpenGL ES, and keeps the window of the other graphics APIs as it is. Throws `std::runtime_error` when EGL cannot start.
    void renewContext();

    // The surface of the window for the device of the graphics API it is open for, which is detached while the activity has no window.
    [[nodiscard]] gpu::Surface describeWindow(bool& detached) const;

    void close() noexcept {
        api = gpu::Api::None;
    }

    // Hand the window to the device of the running app, or to none, when the window comes, and take it away before it goes.
    void attachWindow(gpu::Device* device);
    void detachWindow(gpu::Device* device) noexcept;

    // The surface of a window beyond the activity, such as the window of an output on another display, for the device of the running app: the window itself for Vulkan, or another drawable of the EGL context for OpenGL ES, which `drawable` keeps. Throws `std::runtime_error` when EGL cannot draw into the window.
    [[nodiscard]] gpu::Surface describeOutput(ANativeWindow& native, int width, int height, std::unique_ptr<gpu::GlContext>& drawable) const;

    // Ends the EGL context once the activity ends, after the last device, so the window of the next activity opens again.
    void release() noexcept {
        egl.reset();
        api = gpu::Api::None;
    }

  private:
#if defined(NDEBUG)
    static constexpr bool kValidation = false;
#else
    static constexpr bool kValidation = true;
#endif

    [[nodiscard]] gpu::Surface describeSurface(gpu::Api value) const;
    void makeContext();

    const Window& window;
    gpu::WindowTransactions& transactions;
    Settings settings;
    gpu::Surface::Pacing pacing{};
    gpu::Api api = gpu::Api::None;
    std::unique_ptr<EglContext> egl;
};

} // namespace haylen::platform::android
