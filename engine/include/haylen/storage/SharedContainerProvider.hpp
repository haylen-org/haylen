// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `64f48e5ddf03b3d94e19ee3da7b7f5383552c523c46e03ed544c15add8dd46c0`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/Answer.hpp"
#include "haylen/storage/SharedContainerClient.hpp"

namespace haylen::storage {

// The base of an implementation of `haylen.storage.SharedContainer`, whose object fills the table of the contract with the functions of the class.
class SharedContainerProvider {
  public:
    virtual ~SharedContainerProvider() = default;

    SharedContainerProvider(const SharedContainerProvider&) = delete;
    SharedContainerProvider& operator=(const SharedContainerProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SharedContainerClient getClient() noexcept {
        return SharedContainerClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SharedContainerProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SharedContainerProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] SharedContainerClient getInner() const noexcept {
        return SharedContainerClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::string_view getFolder(std::string_view group) = 0;
    [[nodiscard]] virtual haylen::platform::Answer getAccess(std::string_view group) {
        if (inner.table != nullptr) {
            return getInner().getAccess(group);
        }
        return {};
    }

  protected:
    SharedContainerProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult getFolderEntry(void* self, HaylenString group, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SharedContainerClient::kName, "getFolder", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<SharedContainerProvider*>(self)->getFolder(haylen::core::ContractValues::fromC(group))); });
    }

    static HaylenResult getAccessEntry(void* self, HaylenString group, HaylenPlatformAnswer* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SharedContainerClient::kName, "getAccess", {}}, [&] { *result = haylen::platform::Answer::toC(static_cast<SharedContainerProvider*>(self)->getAccess(haylen::core::ContractValues::fromC(group))); });
    }

    [[nodiscard]] static const HaylenStorageSharedContainerTable& getTable() noexcept {
        static constexpr HaylenStorageSharedContainerTable table{.getFolder = &SharedContainerProvider::getFolderEntry, .getAccess = &SharedContainerProvider::getAccessEntry};
        return table;
    }
};

} // namespace haylen::storage
