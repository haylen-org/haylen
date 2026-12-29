// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `57cb11ec4cabee8238730cf3436b71d518b369b12ce0765847d909f64b51fe4c`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/net/LobbiesClient.hpp"
#include "haylen/net/LobbyConnectionClient.hpp"
#include "haylen/net/LobbyServerClient.hpp"
#include "haylen/net/PeerClient.hpp"

namespace haylen::net {

// The base of an implementation of `haylen.net.Lobbies`, whose object fills the table of the contract with the functions of the class.
class LobbiesProvider {
  public:
    virtual ~LobbiesProvider() = default;

    LobbiesProvider(const LobbiesProvider&) = delete;
    LobbiesProvider& operator=(const LobbiesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] LobbiesClient getClient() noexcept {
        return LobbiesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static LobbiesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<LobbiesProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] LobbiesClient getInner() const noexcept {
        return LobbiesClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    [[nodiscard]] virtual LobbyConnectionClient connect(std::string_view name, PeerClient peer, const LobbiesClient::ConnectOptions& options) = 0;
    [[nodiscard]] virtual LobbyServerClient openServer(const LobbiesClient::ServerOptions& options) = 0;

  protected:
    LobbiesProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult connectEntry(void* self, HaylenString name, HaylenObject peer, const HaylenNetLobbiesConnectOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LobbiesClient::kName, "connect", {{options == nullptr ? nullptr : &options->header, HAYLEN_NET_LOBBIES_CONNECT_OPTIONS_TYPE, "haylen.net.Lobbies.ConnectOptions"}}}, [&]() noexcept {
            haylen::core::ContractArguments::release<PeerClient>(peer);
            if (options != nullptr && options->header.type == HAYLEN_NET_LOBBIES_CONNECT_OPTIONS_TYPE) {
                static_cast<LobbiesProvider*>(self)->releaseChain(options->header.next);
            }
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<LobbiesProvider*>(self)->getKnownChains(), LobbiesClient::kName, "connect");
            haylen::core::ContractArguments::requireWhole<PeerClient>(peer, LobbiesClient::kName, "connect", "peer");
            const auto optionsValue = LobbiesClient::ConnectOptions::fromC(*options);
            handed.pass();
            *result = static_cast<LobbiesProvider*>(self)->connect(haylen::core::ContractValues::fromC(name), PeerClient(peer), optionsValue).getObject();
        });
        // clang-format on
    }

    static HaylenResult openServerEntry(void* self, const HaylenNetLobbiesServerOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LobbiesClient::kName, "openServer", {{options == nullptr ? nullptr : &options->header, HAYLEN_NET_LOBBIES_SERVER_OPTIONS_TYPE, "haylen.net.Lobbies.ServerOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<LobbiesProvider*>(self)->getKnownChains(), LobbiesClient::kName, "openServer");
            *result = static_cast<LobbiesProvider*>(self)->openServer(LobbiesClient::ServerOptions::fromC(*options)).getObject();
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenNetLobbiesTable& getTable() noexcept {
        static constexpr HaylenNetLobbiesTable table{.connect = &LobbiesProvider::connectEntry, .openServer = &LobbiesProvider::openServerEntry};
        return table;
    }
};

} // namespace haylen::net
