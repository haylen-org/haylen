// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `5451d221403ea922925fa4b8ca17c9ad7c1b2463e4e1b4e54b203f9cae5e5e8b`.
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
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SocketsClient::kName, "getOpenSocketCount", {}}, [&]() noexcept { return static_cast<SocketsProvider*>(self)->getOpenSocketCount(); });
    }

    [[nodiscard]] static const HaylenNetSocketsTable& getTable() noexcept {
        static constexpr HaylenNetSocketsTable table{.getOpenSocketCount = &SocketsProvider::getOpenSocketCountEntry};
        return table;
    }
};

} // namespace haylen::net
