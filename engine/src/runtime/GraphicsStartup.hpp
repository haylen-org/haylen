#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/DeviceOptions.hpp"
#include "haylen/platform/WindowClient.hpp"

namespace haylen::platform {

// Starts the GPU device of the window of a platform layer and replaces the one that stops working, the same way on every platform. It tries the graphics APIs of the app in order, where each API opens the window through `haylen.platform.Window` with what it draws through and starts its device through `gpu::Devices`, and the first that starts keeps the window. The reasons of the ones that failed reach the log, so a machine that falls back says why, and an API that failed is not tried again. A device that stops working, after a reset of the GPU, the removal of the adapter or a lost context, gets one replacement, which starts through the same API on a new context, and a replacement that stops working too shows a GPU that keeps no device for the app.
class GraphicsStartup final {
  public:
    // Takes the graphics APIs in the order to try them.
    explicit GraphicsStartup(std::vector<gpu::Device::Api> order);

    // Returns the device of the first graphics API that starts on the window with the options, starting from the API of the last device, or nothing while an API prepares, the window waits for its context or has no area, so the platform layer asks again in a later frame from the same API. Throws `std::runtime_error` with `kFailure` once no API is left.
    [[nodiscard]] std::unique_ptr<gpu::Device> open(const WindowClient& window, const gpu::DeviceOptions& options);

    // Logs that the device of the last start stopped working, and returns the reason the app ends with when that device replaced a lost one, or nothing when the next `open` makes its replacement.
    [[nodiscard]] std::optional<std::string> recordLoss();

    static constexpr const char* kFailure = "No graphics API could start on this device, so the app cannot draw.";

  private:
    // Starts the device on the surface of the window, which a device of a context of the window takes without its drawable while the window is gone, and any other device takes as no surface.
    [[nodiscard]] static std::unique_ptr<gpu::Device> createDevice(gpu::Device::Api api, const WindowClient& window, const gpu::DeviceOptions& options);

    std::vector<gpu::Device::Api> apis;
    std::size_t next = 0;
    gpu::Device::Api started = gpu::Device::Api::None;
    bool renewing = false;
    bool replaced = false;
};

} // namespace haylen::platform
