#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

#include "haylen/core/FunctionRef.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/net/NetworkConditions.hpp"
#include "haylen/net/Peer.hpp"

namespace haylen::net {

class WatchedPeer;

// Follows the peers of an app for the tools of a match: it measures the connection to each player, simulates a worse network in both directions and records what a peer hears and sends, on the peers of every transport alike. A watched peer hands on what its transport carries without a copy and without allocating while nothing is simulated or recorded. The network plugin owns the one of the app and moves its clock, and the peers keep it alive.
class PeerWatch final : public std::enable_shared_from_this<PeerWatch> {
  public:
    // How the connection to one player performs, as `readConnections` reads it.
    struct Connection {
        std::uint32_t localPlayer = 0;
        Peer::Role role = Peer::Role::Member;
        std::uint32_t player = 0;

        // The figures of the transport with what the simulated conditions add.
        Peer::Stats stats{};

        // The seconds that the round trip varies by, smoothed.
        double jitter = 0.0;

        // The bytes of messages in each second, smoothed over the last ones.
        double sentRate = 0.0;
        double receivedRate = 0.0;
    };

    // Who records a peer. The app and the tools each keep a recording of their own, so neither ends the one of the other.
    enum class Recorder : std::uint8_t { App, Tools };

    // Receives the bytes of a recording that ended without `stopRecording`, with the ID of the player of its peer.
    using RecordingEnded = std::function<void(std::uint32_t localPlayer, std::vector<std::byte> recording)>;

    // The most bytes of a recording unless its caller gives another bound.
    static constexpr std::size_t kMaxRecording = std::size_t{64} * 1024 * 1024;

    // The seconds between two measures of every connection.
    static constexpr double kMeasureInterval = 0.25;

    [[nodiscard]] static std::shared_ptr<PeerWatch> create();

    PeerWatch(const PeerWatch&) = delete;
    PeerWatch& operator=(const PeerWatch&) = delete;
    ~PeerWatch();

    // Returns a peer that does what the given one does and that the watch follows until it is destroyed. As the lifetime of its transport ends, the peer lets go of the one of the transport at once: its holder hears what the transport still held and then every player leave, and a later `send` fails with the code `notOpen`. It ends in the same way with its owner.
    [[nodiscard]] Peer watch(Peer peer, const core::Lifetime& transport = {}, const core::Lifetime& owner = {});

    // Returns a peer that does what one does that somebody else keeps, such as a shared one, and that leaves it open when it is let go of. As the lifetime ends, it ends as a peer of `watch` does with its transport, but for the events that nobody read yet, which stay with the one who keeps the peer. The connections of a peer that the watch follows already count once.
    [[nodiscard]] Peer borrow(const PeerClient& peer, const core::Lifetime& lifetime);

    // The lifetime of a watched peer, which ends right before the peer goes as its holder lets go of it. Throws `std::invalid_argument` for a peer that the watch does not follow.
    [[nodiscard]] core::Lifetime getPeerLifetime(const PeerClient& peer) const;

    // Tells that a watched peer only carries another session, such as the connection to a lobby server, whose own peers the watch follows. The watch leaves it out of the connections and the simulation, so nothing counts or waits twice. A peer that the watch does not follow needs no mark.
    void setCarrier(const Peer& peer);

    // Changes the network that the watch simulates for every peer, for what they send and what they receive. What is on its way keeps its time. Throws `std::invalid_argument` for values out of their ranges.
    void setConditions(const NetworkConditions& value);

    [[nodiscard]] const NetworkConditions& getConditions() const noexcept {
        return conditions;
    }

    // Moves the clock to a time in seconds, sends what waited until it, measures the connections and hands over the recordings of the peers that were destroyed meanwhile.
    void update(double seconds);

    [[nodiscard]] double getTime() const noexcept {
        return time;
    }

    // Whether messages wait on a simulated network or for the reader of a peer whose transport ended, so an app that redraws on change goes on updating until they arrived.
    [[nodiscard]] bool hasWaiting() const noexcept;

    // Fills the list with the connection of every peer to every player it reaches, in the storage that the list holds.
    void readConnections(std::vector<Connection>& connections) const;

    // Starts recording what a watched peer hears and sends, up to the bytes, past which the recording takes nothing more and the log warns. The players that the peer reaches already join at the start of the recording. When the peer is destroyed before `stopRecording`, the next update hands the recording to `ended`, or drops it without one or once the owner ended. Throws `std::invalid_argument` for a peer that the watch does not follow and `std::logic_error` for one that the same recorder records already.
    void startRecording(const PeerClient& peer, std::size_t maxBytes = kMaxRecording, RecordingEnded ended = {}, Recorder recorder = Recorder::App, core::Lifetime owner = {});

    // Ends the recording that the app makes of a peer and returns its bytes, which a `MatchReplay` plays. Throws `std::logic_error` for a peer that the app does not record.
    [[nodiscard]] std::vector<std::byte> stopRecording(const PeerClient& peer);

    // Ends every recording of a recorder, those of the peers that carry another session too, and hands each one to its `ended`.
    void stopRecordings(Recorder recorder);

    [[nodiscard]] bool isRecording(const PeerClient& peer, Recorder recorder = Recorder::App) const;

    // Visits every followed peer that carries no other session.
    void forEachPeer(core::FunctionRef<void(const PeerClient& peer)> visitor) const;

  private:
    friend class WatchedPeer;

    // A recording that waits for the next update.
    struct Ended {
        std::uint32_t localPlayer = 0;
        std::vector<std::byte> recording;
        RecordingEnded receiver;
    };

    PeerWatch();

    Peer follow(std::unique_ptr<WatchedPeer> peer);
    [[nodiscard]] WatchedPeer* findPeer(const PeerClient& peer) const noexcept;
    [[nodiscard]] WatchedPeer& requirePeer(const PeerClient& peer) const;
    void remove(const WatchedPeer& peer) noexcept;
    void handOverRecordings();

    std::vector<std::unique_ptr<WatchedPeer>> peers;
    std::vector<Ended> endedRecordings;
    NetworkConditions conditions;
    double time = 0.0;
    double measured = 0.0;
    std::uint64_t nextSeed = 1;
};

} // namespace haylen::net
