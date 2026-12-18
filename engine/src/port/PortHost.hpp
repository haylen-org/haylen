#pragma once

#include <memory>
#include <utility>

#include "haylen/port/Host.hpp"
#include "platform/NativeHost.hpp"

namespace haylen::port {

// The native host of a port, which keeps what the engine holds of every host and hands the GPU device of the port to the player. Inside it, `Host` names the host of the engine that it derives from, so the device of the port is always `port::Host`.
class PortHost final : public platform::NativeHost {
  public:
    explicit PortHost(std::unique_ptr<port::Host> device) noexcept : host(std::move(device)) {}

    [[nodiscard]] std::unique_ptr<gpu::Device> createGpuDevice() override;
    [[nodiscard]] bool prepareGpuDevice() override;
    [[nodiscard]] audio::Mixer::Setup getAudioSetup() const override;

  private:
    std::unique_ptr<port::Host> host;
};

} // namespace haylen::port
