// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `613e2979432e61c6bf080647927841143a4c365a8a24d3b5a337476f7b0e6265`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/DebugChannelClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.DebugChannel`, whose object fills the table of the contract with the functions of the class.
class DebugChannelProvider {
  public:
    virtual ~DebugChannelProvider() = default;

    DebugChannelProvider(const DebugChannelProvider&) = delete;
    DebugChannelProvider& operator=(const DebugChannelProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] DebugChannelClient getClient() noexcept {
        return DebugChannelClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static DebugChannelProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<DebugChannelProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void send(std::string_view message) = 0;
    [[nodiscard]] virtual bool canHalt() noexcept = 0;
    [[nodiscard]] virtual bool pumpHalted() = 0;

  protected:
    DebugChannelProvider() = default;

  private:
    static HaylenResult sendEntry(void* self, HaylenString message, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DebugChannelClient::kName, "send", {}}, [&] { static_cast<DebugChannelProvider*>(self)->send(haylen::core::ContractValues::fromC(message)); });
    }

    static bool canHaltEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DebugChannelClient::kName, "canHalt", {}}, [&]() noexcept { return static_cast<DebugChannelProvider*>(self)->canHalt(); });
    }

    static HaylenResult pumpHaltedEntry(void* self, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DebugChannelClient::kName, "pumpHalted", {}}, [&] { *result = static_cast<DebugChannelProvider*>(self)->pumpHalted(); });
    }

    [[nodiscard]] static const HaylenPlatformDebugChannelTable& getTable() noexcept {
        static constexpr HaylenPlatformDebugChannelTable table{.send = &DebugChannelProvider::sendEntry, .canHalt = &DebugChannelProvider::canHaltEntry, .pumpHalted = &DebugChannelProvider::pumpHaltedEntry};
        return table;
    }
};

} // namespace haylen::platform
