// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `727577d92308c66ef14ed5790dc0bee13681f85ff0a84555caabbd4039c862b9`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/net/PeerClient.hpp"

namespace haylen::net {

// The base of an implementation of `haylen.net.Peer`, whose object fills the table of the contract with the functions of the class.
class PeerProvider {
  public:
    virtual ~PeerProvider() = default;

    PeerProvider(const PeerProvider&) = delete;
    PeerProvider& operator=(const PeerProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] PeerClient getClient() noexcept {
        return PeerClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static PeerProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<PeerProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::uint32_t getLocalPlayer() noexcept = 0;
    [[nodiscard]] virtual PeerClient::Role getRole() noexcept = 0;
    [[nodiscard]] virtual std::uint64_t getMaxMessageSize(PeerClient::Channel channel) noexcept = 0;
    virtual void send(std::uint32_t player, PeerClient::Channel channel, std::span<const std::byte> data) = 0;
    virtual void receive(HaylenSink events) noexcept = 0;
    [[nodiscard]] virtual PeerClient::Stats getStats(std::uint32_t player) = 0;
    virtual void disconnect(std::uint32_t player) = 0;
    virtual void release() noexcept = 0;

  protected:
    PeerProvider() = default;

  private:
    static uint32_t getLocalPlayerEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, PeerClient::kName, "getLocalPlayer", {}}, [&]() noexcept { return static_cast<PeerProvider*>(self)->getLocalPlayer(); });
    }

    static uint32_t getRoleEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, PeerClient::kName, "getRole", {}}, [&]() noexcept { return static_cast<std::uint32_t>(static_cast<PeerProvider*>(self)->getRole()); });
    }

    static uint64_t getMaxMessageSizeEntry(void* self, uint32_t channel) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, PeerClient::kName, "getMaxMessageSize", {}}, [&]() noexcept { return static_cast<PeerProvider*>(self)->getMaxMessageSize(static_cast<PeerClient::Channel>(channel)); });
    }

    static HaylenResult sendEntry(void* self, uint32_t player, uint32_t channel, HaylenBytes data, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PeerClient::kName, "send", {}}, [&] { static_cast<PeerProvider*>(self)->send(player, static_cast<PeerClient::Channel>(channel), haylen::core::ContractValues::fromC(data)); });
    }

    static void receiveEntry(void* self, HaylenSink events) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, PeerClient::kName, "receive", {}}, [&]() noexcept { static_cast<PeerProvider*>(self)->receive(events); });
    }

    static HaylenResult getStatsEntry(void* self, uint32_t player, HaylenNetPeerStats* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PeerClient::kName, "getStats", {}}, [&] { *result = PeerClient::Stats::toC(static_cast<PeerProvider*>(self)->getStats(player)); });
    }

    static HaylenResult disconnectEntry(void* self, uint32_t player, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PeerClient::kName, "disconnect", {}}, [&] { static_cast<PeerProvider*>(self)->disconnect(player); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, PeerClient::kName, "release", {}}, [&]() noexcept { static_cast<PeerProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenNetPeerTable& getTable() noexcept {
        static constexpr HaylenNetPeerTable table{.getLocalPlayer = &PeerProvider::getLocalPlayerEntry, .getRole = &PeerProvider::getRoleEntry, .getMaxMessageSize = &PeerProvider::getMaxMessageSizeEntry, .send = &PeerProvider::sendEntry, .receive = &PeerProvider::receiveEntry, .getStats = &PeerProvider::getStatsEntry, .disconnect = &PeerProvider::disconnectEntry, .release = &PeerProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::net
