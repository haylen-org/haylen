#pragma once

#include <optional>

#include "gpu/LentQueue.hpp"
#include "graphics/CurrentDevice.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/gpu/DeviceCapabilities.hpp"
#include "haylen/gpu/DeviceProvider.hpp"

namespace haylen::graphics {

class Device;
class FrameComposer;

// The service `haylen.gpu.Device` of the plugin `haylen.graphics`, which answers what the GPU device of the engine draws through, runs and can do and hands out the device and the queues it compiles on, while the plugin runs. Plugins that require the service start after the plugin and stop before it, so the device is there for every call.
class DeviceService final : public gpu::DeviceProvider {
  public:
    DeviceService() = default;

    void start(Device& device, FrameComposer& composer, const core::Lifetime& owner);
    void stop();

    [[nodiscard]] gpu::Api getApi() noexcept override;
    [[nodiscard]] gpu::Language getLanguage() noexcept override;
    [[nodiscard]] gpu::DeviceCapabilities getCapabilities() noexcept override;
    [[nodiscard]] gpu::CaptureTool getCaptureTool() override;
    [[nodiscard]] gpu::GraphicsDeviceClient getGraphicsDevice() override;
    [[nodiscard]] gpu::GraphicsQueueClient getPreparationQueue() override;
    [[nodiscard]] gpu::GraphicsQueueClient getPipelineQueue() override;

  private:
    std::optional<CurrentDevice> current;
    std::optional<gpu::LentQueue> preparations;
    std::optional<gpu::LentQueue> pipelines;
};

} // namespace haylen::graphics
