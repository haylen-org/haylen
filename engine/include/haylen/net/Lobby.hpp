#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/LobbyClient.hpp"
#include "haylen/net/MatchmakerClient.hpp"

namespace haylen::net {

// The place of the player in a lobby of a matchmaker that a plugin adds to `haylen.net.Matchmakers`, where players meet before a match. It keeps what the matchmaker reports about the lobby, its ID, invite code, owner, lock, data and members with the data of each one, and queues each event for `receive`, so a game reads the lobby once in each step as it reads its peer. It leaves the lobby when it closes or is destroyed, and once the matchmaker leaves the app, whose lifetime the factories take, it closes with a `closed` event, so it never reaches a matchmaker that is gone.
class Lobby final {
  public:
    using EventKind = LobbyClient::EventKind;
    using Visibility = MatchmakerClient::Visibility;

    enum class State : std::uint8_t {
        Entering,
        Entered,
        Failed,
        Closed,
    };

    // The lobby that the player hosts, the data that the player shows the other members, such as its team or that it is ready, and the version of the app, since only players of the same one meet.
    struct Options {
        std::uint32_t maxMembers = 4;
        Visibility visibility = Visibility::Public;
        core::Variant data{};
        core::Variant memberData{};
        std::string appVersion{};
    };

    struct JoinOptions {
        core::Variant memberData{};
        std::string appVersion{};
    };

    struct Member {
        std::string id;
        std::string name;

        // Whether the member is connected to the service of the lobby. One that lost its connection is away and keeps its place for a while.
        bool connected = true;

        // The map that the member shows the others, which is empty for a member that shows none.
        core::Variant data{};
    };

    // What happened to the lobby: the member that joined, left or owns the lobby now, the name of a member that joined, whether the member is connected now, and why the lobby failed or closed.
    struct Event {
        EventKind kind = EventKind::Entered;
        std::string member;
        std::string name;
        Failure::Code code = Failure::Code::Failed;
        std::string message;
        bool connected = false;
    };

    // Asks the matchmaker for a new lobby that the player owns, which closes as the lifetime of the matchmaker ends and which the player leaves as the holder ends. Throws `core::ContractError` when the matchmaker refuses the options.
    [[nodiscard]] static std::shared_ptr<Lobby> host(MatchmakerClient matchmaker, const Options& options, const core::Lifetime& lifetime = {}, const core::Lifetime& holder = {});

    // Asks the matchmaker to join a lobby by its ID or its invite code, which ends as one of `host` does. Throws `core::ContractError` when the matchmaker refuses the lobby.
    [[nodiscard]] static std::shared_ptr<Lobby> join(MatchmakerClient matchmaker, std::string_view lobby, const JoinOptions& options, const core::Lifetime& lifetime = {}, const core::Lifetime& holder = {});

    // Asks the matchmaker for a place in a public lobby whose data holds the values of the filter, or for a new lobby of the options when none has room, in one step. The data of the new lobby takes the values of the filter too, so the next player finds it. Throws `core::ContractError` with the code `invalid` for data that holds another value than the filter, and when the matchmaker refuses the options.
    [[nodiscard]] static std::shared_ptr<Lobby> joinOrHost(MatchmakerClient matchmaker, const core::Variant& filter, const Options& options, const core::Lifetime& lifetime = {}, const core::Lifetime& holder = {});

    ~Lobby();

    Lobby(const Lobby&) = delete;
    Lobby& operator=(const Lobby&) = delete;

    [[nodiscard]] State getState() const noexcept {
        return state;
    }

    [[nodiscard]] const std::string& getId() const noexcept {
        return id;
    }

    [[nodiscard]] const std::string& getInviteCode() const noexcept {
        return inviteCode;
    }

    [[nodiscard]] const std::string& getOwner() const noexcept {
        return owner;
    }

    [[nodiscard]] const std::string& getLocalMember() const noexcept {
        return localMember;
    }

    [[nodiscard]] std::uint32_t getMaxMembers() const noexcept {
        return maxMembers;
    }

    // Whether nobody else joins the lobby.
    [[nodiscard]] bool isLocked() const noexcept {
        return locked;
    }

    [[nodiscard]] const core::Variant& getData() const noexcept {
        return data;
    }

    [[nodiscard]] std::span<const Member> getMembers() const noexcept {
        return members;
    }

    // Why the player could not enter the lobby or why it closed by itself, whose sentence stays valid while the lobby lives, and nothing before either.
    [[nodiscard]] std::optional<Failure> getFailure() const noexcept {
        return failed ? std::optional(Failure{.code = failureCode, .message = failureMessage}) : std::nullopt;
    }

    [[nodiscard]] bool hasEvents() const noexcept {
        return !events.empty();
    }

    // Replaces the data of the lobby, which only its owner changes, and every member hears `dataChanged` once the matchmaker took it. Throws `core::ContractError` with the code `notOpen` for a lobby that the player is not in, and with the reason of the matchmaker when the matchmaker refuses the data.
    void replaceData(const core::Variant& value) const;

    // Replaces the data that the player shows the other members, who hear `memberDataChanged` once the matchmaker took it. It fails as `replaceData` does.
    void replaceMemberData(const core::Variant& value) const;

    // Takes another member out of the lobby or makes it the owner, which only the owner of the lobby does. The removed member hears `closed` with the code `removed` and may join again by the invite code unless the lobby is locked. Both throw `core::ContractError` with the code `notFound` for an ID that no other member has, and fail as `replaceData` does.
    void removeMember(std::string_view member) const;
    void transferOwnership(std::string_view member) const;

    // Locks the lobby, so no search finds it and nobody joins it, or opens it again, which only its owner does. A member that lost its connection still comes back. Every member hears `lockChanged` once the matchmaker took it. It fails as `replaceData` does.
    void setLocked(bool value) const;

    // Hands every event that arrived since the last call to the visitor, in the order they arrived.
    void receive(core::FunctionRef<void(const Event&)> visitor);

    // Leaves the lobby without hearing anything more of it.
    void close() noexcept;

  private:
    // The factories make the lobby before they ask the matchmaker, which may report to it at once.
    Lobby() = default;

    [[nodiscard]] static HaylenCallback makeEvents(const std::shared_ptr<Lobby>& lobby);

    // Closes the lobby once the lifetime of its matchmaker ends, while the matchmaker still lives, or the one of its holder.
    void follow(const core::Lifetime& lifetime, const core::Lifetime& holder);
    void apply(const LobbyClient::Event& event);
    void end(State value, const LobbyClient::Event& event);

    void requireEntered() const;
    void requireOtherMember(std::string_view member) const;

    [[nodiscard]] static core::Variant toMap(const core::Variant& data);

    // Joins the data of a lobby and the values of the filter that finds it.
    [[nodiscard]] static core::Variant mergeData(const core::Variant& data, const core::Variant& filter);

    LobbyClient client;
    State state = State::Entering;
    std::string id;
    std::string inviteCode;
    std::string owner;
    std::string localMember;
    std::uint32_t maxMembers = 0;
    bool locked = false;
    core::Variant data;
    std::vector<Member> members;
    bool failed = false;
    Failure::Code failureCode = Failure::Code::Failed;
    std::string failureMessage;
    std::vector<Event> events;
    std::vector<Event> reading;
    core::ScopedConnection ending;
    core::ScopedConnection holderEnding;
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::Lobby::State> : EnumTable<haylen::net::Lobby::State> {
    static constexpr std::array<Entry, 4> kNames{{{"entering", Value::Entering}, {"entered", Value::Entered}, {"failed", Value::Failed}, {"closed", Value::Closed}}};
};

} // namespace haylen::core
