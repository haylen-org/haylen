#pragma once

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "haylen/core/Lifetime.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/DeviceOptions.hpp"
#include "haylen/gpu/Surface.hpp"

namespace haylen::gpu {

// The registry of the devices of every graphics API, which orders the APIs a platform tries when it opens its window. The devices that the build compiled, which `HAYLEN_GRAPHICS_APIS` lists, are its first providers for the whole process, and a plugin adds a provider of an API with an owner: the provider added last answers for its API while its owner lasts, as a device of an API that the build lacks, one that replaces the built-in device of its API, or one that wraps the device of the provider under it. Every function runs on the frame thread.
class Devices final {
  public:
    // The devices of a graphics API that a provider makes.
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

    // The APIs that have a provider, in the order of `kDefaultOrder`.
    [[nodiscard]] static std::vector<Api> getApis();

    // The APIs to try in order: the preferred ones of `getApis`, then the others of `getApis` in the default order.
    [[nodiscard]] static std::vector<Api> order(std::span<const Api> preferred);

    // Makes the devices of the API with the provider until the owner ends, over the providers that the API had. Throws `std::runtime_error` for the API `none`.
    static void add(Api api, std::unique_ptr<Provider> provider, core::Lifetime owner);

    // Takes out a provider that was added, whose devices go on without it. Does nothing for one that left.
    static void remove(const Provider& provider) noexcept;

    // Whether the API draws through a `GlContext` that the platform creates with the window.
    [[nodiscard]] static bool usesGlContext(Api api) noexcept;

    // Starts what the API needs before `create` that arrives in a later turn of the event loop, such as the adapter and the device that the browser hands to WebGPU, which follow the options that ask for a software rasterizer or a GPU of low power, and returns whether `create` can run now. The platform keeps running its frames while it returns false, and `create` then reports a request that failed. The devices of the build also tell the drivers of a laptop with two GPUs which one the options ask for, through `AdapterPreference`, so the platform calls it before it opens the window of the API.
    [[nodiscard]] static bool prepare(Api api, const DeviceOptions& options);

    // Creates the device of the API, drawing into the surface or offscreen when there is none. Throws `std::runtime_error` with a clear sentence when the API cannot start on this machine, so the platform tries the next one.
    [[nodiscard]] static std::unique_ptr<Device> create(Api api, const std::optional<Surface>& surface, const DeviceOptions& options);

    // Prepare and create through the provider of the API under the one given, which a provider calls that wraps the devices of the API. The creation throws `std::runtime_error` when no provider lies under it.
    [[nodiscard]] static bool prepareUnder(Api api, const Provider& above, const DeviceOptions& options);
    [[nodiscard]] static std::unique_ptr<Device> createUnder(Api api, const Provider& above, const std::optional<Surface>& surface, const DeviceOptions& options);

    // A device that draws nothing and checks every call of the engine against the contract of `Device`, reporting the API and running the shader language it is given, on which a runtime plays apps before its own device draws.
    [[nodiscard]] static std::unique_ptr<Device> createChecking(Api api, Language language);

    // A device that was lost itself, with the API, the language and the capabilities of the one that it stands in for until the platform starts the next, so an engine that lets go of objects or stops meanwhile reaches a device that answers.
    [[nodiscard]] static std::unique_ptr<Device> createLost(const Device& lost);

  private:
    struct Entry {
        Api api = Api::None;
        std::unique_ptr<Provider> provider;
        core::Lifetime owner;
    };

    // Every API in the default order of preference of the platforms.
    static constexpr std::array<Api, 9> kDefaultOrder{Api::Port, Api::Metal, Api::Direct3D12, Api::Direct3D11, Api::Vulkan, Api::WebGpu, Api::OpenGl, Api::OpenGlEs, Api::WebGl2};

    // The entries in the order they were added, the devices of the build first, without the ones whose owner ended.
    [[nodiscard]] static std::vector<Entry>& getEntries();
    [[nodiscard]] static std::vector<Entry>& makeEntries();

    // The provider of the API added last, or added last before the provider above when one is given, or null.
    [[nodiscard]] static Provider* findProvider(Api api, const Provider* above = nullptr);

    [[noreturn]] static void throwMissing(Api api);
};

} // namespace haylen::gpu
