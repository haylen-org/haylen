// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `0ea4960f75b7d655ffff0384eba5248b60b58c59c93461c7eb9e3fb1556ba875`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/SocketConnectionClient.hpp"
#include "haylen/platform/SocketsClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.Sockets`, whose object fills the table of the contract with the functions of the class.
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

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SocketsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SocketsProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual SocketConnectionClient connect(std::string_view host, std::int32_t port, const SocketsClient::Options& options, HaylenCallback events) = 0;

  protected:
    SocketsProvider() = default;

  private:
    static HaylenResult connectEntry(void* self, HaylenString host, int32_t port, const HaylenPlatformSocketsOptions* options, HaylenCallback events, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SocketsClient::kName, "connect", {{options == nullptr ? nullptr : &options->header, HAYLEN_PLATFORM_SOCKETS_OPTIONS_TYPE, "haylen.platform.Sockets.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<SocketsProvider*>(self)->getKnownChains(), SocketsClient::kName, "connect");
            *result = static_cast<SocketsProvider*>(self)->connect(haylen::core::ContractValues::fromC(host), port, SocketsClient::Options::fromC(*options), events).getObject();
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenPlatformSocketsTable& getTable() noexcept {
        static constexpr HaylenPlatformSocketsTable table{.connect = &SocketsProvider::connectEntry};
        return table;
    }
};

} // namespace haylen::platform
