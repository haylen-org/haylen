// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `fc575a141a3d17169535d9cfb5473b91be3c86d9818abd64f6eac2f5316ca332`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/net/LobbyClient.hpp"
#include "haylen/net/MatchmakerClient.hpp"

namespace haylen::net {

// The base of an implementation of `haylen.net.Matchmaker`, whose object fills the table of the contract with the functions of the class.
class MatchmakerProvider {
  public:
    virtual ~MatchmakerProvider() = default;

    MatchmakerProvider(const MatchmakerProvider&) = delete;
    MatchmakerProvider& operator=(const MatchmakerProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] MatchmakerClient getClient() noexcept {
        return MatchmakerClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual LobbyClient hostLobby(HaylenCallback events, const MatchmakerClient::LobbyOptions& options) = 0;
    [[nodiscard]] virtual LobbyClient joinLobby(std::string_view lobby, HaylenCallback events) = 0;
    virtual void findLobbies(const core::Variant& filter, HaylenCallback done) = 0;

  protected:
    MatchmakerProvider() = default;

  private:
    static HaylenResult hostLobbyEntry(void* self, HaylenCallback events, const HaylenNetMatchmakerLobbyOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, MatchmakerClient::kName, "hostLobby", {{options == nullptr ? nullptr : &options->header, HAYLEN_NET_MATCHMAKER_LOBBY_OPTIONS_TYPE, "haylen.net.Matchmaker.LobbyOptions"}}}, [&] {
            core::ContractChain::requireKnown(options->header.next, static_cast<MatchmakerProvider*>(self)->getKnownChains(), MatchmakerClient::kName, "hostLobby");
            *result = static_cast<MatchmakerProvider*>(self)->hostLobby(events, MatchmakerClient::LobbyOptions::fromC(*options)).getObject();
        });
        // clang-format on
    }

    static HaylenResult joinLobbyEntry(void* self, HaylenString lobby, HaylenCallback events, HaylenObject* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, MatchmakerClient::kName, "joinLobby", {}}, [&] { *result = static_cast<MatchmakerProvider*>(self)->joinLobby(core::ContractValues::fromC(lobby), events).getObject(); });
    }

    static HaylenResult findLobbiesEntry(void* self, HaylenVariant filter, HaylenCallback done, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, MatchmakerClient::kName, "findLobbies", {}}, [&] { static_cast<MatchmakerProvider*>(self)->findLobbies(core::ContractValues::fromC(filter), done); });
    }

    [[nodiscard]] static const HaylenNetMatchmakerTable& getTable() noexcept {
        static constexpr HaylenNetMatchmakerTable table{.hostLobby = &MatchmakerProvider::hostLobbyEntry, .joinLobby = &MatchmakerProvider::joinLobbyEntry, .findLobbies = &MatchmakerProvider::findLobbiesEntry};
        return table;
    }
};

} // namespace haylen::net
