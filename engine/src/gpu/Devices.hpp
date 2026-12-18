#pragma once

#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/DeviceOptions.hpp"
#include "haylen/gpu/Surface.hpp"

namespace haylen::gpu {

// Makes the device of each graphics API that the build compiled, which `HAYLEN_GRAPHICS_APIS` lists, and orders the APIs a platform tries when it opens its window.
class Devices final {
  public:
    // The APIs this build compiled, in the default order of preference of the platforms: the API of a port, Metal, Direct3D 12, Direct3D 11, Vulkan, WebGPU, OpenGL, OpenGL ES and WebGL2.
    [[nodiscard]] static std::span<const Device::Api> getApis() noexcept;

    // The APIs to try in order: the preferred ones that the build compiled, then the other compiled ones in the default order.
    [[nodiscard]] static std::vector<Device::Api> order(std::span<const Device::Api> preferred);

    // Whether the API draws through a `GlContext` that the platform creates with the window.
    [[nodiscard]] static bool usesGlContext(Device::Api api) noexcept;

    // Starts what the API needs before `create` that arrives in a later turn of the event loop, such as the adapter and the device that the browser hands to WebGPU, which follow the options that ask for a software rasterizer or a GPU of low power, and returns whether `create` can run now. The platform keeps running its frames while it returns false, and `create` then reports a request that failed. It also tells the drivers of a laptop with two GPUs which one the options ask for, through `GpuPreference`, so the platform calls it before it opens the window of the API.
    [[nodiscard]] static bool prepare(Device::Api api, const DeviceOptions& options);

    // Creates the device of the API, drawing into the surface or offscreen when there is none. Throws `std::runtime_error` with a clear sentence when the API cannot start on this machine, so the platform tries the next one.
    [[nodiscard]] static std::unique_ptr<Device> create(Device::Api api, const std::optional<Surface>& surface, const DeviceOptions& options);

    // A device that draws nothing and checks every call of the engine against the contract of `Device`, reporting the API and running the shader language it is given, on which a runtime plays apps before its own device draws.
    [[nodiscard]] static std::unique_ptr<Device> createChecking(Device::Api api, Device::Language language);

    // The name of an API in `Device::kApiNames`, such as `vulkan`.
    [[nodiscard]] static std::string_view getApiName(Device::Api api) noexcept;

    // The API of a name in `Device::kApiNames`, or nothing for a name that is not one or names none.
    [[nodiscard]] static std::optional<Device::Api> findApi(std::string_view name) noexcept;

  private:
    [[nodiscard]] static std::vector<Device::Api> listCompiledApis();

    static const std::vector<Device::Api> kCompiledApis;
};

} // namespace haylen::gpu
