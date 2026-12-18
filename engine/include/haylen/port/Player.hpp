#pragma once

#include <memory>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Kernel.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/port/Host.hpp"
#include "haylen/port/Services.hpp"

namespace haylen::port {

// Plays apps for the runtime of a port, the way the player plays them on every platform: it reads the command line, plays the package it names or the bundled one, replaces the running app whenever a package restarts it and hands the app the events that the runtime posts through `haylen.platform.EventQueue`. The runtime installs the services of its platform once, runs the launch phases of the process, creates the player with its window, opens the window for the graphics APIs of `getGraphicsApis` until a device starts, calls `initialize`, then `frame` once a frame and `cleanup` when the window closes.
class Player final {
  public:
    // Starts the process as every platform does, with the check of the processor and the handlers of native crashes, and installs the services of the platform for the rest of the process, before the first player. Throws `std::runtime_error` with the sentence that names the instructions that the processor lacks, and `std::invalid_argument` when the platform or the displays are missing or the services were installed already.
    static void installServices(Services services);

    // Starts the plugins of the process and runs its launch phases up to this one, at the points of the platform that they name: `Early` before anything else and `Platform` once the application object of the platform exists, while the first app runs the phases that are left. Returns `false` once the process ends before its first app, because a plugin of the process asked for it or could not start, with the status of `getExitStatus`.
    static bool launchProcess(core::Kernel::Phase phase);

    // Stops the plugins of the process, where the platform reports the end of the process.
    static void shutdownProcess() noexcept;

    // Creates the player of the process for the command line, with the window of the port.
    static void create(int argc, char* argv[], std::unique_ptr<Host> host);

    // The graphics APIs the window tries in turn until one starts: the one that `--graphics-api` names, or else the ones of `window.graphicsApis` of the app, then the other APIs of the build.
    [[nodiscard]] static const std::vector<gpu::Device::Api>& getGraphicsApis() noexcept;

    // Starts the app once the window is open, plays one frame of the seconds since the last one, and ends the app as the window closes.
    static void initialize();
    static void frame(double seconds);
    static void cleanup();

    // Finds a service of the plugin contract that a plugin of the process provides, such as `haylen.platform.EventQueue`, which the runtime hands the events of its window and its system through, and `haylen.platform.SystemState`, which it reports what its system tells through. A service that no plugin provides, or that the plugins of the process have not started yet, has an absent client.
    template <typename Client> [[nodiscard]] static Client findService() {
        return Client(findService(Client::kName));
    }

    // Finds the object of a service by its name, or an empty object when no plugin provides it.
    [[nodiscard]] static HaylenObject findService(std::string_view name);

    // The GPU device of the running app, which the runtime tells when the surface of its window changes, or null while no app runs.
    [[nodiscard]] static gpu::Device* getGpuDevice() noexcept;

    // The status that the last app quit with, or 1 when the engine could not start, which the process exits with.
    [[nodiscard]] static int getExitStatus() noexcept;
};

} // namespace haylen::port
