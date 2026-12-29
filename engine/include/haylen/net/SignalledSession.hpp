#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/net/Failure.hpp"
#include "haylen/net/Peer.hpp"

namespace haylen::net {

// A session whose player reaches the others directly, without a server between them. Two players find each other through signals, which the session hands the app with `receive` and the app carries to the other player, such as through its server or a WebSocket, which hands them to its session with `signal`. `WebRtcSession` opens such connections where a page of a browser takes part, and `DirectSession` over the UDP sockets of apps.
class SignalledSession {
  public:
    // What the session asks of the app.
    enum class EventKind : std::uint8_t {
        // A signal for a player, which the app carries to that player as it is.
        Signal,
        // The connection to a player failed, with the sentence that says why.
        Failed,
    };

    struct Event {
        EventKind kind = EventKind::Signal;
        std::uint32_t player = 0;

        // Why the kind `Failed` failed.
        Failure::Code code = Failure::Code::Failed;
        std::string_view message;

        // The signal for the session of the other player.
        std::string_view text;
    };

    SignalledSession(const SignalledSession&) = delete;
    SignalledSession& operator=(const SignalledSession&) = delete;
    virtual ~SignalledSession() = default;

    // Adds the peer of the local player with its ID above 0, which a session holds one of. A client connects to its server alone, while a server and members connect to any number of players. Throws `std::invalid_argument` for the ID 0 and `std::logic_error` for a second peer.
    [[nodiscard]] virtual Peer addPeer(Peer::Role role, std::uint32_t player) = 0;

    // Starts the connection to the player, whose signals then reach `receive`. A connection that does not open in time fails with the code `Timeout` while the other player answered no signal, and the player connects again after a failure. Throws `std::invalid_argument` for a player that the peer cannot connect to, such as one it connects to already.
    virtual void connect(std::uint32_t player) = 0;

    // Hands the connection to the player a signal that the player sent. The first signal of a player that the peer does not connect to yet starts a connection that answers it, a player who starts again takes the place of its connection before, and a signal of an attempt that ended or one that arrives after the peer left changes nothing.
    virtual void signal(std::uint32_t player, std::string_view text) = 0;

    // Hands every event that the session has for the app since the last call to the visitor, in their order. The text of an event stays valid while the visitor runs.
    virtual void receive(core::FunctionRef<void(const Event&)> visitor) = 0;

    // Whether the connection to the player is open now, even while events of its end wait for their reader.
    [[nodiscard]] virtual bool reaches(std::uint32_t player) const noexcept = 0;

    // Whether events of the session or of its peer wait for their reader.
    [[nodiscard]] virtual bool hasEvents() const noexcept = 0;

  protected:
    SignalledSession() = default;

    // Throws the failure of `connect` for a player that the local one cannot connect to, where `known` tells that it connects to the player already and `others` counts the players that it connects to.
    static void checkConnection(Peer::Role role, std::uint32_t localPlayer, std::uint32_t player, bool known, std::size_t others);
};

} // namespace haylen::net

namespace haylen::core {

template <> struct EnumNames<haylen::net::SignalledSession::EventKind> : EnumTable<haylen::net::SignalledSession::EventKind> {
    static constexpr std::array<Entry, 2> kNames{{{"signal", Value::Signal}, {"failed", Value::Failed}}};
};

} // namespace haylen::core
