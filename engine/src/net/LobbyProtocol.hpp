#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/ByteReader.hpp"
#include "haylen/core/ByteWriter.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/MatchmakerClient.hpp"
#include "haylen/net/Peer.hpp"
#include "net/LobbyRefusal.hpp"

namespace haylen::net {

// The messages that a lobby server and its players exchange over a peer. Each one starts with its kind, a byte, and holds only the fields of that kind, integers of variable length, texts after their length and the data of a lobby as a map. A place is the number that a player gives its place in one lobby, a member is the number of a player in a lobby, and a station is the number of the peer that a member opened there, which no later peer of the lobby takes again, so nothing that was sent to a peer reaches the next one. A player that lost its connection comes back with the number and the secret of its greeting, and the server then tells every place of it again. The reader treats every byte as hostile and throws `std::invalid_argument` for a message that breaks its form.
class LobbyProtocol final {
  public:
    static constexpr std::uint32_t kVersion = 4;

    // The largest text of a name, an ID or an invite code, the largest signal of a direct connection, the largest data of a lobby and the most lobbies that one search answers, which together fit in one message.
    static constexpr std::size_t kMaxTextSize = 128;
    static constexpr std::size_t kMaxSignalSize = 65536;
    static constexpr std::size_t kMaxDataSize = 2048;
    static constexpr std::size_t kMaxFound = 50;

    // The most bytes of the answer of a search, the largest message of the protocol: its kind, its number and its count, and each lobby with its two numbers and the sizes of its texts.
    static constexpr std::size_t kMaxAnswerSize = 7 + kMaxFound * (12 + kMaxTextSize + kMaxDataSize);

    // The most bytes in front of a message that the server carries between two players.
    static constexpr std::size_t kRelayHeaderSize = 11;

    // The ways to other players that a peer offers for direct connections, as the bits of one number: WebRTC and the sealed UDP of a `DirectSession`.
    static constexpr std::uint32_t kWebRtcWay = 1;
    static constexpr std::uint32_t kUdpWay = 2;

    enum class Kind : std::uint8_t {
        // The first message of a player, with the version of the protocol, the name that it shows, and the number and the secret of its last greeting when it comes back.
        Hello = 1,
        Host,
        Join,
        // Joins a lobby that a search with the filter finds, or hosts one.
        JoinOrHost,
        ReplaceData,
        ReplaceMemberData,
        // The owner of the lobby takes a member out, hands the lobby over, or locks and unlocks it.
        RemoveMember,
        TransferOwnership,
        SetLocked,
        Leave,
        Find,
        OpenPeer,
        ClosePeer,
        // A player ends the connection between its peer and another one.
        Cut,
        // A signal of a direct connection, whose station is the receiver on the way to the server and the sender on the way from it.
        Signal,
        // A message between two peers, whose station follows the same rule.
        Relay,
        Entered,
        // The player is not in the lobby of the place, or the server takes nothing of the player when the place is 0.
        Refused,
        Joined,
        Left,
        OwnerChanged,
        DataChanged,
        Found,
        PeerOpened,
        PeerClosed,
        // The answer to the greeting: the number and the secret that the player comes back with, how long the server keeps its places, and whether it came back, after everything that the server tells of its places then.
        Greeted,
        // The server tells a place of a player that came back again from here to `Settled`: the station of its peer, the owner, the data, the lock, every member and every peer that it reaches.
        Resumed,
        Settled,
        // A member lost its connection to the server or came back.
        ConnectionChanged,
        MemberDataChanged,
        LockChanged,
    };

    struct FoundLobby {
        std::string lobby;
        std::uint32_t members = 0;
        std::uint32_t maxMembers = 0;
        core::Variant data;
    };

    // Any message but a relayed one, whose fields that its kind does not use stay at their defaults.
    struct Message {
        Kind kind = Kind::Hello;
        std::uint32_t place = 0;
        std::uint32_t member = 0;
        std::uint32_t station = 0;
        std::uint32_t count = 0;
        std::uint32_t ways = 0;

        // The number of the connection between two peers, which grows each time the server opens it again, so nothing of the earlier one passes for the later one.
        std::uint32_t epoch = 0;

        // The milliseconds that the server keeps the places of a player that lost its connection.
        std::uint32_t window = 0;

        // Whether the player came back in `Greeted`, and whether the two peers reached each other before in `PeerOpened`.
        bool again = false;
        bool connected = false;
        bool locked = false;

        // The bytes that the server carries for the player in a second.
        std::uint32_t bytesPerSecond = 0;
        Peer::Role role = Peer::Role::Member;
        MatchmakerClient::Visibility visibility = MatchmakerClient::Visibility::Public;
        LobbyRefusal refusal = LobbyRefusal::NotFound;
        std::string text{};
        std::string code{};
        std::string secret{};

        // The version of the app of a player, or the one of the lobby that refuses it.
        std::string version{};
        core::Variant data{};
        core::Variant memberData{};
        core::Variant filter{};
        std::vector<FoundLobby> found{};
    };

    // A message between two peers, whose bytes stay valid while the message that holds them does.
    struct RelayedMessage {
        std::uint32_t place = 0;
        std::uint32_t station = 0;
        std::span<const std::byte> data;
    };

    [[nodiscard]] static bool isRelay(std::span<const std::byte> bytes) noexcept;

    static void write(core::ByteWriter& writer, const Message& message);
    [[nodiscard]] static Message read(std::span<const std::byte> bytes);

    static void writeRelay(core::ByteWriter& writer, std::uint32_t place, std::uint32_t station, std::span<const std::byte> header, std::span<const std::byte> data);
    [[nodiscard]] static RelayedMessage readRelay(std::span<const std::byte> bytes);

    // Returns the data of a lobby or the filter of a search, which the noun names in the sentences of the failures, as a map, an empty one for null. Throws `core::ContractError` with the code `invalid` for data that a lobby cannot hold.
    [[nodiscard]] static core::Variant checkData(const core::Variant& data, std::string_view noun);

    // Throws `core::ContractError` with the code `invalid` for a version of an app that no message carries.
    static void checkVersion(std::string_view version);

    // Whether the data holds every value of the filter, where an integer equals the same number.
    [[nodiscard]] static bool matches(const core::Variant& data, const core::Variant& filter);

    // What tells a player why the server refused it.
    [[nodiscard]] static Failure describe(LobbyRefusal refusal) noexcept;

  private:
    class Writing;
    class Reading;

    // Names the fields of the kind of the message once, for the writer and the reader alike.
    template <typename Archive, typename Subject> static void visit(Archive& archive, Subject& message);

    [[nodiscard]] static std::uint32_t readNumber(core::ByteReader& reader);
    [[nodiscard]] static bool isPlain(const core::Variant& value);
    [[nodiscard]] static bool isNumber(const core::Variant& value) noexcept;
    [[nodiscard]] static double toNumber(const core::Variant& value);
};

} // namespace haylen::net
