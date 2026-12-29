// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `2b75b8afa7273d5a127f18a302450d57efe43c4f912a7a7f900911f184a64fc5`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/net/LobbyConnectionClient.hpp"

namespace haylen::net {

// The base of an implementation of `haylen.net.LobbyConnection`, whose object fills the table of the contract with the functions of the class.
class LobbyConnectionProvider {
  public:
    virtual ~LobbyConnectionProvider() = default;

    LobbyConnectionProvider(const LobbyConnectionProvider&) = delete;
    LobbyConnectionProvider& operator=(const LobbyConnectionProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] LobbyConnectionClient getClient() noexcept {
        return LobbyConnectionClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static LobbyConnectionProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<LobbyConnectionProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual LobbyConnectionClient::State getState() noexcept = 0;
    [[nodiscard]] virtual LobbyConnectionClient::Failure getFailure() noexcept = 0;
    virtual void release() noexcept = 0;

  protected:
    LobbyConnectionProvider() = default;

  private:
    static uint32_t getStateEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, LobbyConnectionClient::kName, "getState", {}}, [&]() noexcept { return static_cast<std::uint32_t>(static_cast<LobbyConnectionProvider*>(self)->getState()); });
    }

    static void getFailureEntry(void* self, HaylenNetLobbyConnectionFailure* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, LobbyConnectionClient::kName, "getFailure", {}}, [&]() noexcept { *result = LobbyConnectionClient::Failure::toC(static_cast<LobbyConnectionProvider*>(self)->getFailure()); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, LobbyConnectionClient::kName, "release", {}}, [&]() noexcept { static_cast<LobbyConnectionProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenNetLobbyConnectionTable& getTable() noexcept {
        static constexpr HaylenNetLobbyConnectionTable table{.getState = &LobbyConnectionProvider::getStateEntry, .getFailure = &LobbyConnectionProvider::getFailureEntry, .release = &LobbyConnectionProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::net
