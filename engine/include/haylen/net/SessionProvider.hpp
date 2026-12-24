// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `725e8b05f46f95db42d7a4e086f949341fe85d0ad2d2a6230a7cbe81ba8f7549`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/net/PeerClient.hpp"
#include "haylen/net/SessionClient.hpp"

namespace haylen::net {

// The base of an implementation of `haylen.net.Session`, whose object fills the table of the contract with the functions of the class.
class SessionProvider {
  public:
    virtual ~SessionProvider() = default;

    SessionProvider(const SessionProvider&) = delete;
    SessionProvider& operator=(const SessionProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SessionClient getClient() noexcept {
        return SessionClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SessionProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SessionProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual PeerClient addPeer() = 0;
    [[nodiscard]] virtual std::uint32_t getPort() noexcept = 0;
    [[nodiscard]] virtual std::string_view getCertificateHash() noexcept = 0;
    [[nodiscard]] virtual std::span<const std::byte> getTokenData(std::uint32_t player) = 0;
    virtual void connect(std::uint32_t player) = 0;
    virtual void signal(std::uint32_t player, std::string_view text) = 0;
    virtual void receive(HaylenSink events) noexcept = 0;
    virtual void release() noexcept = 0;

  protected:
    SessionProvider() = default;

  private:
    static HaylenResult addPeerEntry(void* self, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "addPeer", {}}, [&] { *result = static_cast<SessionProvider*>(self)->addPeer().getObject(); });
    }

    static uint32_t getPortEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getPort", {}}, [&]() noexcept { return static_cast<SessionProvider*>(self)->getPort(); });
    }

    static HaylenString getCertificateHashEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getCertificateHash", {}}, [&]() noexcept { return haylen::core::ContractValues::toC(static_cast<SessionProvider*>(self)->getCertificateHash()); });
    }

    static HaylenResult getTokenDataEntry(void* self, uint32_t player, HaylenBytes* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getTokenData", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<SessionProvider*>(self)->getTokenData(player)); });
    }

    static HaylenResult connectEntry(void* self, uint32_t player, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "connect", {}}, [&] { static_cast<SessionProvider*>(self)->connect(player); });
    }

    static HaylenResult signalEntry(void* self, uint32_t player, HaylenString text, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "signal", {}}, [&] { static_cast<SessionProvider*>(self)->signal(player, haylen::core::ContractValues::fromC(text)); });
    }

    static void receiveEntry(void* self, HaylenSink events) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "receive", {}}, [&]() noexcept { static_cast<SessionProvider*>(self)->receive(events); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "release", {}}, [&]() noexcept { static_cast<SessionProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenNetSessionTable& getTable() noexcept {
        static constexpr HaylenNetSessionTable table{.addPeer = &SessionProvider::addPeerEntry, .getPort = &SessionProvider::getPortEntry, .getCertificateHash = &SessionProvider::getCertificateHashEntry, .getTokenData = &SessionProvider::getTokenDataEntry, .connect = &SessionProvider::connectEntry, .signal = &SessionProvider::signalEntry, .receive = &SessionProvider::receiveEntry, .release = &SessionProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::net
