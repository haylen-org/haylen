// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `4389f38803acb6cc912ebf127180790fbe5d7578fc706f8839a94dcedab7ef6f`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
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

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void write(WebTransportConnectionClient::Stream stream, std::span<const std::byte> data) = 0;
    virtual void release() noexcept = 0;

  protected:
    WebTransportConnectionProvider() = default;

  private:
    static HaylenResult writeEntry(void* self, uint32_t stream, HaylenBytes data, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WebTransportConnectionClient::kName, "write", {}}, [&] { static_cast<WebTransportConnectionProvider*>(self)->write(static_cast<WebTransportConnectionClient::Stream>(stream), haylen::core::ContractValues::fromC(data)); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WebTransportConnectionClient::kName, "release", {}}, [&]() noexcept { static_cast<WebTransportConnectionProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenPlatformWebTransportConnectionTable& getTable() noexcept {
        static constexpr HaylenPlatformWebTransportConnectionTable table{.write = &WebTransportConnectionProvider::writeEntry, .release = &WebTransportConnectionProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::platform
