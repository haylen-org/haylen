// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `a3c076e66fb9563efc50f56a971ec90243d223c0229c526ddde73786e8fcee75`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/storage/CloudSavesClient.hpp"
#include "haylen/storage/SaveSlotsClient.hpp"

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

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void push(std::string_view backend, std::string_view slot, HaylenOwner owner, HaylenCallback answer) = 0;
    virtual void pull(std::string_view backend, std::string_view slot, SaveSlotsClient::ImportPolicy policy, HaylenOwner owner, HaylenCallback answer) = 0;
    virtual void list(std::string_view backend, HaylenOwner owner, HaylenCallback answer) = 0;
    virtual void remove(std::string_view backend, std::string_view slot, HaylenOwner owner, HaylenCallback answer) = 0;

  protected:
    CloudSavesProvider() = default;

  private:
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

    static HaylenResult pullEntry(void* self, HaylenString backend, HaylenString slot, uint32_t policy, HaylenOwner owner, HaylenCallback answer, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CloudSavesClient::kName, "pull", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(answer);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<CloudSavesProvider*>(self)->pull(haylen::core::ContractValues::fromC(backend), haylen::core::ContractValues::fromC(slot), static_cast<SaveSlotsClient::ImportPolicy>(policy), owner, answer);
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
        static constexpr HaylenStorageCloudSavesTable table{.push = &CloudSavesProvider::pushEntry, .pull = &CloudSavesProvider::pullEntry, .list = &CloudSavesProvider::listEntry, .remove = &CloudSavesProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::storage
