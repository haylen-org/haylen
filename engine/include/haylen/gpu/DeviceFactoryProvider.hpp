// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `b4b4a9887e32dcc1fb119ec69ad963a3bbb60e22e988761bfc1063cfb416d4e9`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/gpu/DeviceFactoryClient.hpp"
#include "haylen/gpu/DeviceRequesterClient.hpp"
#include "haylen/gpu/GlContextClient.hpp"
#include "haylen/gpu/GraphicsDeviceClient.hpp"
#include "haylen/gpu/WindowTransactionsClient.hpp"

namespace haylen::gpu {

// The base of an implementation of `haylen.gpu.DeviceFactory`, whose object fills the table of the contract with the functions of the class.
class DeviceFactoryProvider {
  public:
    virtual ~DeviceFactoryProvider() = default;

    DeviceFactoryProvider(const DeviceFactoryProvider&) = delete;
    DeviceFactoryProvider& operator=(const DeviceFactoryProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] DeviceFactoryClient getClient() noexcept {
        return DeviceFactoryClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static DeviceFactoryProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<DeviceFactoryProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual bool prepare(const DeviceFactoryClient::Options& options) = 0;
    [[nodiscard]] virtual GraphicsDeviceClient create(const GraphicsDeviceClient::Surface& surface, const DeviceFactoryClient::Options& options) = 0;
    virtual void release() noexcept = 0;

  protected:
    DeviceFactoryProvider() = default;

  private:
    static HaylenResult prepareEntry(void* self, const HaylenGpuDeviceFactoryOptions* options, bool* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DeviceFactoryClient::kName, "prepare", {{options == nullptr ? nullptr : &options->header, HAYLEN_GPU_DEVICE_FACTORY_OPTIONS_TYPE, "haylen.gpu.DeviceFactory.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<DeviceFactoryProvider*>(self)->getKnownChains(), DeviceFactoryClient::kName, "prepare");
            for (const HaylenGpuDeviceFactoryNamedRequester& item : std::span(options->requesters, options->requestersCount)) {
                haylen::core::ContractArguments::require(item.requester, DeviceFactoryClient::kName, "prepare", "options.requesters.requester");
            }
            *result = static_cast<DeviceFactoryProvider*>(self)->prepare(DeviceFactoryClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult createEntry(void* self, const HaylenGpuGraphicsDeviceSurface* surface, const HaylenGpuDeviceFactoryOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DeviceFactoryClient::kName, "create", {{surface == nullptr ? nullptr : &surface->header, HAYLEN_GPU_GRAPHICS_DEVICE_SURFACE_TYPE, "haylen.gpu.GraphicsDevice.Surface"}, {options == nullptr ? nullptr : &options->header, HAYLEN_GPU_DEVICE_FACTORY_OPTIONS_TYPE, "haylen.gpu.DeviceFactory.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(surface->header.next, static_cast<DeviceFactoryProvider*>(self)->getKnownChains(), DeviceFactoryClient::kName, "create");
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<DeviceFactoryProvider*>(self)->getKnownChains(), DeviceFactoryClient::kName, "create");
            for (const HaylenGpuDeviceFactoryNamedRequester& item : std::span(options->requesters, options->requestersCount)) {
                haylen::core::ContractArguments::require(item.requester, DeviceFactoryClient::kName, "create", "options.requesters.requester");
            }
            *result = static_cast<DeviceFactoryProvider*>(self)->create(GraphicsDeviceClient::Surface::fromC(*surface), DeviceFactoryClient::Options::fromC(*options)).getObject();
        });
        // clang-format on
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DeviceFactoryClient::kName, "release", {}}, [&]() noexcept { static_cast<DeviceFactoryProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenGpuDeviceFactoryTable& getTable() noexcept {
        static constexpr HaylenGpuDeviceFactoryTable table{.prepare = &DeviceFactoryProvider::prepareEntry, .create = &DeviceFactoryProvider::createEntry, .release = &DeviceFactoryProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::gpu
