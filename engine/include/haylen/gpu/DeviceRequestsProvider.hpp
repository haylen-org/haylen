// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `3736f8fe70ca91de3bce26292b3b69e230535830810d60f3676eddac9b774439`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/gpu/DeviceRequesterClient.hpp"
#include "haylen/gpu/DeviceRequestsClient.hpp"

namespace haylen::gpu {

// The base of an implementation of `haylen.gpu.DeviceRequests`, whose object fills the table of the contract with the functions of the class.
class DeviceRequestsProvider {
  public:
    virtual ~DeviceRequestsProvider() = default;

    DeviceRequestsProvider(const DeviceRequestsProvider&) = delete;
    DeviceRequestsProvider& operator=(const DeviceRequestsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] DeviceRequestsClient getClient() noexcept {
        return DeviceRequestsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static DeviceRequestsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<DeviceRequestsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] DeviceRequestsClient getInner() const noexcept {
        return DeviceRequestsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(DeviceRequesterClient requester, std::string_view name, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle requester) = 0;

  protected:
    DeviceRequestsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenObject requester, HaylenString name, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DeviceRequestsClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<DeviceRequesterClient>(requester, DeviceRequestsClient::kName, "add", "requester");
            haylen::core::ContractArguments::requireOwner(owner, DeviceRequestsClient::kName, "add", "owner");
            *result = static_cast<DeviceRequestsProvider*>(self)->add(DeviceRequesterClient(requester), haylen::core::ContractValues::fromC(name), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle requester, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DeviceRequestsClient::kName, "remove", {}}, [&] { static_cast<DeviceRequestsProvider*>(self)->remove(requester); });
    }

    [[nodiscard]] static const HaylenGpuDeviceRequestsTable& getTable() noexcept {
        static constexpr HaylenGpuDeviceRequestsTable table{.add = &DeviceRequestsProvider::addEntry, .remove = &DeviceRequestsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::gpu
