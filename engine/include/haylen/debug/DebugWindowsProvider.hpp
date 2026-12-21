// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `883081854e75ef5af93c77d838e0ba44e8eb68037fa5c97a0f68a72a9b15698a`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/debug/DebugWindowClient.hpp"
#include "haylen/debug/DebugWindowsClient.hpp"

namespace haylen::debug {

// The base of an implementation of `haylen.debug.DebugWindows`, whose object fills the table of the contract with the functions of the class.
class DebugWindowsProvider {
  public:
    virtual ~DebugWindowsProvider() = default;

    DebugWindowsProvider(const DebugWindowsProvider&) = delete;
    DebugWindowsProvider& operator=(const DebugWindowsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] DebugWindowsClient getClient() noexcept {
        return DebugWindowsClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle add(DebugWindowClient window, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle window) = 0;

  protected:
    DebugWindowsProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenObject window, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, DebugWindowsClient::kName, "add", {}}, [&] { *result = static_cast<DebugWindowsProvider*>(self)->add(DebugWindowClient(window), owner); });
    }

    static HaylenResult removeEntry(void* self, HaylenHandle window, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, DebugWindowsClient::kName, "remove", {}}, [&] { static_cast<DebugWindowsProvider*>(self)->remove(window); });
    }

    [[nodiscard]] static const HaylenDebugDebugWindowsTable& getTable() noexcept {
        static constexpr HaylenDebugDebugWindowsTable table{.add = &DebugWindowsProvider::addEntry, .remove = &DebugWindowsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::debug
