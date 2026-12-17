#pragma once

#include <memory>
#include <optional>

#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/Surface.hpp"
#include "platform/GraphicsStartup.hpp"
#include "platform/android/AndroidEglContext.hpp"
#include "platform/android/AndroidWindow.hpp"

namespace haylen::platform {

// The graphics of an Android activity, which the graphics startup of the player drives to make the GPU device of each app, and which hands the device the window of the activity as it comes, changes its size and goes. Vulkan draws into the `ANativeWindow` itself, and OpenGL ES through an EGL context that lasts while the activity lives, whose window surface comes and goes with the window, until the GPU loses it. It runs on the frame thread.
class AndroidGraphics final : public GraphicsStartup::Window {
  public:
    // How the window shows the frames.
    struct Settings {
        int sampleCount = 1;
        bool vsync = true;
    };

    explicit AndroidGraphics(const AndroidWindow& activityWindow) noexcept : window(activityWindow) {}

    // Takes the settings of the window, before the first device.
    void configure(Settings value) noexcept {
        settings = value;
    }

    // The activity draws through every graphics API into the same window, which a device without it waits for, so every API is ready at once.
    [[nodiscard]] bool prepare(gpu::Device::Api, bool) override {
        return true;
    }

    [[nodiscard]] gpu::Device::Api getApi() const noexcept override {
        return api;
    }

    void open(gpu::Device::Api value) override {
        api = value;
    }

    [[nodiscard]] bool hasArea() override {
        return true;
    }

    // Creates the GPU device of an app, which draws into the window while the activity has one.
    [[nodiscard]] std::unique_ptr<gpu::Device> createDevice(gpu::Device::Api value, bool renewed) override;

    void close() noexcept override {
        api = gpu::Device::Api::None;
    }

    // Hand the window to the device of the running app, or to none, when the window comes or changes its size, and take it away before it goes.
    void attachWindow(gpu::Device* device);
    void resizeWindow(gpu::Device* device);
    void detachWindow(gpu::Device* device) noexcept;

    // The surface of a window beyond the activity, such as the window of an output on another display, for the device of the running app: the window itself for Vulkan, or another drawable of the EGL context for OpenGL ES, which `drawable` keeps. Throws `std::runtime_error` when EGL cannot draw into the window.
    [[nodiscard]] gpu::Surface describeOutput(ANativeWindow& native, int width, int height, std::unique_ptr<gpu::GlContext>& drawable) const;

    // Whether the device stopped working, as it reports itself or as the EGL context it draws through reports.
    [[nodiscard]] bool isLost(const gpu::Device& device) const noexcept;

    // Ends the EGL context once the activity ends, after the last device.
    void release() noexcept {
        egl.reset();
    }

  private:
#if defined(NDEBUG)
    static constexpr bool kValidation = false;
#else
    static constexpr bool kValidation = true;
#endif

    [[nodiscard]] std::optional<gpu::Surface> describeSurface(gpu::Device::Api value) const;

    const AndroidWindow& window;
    Settings settings;
    gpu::Device::Api api = gpu::Device::Api::None;
    std::unique_ptr<AndroidEglContext> egl;
};

} // namespace haylen::platform
