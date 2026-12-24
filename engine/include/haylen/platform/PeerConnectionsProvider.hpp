// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `644a127c5013ce1b8117a00f67d77a9de0ec23c1138f098405a153574c24eb16`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/PeerConnectionClient.hpp"
#include "haylen/platform/PeerConnectionsClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.PeerConnections`, whose object fills the table of the contract with the functions of the class.
class PeerConnectionsProvider {
  public:
    virtual ~PeerConnectionsProvider() = default;

    PeerConnectionsProvider(const PeerConnectionsProvider&) = delete;
    PeerConnectionsProvider& operator=(const PeerConnectionsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] PeerConnectionsClient getClient() noexcept {
        return PeerConnectionsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static PeerConnectionsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<PeerConnectionsProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual PeerConnectionClient open(std::string_view configuration, HaylenCallback events) = 0;

  protected:
    PeerConnectionsProvider() = default;

  private:
    static HaylenResult openEntry(void* self, HaylenString configuration, HaylenCallback events, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PeerConnectionsClient::kName, "open", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(events);
        }, [&](auto& handed) {
            handed.pass();
            *result = static_cast<PeerConnectionsProvider*>(self)->open(haylen::core::ContractValues::fromC(configuration), events).getObject();
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenPlatformPeerConnectionsTable& getTable() noexcept {
        static constexpr HaylenPlatformPeerConnectionsTable table{.open = &PeerConnectionsProvider::openEntry};
        return table;
    }
};

} // namespace haylen::platform
