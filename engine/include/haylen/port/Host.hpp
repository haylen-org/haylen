#pragma once

#include <memory>

#include "haylen/gpu/Device.hpp"

namespace haylen::port {

// The GPU device of a port, which draws into the window that the port provides through `haylen.platform.Window`. The runtime of a port implements it and hands it to `Player::create`, and the engine keeps everything else of the host, such as the development session. Every method runs on the frame thread.
class Host {
  public:
    Host() = default;
    Host(const Host&) = delete;
    Host& operator=(const Host&) = delete;
    virtual ~Host() = default;

    // Prepares the GPU device of the next app and returns whether `createGpuDevice` creates it now, and creates the device that draws into the window. One device exists while an app runs.
    [[nodiscard]] virtual bool prepareGpuDevice() = 0;
    [[nodiscard]] virtual std::unique_ptr<gpu::Device> createGpuDevice() = 0;
};

} // namespace haylen::port
