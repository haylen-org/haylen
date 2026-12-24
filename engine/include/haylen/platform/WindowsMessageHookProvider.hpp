// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `41e2bbe3120f86f34eca9165269d5d3b0b54ac2fb1d087c1914114c240292a2f`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/WindowsMessageHookClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.WindowsMessageHook`, whose object fills the table of the contract with the functions of the class.
class WindowsMessageHookProvider {
  public:
    virtual ~WindowsMessageHookProvider() = default;

    WindowsMessageHookProvider(const WindowsMessageHookProvider&) = delete;
    WindowsMessageHookProvider& operator=(const WindowsMessageHookProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] WindowsMessageHookClient getClient() noexcept {
        return WindowsMessageHookClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static WindowsMessageHookProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<WindowsMessageHookProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual bool message(const WindowsMessageHookClient::Message& message) = 0;

  protected:
    WindowsMessageHookProvider() = default;

  private:
    static HaylenResult messageEntry(void* self, const HaylenPlatformWindowsMessageHookMessage* message, bool* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WindowsMessageHookClient::kName, "message", {{message == nullptr ? nullptr : &message->header, HAYLEN_PLATFORM_WINDOWS_MESSAGE_HOOK_MESSAGE_TYPE, "haylen.platform.WindowsMessageHook.Message"}}}, [&] {
            haylen::core::ContractChain::requireKnown(message->header.next, static_cast<WindowsMessageHookProvider*>(self)->getKnownChains(), WindowsMessageHookClient::kName, "message");
            *result = static_cast<WindowsMessageHookProvider*>(self)->message(WindowsMessageHookClient::Message::fromC(*message));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenPlatformWindowsMessageHookTable& getTable() noexcept {
        static constexpr HaylenPlatformWindowsMessageHookTable table{.message = &WindowsMessageHookProvider::messageEntry};
        return table;
    }
};

} // namespace haylen::platform
