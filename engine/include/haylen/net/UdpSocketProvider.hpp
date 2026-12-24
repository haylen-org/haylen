// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `9f087889f35c6c240430dfba6048126d119b8fb5f4e3a72b3b5293c9057e5309`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/net/UdpSocketClient.hpp"

namespace haylen::net {

// The base of an implementation of `haylen.net.UdpSocket`, whose object fills the table of the contract with the functions of the class.
class UdpSocketProvider {
  public:
    virtual ~UdpSocketProvider() = default;

    UdpSocketProvider(const UdpSocketProvider&) = delete;
    UdpSocketProvider& operator=(const UdpSocketProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] UdpSocketClient getClient() noexcept {
        return UdpSocketClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static UdpSocketProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<UdpSocketProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual UdpSocketClient::State getState() noexcept = 0;
    [[nodiscard]] virtual std::uint32_t getPort() noexcept = 0;
    virtual void send(std::string_view host, std::uint32_t port, std::span<const std::byte> data) = 0;
    [[nodiscard]] virtual std::uint64_t getBufferedAmount() noexcept = 0;
    virtual void close() noexcept = 0;
    virtual void release() noexcept = 0;

  protected:
    UdpSocketProvider() = default;

  private:
    static uint32_t getStateEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, UdpSocketClient::kName, "getState", {}}, [&]() noexcept { return static_cast<std::uint32_t>(static_cast<UdpSocketProvider*>(self)->getState()); });
    }

    static uint32_t getPortEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, UdpSocketClient::kName, "getPort", {}}, [&]() noexcept { return static_cast<UdpSocketProvider*>(self)->getPort(); });
    }

    static HaylenResult sendEntry(void* self, HaylenString host, uint32_t port, HaylenBytes data, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, UdpSocketClient::kName, "send", {}}, [&] { static_cast<UdpSocketProvider*>(self)->send(haylen::core::ContractValues::fromC(host), port, haylen::core::ContractValues::fromC(data)); });
    }

    static uint64_t getBufferedAmountEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, UdpSocketClient::kName, "getBufferedAmount", {}}, [&]() noexcept { return static_cast<UdpSocketProvider*>(self)->getBufferedAmount(); });
    }

    static void closeEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, UdpSocketClient::kName, "close", {}}, [&]() noexcept { static_cast<UdpSocketProvider*>(self)->close(); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, UdpSocketClient::kName, "release", {}}, [&]() noexcept { static_cast<UdpSocketProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenNetUdpSocketTable& getTable() noexcept {
        static constexpr HaylenNetUdpSocketTable table{.getState = &UdpSocketProvider::getStateEntry, .getPort = &UdpSocketProvider::getPortEntry, .send = &UdpSocketProvider::sendEntry, .getBufferedAmount = &UdpSocketProvider::getBufferedAmountEntry, .close = &UdpSocketProvider::closeEntry, .release = &UdpSocketProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::net
