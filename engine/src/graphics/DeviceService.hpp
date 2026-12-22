#pragma once

#include "haylen/gpu/DeviceProvider.hpp"

namespace haylen::gpu {
class Device;
}

namespace haylen::graphics {

class Device;

// The service `haylen.gpu.Device` of the plugin `haylen.graphics`, which answers what the GPU device of the engine draws through, runs and can do, while the plugin runs. Plugins that require the service start after the plugin and stop before it, so the device is there for every call.
class DeviceService final : public gpu::DeviceProvider {
  public:
    DeviceService() = default;

    void start(Device& value) noexcept;
    void stop() noexcept;

    [[nodiscard]] gpu::Api getApi() noexcept override;
    [[nodiscard]] gpu::Language getLanguage() noexcept override;
    [[nodiscard]] gpu::DeviceClient::Capabilities getCapabilities() noexcept override;
    [[nodiscard]] gpu::CaptureTool getCaptureTool() override;
    [[nodiscard]] gpu::NativeHandles getNativeHandles() noexcept override;

  private:
    Device* device = nullptr;

    [[nodiscard]] gpu::Device& getGpu() const noexcept;
};

} // namespace haylen::graphics
