#pragma once

#include <memory>
#include <optional>

#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/DeviceOptions.hpp"
#include "haylen/gpu/Devices.hpp"
#include "haylen/gpu/Surface.hpp"

namespace haylen::gpu {

// The devices of the graphics APIs that the build compiled, which `HAYLEN_GRAPHICS_APIS` lists, with the device of a port among them, and which `Devices` adds under every provider for the whole process.
class BuiltInDevices final {
  public:
    // The provider of the device that the build compiled for the API, or null when the build has none.
    [[nodiscard]] static std::unique_ptr<Devices::Provider> find(Device::Api api);

  private:
    // The factory of a device folder, which tells the drivers of a laptop with two GPUs which one the options ask for before the device starts, and waits for what the API hands over in a later turn of the event loop when it has a request to make.
    class Provider final : public Devices::Provider {
      public:
        using Request = bool (*)(const DeviceOptions& options);
        using Create = std::unique_ptr<Device> (*)(const std::optional<Surface>& surface, const DeviceOptions& options);

        Provider(Create factory, Request asked) noexcept : make(factory), request(asked) {}

        [[nodiscard]] bool prepare(const DeviceOptions& options) override;
        [[nodiscard]] std::unique_ptr<Device> create(const std::optional<Surface>& surface, const DeviceOptions& options) override;

      private:
        Create make;
        Request request;
    };

    [[nodiscard]] static std::unique_ptr<Devices::Provider> make(Provider::Create factory, Provider::Request request = nullptr);
};

} // namespace haylen::gpu
