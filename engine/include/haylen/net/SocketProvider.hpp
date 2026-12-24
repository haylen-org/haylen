// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `187193cf17b764f1dcea71803633a15ae69fb5e221caaeb44c6a10d4f58d2845`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/net/SocketClient.hpp"

namespace haylen::net {

// The base of an implementation of `haylen.net.Socket`, whose object fills the table of the contract with the functions of the class.
class SocketProvider {
  public:
    virtual ~SocketProvider() = default;

    SocketProvider(const SocketProvider&) = delete;
    SocketProvider& operator=(const SocketProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SocketClient getClient() noexcept {
        return SocketClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SocketProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SocketProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual SocketClient::State getState() noexcept = 0;
    virtual void send(std::span<const std::byte> data) = 0;
    virtual void shutdownSend() = 0;
    [[nodiscard]] virtual std::uint64_t getBufferedAmount() noexcept = 0;
    virtual void close() noexcept = 0;
    virtual void release() noexcept = 0;

  protected:
    SocketProvider() = default;

  private:
    static uint32_t getStateEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SocketClient::kName, "getState", {}}, [&]() noexcept { return static_cast<std::uint32_t>(static_cast<SocketProvider*>(self)->getState()); });
    }

    static HaylenResult sendEntry(void* self, HaylenBytes data, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SocketClient::kName, "send", {}}, [&] { static_cast<SocketProvider*>(self)->send(haylen::core::ContractValues::fromC(data)); });
    }

    static HaylenResult shutdownSendEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SocketClient::kName, "shutdownSend", {}}, [&] { static_cast<SocketProvider*>(self)->shutdownSend(); });
    }

    static uint64_t getBufferedAmountEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SocketClient::kName, "getBufferedAmount", {}}, [&]() noexcept { return static_cast<SocketProvider*>(self)->getBufferedAmount(); });
    }

    static void closeEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SocketClient::kName, "close", {}}, [&]() noexcept { static_cast<SocketProvider*>(self)->close(); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SocketClient::kName, "release", {}}, [&]() noexcept { static_cast<SocketProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenNetSocketTable& getTable() noexcept {
        static constexpr HaylenNetSocketTable table{.getState = &SocketProvider::getStateEntry, .send = &SocketProvider::sendEntry, .shutdownSend = &SocketProvider::shutdownSendEntry, .getBufferedAmount = &SocketProvider::getBufferedAmountEntry, .close = &SocketProvider::closeEntry, .release = &SocketProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::net
