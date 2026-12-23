#pragma once

#include <chrono>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/DeviceOptions.hpp"
#include "haylen/gpu/DeviceRequests.hpp"
#include "haylen/platform/WindowClient.hpp"

namespace haylen::platform {

// Starts the GPU device of the window of a platform layer and replaces the one that stops working, the same way on every platform. It tries the graphics APIs of the app in order, each with the requests that the requesters of `gpu::DeviceRequests` make for its device, whose libraries it loads first and whose requesters it tells how the device started, where each API opens the window through `haylen.platform.Window` with what it draws through and starts its device through `gpu::Devices`, and the first that starts keeps the window. The reasons of the ones that failed reach the log, so a machine that falls back says why, and an API that failed is not tried again. A device that stops working, after a reset of the GPU, the removal of the adapter or a lost context, gets one replacement, which starts through the same API on a new context, and a replacement that stops working too shows a GPU that keeps no device for the app.
class GraphicsStartup final {
  public:
    // Takes the graphics APIs in the order to try them.
    explicit GraphicsStartup(std::vector<gpu::Api> order);

    // Returns the device of the first graphics API that starts on the window with the options, starting from the API of the last device, or nothing while an API prepares, the window waits for its context or has no area, so the platform layer asks again in a later frame from the same API. Throws `std::runtime_error` with `kFailure` once no API is left.
    [[nodiscard]] std::unique_ptr<gpu::Device> open(const WindowClient& window, const gpu::DeviceOptions& options, std::chrono::steady_clock::time_point now);

    // Logs that the device of the last start stopped working, and returns the reason the app ends with when that device replaced a lost one and presented its first frame, or opened when it presented none, within `kRepeatedLoss` before, or nothing when the next `open` makes its replacement.
    [[nodiscard]] std::optional<std::string> recordLoss(std::chrono::steady_clock::time_point now);

    // Notes a frame that the device presented, the first of which starts the time that a replacement has to prove itself.
    void recordFrame(std::chrono::steady_clock::time_point now) noexcept;

    // A GPU that what the app draws makes fail, or whose driver is broken, fails again within moments, and systems count the resets of a GPU over one minute to tell it from one that failed once. A replacement that drew for longer and is lost then met a new loss.
    static constexpr std::chrono::seconds kRepeatedLoss{60};

    static constexpr const char* kFailure = "No graphics API could start on this device, so the app cannot draw.";

  private:
    // The requests of the requesters for the device of one graphics API, which the attempts of that API share until it starts or fails, and what became of the optional ones that a device declined.
    struct Gathered {
        gpu::Api api = gpu::Api::None;
        gpu::DeviceOptions options;
        std::vector<std::shared_ptr<gpu::DeviceRequests::Requester>> requesters;
        std::shared_ptr<std::vector<std::string>> declines;
    };

    // Asks every requester for the device of the API once, and loads the libraries of the requests. Throws `std::runtime_error` when a library of a required request does not load, once the requests are kept for `answer`.
    [[nodiscard]] const gpu::DeviceOptions& gather(gpu::Api api, const gpu::DeviceOptions& options);

    // Tells the requesters how the device of the gathered API started, with the reason it did not when there is one, and forgets the requests.
    void answer(const std::optional<std::string_view>& failure);

    // Loads the libraries of the request, and returns why an optional request cannot start with the device when one does not load.
    [[nodiscard]] static std::optional<std::string> loadLibraries(const gpu::DeviceRequest& request);

    // Loads a library that a request names from the folders of the libraries of the app, or returns why it did not load.
    [[nodiscard]] static std::optional<std::string> loadLibrary(const std::string& name);

    // Starts the device on the surface of the window, which a device of a context of the window takes without its drawable while the window is gone, and any other device takes as no surface.
    [[nodiscard]] static std::unique_ptr<gpu::Device> createDevice(gpu::Api api, const WindowClient& window, const gpu::DeviceOptions& options);

    std::vector<gpu::Api> apis;
    std::size_t next = 0;
    gpu::Api started = gpu::Api::None;
    bool renewing = false;
    bool replaced = false;

    // When the device opened, and when it presented its first frame, or none before it did.
    std::chrono::steady_clock::time_point opened;
    std::optional<std::chrono::steady_clock::time_point> presented;
    std::optional<Gathered> gathered;
};

} // namespace haylen::platform
