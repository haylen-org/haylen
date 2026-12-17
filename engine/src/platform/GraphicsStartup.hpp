#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "haylen/gpu/Device.hpp"

namespace haylen::platform {

// Starts the GPU device of the window of a platform layer and replaces the one that stops working, the same way on every platform. It tries the graphics APIs of the app in order, where each API opens the window with what it draws through and starts its device, and the first that starts keeps the window. The reasons of the ones that failed reach the log, so a machine that falls back says why, and an API that failed is not tried again. A device that stops working, after a reset of the GPU, the removal of the adapter or a lost context, gets one replacement, which starts through the same API on a new context, and a replacement that stops working too shows a GPU that keeps no device for the app.
class GraphicsStartup final {
  public:
    // The window of a platform layer as the startup drives it, for one graphics API at a time. A renewed device replaces one that stopped working, so it draws through a new context where its API has one, since a lost context takes no more commands.
    class Window {
      public:
        virtual ~Window() = default;

        // Whether the graphics API is ready to start a device, which some APIs, such as WebGPU, or a context that a browser still restores, report only in a later frame.
        [[nodiscard]] virtual bool prepare(gpu::Device::Api api, bool renewed) = 0;

        // The graphics API the window is open for, or `None` while it is closed.
        [[nodiscard]] virtual gpu::Device::Api getApi() const noexcept = 0;

        // Opens the window for the graphics API. Throws `std::runtime_error` when the system cannot make such a window.
        virtual void open(gpu::Device::Api api) = 0;

        // Reads the size of the window again and tells whether it has an area to draw into.
        [[nodiscard]] virtual bool hasArea() = 0;

        // Starts the device of the graphics API on the window. Throws `std::runtime_error` when the device cannot start.
        [[nodiscard]] virtual std::unique_ptr<gpu::Device> createDevice(gpu::Device::Api api, bool renewed) = 0;
        virtual void close() noexcept = 0;
    };

    // Takes the graphics APIs in the order to try them.
    explicit GraphicsStartup(std::vector<gpu::Device::Api> order);

    // Returns the device of the first graphics API that starts on the window, starting from the API of the last device, or nothing while an API prepares or the window has no area, so the platform layer asks again in a later frame from the same API. Throws `std::runtime_error` with `kFailure` once no API is left.
    [[nodiscard]] std::unique_ptr<gpu::Device> open(Window& window);

    // Logs that the device of the last start stopped working, and returns the reason the app ends with when that device replaced a lost one, or nothing when the next `open` makes its replacement.
    [[nodiscard]] std::optional<std::string> recordLoss();

    static constexpr const char* kFailure = "No graphics API could start on this device, so the app cannot draw.";

  private:
    std::vector<gpu::Device::Api> apis;
    std::size_t next = 0;
    gpu::Device::Api started = gpu::Device::Api::None;
    bool renewing = false;
    bool replaced = false;
};

} // namespace haylen::platform
