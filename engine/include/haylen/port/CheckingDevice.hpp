#pragma once

#include <memory>

#include "haylen/gpu/Device.hpp"

namespace haylen::port {

// The GPU device that draws nothing and checks every call of the engine against the contract of `gpu::Device`, on which the runtime of a port plays apps before its own device draws.
class CheckingDevice final {
  public:
    // Makes the device, which reports the API and runs the shader language it is given.
    [[nodiscard]] static std::unique_ptr<gpu::Device> create(gpu::Device::Api api, gpu::Device::Language language);
};

} // namespace haylen::port
