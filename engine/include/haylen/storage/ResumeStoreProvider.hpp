// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `f9702ed9c91ea9db78211a09840f58f329bbfe3d9e9de074784f7a95c5857a52`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/storage/ResumeStoreClient.hpp"

namespace haylen::storage {

// The base of an implementation of `haylen.storage.ResumeStore`, whose object fills the table of the contract with the functions of the class.
class ResumeStoreProvider {
  public:
    virtual ~ResumeStoreProvider() = default;

    ResumeStoreProvider(const ResumeStoreProvider&) = delete;
    ResumeStoreProvider& operator=(const ResumeStoreProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ResumeStoreClient getClient() noexcept {
        return ResumeStoreClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ResumeStoreProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ResumeStoreProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] ResumeStoreClient getInner() const noexcept {
        return ResumeStoreClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void keep(std::string_view section, std::string_view value) = 0;
    [[nodiscard]] virtual ResumeStoreClient::Restored getRestored(std::string_view section) = 0;

  protected:
    ResumeStoreProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult keepEntry(void* self, HaylenString section, HaylenString value, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ResumeStoreClient::kName, "keep", {}}, [&] { static_cast<ResumeStoreProvider*>(self)->keep(haylen::core::ContractValues::fromC(section), haylen::core::ContractValues::fromC(value)); });
    }

    static HaylenResult getRestoredEntry(void* self, HaylenString section, HaylenStorageResumeStoreRestored* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ResumeStoreClient::kName, "getRestored", {}}, [&] { *result = ResumeStoreClient::Restored::toC(static_cast<ResumeStoreProvider*>(self)->getRestored(haylen::core::ContractValues::fromC(section))); });
    }

    [[nodiscard]] static const HaylenStorageResumeStoreTable& getTable() noexcept {
        static constexpr HaylenStorageResumeStoreTable table{.keep = &ResumeStoreProvider::keepEntry, .getRestored = &ResumeStoreProvider::getRestoredEntry};
        return table;
    }
};

} // namespace haylen::storage
