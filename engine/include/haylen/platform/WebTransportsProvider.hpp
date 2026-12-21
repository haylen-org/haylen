// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `f1654fe7283fcd0003a95bd6645ab4ae683772d2427feefe5a2453d284b4b218`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/WebTransportConnectionClient.hpp"
#include "haylen/platform/WebTransportsClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.WebTransports`, whose object fills the table of the contract with the functions of the class.
class WebTransportsProvider {
  public:
    virtual ~WebTransportsProvider() = default;

    WebTransportsProvider(const WebTransportsProvider&) = delete;
    WebTransportsProvider& operator=(const WebTransportsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] WebTransportsClient getClient() noexcept {
        return WebTransportsClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual WebTransportConnectionClient open(std::string_view url, std::span<const HaylenString> serverCertificateHashes, HaylenCallback events) = 0;

  protected:
    WebTransportsProvider() = default;

  private:
    static HaylenResult openEntry(void* self, HaylenString url, const HaylenString* serverCertificateHashes, size_t serverCertificateHashesCount, HaylenCallback events, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WebTransportsClient::kName, "open", {}}, [&] { *result = static_cast<WebTransportsProvider*>(self)->open(haylen::core::ContractValues::fromC(url), serverCertificateHashesCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(serverCertificateHashes, serverCertificateHashesCount), events).getObject(); });
    }

    [[nodiscard]] static const HaylenPlatformWebTransportsTable& getTable() noexcept {
        static constexpr HaylenPlatformWebTransportsTable table{.open = &WebTransportsProvider::openEntry};
        return table;
    }
};

} // namespace haylen::platform
