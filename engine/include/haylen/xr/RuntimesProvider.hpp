// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `1ed48ec582642473e91793c0c3cfdf290ccca25e3edc99a8453fcf029706dd4f`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/xr/RuntimeClient.hpp"
#include "haylen/xr/RuntimesClient.hpp"

namespace haylen::xr {

// The base of an implementation of `haylen.xr.Runtimes`, whose object fills the table of the contract with the functions of the class.
class RuntimesProvider {
  public:
    virtual ~RuntimesProvider() = default;

    RuntimesProvider(const RuntimesProvider&) = delete;
    RuntimesProvider& operator=(const RuntimesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] RuntimesClient getClient() noexcept {
        return RuntimesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static RuntimesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<RuntimesProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(RuntimeClient runtime, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle runtime) = 0;

  protected:
    RuntimesProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenObject runtime, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RuntimesClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<RuntimeClient>(runtime, RuntimesClient::kName, "add", "runtime");
            haylen::core::ContractArguments::requireOwner(owner, RuntimesClient::kName, "add", "owner");
            *result = static_cast<RuntimesProvider*>(self)->add(RuntimeClient(runtime), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle runtime, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RuntimesClient::kName, "remove", {}}, [&] { static_cast<RuntimesProvider*>(self)->remove(runtime); });
    }

    [[nodiscard]] static const HaylenXrRuntimesTable& getTable() noexcept {
        static constexpr HaylenXrRuntimesTable table{.add = &RuntimesProvider::addEntry, .remove = &RuntimesProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::xr
