// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `82dcf3602affffd180e9b5cc32d07dbd745636ef08b7aa95aee248dcc2b26c43`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/gpu/Api.hpp"
#include "haylen/gpu/DeviceFactoryClient.hpp"
#include "haylen/gpu/DeviceRequesterClient.hpp"
#include "haylen/gpu/DevicesClient.hpp"
#include "haylen/gpu/GlContextClient.hpp"
#include "haylen/gpu/GraphicsDeviceClient.hpp"
#include "haylen/gpu/WindowTransactionsClient.hpp"

namespace haylen::gpu {

// The base of an implementation of `haylen.gpu.Devices`, whose object fills the table of the contract with the functions of the class.
class DevicesProvider {
  public:
    virtual ~DevicesProvider() = default;

    DevicesProvider(const DevicesProvider&) = delete;
    DevicesProvider& operator=(const DevicesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] DevicesClient getClient() noexcept {
        return DevicesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static DevicesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<DevicesProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] DevicesClient getInner() const noexcept {
        return DevicesClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(Api api, DeviceFactoryClient factory, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle factory) = 0;
    virtual void listApis(HaylenSink apis) = 0;
    [[nodiscard]] virtual bool prepareUnder(HaylenHandle factory, const DeviceFactoryClient::Options& options) = 0;
    [[nodiscard]] virtual GraphicsDeviceClient createUnder(HaylenHandle factory, const GraphicsDeviceClient::Surface& surface, const DeviceFactoryClient::Options& options) = 0;

  protected:
    DevicesProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, uint32_t api, HaylenObject factory, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DevicesClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<DeviceFactoryClient>(factory, DevicesClient::kName, "add", "factory");
            haylen::core::ContractArguments::requireOwner(owner, DevicesClient::kName, "add", "owner");
            *result = static_cast<DevicesProvider*>(self)->add(static_cast<Api>(api), DeviceFactoryClient(factory), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle factory, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DevicesClient::kName, "remove", {}}, [&] { static_cast<DevicesProvider*>(self)->remove(factory); });
    }

    static HaylenResult listApisEntry(void* self, HaylenSink apis, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DevicesClient::kName, "listApis", {}}, [&] { static_cast<DevicesProvider*>(self)->listApis(apis); });
    }

    static HaylenResult prepareUnderEntry(void* self, HaylenHandle factory, const HaylenGpuDeviceFactoryOptions* options, bool* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DevicesClient::kName, "prepareUnder", {{options == nullptr ? nullptr : &options->header, HAYLEN_GPU_DEVICE_FACTORY_OPTIONS_TYPE, "haylen.gpu.DeviceFactory.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<DevicesProvider*>(self)->getKnownChains(), DevicesClient::kName, "prepareUnder");
            for (const HaylenGpuDeviceFactoryNamedRequester& item : std::span(options->requesters, options->requestersCount)) {
                haylen::core::ContractArguments::require(item.requester, DevicesClient::kName, "prepareUnder", "options.requesters.requester");
            }
            *result = static_cast<DevicesProvider*>(self)->prepareUnder(factory, DeviceFactoryClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult createUnderEntry(void* self, HaylenHandle factory, const HaylenGpuGraphicsDeviceSurface* surface, const HaylenGpuDeviceFactoryOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DevicesClient::kName, "createUnder", {{surface == nullptr ? nullptr : &surface->header, HAYLEN_GPU_GRAPHICS_DEVICE_SURFACE_TYPE, "haylen.gpu.GraphicsDevice.Surface"}, {options == nullptr ? nullptr : &options->header, HAYLEN_GPU_DEVICE_FACTORY_OPTIONS_TYPE, "haylen.gpu.DeviceFactory.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(surface->header.next, static_cast<DevicesProvider*>(self)->getKnownChains(), DevicesClient::kName, "createUnder");
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<DevicesProvider*>(self)->getKnownChains(), DevicesClient::kName, "createUnder");
            for (const HaylenGpuDeviceFactoryNamedRequester& item : std::span(options->requesters, options->requestersCount)) {
                haylen::core::ContractArguments::require(item.requester, DevicesClient::kName, "createUnder", "options.requesters.requester");
            }
            *result = static_cast<DevicesProvider*>(self)->createUnder(factory, GraphicsDeviceClient::Surface::fromC(*surface), DeviceFactoryClient::Options::fromC(*options)).getObject();
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenGpuDevicesTable& getTable() noexcept {
        static constexpr HaylenGpuDevicesTable table{.add = &DevicesProvider::addEntry, .remove = &DevicesProvider::removeEntry, .listApis = &DevicesProvider::listApisEntry, .prepareUnder = &DevicesProvider::prepareUnderEntry, .createUnder = &DevicesProvider::createUnderEntry};
        return table;
    }
};

} // namespace haylen::gpu
