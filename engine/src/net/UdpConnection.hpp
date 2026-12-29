#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

#include "haylen/core/ByteReader.hpp"
#include "haylen/core/ByteWriter.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/net/Peer.hpp"
#include "net/UdpProtocol.hpp"

namespace haylen::net {

// The reliability of one connection of a UDP session, which knows no socket and no clock: the session hands it the packets that arrived and the time, and sends the packets it writes. Each packet carries a sequence and acknowledges the 33 latest sequences it received, so a message of a reliable channel goes again once the packet that carried it is lost or its time to resend ran out. A message larger than one piece splits into pieces that the other side joins again. The connection measures the round trip, its variation and the share of lost packets, and sends no more bytes in flight than its congestion window. The window grows while packets arrive and the messages fill it, and goes down to what the line delivers once two round trips in a row show a queue or the network loses more than a line in the air does, so a few lost packets take nothing from an app. Once its buffers have grown, sending and reading the messages that arrive in their order allocate nothing.
class UdpConnection final {
  public:
    using Deliver = core::FunctionRef<void(Peer::Channel, std::span<const std::byte>)>;
    using Output = core::FunctionRef<void(std::span<const std::byte>)>;

    // The bytes of a message that one packet carries at most, so a piece and its header fit in a packet.
    static constexpr std::size_t kPieceSize = 1100;

    // The pieces of a reliable channel that wait for their acknowledgement at most, a power of two below half of the sequence numbers.
    static constexpr std::uint16_t kWindow = 1024;

    // The largest message, whose pieces fill half of the window, so two of them always fit.
    static constexpr std::uint64_t kMaxMessageSize = kPieceSize * (kWindow / 2);

    // The largest unreliable message, whose pieces fill the smallest congestion window, so a message that starts with room left passes the window by less than one of its smallest sizes.
    static constexpr std::uint64_t kMaxUnreliableSize = kPieceSize * 4;

    // A connection that sent nothing to acknowledge for this long asks for an acknowledgement alone.
    static constexpr double kKeepAlive = 0.25;

    UdpConnection(std::uint64_t id, std::uint64_t maxMessageSize, double now);

    [[nodiscard]] std::uint64_t getId() const noexcept {
        return id;
    }

    // Whether the pieces of a channel that wait for their acknowledgement leave room for a message of the size, which the unreliable channel always has.
    [[nodiscard]] bool canSend(Peer::Channel channel, std::size_t size) const noexcept;

    // Queues a message for the next write. Throws a failure of the code `busy` when the pieces of a reliable channel that wait for their acknowledgement leave no room for it.
    void send(Peer::Channel channel, std::span<const std::byte> data);

    // Reads a `Data` packet of this connection and hands every message it completes to `deliver`. Throws `std::invalid_argument` for a packet that breaks the form, after the messages before the break.
    void read(std::span<const std::byte> packet, double now, Deliver deliver);

    // Writes the packets that are due now to `output`: the queued messages, the pieces to send again, and the acknowledgements.
    void write(double now, Output output);

    // The seconds since the last packet of the other side arrived.
    [[nodiscard]] double getSilence(double now) const noexcept {
        return now - lastReceived;
    }

    [[nodiscard]] Peer::Stats getStats() const noexcept;

    // The mean variation of the round trip in seconds.
    [[nodiscard]] double getJitter() const noexcept {
        return roundTripVariation;
    }

    // The bytes of packets that the connection sends at most before their acknowledgements arrive.
    [[nodiscard]] double getCongestionWindow() const noexcept {
        return congestionWindow;
    }

  private:
    // A piece of a reliable channel, whose bytes sit in the ring of bytes of its outbox.
    struct Piece {
        std::size_t offset = 0;
        std::size_t size = 0;
        std::uint16_t id = 0;
        std::uint32_t index = 0;
        std::uint32_t count = 1;
        double sentAt = 0.0;
        bool used = false;
        bool sent = false;
        bool acknowledged = false;
    };

    // The pieces of a reliable channel from the oldest that waits for its acknowledgement to the next ID, in a ring of the window, with their bytes in a ring of bytes from `tail`, the bytes of the oldest piece, to `head`, where the next piece goes. The pieces leave in the order they came, so the ring of bytes grows only while more bytes wait than it holds.
    struct Outbox {
        std::vector<Piece> pieces;
        std::vector<std::byte> bytes;
        std::size_t head = 0;
        std::size_t tail = 0;
        std::uint16_t next = 0;
        std::uint16_t oldest = 0;
    };

    struct Arrival {
        std::vector<std::byte> data;
        std::uint16_t id = 0;
        std::uint32_t index = 0;
        std::uint32_t count = 1;
        bool filled = false;
        bool handled = false;
    };

    // The pieces of a reliable channel that arrived, in a ring of the window from `base`, the next ID to deliver in order or the oldest ID not handled yet.
    struct Inbox {
        std::vector<Arrival> slots;
        std::uint16_t base = 0;
    };

    struct Datagram {
        std::vector<std::byte> data;
        std::uint16_t group = 0;
        std::uint32_t index = 0;
        std::uint32_t count = 1;
    };

    // The pieces of one unreliable message that arrived so far.
    struct Assembly {
        std::vector<std::byte> data;
        std::vector<bool> received;
        std::uint16_t group = 0;
        std::uint32_t count = 0;
        std::uint32_t arrived = 0;
        std::size_t size = 0;
        double startedAt = 0.0;
        bool used = false;
    };

    struct PieceRef {
        std::uint8_t outbox = 0;
        std::uint16_t id = 0;
    };

    struct SentPacket {
        std::size_t firstRef = 0;
        std::size_t refCount = 0;
        // The bytes of a packet that carries messages or asks for an acknowledgement, and 0 for one that acknowledges alone.
        std::size_t size = 0;
        double sentAt = 0.0;
        double deliveredBefore = 0.0;
        std::uint16_t sequence = 0;
        bool used = false;
        bool acknowledged = false;
        bool judged = false;
        bool inFlight = false;
    };

    // The newest packet that arrived and those before it, one bit each, as a packet tells them to the other side.
    struct Acknowledgement {
        std::uint16_t latest = 0;
        std::uint32_t bits = 0;
    };

    // The piece that `read` takes from a packet.
    struct Incoming {
        Peer::Channel channel = Peer::Channel::ReliableOrdered;
        std::uint16_t id = 0;
        std::uint32_t index = 0;
        std::uint32_t count = 1;
        std::span<const std::byte> data;
    };

    static constexpr std::size_t kSentPackets = 1024;
    static constexpr std::size_t kOutboxBytes = 65536;
    static constexpr std::size_t kPieceRefs = 16384;
    static constexpr std::size_t kSeenPackets = 256;
    static constexpr int kAcknowledgedBits = 32;
    static constexpr std::size_t kAssemblies = 8;
    static constexpr double kAssemblyLife = 2.0;
    static constexpr double kMinResend = 0.05;
    static constexpr double kMaxResend = 1.0;

    // The congestion window in bytes: the packets of a new connection, those that hold the largest unreliable message, and the most, which is also the most packets in flight, whatever their size.
    static constexpr std::size_t kMaxPacketsInFlight = 512;
    static constexpr double kPacketSize = static_cast<double>(UdpProtocol::kMaxPacketSize);
    static constexpr double kInitialWindow = 16.0 * kPacketSize;
    static constexpr double kMinWindow = static_cast<double>(kMaxUnreliableSize / kPieceSize) * kPacketSize;
    static constexpr double kMaxWindow = static_cast<double>(kMaxPacketsInFlight) * kPacketSize;

    // A round trip longer than the shortest one by as much again, and by three frames at least, means a queue on the line. The shortest one is that of the last two spans, so it follows a player who moves to another network.
    static constexpr double kNoRoundTrip = std::numeric_limits<double>::infinity();
    static constexpr double kMinQueue = 0.05;
    static constexpr double kShortestSpan = 5.0;

    // The share of what the line holds that the window keeps for one round trip to drain a queue.
    static constexpr double kDrainGain = 0.5;

    // The share of lost packets above which the line counts as full, and how many times what arrived in a round trip the window then holds, which a loss below a fifth never lowers.
    static constexpr float kFullLoss = 0.1F;
    static constexpr double kLossGain = 1.25;
    static constexpr float kLossWeight = 0.01F;
    static constexpr std::uint16_t kReorderPackets = 3;

    // The flags of a piece in a packet: its channel in the low bits and whether it is one piece of several.
    static constexpr std::uint8_t kChannelMask = 0x03;
    static constexpr std::uint8_t kPiecesFlag = 0x04;

    // The byte in the place of the flags of a piece that carries nothing and asks for an acknowledgement.
    static constexpr std::uint8_t kAsk = 0x08;

    // The header of a piece at most: its flags, its ID and the varints of its index, its count and its size.
    static constexpr std::size_t kPieceHeaderSize = 18;

    [[nodiscard]] static bool isNewer(std::uint16_t value, std::uint16_t than) noexcept {
        return static_cast<std::int16_t>(static_cast<std::uint16_t>(value - than)) > 0;
    }

    [[nodiscard]] static std::size_t countWaiting(const Outbox& outbox) noexcept;
    [[nodiscard]] static std::uint32_t countPieces(std::uint64_t size) noexcept;
    [[nodiscard]] static Peer::Channel toChannel(std::uint8_t outbox) noexcept;
    [[nodiscard]] static std::size_t reserve(Outbox& outbox, std::size_t size);
    [[nodiscard]] static std::span<const std::byte> getBytes(const Outbox& outbox, const Piece& piece) noexcept;

    [[nodiscard]] bool markSeen(std::uint16_t sequence);
    void keepAcknowledgement(std::uint16_t sequence);
    [[nodiscard]] Acknowledgement getAcknowledgement() const noexcept;
    [[nodiscard]] std::uint32_t getAcknowledgedBits() const noexcept;
    void readAcknowledgements(std::uint16_t acknowledged, std::uint32_t bits, double now);
    void acknowledge(std::uint16_t sequence);
    void judgeLosses(std::uint16_t acknowledged, double now);
    void judge(SentPacket& sent, bool lost);
    void land(SentPacket& sent) noexcept;
    void measure(const SentPacket& sent, double now);
    void sampleRoundTrip(double seconds);
    void growWindow(double size) noexcept;

    // Ends a round trip of the congestion control once a packet that left after the last one arrived, and lowers the window to what the line delivered in it when the line is full.
    void controlCongestion(std::uint16_t acknowledged, double now);
    [[nodiscard]] bool hasWindow() const noexcept;
    [[nodiscard]] double getResendDelay() const noexcept;
    void releaseAcknowledged(Outbox& outbox) noexcept;
    void visitPieces(const SentPacket& sent, core::FunctionRef<void(Piece&)> visitor);

    [[nodiscard]] Incoming readPiece(std::uint8_t flags, core::ByteReader& reader) const;
    void arriveOrdered(const Incoming& piece, Deliver deliver);
    void arriveUnordered(const Incoming& piece, Deliver deliver);
    void arriveUnreliable(const Incoming& piece, double now, Deliver deliver);
    [[nodiscard]] bool joinPieces(Inbox& inbox, std::uint16_t first, std::uint32_t count);
    [[nodiscard]] Assembly& findAssembly(const Incoming& piece, double now);

    void beginPacket(const Acknowledgement& carried);
    void writePiece(std::uint8_t channel, std::uint16_t id, std::uint32_t index, std::uint32_t count, std::span<const std::byte> data);
    void finishPacket(double now, Output output);
    [[nodiscard]] bool hasRoom(std::size_t size) const noexcept;

    std::uint64_t id = 0;
    std::uint64_t maxMessageSize = 0;
    std::uint32_t maxPieces = 1;

    std::array<Outbox, 2> outboxes;
    std::array<Inbox, 2> inboxes;
    std::vector<Datagram> datagrams;
    std::size_t datagramCount = 0;
    std::uint16_t nextGroup = 0;
    std::array<Assembly, kAssemblies> assemblies;
    std::vector<std::byte> joined;

    core::ByteWriter packet;
    std::vector<SentPacket> sentPackets;
    std::vector<PieceRef> pieceRefs;
    std::size_t nextRef = 0;
    SentPacket* current = nullptr;
    std::uint16_t sequence = 0;
    std::uint16_t unjudged = 0;
    std::size_t packetsInFlight = 0;
    std::size_t bytesInFlight = 0;
    bool acknowledgementDue = false;
    double lastAsked = 0.0;

    std::array<std::uint16_t, kSeenPackets> seenSequences{};
    std::array<bool, kSeenPackets> seen{};
    // The newest sequence that arrived, which starts as the one before the first, so the acknowledgements of a side that received nothing yet acknowledge nothing.
    std::uint16_t latestReceived = 0xFFFF;
    bool receivedAny = false;

    // The newest sequence that the last acknowledgement named, the one that the open packet names, and the acknowledgements that wait for the next write.
    std::uint16_t answered = 0xFFFF;
    std::uint16_t carriedLatest = 0xFFFF;
    std::vector<Acknowledgement> owed;
    double lastReceived = 0.0;

    double roundTrip = 0.0;
    double roundTripVariation = 0.0;
    bool sampled = false;
    float loss = 0.0F;
    double congestionWindow = kInitialWindow;
    double slowStartThreshold = kMaxWindow;

    // The bytes that arrived at the other side, the most of them in a second within this round trip and the one before it, the most bytes in flight in this round trip and the first packet of the next one.
    double deliveredBytes = 0.0;
    std::array<double, 2> deliveryRates{};
    std::size_t mostInFlight = 0;
    std::uint16_t nextRound = 0;

    // Whether the window held a message back in this round trip, whether the round trip before was as long as one with a queue, and when a queue drained last.
    bool heldBack = false;
    bool longRound = false;
    double drainedAt = 0.0;

    // The shortest round trip in this round trip of the congestion control, and in this span and the one before it.
    double roundTripInRound = kNoRoundTrip;
    std::array<double, 2> shortestRoundTrips{kNoRoundTrip, kNoRoundTrip};
    double spanStart = 0.0;
    std::uint64_t sentBytes = 0;
    std::uint64_t receivedBytes = 0;
};

} // namespace haylen::net
