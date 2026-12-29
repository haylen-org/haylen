// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `59981b5ae992038955038f63e10834cdac1eccf97b173bb867786c20e2360fdd`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/storage/CloudSavesClient.hpp"

namespace haylen::storage {

// The base of an implementation of `haylen.storage.CloudSaves`, whose object fills the table of the contract with the functions of the class.
class CloudSavesProvider {
  public:
    virtual ~CloudSavesProvider() = default;

    CloudSavesProvider(const CloudSavesProvider&) = delete;
    CloudSavesProvider& operator=(const CloudSavesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] CloudSavesClient getClient() noexcept {
        return CloudSavesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static CloudSavesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<CloudSavesProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] CloudSavesClient getInner() const noexcept {
        return CloudSavesClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    virtual void push(std::string_view backend, std::string_view slot, HaylenOwner owner, HaylenCallback answer) = 0;
    virtual void pull(std::string_view backend, std::string_view slot, HaylenOwner owner, HaylenCallback answer) = 0;
    virtual void resolve(std::string_view backend, const CloudSavesClient::Resolution& resolution, HaylenCallback answer) = 0;
    virtual void readRemote(std::string_view backend, std::string_view slot, HaylenOwner owner, HaylenCallback answer) = 0;
    virtual void list(std::string_view backend, HaylenOwner owner, HaylenCallback answer) = 0;
    virtual void remove(std::string_view backend, std::string_view slot, HaylenOwner owner, HaylenCallback answer) = 0;

  protected:
    CloudSavesProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult pushEntry(void* self, HaylenString backend, HaylenString slot, HaylenOwner owner, HaylenCallback answer, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CloudSavesClient::kName, "push", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(answer);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<CloudSavesProvider*>(self)->push(haylen::core::ContractValues::fromC(backend), haylen::core::ContractValues::fromC(slot), owner, answer);
        });
        // clang-format on
    }

    static HaylenResult pullEntry(void* self, HaylenString backend, HaylenString slot, HaylenOwner owner, HaylenCallback answer, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CloudSavesClient::kName, "pull", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(answer);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<CloudSavesProvider*>(self)->pull(haylen::core::ContractValues::fromC(backend), haylen::core::ContractValues::fromC(slot), owner, answer);
        });
        // clang-format on
    }

    static HaylenResult resolveEntry(void* self, HaylenString backend, const HaylenStorageCloudSavesResolution* resolution, HaylenCallback answer, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CloudSavesClient::kName, "resolve", {{resolution == nullptr ? nullptr : &resolution->header, HAYLEN_STORAGE_CLOUD_SAVES_RESOLUTION_TYPE, "haylen.storage.CloudSaves.Resolution"}}}, [&]() noexcept {
            if (resolution != nullptr && resolution->header.type == HAYLEN_STORAGE_CLOUD_SAVES_RESOLUTION_TYPE) {
                static_cast<CloudSavesProvider*>(self)->releaseChain(resolution->header.next);
            }
            haylen::core::ContractArguments::release(answer);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(resolution->header.next, static_cast<CloudSavesProvider*>(self)->getKnownChains(), CloudSavesClient::kName, "resolve");
            const auto resolutionValue = CloudSavesClient::Resolution::fromC(*resolution);
            handed.pass();
            static_cast<CloudSavesProvider*>(self)->resolve(haylen::core::ContractValues::fromC(backend), resolutionValue, answer);
        });
        // clang-format on
    }

    static HaylenResult readRemoteEntry(void* self, HaylenString backend, HaylenString slot, HaylenOwner owner, HaylenCallback answer, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CloudSavesClient::kName, "readRemote", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(answer);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<CloudSavesProvider*>(self)->readRemote(haylen::core::ContractValues::fromC(backend), haylen::core::ContractValues::fromC(slot), owner, answer);
        });
        // clang-format on
    }

    static HaylenResult listEntry(void* self, HaylenString backend, HaylenOwner owner, HaylenCallback answer, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CloudSavesClient::kName, "list", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(answer);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<CloudSavesProvider*>(self)->list(haylen::core::ContractValues::fromC(backend), owner, answer);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenString backend, HaylenString slot, HaylenOwner owner, HaylenCallback answer, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CloudSavesClient::kName, "remove", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(answer);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<CloudSavesProvider*>(self)->remove(haylen::core::ContractValues::fromC(backend), haylen::core::ContractValues::fromC(slot), owner, answer);
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenStorageCloudSavesTable& getTable() noexcept {
        static constexpr HaylenStorageCloudSavesTable table{.push = &CloudSavesProvider::pushEntry, .pull = &CloudSavesProvider::pullEntry, .resolve = &CloudSavesProvider::resolveEntry, .readRemote = &CloudSavesProvider::readRemoteEntry, .list = &CloudSavesProvider::listEntry, .remove = &CloudSavesProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::storage
