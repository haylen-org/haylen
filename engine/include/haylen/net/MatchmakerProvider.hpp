// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `6e73cbd85d416d4f848725c828f8492ed065d4cd2dd6fcdd707b7c81bab2e5e6`.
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

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static MatchmakerProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<MatchmakerProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    [[nodiscard]] virtual LobbyClient hostLobby(HaylenCallback events, const MatchmakerClient::LobbyOptions& options) = 0;
    [[nodiscard]] virtual LobbyClient joinLobby(std::string_view lobby, HaylenCallback events, const MatchmakerClient::JoinOptions& options) = 0;
    [[nodiscard]] virtual LobbyClient joinOrHostLobby(const haylen::core::Variant& filter, HaylenCallback events, const MatchmakerClient::LobbyOptions& options) = 0;
    virtual void findLobbies(const MatchmakerClient::SearchOptions& options, HaylenCallback done) = 0;

  protected:
    MatchmakerProvider() = default;

  private:
    static HaylenResult hostLobbyEntry(void* self, HaylenCallback events, const HaylenNetMatchmakerLobbyOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MatchmakerClient::kName, "hostLobby", {{options == nullptr ? nullptr : &options->header, HAYLEN_NET_MATCHMAKER_LOBBY_OPTIONS_TYPE, "haylen.net.Matchmaker.LobbyOptions"}}}, [&]() noexcept {
            haylen::core::ContractArguments::release(events);
            if (options != nullptr && options->header.type == HAYLEN_NET_MATCHMAKER_LOBBY_OPTIONS_TYPE) {
                static_cast<MatchmakerProvider*>(self)->releaseChain(options->header.next);
            }
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<MatchmakerProvider*>(self)->getKnownChains(), MatchmakerClient::kName, "hostLobby");
            const auto optionsValue = MatchmakerClient::LobbyOptions::fromC(*options);
            handed.pass();
            *result = static_cast<MatchmakerProvider*>(self)->hostLobby(events, optionsValue).getObject();
        });
        // clang-format on
    }

    static HaylenResult joinLobbyEntry(void* self, HaylenString lobby, HaylenCallback events, const HaylenNetMatchmakerJoinOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MatchmakerClient::kName, "joinLobby", {{options == nullptr ? nullptr : &options->header, HAYLEN_NET_MATCHMAKER_JOIN_OPTIONS_TYPE, "haylen.net.Matchmaker.JoinOptions"}}}, [&]() noexcept {
            haylen::core::ContractArguments::release(events);
            if (options != nullptr && options->header.type == HAYLEN_NET_MATCHMAKER_JOIN_OPTIONS_TYPE) {
                static_cast<MatchmakerProvider*>(self)->releaseChain(options->header.next);
            }
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<MatchmakerProvider*>(self)->getKnownChains(), MatchmakerClient::kName, "joinLobby");
            const auto optionsValue = MatchmakerClient::JoinOptions::fromC(*options);
            handed.pass();
            *result = static_cast<MatchmakerProvider*>(self)->joinLobby(haylen::core::ContractValues::fromC(lobby), events, optionsValue).getObject();
        });
        // clang-format on
    }

    static HaylenResult joinOrHostLobbyEntry(void* self, HaylenVariant filter, HaylenCallback events, const HaylenNetMatchmakerLobbyOptions* options, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MatchmakerClient::kName, "joinOrHostLobby", {{options == nullptr ? nullptr : &options->header, HAYLEN_NET_MATCHMAKER_LOBBY_OPTIONS_TYPE, "haylen.net.Matchmaker.LobbyOptions"}}}, [&]() noexcept {
            haylen::core::ContractArguments::release(events);
            if (options != nullptr && options->header.type == HAYLEN_NET_MATCHMAKER_LOBBY_OPTIONS_TYPE) {
                static_cast<MatchmakerProvider*>(self)->releaseChain(options->header.next);
            }
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<MatchmakerProvider*>(self)->getKnownChains(), MatchmakerClient::kName, "joinOrHostLobby");
            const auto filterValue = haylen::core::ContractValues::fromC(filter);
            const auto optionsValue = MatchmakerClient::LobbyOptions::fromC(*options);
            handed.pass();
            *result = static_cast<MatchmakerProvider*>(self)->joinOrHostLobby(filterValue, events, optionsValue).getObject();
        });
        // clang-format on
    }

    static HaylenResult findLobbiesEntry(void* self, const HaylenNetMatchmakerSearchOptions* options, HaylenCallback done, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MatchmakerClient::kName, "findLobbies", {{options == nullptr ? nullptr : &options->header, HAYLEN_NET_MATCHMAKER_SEARCH_OPTIONS_TYPE, "haylen.net.Matchmaker.SearchOptions"}}}, [&]() noexcept {
            if (options != nullptr && options->header.type == HAYLEN_NET_MATCHMAKER_SEARCH_OPTIONS_TYPE) {
                static_cast<MatchmakerProvider*>(self)->releaseChain(options->header.next);
            }
            haylen::core::ContractArguments::release(done);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<MatchmakerProvider*>(self)->getKnownChains(), MatchmakerClient::kName, "findLobbies");
            const auto optionsValue = MatchmakerClient::SearchOptions::fromC(*options);
            handed.pass();
            static_cast<MatchmakerProvider*>(self)->findLobbies(optionsValue, done);
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenNetMatchmakerTable& getTable() noexcept {
        static constexpr HaylenNetMatchmakerTable table{.hostLobby = &MatchmakerProvider::hostLobbyEntry, .joinLobby = &MatchmakerProvider::joinLobbyEntry, .joinOrHostLobby = &MatchmakerProvider::joinOrHostLobbyEntry, .findLobbies = &MatchmakerProvider::findLobbiesEntry};
        return table;
    }
};

} // namespace haylen::net
