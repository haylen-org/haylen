// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `329e25a1799bb4412bbf83c29b9285ab57c446afa88d8442bcd1cadbcbc4e1b4`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/net/SocketsClient.hpp"

namespace haylen::net {

// The base of an implementation of `haylen.net.Sockets`, whose object fills the table of the contract with the functions of the class.
class SocketsProvider {
  public:
    virtual ~SocketsProvider() = default;

    SocketsProvider(const SocketsProvider&) = delete;
    SocketsProvider& operator=(const SocketsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SocketsClient getClient() noexcept {
        return SocketsClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::uint64_t getOpenSocketCount() noexcept = 0;

  protected:
    SocketsProvider() = default;

  private:
    static uint64_t getOpenSocketCountEntry(void* self) noexcept {
        return core::ContractGuard::call({core::ContractChecks::Thread::Frame, SocketsClient::kName, "getOpenSocketCount", {}}, [&]() noexcept { return static_cast<SocketsProvider*>(self)->getOpenSocketCount(); });
    }

    [[nodiscard]] static const HaylenNetSocketsTable& getTable() noexcept {
        static constexpr HaylenNetSocketsTable table{.getOpenSocketCount = &SocketsProvider::getOpenSocketCountEntry};
        return table;
    }
};

} // namespace haylen::net
