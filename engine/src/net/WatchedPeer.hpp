#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "haylen/net/PeerProvider.hpp"
#include "haylen/net/PeerWatch.hpp"
#include "net/DelayLine.hpp"
#include "net/MatchRecorder.hpp"
#include "net/PeerEvents.hpp"

namespace haylen::net {

// A peer that a `PeerWatch` follows, which forwards every call to the peer of its transport and holds the messages back while the watch simulates a network.
class WatchedPeer final : public PeerProvider {
  public:
    WatchedPeer(std::shared_ptr<PeerWatch> owner, Peer peer, std::uint64_t seed);

    [[nodiscard]] std::uint32_t getLocalPlayer() noexcept override;
    [[nodiscard]] PeerClient::Role getRole() noexcept override;
    [[nodiscard]] std::uint64_t getMaxMessageSize(PeerClient::Channel channel) noexcept override;
    void send(std::uint32_t player, PeerClient::Channel channel, std::span<const std::byte> data) override;
    void receive(HaylenSink events) noexcept override;
    [[nodiscard]] PeerClient::Stats getStats(std::uint32_t player) override;
    void disconnect(std::uint32_t player) override;
    void release() noexcept override;

    void setCarrier() noexcept {
        carrier = true;
    }

    [[nodiscard]] bool isCarrier() const noexcept {
        return carrier;
    }

    [[nodiscard]] bool isRecording(PeerWatch::Recorder recorder) const noexcept {
        return recordings[static_cast<std::size_t>(recorder)].writer != nullptr;
    }

    [[nodiscard]] bool hasWaiting() const noexcept {
        return !inbound.empty() || !outbound.empty();
    }

    // Sends the messages whose time on the simulated network passed.
    void flush();
    void measure(double seconds);
    void readConnections(std::vector<PeerWatch::Connection>& connections);
    void startRecording(PeerWatch::Recorder recorder, std::size_t maxBytes, PeerWatch::RecordingEnded ended);
    [[nodiscard]] std::vector<std::byte> stopRecording();

    // Ends the recording of a recorder, if there is one, and leaves its bytes to the watch, which hands them over.
    void endRecording(PeerWatch::Recorder recorder);

  private:
    // What the peer knows of a player that joined.
    struct Link {
        // Whether the app heard the player join, and whether the last call of `receive` told the app that it left.
        bool joined = false;
        bool left = false;
        DelayLine::Track incoming{};
        DelayLine::Track outgoing{};

        // The earliest time that a message arrives, after the last join, and the time of the last event on its way.
        double opened = 0.0;
        double lastArrival = 0.0;

        // The last figures of the transport and what they tell with the ones before.
        PeerClient::Stats stats{};
        bool measured = false;
        double jitter = 0.0;
        double sentRate = 0.0;
        double receivedRate = 0.0;

        [[nodiscard]] bool isConnected() const noexcept {
            return joined && !left;
        }
    };

    // One call of `receive`, which hands each event of the transport to the reader of the app.
    struct Reading {
        WatchedPeer& peer;
        HaylenSink events;
    };

    // A recording of this peer while its writer exists.
    struct Recording {
        std::unique_ptr<MatchRecorder> writer;
        PeerWatch::RecordingEnded ended;
    };

    // Whether the messages go through the simulated network, which they do until the last one that waits arrived.
    [[nodiscard]] bool isSimulating() const noexcept;
    [[nodiscard]] static double smooth(double last, double value) noexcept;
    void addSimulated(PeerClient::Stats& stats) const noexcept;
    // Whether the player is one that the app may still send to, which it is until the call of `receive` after the one that told of its leave.
    [[nodiscard]] bool isCounted(std::uint32_t player) const noexcept;
    [[nodiscard]] std::optional<PeerClient::Stats> findStats(std::uint32_t player);
    [[nodiscard]] std::vector<std::byte> finish(Recording& recording);
    static void forward(void* user, const void* item);
    void hear(const PeerClient::Event& event);
    void forget(std::uint32_t player);
    void hold(const PeerClient::Event& event);
    void carry(std::uint32_t player, PeerClient::Channel channel, std::span<const std::byte> data) const;

    std::shared_ptr<PeerWatch> watch;
    Peer inner;
    DelayLine inbound;
    DelayLine outbound;
    PeerEvents ready;
    std::map<std::uint32_t, Link> links;
    std::vector<std::uint32_t> leavers;
    std::array<Recording, 2> recordings;
    bool carrier = false;
};

} // namespace haylen::net
