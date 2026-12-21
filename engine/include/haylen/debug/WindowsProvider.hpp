// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `349b32f093f8edd3cb5c6c7aa6762dc3649e0f95ab392178ca2c0a97a73504a4`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/debug/WindowClient.hpp"
#include "haylen/debug/WindowsClient.hpp"

namespace haylen::debug {

// The base of an implementation of `haylen.debug.Windows`, whose object fills the table of the contract with the functions of the class.
class WindowsProvider {
  public:
    virtual ~WindowsProvider() = default;

    WindowsProvider(const WindowsProvider&) = delete;
    WindowsProvider& operator=(const WindowsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] WindowsClient getClient() noexcept {
        return WindowsClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle add(WindowClient window, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle window) = 0;

  protected:
    WindowsProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenObject window, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WindowsClient::kName, "add", {}}, [&] { *result = static_cast<WindowsProvider*>(self)->add(WindowClient(window), owner); });
    }

    static HaylenResult removeEntry(void* self, HaylenHandle window, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WindowsClient::kName, "remove", {}}, [&] { static_cast<WindowsProvider*>(self)->remove(window); });
    }

    [[nodiscard]] static const HaylenDebugWindowsTable& getTable() noexcept {
        static constexpr HaylenDebugWindowsTable table{.add = &WindowsProvider::addEntry, .remove = &WindowsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::debug
