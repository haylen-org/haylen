// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `9c0ff853d44a1039ab3a5b6a5422d16fea48277fe56131953421e74a29cb4668`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/storage/SaveBackendClient.hpp"
#include "haylen/storage/SaveBackendsClient.hpp"

namespace haylen::storage {

// The base of an implementation of `haylen.storage.SaveBackends`, whose object fills the table of the contract with the functions of the class.
class SaveBackendsProvider {
  public:
    virtual ~SaveBackendsProvider() = default;

    SaveBackendsProvider(const SaveBackendsProvider&) = delete;
    SaveBackendsProvider& operator=(const SaveBackendsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SaveBackendsClient getClient() noexcept {
        return SaveBackendsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SaveBackendsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SaveBackendsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] SaveBackendsClient getInner() const noexcept {
        return SaveBackendsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, SaveBackendClient backend, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle backend) = 0;
    [[nodiscard]] virtual SaveBackendClient find(std::string_view name) = 0;

  protected:
    SaveBackendsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject backend, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SaveBackendsClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<SaveBackendClient>(backend, SaveBackendsClient::kName, "add", "backend");
            haylen::core::ContractArguments::requireOwner(owner, SaveBackendsClient::kName, "add", "owner");
            *result = static_cast<SaveBackendsProvider*>(self)->add(haylen::core::ContractValues::fromC(name), SaveBackendClient(backend), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle backend, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SaveBackendsClient::kName, "remove", {}}, [&] { static_cast<SaveBackendsProvider*>(self)->remove(backend); });
    }

    static HaylenResult findEntry(void* self, HaylenString name, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SaveBackendsClient::kName, "find", {}}, [&] { *result = static_cast<SaveBackendsProvider*>(self)->find(haylen::core::ContractValues::fromC(name)).getObject(); });
    }

    [[nodiscard]] static const HaylenStorageSaveBackendsTable& getTable() noexcept {
        static constexpr HaylenStorageSaveBackendsTable table{.add = &SaveBackendsProvider::addEntry, .remove = &SaveBackendsProvider::removeEntry, .find = &SaveBackendsProvider::findEntry};
        return table;
    }
};

} // namespace haylen::storage
