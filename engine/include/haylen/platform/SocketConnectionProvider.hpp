// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `279ef0f0b38756236f9ef39047f05cb9fc954abccefa1f400c16647be8098374`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/SocketConnectionClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.SocketConnection`, whose object fills the table of the contract with the functions of the class.
class SocketConnectionProvider {
  public:
    virtual ~SocketConnectionProvider() = default;

    SocketConnectionProvider(const SocketConnectionProvider&) = delete;
    SocketConnectionProvider& operator=(const SocketConnectionProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SocketConnectionClient getClient() noexcept {
        return SocketConnectionClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SocketConnectionProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SocketConnectionProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void send(std::span<const std::byte> data) = 0;
    virtual void shutdownSend() = 0;
    virtual void close() noexcept = 0;
    [[nodiscard]] virtual std::uint64_t getBufferedAmount() noexcept = 0;
    virtual void release() noexcept = 0;

  protected:
    SocketConnectionProvider() = default;

  private:
    static HaylenResult sendEntry(void* self, HaylenBytes data, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SocketConnectionClient::kName, "send", {}}, [&] { static_cast<SocketConnectionProvider*>(self)->send(haylen::core::ContractValues::fromC(data)); });
    }

    static HaylenResult shutdownSendEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SocketConnectionClient::kName, "shutdownSend", {}}, [&] { static_cast<SocketConnectionProvider*>(self)->shutdownSend(); });
    }

    static void closeEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SocketConnectionClient::kName, "close", {}}, [&]() noexcept { static_cast<SocketConnectionProvider*>(self)->close(); });
    }

    static uint64_t getBufferedAmountEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SocketConnectionClient::kName, "getBufferedAmount", {}}, [&]() noexcept { return static_cast<SocketConnectionProvider*>(self)->getBufferedAmount(); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SocketConnectionClient::kName, "release", {}}, [&]() noexcept { static_cast<SocketConnectionProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenPlatformSocketConnectionTable& getTable() noexcept {
        static constexpr HaylenPlatformSocketConnectionTable table{.send = &SocketConnectionProvider::sendEntry, .shutdownSend = &SocketConnectionProvider::shutdownSendEntry, .close = &SocketConnectionProvider::closeEntry, .getBufferedAmount = &SocketConnectionProvider::getBufferedAmountEntry, .release = &SocketConnectionProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::platform
