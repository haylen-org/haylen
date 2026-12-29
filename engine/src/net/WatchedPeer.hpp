#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/net/PeerProvider.hpp"
#include "haylen/net/PeerWatch.hpp"
#include "net/DelayLine.hpp"
#include "net/MatchRecorder.hpp"
#include "net/PeerEvents.hpp"

namespace haylen::net {

// A peer that a `PeerWatch` follows, which forwards every call to the peer of its transport and holds the messages back while the watch simulates a network. Once its transport or its owner ended, it answers alone what it knew of it.
class WatchedPeer final : public PeerProvider {
  public:
    // Whether the peer of the transport goes with this one or stays with somebody else, who shares it.
    enum class Ownership : std::uint8_t { Owned, Borrowed };

    // The lifetimes that the peer ends with: the one of its transport and the one of whoever the app gave it to.
    struct Bounds {
        core::Lifetime transport;
        core::Lifetime owner;
    };

    WatchedPeer(std::shared_ptr<PeerWatch> followed, Peer peer, std::uint64_t seed, const Bounds& bounds, Ownership kind = Ownership::Owned);
    ~WatchedPeer() override;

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

    // The lifetime that ends right before the peer goes, while it still answers.
    [[nodiscard]] core::Lifetime getLifetime() const noexcept {
        return alive.getLifetime();
    }

    [[nodiscard]] bool isRecording(PeerWatch::Recorder recorder) const noexcept {
        return recordings[static_cast<std::size_t>(recorder)].writer != nullptr;
    }

    [[nodiscard]] bool hasWaiting() const noexcept {
        return !inbound.empty() || !outbound.empty() || !ready.empty();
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

    // What the peer answers of itself once its transport or its owner ended, with the sentence that a send fails with.
    struct Closed {
        std::string_view reason;
        std::uint32_t localPlayer = 0;
        PeerClient::Role role = PeerClient::Role::Member;
        std::array<std::uint64_t, core::EnumNames<PeerClient::Channel>::kNames.size()> maxMessageSizes{};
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
    void end(std::string_view reason);

    // Lets go of the peer of the transport, which a borrowed one stays open after.
    void letGo() noexcept;

    // Adds an event to the ones that the reader hears next and keeps the players that are there after it.
    void makeReady(std::set<std::uint32_t>& players, PeerClient::EventKind kind, std::uint32_t player, PeerClient::Channel channel, std::span<const std::byte> data, bool held);
    void hear(const PeerClient::Event& event);
    void forget(std::uint32_t player);
    void hold(const PeerClient::Event& event);
    // Hands a message that crossed the simulated network to the transport, and returns whether it had room for it.
    [[nodiscard]] bool deliver(const DelayLine::Packet& packet, std::span<const std::byte> data) const;
    void carry(std::uint32_t player, PeerClient::Channel channel, std::span<const std::byte> data) const;

    std::shared_ptr<PeerWatch> watch;
    Peer inner;
    Ownership ownership;
    core::LifetimeSource alive;
    DelayLine inbound;
    DelayLine outbound;
    PeerEvents ready;
    std::map<std::uint32_t, Link> links;
    std::vector<std::uint32_t> leavers;

    // The players whose transport had no room for a message in this frame, which every frame reuses.
    std::vector<std::uint32_t> crowded;
    std::array<Recording, 2> recordings;
    bool carrier = false;
    std::optional<Closed> closed;
    core::ScopedConnection transportEnding;
    core::ScopedConnection ownerEnding;
};

} // namespace haylen::net
