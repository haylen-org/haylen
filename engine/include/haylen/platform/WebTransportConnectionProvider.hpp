// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `3fb3a8703e973aba2eaf1f3e779f0ed02762a90176768f285cedaa1d467b2892`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/WebTransportConnectionClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.WebTransportConnection`, whose object fills the table of the contract with the functions of the class.
class WebTransportConnectionProvider {
  public:
    virtual ~WebTransportConnectionProvider() = default;

    WebTransportConnectionProvider(const WebTransportConnectionProvider&) = delete;
    WebTransportConnectionProvider& operator=(const WebTransportConnectionProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] WebTransportConnectionClient getClient() noexcept {
        return WebTransportConnectionClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static WebTransportConnectionProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<WebTransportConnectionProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::int64_t openStream(const WebTransportConnectionClient::StreamOptions& options) = 0;
    virtual void write(std::int64_t stream, std::span<const std::byte> data) = 0;
    virtual void finishStream(std::int64_t stream) = 0;
    virtual void resetStream(std::int64_t stream, std::uint32_t errorCode) = 0;
    virtual void sendDatagram(std::span<const std::byte> data) = 0;
    [[nodiscard]] virtual std::uint64_t getBufferedAmount() noexcept = 0;
    virtual void close(std::uint32_t errorCode, std::string_view reason) noexcept = 0;
    virtual void release() noexcept = 0;

  protected:
    WebTransportConnectionProvider() = default;

  private:
    static HaylenResult openStreamEntry(void* self, const HaylenPlatformWebTransportConnectionStreamOptions* options, int64_t* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WebTransportConnectionClient::kName, "openStream", {{options == nullptr ? nullptr : &options->header, HAYLEN_PLATFORM_WEB_TRANSPORT_CONNECTION_STREAM_OPTIONS_TYPE, "haylen.platform.WebTransportConnection.StreamOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<WebTransportConnectionProvider*>(self)->getKnownChains(), WebTransportConnectionClient::kName, "openStream");
            *result = static_cast<WebTransportConnectionProvider*>(self)->openStream(WebTransportConnectionClient::StreamOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult writeEntry(void* self, int64_t stream, HaylenBytes data, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WebTransportConnectionClient::kName, "write", {}}, [&] { static_cast<WebTransportConnectionProvider*>(self)->write(stream, haylen::core::ContractValues::fromC(data)); });
    }

    static HaylenResult finishStreamEntry(void* self, int64_t stream, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WebTransportConnectionClient::kName, "finishStream", {}}, [&] { static_cast<WebTransportConnectionProvider*>(self)->finishStream(stream); });
    }

    static HaylenResult resetStreamEntry(void* self, int64_t stream, uint32_t errorCode, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WebTransportConnectionClient::kName, "resetStream", {}}, [&] { static_cast<WebTransportConnectionProvider*>(self)->resetStream(stream, errorCode); });
    }

    static HaylenResult sendDatagramEntry(void* self, HaylenBytes data, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WebTransportConnectionClient::kName, "sendDatagram", {}}, [&] { static_cast<WebTransportConnectionProvider*>(self)->sendDatagram(haylen::core::ContractValues::fromC(data)); });
    }

    static uint64_t getBufferedAmountEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WebTransportConnectionClient::kName, "getBufferedAmount", {}}, [&]() noexcept { return static_cast<WebTransportConnectionProvider*>(self)->getBufferedAmount(); });
    }

    static void closeEntry(void* self, uint32_t errorCode, HaylenString reason) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WebTransportConnectionClient::kName, "close", {}}, [&]() noexcept { static_cast<WebTransportConnectionProvider*>(self)->close(errorCode, haylen::core::ContractValues::fromC(reason)); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WebTransportConnectionClient::kName, "release", {}}, [&]() noexcept { static_cast<WebTransportConnectionProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenPlatformWebTransportConnectionTable& getTable() noexcept {
        static constexpr HaylenPlatformWebTransportConnectionTable table{.openStream = &WebTransportConnectionProvider::openStreamEntry, .write = &WebTransportConnectionProvider::writeEntry, .finishStream = &WebTransportConnectionProvider::finishStreamEntry, .resetStream = &WebTransportConnectionProvider::resetStreamEntry, .sendDatagram = &WebTransportConnectionProvider::sendDatagramEntry, .getBufferedAmount = &WebTransportConnectionProvider::getBufferedAmountEntry, .close = &WebTransportConnectionProvider::closeEntry, .release = &WebTransportConnectionProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::platform
