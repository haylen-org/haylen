// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `1f50d32501dfb66558148f1acba602aa2ac7fe6583386b32e29cc3368ff15b32`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNet.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/net/LobbyClient.hpp"

namespace haylen::net {

// The client of the interface `haylen.net.Matchmaker`, which calls the table of its provider. A service where players meet before a match, which a plugin adds to `Matchmakers` under a name, such as the lobbies of a store or of a cloud service. A player hosts a lobby, finds lobbies or joins one by its ID or its invite code, and the members of a lobby then reach each other through a transport.
class MatchmakerClient final {
  public:
    // Who finds a lobby.
    enum class Visibility : std::uint32_t {
        Public,
        Friends,
        Private,
    };

    // The lobby that a player hosts.
    struct LobbyOptions {
        static constexpr std::uint64_t kType = HAYLEN_NET_MATCHMAKER_LOBBY_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.Matchmaker.LobbyOptions";

        std::uint32_t maxMembers{};
        MatchmakerClient::Visibility visibility{};
        haylen::core::Variant data{};
        haylen::core::Variant memberData{};
        std::string_view appVersion{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetMatchmakerLobbyOptions toC(const LobbyOptions& value) {
            HaylenNetMatchmakerLobbyOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.maxMembers = value.maxMembers;
            result.visibility = static_cast<std::uint32_t>(value.visibility);
            result.data = haylen::core::ContractValues::toC(value.data);
            result.memberData = haylen::core::ContractValues::toC(value.memberData);
            result.appVersion = haylen::core::ContractValues::toC(value.appVersion);
            return result;
        }
        [[nodiscard]] static LobbyOptions fromC(const HaylenNetMatchmakerLobbyOptions& value) {
            LobbyOptions result;
            result.maxMembers = value.maxMembers;
            result.visibility = static_cast<MatchmakerClient::Visibility>(value.visibility);
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.memberData = haylen::core::ContractValues::fromC(value.memberData);
            result.appVersion = haylen::core::ContractValues::fromC(value.appVersion);
            result.next = value.header.next;
            return result;
        }
    };

    // How a player joins a lobby.
    struct JoinOptions {
        static constexpr std::uint64_t kType = HAYLEN_NET_MATCHMAKER_JOIN_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.Matchmaker.JoinOptions";

        haylen::core::Variant memberData{};
        std::string_view appVersion{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetMatchmakerJoinOptions toC(const JoinOptions& value) {
            HaylenNetMatchmakerJoinOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.memberData = haylen::core::ContractValues::toC(value.memberData);
            result.appVersion = haylen::core::ContractValues::toC(value.appVersion);
            return result;
        }
        [[nodiscard]] static JoinOptions fromC(const HaylenNetMatchmakerJoinOptions& value) {
            JoinOptions result;
            result.memberData = haylen::core::ContractValues::fromC(value.memberData);
            result.appVersion = haylen::core::ContractValues::fromC(value.appVersion);
            result.next = value.header.next;
            return result;
        }
    };

    // What a search looks for.
    struct SearchOptions {
        static constexpr std::uint64_t kType = HAYLEN_NET_MATCHMAKER_SEARCH_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.Matchmaker.SearchOptions";

        haylen::core::Variant filter{};
        std::string_view appVersion{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetMatchmakerSearchOptions toC(const SearchOptions& value) {
            HaylenNetMatchmakerSearchOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.filter = haylen::core::ContractValues::toC(value.filter);
            result.appVersion = haylen::core::ContractValues::toC(value.appVersion);
            return result;
        }
        [[nodiscard]] static SearchOptions fromC(const HaylenNetMatchmakerSearchOptions& value) {
            SearchOptions result;
            result.filter = haylen::core::ContractValues::fromC(value.filter);
            result.appVersion = haylen::core::ContractValues::fromC(value.appVersion);
            result.next = value.header.next;
            return result;
        }
    };

    // A lobby that a search found.
    struct LobbyInfo {
        static constexpr std::uint64_t kType = HAYLEN_NET_MATCHMAKER_LOBBY_INFO_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.Matchmaker.LobbyInfo";

        std::string_view id{};
        std::uint32_t memberCount{};
        std::uint32_t maxMembers{};
        haylen::core::Variant data{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetMatchmakerLobbyInfo toC(const LobbyInfo& value) {
            HaylenNetMatchmakerLobbyInfo result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.id = haylen::core::ContractValues::toC(value.id);
            result.memberCount = value.memberCount;
            result.maxMembers = value.maxMembers;
            result.data = haylen::core::ContractValues::toC(value.data);
            return result;
        }
        [[nodiscard]] static LobbyInfo fromC(const HaylenNetMatchmakerLobbyInfo& value) {
            LobbyInfo result;
            result.id = haylen::core::ContractValues::fromC(value.id);
            result.memberCount = value.memberCount;
            result.maxMembers = value.maxMembers;
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.next = value.header.next;
            return result;
        }
    };

    // The answer of a search for lobbies, which stays valid while the callback runs.
    struct Found {
        static constexpr std::uint64_t kType = HAYLEN_NET_MATCHMAKER_FOUND_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.Matchmaker.Found";

        std::span<const HaylenNetMatchmakerLobbyInfo> lobbies{};
        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetMatchmakerFound toC(const Found& value) noexcept {
            HaylenNetMatchmakerFound result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.lobbies = value.lobbies.data();
            result.lobbiesCount = value.lobbies.size();
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Found fromC(const HaylenNetMatchmakerFound& value) noexcept {
            Found result;
            result.lobbies = value.lobbiesCount == 0 ? std::span<const HaylenNetMatchmakerLobbyInfo>() : std::span<const HaylenNetMatchmakerLobbyInfo>(value.lobbies, value.lobbiesCount);
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.net.Matchmaker";

    MatchmakerClient() = default;
    explicit MatchmakerClient(HaylenObject object) noexcept : table(static_cast<const HaylenNetMatchmakerTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->hostLobby == nullptr) {
            return "the function \"hostLobby\"";
        }
        if (table->joinLobby == nullptr) {
            return "the function \"joinLobby\"";
        }
        if (table->joinOrHostLobby == nullptr) {
            return "the function \"joinOrHostLobby\"";
        }
        if (table->findLobbies == nullptr) {
            return "the function \"findLobbies\"";
        }
        return {};
    }

    [[nodiscard]] LobbyClient hostLobby(HaylenCallback events, const MatchmakerClient::LobbyOptions& options) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(events);
        });
        // clang-format on
        const HaylenNetMatchmakerLobbyOptions optionsValue = MatchmakerClient::LobbyOptions::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->hostLobby(self, events, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "hostLobby");
        failure.requireWhole<LobbyClient>(result, kName, "hostLobby");
        return LobbyClient(result);
    }

    [[nodiscard]] LobbyClient joinLobby(std::string_view lobby, HaylenCallback events, const MatchmakerClient::JoinOptions& options) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(events);
        });
        // clang-format on
        const HaylenNetMatchmakerJoinOptions optionsValue = MatchmakerClient::JoinOptions::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->joinLobby(self, haylen::core::ContractValues::toC(lobby), events, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "joinLobby");
        failure.requireWhole<LobbyClient>(result, kName, "joinLobby");
        return LobbyClient(result);
    }

    [[nodiscard]] LobbyClient joinOrHostLobby(const haylen::core::Variant& filter, HaylenCallback events, const MatchmakerClient::LobbyOptions& options) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(events);
        });
        // clang-format on
        const auto filterValue = haylen::core::ContractValues::toC(filter);
        const HaylenNetMatchmakerLobbyOptions optionsValue = MatchmakerClient::LobbyOptions::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->joinOrHostLobby(self, filterValue, events, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "joinOrHostLobby");
        failure.requireWhole<LobbyClient>(result, kName, "joinOrHostLobby");
        return LobbyClient(result);
    }

    void findLobbies(const MatchmakerClient::SearchOptions& options, HaylenCallback done) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(done);
        });
        // clang-format on
        const HaylenNetMatchmakerSearchOptions optionsValue = MatchmakerClient::SearchOptions::toC(options);
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->findLobbies(self, &optionsValue, done, failure.getError());
        failure.check(code, kName, "findLobbies");
    }

  private:
    const HaylenNetMatchmakerTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::MatchmakerClient::Visibility> : EnumTable<haylen::net::MatchmakerClient::Visibility> {
    static constexpr std::array<Entry, 3> kNames{{{"public", Value::Public}, {"friends", Value::Friends}, {"private", Value::Private}}};
};

} // namespace haylen::core
