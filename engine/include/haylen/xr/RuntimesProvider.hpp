// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `389d2b05279b33a3d41b36114bf76049db1fa14ac616c7311474b7c881dff1eb`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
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

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle add(RuntimeClient runtime, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle runtime) = 0;

  protected:
    RuntimesProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenObject runtime, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RuntimesClient::kName, "add", {}}, [&] { *result = static_cast<RuntimesProvider*>(self)->add(RuntimeClient(runtime), owner); });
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
