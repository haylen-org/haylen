// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `36f5e3e84fecb55c61bdb71de5fdbc28e05234305838135307dcc80d19e27541`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ErrorScreenClient.hpp"
#include "haylen/core/ErrorScreensClient.hpp"

namespace haylen::core {

// The base of an implementation of `haylen.core.ErrorScreens`, whose object fills the table of the contract with the functions of the class.
class ErrorScreensProvider {
  public:
    virtual ~ErrorScreensProvider() = default;

    ErrorScreensProvider(const ErrorScreensProvider&) = delete;
    ErrorScreensProvider& operator=(const ErrorScreensProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ErrorScreensClient getClient() noexcept {
        return ErrorScreensClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ErrorScreensProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ErrorScreensProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(ErrorScreenClient screen, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle screen) = 0;
    virtual void perform(ErrorScreensClient::Action action) = 0;

  protected:
    ErrorScreensProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenObject screen, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, ErrorScreensClient::kName, "add", {}}, [&] {
            core::ContractArguments::requireWhole<ErrorScreenClient>(screen, ErrorScreensClient::kName, "add", "screen");
            core::ContractArguments::requireOwner(owner, ErrorScreensClient::kName, "add", "owner");
            *result = static_cast<ErrorScreensProvider*>(self)->add(ErrorScreenClient(screen), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle screen, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, ErrorScreensClient::kName, "remove", {}}, [&] { static_cast<ErrorScreensProvider*>(self)->remove(screen); });
    }

    static HaylenResult performEntry(void* self, uint32_t action, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, ErrorScreensClient::kName, "perform", {}}, [&] { static_cast<ErrorScreensProvider*>(self)->perform(static_cast<ErrorScreensClient::Action>(action)); });
    }

    [[nodiscard]] static const HaylenCoreErrorScreensTable& getTable() noexcept {
        static constexpr HaylenCoreErrorScreensTable table{.add = &ErrorScreensProvider::addEntry, .remove = &ErrorScreensProvider::removeEntry, .perform = &ErrorScreensProvider::performEntry};
        return table;
    }
};

} // namespace haylen::core
