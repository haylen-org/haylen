#pragma once

#include <memory>
#include <optional>

#include "haylen/gpu/Api.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/DeviceOptions.hpp"
#include "haylen/gpu/Devices.hpp"
#include "haylen/gpu/Surface.hpp"

namespace haylen::platform::openxr {

class Runtime;

// Wraps the device of one graphics API, so a device that the XR plugin asks for starts with what the OpenXR runtime needs of it, such as the GPU of the headset and the extensions of Vulkan that the runtime composes with, and every other device starts as the provider under it makes it.
class DeviceProvider final : public gpu::Devices::Provider {
  public:
    DeviceProvider(Runtime& owner, gpu::Api value) noexcept : runtime(owner), api(value) {}

    [[nodiscard]] bool prepare(const gpu::DeviceOptions& options) override;
    [[nodiscard]] std::unique_ptr<gpu::Device> create(const std::optional<gpu::Surface>& surface, const gpu::DeviceOptions& options) override;

  private:
    Runtime& runtime;
    gpu::Api api;
};

} // namespace haylen::platform::openxr
