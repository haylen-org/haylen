#pragma once

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/core/Lifetime.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/DeviceOptions.hpp"
#include "haylen/gpu/Surface.hpp"

namespace haylen::gpu {

// Makes the device of each graphics API that the build compiled, which `HAYLEN_GRAPHICS_APIS` lists, or that a provider added, and orders the APIs a platform tries when it opens its window. Every function runs on the frame thread.
class Devices final {
  public:
    // The devices of a graphics API that an owner adds, which answer in place of the device that the build compiled for that API while the owner lasts.
    class Provider {
      public:
        Provider() = default;
        Provider(const Provider&) = delete;
        Provider& operator=(const Provider&) = delete;
        virtual ~Provider() = default;

        // Starts what the device needs before `create` and returns whether `create` can run now, as `Devices::prepare` does.
        [[nodiscard]] virtual bool prepare(const DeviceOptions& options) = 0;

        // Creates the device, drawing into the surface or offscreen when there is none. Throws `std::runtime_error` with a clear sentence when it cannot start.
        [[nodiscard]] virtual std::unique_ptr<Device> create(const std::optional<Surface>& surface, const DeviceOptions& options) = 0;
    };

    // The APIs that the build compiled or that a provider added, in the order of `kDefaultOrder`.
    [[nodiscard]] static std::vector<Device::Api> getApis();

    // The APIs to try in order: the preferred ones of `getApis`, then the others of `getApis` in the default order.
    [[nodiscard]] static std::vector<Device::Api> order(std::span<const Device::Api> preferred);

    // Makes the devices of the API with the provider until the owner ends. Throws `std::runtime_error` for the API `none` and when a provider of an owner that lasts already makes the devices of the API.
    static void add(Device::Api api, std::unique_ptr<Provider> provider, core::Lifetime owner);

    // Whether the API draws through a `GlContext` that the platform creates with the window.
    [[nodiscard]] static bool usesGlContext(Device::Api api) noexcept;

    // Starts what the API needs before `create` that arrives in a later turn of the event loop, such as the adapter and the device that the browser hands to WebGPU, which follow the options that ask for a software rasterizer or a GPU of low power, and returns whether `create` can run now. The platform keeps running its frames while it returns false, and `create` then reports a request that failed. It also tells the drivers of a laptop with two GPUs which one the options ask for, through `GpuPreference`, so the platform calls it before it opens the window of the API.
    [[nodiscard]] static bool prepare(Device::Api api, const DeviceOptions& options);

    // Creates the device of the API, drawing into the surface or offscreen when there is none. Throws `std::runtime_error` with a clear sentence when the API cannot start on this machine, so the platform tries the next one.
    [[nodiscard]] static std::unique_ptr<Device> create(Device::Api api, const std::optional<Surface>& surface, const DeviceOptions& options);

    // A device that draws nothing and checks every call of the engine against the contract of `Device`, reporting the API and running the shader language it is given, on which a runtime plays apps before its own device draws.
    [[nodiscard]] static std::unique_ptr<Device> createChecking(Device::Api api, Device::Language language);

    // The name of an API in `core::EnumNames<Device::Api>`, such as `vulkan`.
    [[nodiscard]] static std::string_view getApiName(Device::Api api);

    // The API of a name in `core::EnumNames<Device::Api>`, or nothing for a name that is not one or names none.
    [[nodiscard]] static std::optional<Device::Api> findApi(std::string_view name) noexcept;

  private:
    struct Entry {
        Device::Api api = Device::Api::None;
        std::unique_ptr<Provider> provider;
        core::Lifetime owner;
    };

    // Every API in the default order of preference of the platforms.
    static constexpr std::array<Device::Api, 9> kDefaultOrder{Device::Api::Port, Device::Api::Metal, Device::Api::Direct3D12, Device::Api::Direct3D11, Device::Api::Vulkan, Device::Api::WebGpu, Device::Api::OpenGl, Device::Api::OpenGlEs, Device::Api::WebGl2};

    [[nodiscard]] static bool isCompiled(Device::Api api) noexcept;
    [[nodiscard]] static Provider* findProvider(Device::Api api);

    static std::vector<Entry>& entries;
};

} // namespace haylen::gpu
