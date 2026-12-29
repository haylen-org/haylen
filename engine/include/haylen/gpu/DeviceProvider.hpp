// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `3c4928b07ec14c6d8f05751bd6e86896d7bea60fea8bcf9397a3a882d45f6b4f`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/gpu/Api.hpp"
#include "haylen/gpu/CaptureTool.hpp"
#include "haylen/gpu/DeviceCapabilities.hpp"
#include "haylen/gpu/DeviceClient.hpp"
#include "haylen/gpu/GraphicsDeviceClient.hpp"
#include "haylen/gpu/GraphicsQueueClient.hpp"
#include "haylen/gpu/Language.hpp"

namespace haylen::gpu {

// The base of an implementation of `haylen.gpu.Device`, whose object fills the table of the contract with the functions of the class.
class DeviceProvider {
  public:
    virtual ~DeviceProvider() = default;

    DeviceProvider(const DeviceProvider&) = delete;
    DeviceProvider& operator=(const DeviceProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] DeviceClient getClient() noexcept {
        return DeviceClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static DeviceProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<DeviceProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] DeviceClient getInner() const noexcept {
        return DeviceClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual Api getApi() noexcept = 0;
    [[nodiscard]] virtual Language getLanguage() noexcept = 0;
    [[nodiscard]] virtual DeviceCapabilities getCapabilities() noexcept = 0;
    [[nodiscard]] virtual CaptureTool getCaptureTool() = 0;
    [[nodiscard]] virtual GraphicsDeviceClient getGraphicsDevice() = 0;
    [[nodiscard]] virtual GraphicsQueueClient getPreparationQueue() = 0;
    [[nodiscard]] virtual GraphicsQueueClient getPipelineQueue() = 0;

  protected:
    DeviceProvider() = default;

  private:
    HaylenObject inner{};

    static uint32_t getApiEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DeviceClient::kName, "getApi", {}}, [&]() noexcept { return static_cast<std::uint32_t>(static_cast<DeviceProvider*>(self)->getApi()); });
    }

    static uint32_t getLanguageEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DeviceClient::kName, "getLanguage", {}}, [&]() noexcept { return static_cast<std::uint32_t>(static_cast<DeviceProvider*>(self)->getLanguage()); });
    }

    static void getCapabilitiesEntry(void* self, HaylenGpuDeviceCapabilities* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DeviceClient::kName, "getCapabilities", {}}, [&]() noexcept { *result = DeviceCapabilities::toC(static_cast<DeviceProvider*>(self)->getCapabilities()); });
    }

    static HaylenResult getCaptureToolEntry(void* self, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DeviceClient::kName, "getCaptureTool", {}}, [&] { *result = static_cast<std::uint32_t>(static_cast<DeviceProvider*>(self)->getCaptureTool()); });
    }

    static HaylenResult getGraphicsDeviceEntry(void* self, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DeviceClient::kName, "getGraphicsDevice", {}}, [&] { *result = static_cast<DeviceProvider*>(self)->getGraphicsDevice().getObject(); });
    }

    static HaylenResult getPreparationQueueEntry(void* self, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DeviceClient::kName, "getPreparationQueue", {}}, [&] { *result = static_cast<DeviceProvider*>(self)->getPreparationQueue().getObject(); });
    }

    static HaylenResult getPipelineQueueEntry(void* self, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DeviceClient::kName, "getPipelineQueue", {}}, [&] { *result = static_cast<DeviceProvider*>(self)->getPipelineQueue().getObject(); });
    }

    [[nodiscard]] static const HaylenGpuDeviceTable& getTable() noexcept {
        static constexpr HaylenGpuDeviceTable table{.getApi = &DeviceProvider::getApiEntry, .getLanguage = &DeviceProvider::getLanguageEntry, .getCapabilities = &DeviceProvider::getCapabilitiesEntry, .getCaptureTool = &DeviceProvider::getCaptureToolEntry, .getGraphicsDevice = &DeviceProvider::getGraphicsDeviceEntry, .getPreparationQueue = &DeviceProvider::getPreparationQueueEntry, .getPipelineQueue = &DeviceProvider::getPipelineQueueEntry};
        return table;
    }
};

} // namespace haylen::gpu
