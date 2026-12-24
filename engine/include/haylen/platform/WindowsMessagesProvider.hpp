// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `118c0e4a4bed244d000455c70e7ca8bc542f93b40179d975896ad4017d436575`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/WindowsMessageHookClient.hpp"
#include "haylen/platform/WindowsMessagesClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.WindowsMessages`, whose object fills the table of the contract with the functions of the class.
class WindowsMessagesProvider {
  public:
    virtual ~WindowsMessagesProvider() = default;

    WindowsMessagesProvider(const WindowsMessagesProvider&) = delete;
    WindowsMessagesProvider& operator=(const WindowsMessagesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] WindowsMessagesClient getClient() noexcept {
        return WindowsMessagesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static WindowsMessagesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<WindowsMessagesProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(WindowsMessageHookClient hook, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle hook) = 0;

  protected:
    WindowsMessagesProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenObject hook, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WindowsMessagesClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<WindowsMessageHookClient>(hook, WindowsMessagesClient::kName, "add", "hook");
            haylen::core::ContractArguments::requireOwner(owner, WindowsMessagesClient::kName, "add", "owner");
            *result = static_cast<WindowsMessagesProvider*>(self)->add(WindowsMessageHookClient(hook), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle hook, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WindowsMessagesClient::kName, "remove", {}}, [&] { static_cast<WindowsMessagesProvider*>(self)->remove(hook); });
    }

    [[nodiscard]] static const HaylenPlatformWindowsMessagesTable& getTable() noexcept {
        static constexpr HaylenPlatformWindowsMessagesTable table{.add = &WindowsMessagesProvider::addEntry, .remove = &WindowsMessagesProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::platform
