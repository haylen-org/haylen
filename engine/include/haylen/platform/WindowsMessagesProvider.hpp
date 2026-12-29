// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `00c7a76ef757231550ab3b51d55c7d318394c01450b2f458c3e93641e8f05f60`.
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

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] WindowsMessagesClient getInner() const noexcept {
        return WindowsMessagesClient(inner);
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
    HaylenObject inner{};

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
