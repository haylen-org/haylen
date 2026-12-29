#include "net/UdpConnection.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/net/Failure.hpp"
#include "net/UdpProtocol.hpp"

namespace haylen::net {

UdpConnection::UdpConnection(std::uint64_t value, std::uint64_t largest, double now) : id(value), maxMessageSize(largest), maxPieces(countPieces(largest)), sentPackets(kSentPackets), pieceRefs(kPieceRefs), lastAsked(now), lastReceived(now) {
    for (Outbox& outbox : outboxes) {
        outbox.pieces.resize(kWindow);
        outbox.bytes.resize(kOutboxBytes);
    }

    for (Inbox& inbox : inboxes) {
        inbox.slots.resize(kWindow);
    }
}

std::uint32_t UdpConnection::countPieces(std::uint64_t size) noexcept {
    return std::max<std::uint32_t>(1, static_cast<std::uint32_t>((size + kPieceSize - 1) / kPieceSize));
}

Peer::Channel UdpConnection::toChannel(std::uint8_t outbox) noexcept {
    return outbox == 0 ? Peer::Channel::ReliableOrdered : Peer::Channel::ReliableUnordered;
}

std::size_t UdpConnection::countWaiting(const Outbox& outbox) noexcept {
    return static_cast<std::uint16_t>(outbox.next - outbox.oldest);
}

bool UdpConnection::canSend(Peer::Channel channel, std::size_t size) const noexcept {
    return channel == Peer::Channel::Unreliable || countWaiting(outboxes[channel == Peer::Channel::ReliableOrdered ? 0 : 1]) + countPieces(size) <= kWindow;
}

void UdpConnection::send(Peer::Channel channel, std::span<const std::byte> data) {
    const std::uint32_t count = countPieces(data.size());
    sentBytes += data.size();

    if (channel == Peer::Channel::Unreliable) {
        const std::uint16_t group = nextGroup++;
        for (std::uint32_t index = 0; index < count; ++index) {
            if (datagramCount == datagrams.size()) {
                datagrams.emplace_back();
            }

            Datagram& datagram = datagrams[datagramCount++];
            const std::span<const std::byte> part = data.subspan(index * kPieceSize, std::min(kPieceSize, data.size() - (index * kPieceSize)));
            datagram.data.assign(part.begin(), part.end());
            datagram.group = group;
            datagram.index = index;
            datagram.count = count;
        }

        return;
    }

    Outbox& outbox = outboxes[channel == Peer::Channel::ReliableOrdered ? 0 : 1];
    if (!canSend(channel, data.size())) {
        const std::size_t waiting = countWaiting(outbox);
        sentBytes -= data.size();
        throw Failure::makeError(Failure::Code::Busy, std::format("The connection holds {} pieces of messages that wait for the other side to acknowledge them, so it takes the {} pieces of this message only once the other side acknowledged more.", waiting, count));
    }

    for (std::uint32_t index = 0; index < count; ++index) {
        const std::span<const std::byte> part = data.subspan(index * kPieceSize, std::min(kPieceSize, data.size() - (index * kPieceSize)));
        const std::size_t offset = reserve(outbox, part.size());
        std::ranges::copy(part, outbox.bytes.begin() + static_cast<std::ptrdiff_t>(offset));
        Piece& piece = outbox.pieces[outbox.next % kWindow];
        piece.offset = offset;
        piece.size = part.size();
        piece.id = outbox.next;
        piece.index = index;
        piece.count = count;
        piece.used = true;
        piece.sent = false;
        piece.acknowledged = false;
        ++outbox.next;
    }
}

// Unreliable messages go first, since they carry the latest state, and a message that meets a full congestion window is dropped whole, while the pieces of the reliable channels wait for the next write. A connection without a message asks for an acknowledgement alone from time to time, which measures its round trip and keeps the other side from timing out.
void UdpConnection::write(double now, Output output) {
    for (const Acknowledgement& passed : owed) {
        beginPacket(passed);
        finishPacket(now, output);
    }

    owed.clear();
    const std::uint16_t firstSequence = sequence;
    const Acknowledgement latest = getAcknowledgement();
    beginPacket(latest);

    bool dropping = false;
    for (std::size_t index = 0; index < datagramCount; ++index) {
        const Datagram& datagram = datagrams[index];
        if (datagram.index == 0) {
            dropping = !hasWindow();
            heldBack = heldBack || dropping;
        }

        if (dropping) {
            continue;
        }

        if (!hasRoom(datagram.data.size())) {
            finishPacket(now, output);
            beginPacket(latest);
        }

        writePiece(2, datagram.group, datagram.index, datagram.count, datagram.data);
    }

    datagramCount = 0;
    const double resendDelay = getResendDelay();
    for (std::uint8_t channel = 0; channel < outboxes.size(); ++channel) {
        Outbox& outbox = outboxes[channel];
        for (std::uint16_t pieceId = outbox.oldest; pieceId != outbox.next; ++pieceId) {
            Piece& piece = outbox.pieces[pieceId % kWindow];
            if (!piece.used || piece.acknowledged || (piece.sent && now - piece.sentAt < resendDelay)) {
                continue;
            }

            if (!hasWindow()) {
                heldBack = true;
                break;
            }

            if (!hasRoom(piece.size)) {
                finishPacket(now, output);
                beginPacket(latest);
            }

            writePiece(channel, piece.id, piece.index, piece.count, getBytes(outbox, piece));
            pieceRefs[nextRef % kPieceRefs] = {.outbox = channel, .id = piece.id};
            ++nextRef;
            ++current->refCount;
            piece.sent = true;
            piece.sentAt = now;
        }
    }

    if (now - lastAsked >= kKeepAlive && packet.size() == UdpProtocol::kDataHeaderSize) {
        packet.writeInteger(kAsk);
    }

    const bool wrote = sequence != firstSequence;
    if (packet.size() > UdpProtocol::kDataHeaderSize || (!wrote && acknowledgementDue)) {
        finishPacket(now, output);
    }

    acknowledgementDue = false;
}

// The slot of the packet in the ring of sent packets keeps where the IDs of its pieces start in the ring of piece references, so the acknowledgement of the packet acknowledges them.
void UdpConnection::beginPacket(const Acknowledgement& carried) {
    current = &sentPackets[sequence % kSentPackets];
    if (current->used) {
        land(*current);
    }

    current->firstRef = nextRef;
    current->refCount = 0;
    current->used = false;
    packet.clear();
    packet.writeInteger(static_cast<std::uint8_t>(UdpProtocol::Kind::Data));
    packet.writeInteger(id);
    packet.writeInteger(sequence);
    packet.writeInteger(carried.latest);
    packet.writeInteger(carried.bits);
    carriedLatest = carried.latest;
}

bool UdpConnection::hasRoom(std::size_t size) const noexcept {
    return packet.size() + kPieceHeaderSize + size <= UdpProtocol::kMaxConnectionPacketSize;
}

void UdpConnection::writePiece(std::uint8_t channel, std::uint16_t pieceId, std::uint32_t index, std::uint32_t count, std::span<const std::byte> data) {
    const bool pieces = count > 1;
    packet.writeInteger(static_cast<std::uint8_t>(channel | (pieces ? kPiecesFlag : 0)));
    if (channel != 2 || pieces) {
        packet.writeInteger(pieceId);
    }

    if (pieces) {
        packet.writeVarint(index);
        packet.writeVarint(count);
    }

    packet.writeVarint(data.size());
    packet.writeBytes(data);
}

void UdpConnection::finishPacket(double now, Output output) {
    current->sequence = sequence;
    current->size = packet.size() > UdpProtocol::kDataHeaderSize ? packet.size() : 0;
    current->sentAt = now;
    current->deliveredBefore = deliveredBytes;
    current->used = true;
    current->acknowledged = false;
    current->judged = false;
    current->inFlight = current->size > 0;
    if (current->inFlight) {
        ++packetsInFlight;
        bytesInFlight += current->size;
        mostInFlight = std::max(mostInFlight, bytesInFlight);
        lastAsked = now;
    }

    output(packet.getBytes());
    ++sequence;
    answered = carriedLatest;
}

void UdpConnection::read(std::span<const std::byte> data, double now, Deliver deliver) {
    core::ByteReader reader(data);
    reader.skip(1 + sizeof(std::uint64_t));
    const auto packetSequence = reader.readInteger<std::uint16_t>();
    const auto acknowledged = reader.readInteger<std::uint16_t>();
    const auto bits = reader.readInteger<std::uint32_t>();
    keepAcknowledgement(packetSequence);
    if (!markSeen(packetSequence)) {
        return;
    }

    lastReceived = now;
    readAcknowledgements(acknowledged, bits, now);

    for (Assembly& assembly : assemblies) {
        assembly.used = assembly.used && now - assembly.startedAt < kAssemblyLife;
    }

    while (reader.getRemaining() > 0) {
        acknowledgementDue = true;
        const auto flags = reader.readInteger<std::uint8_t>();
        if (flags == kAsk) {
            continue;
        }

        const Incoming piece = readPiece(flags, reader);
        switch (piece.channel) {
        case Peer::Channel::ReliableOrdered:
            arriveOrdered(piece, deliver);
            break;
        case Peer::Channel::ReliableUnordered:
            arriveUnordered(piece, deliver);
            break;
        case Peer::Channel::Unreliable:
            arriveUnreliable(piece, now, deliver);
            break;
        }
    }
}

UdpConnection::Incoming UdpConnection::readPiece(std::uint8_t flags, core::ByteReader& reader) const {
    const std::uint8_t channel = flags & kChannelMask;
    if (channel > 2 || (flags & ~(kChannelMask | kPiecesFlag)) != 0) {
        throw std::invalid_argument("The packet holds a piece of no channel.");
    }

    Incoming piece;
    piece.channel = channel == 2 ? Peer::Channel::Unreliable : toChannel(channel);
    const bool pieces = (flags & kPiecesFlag) != 0;
    if (channel != 2 || pieces) {
        piece.id = reader.readInteger<std::uint16_t>();
    }

    if (pieces) {
        const std::uint64_t index = reader.readVarint();
        const std::uint64_t count = reader.readVarint();
        if (count < 2 || count > maxPieces || index >= count) {
            throw std::invalid_argument("The packet holds a piece outside the pieces of its message.");
        }

        piece.index = static_cast<std::uint32_t>(index);
        piece.count = static_cast<std::uint32_t>(count);
    }

    const std::uint64_t size = reader.readVarint();
    const bool full = piece.index + 1 < piece.count;
    if (size > kPieceSize || (full && size != kPieceSize) || (piece.count == 1 && size > maxMessageSize)) {
        throw std::invalid_argument("The packet holds a piece of a size that its message does not take.");
    }

    piece.data = reader.readBytes(static_cast<std::size_t>(size));
    return piece;
}

// A packet that arrived before, or one so old that the ring of seen sequences forgot it, carries nothing new.
bool UdpConnection::markSeen(std::uint16_t packetSequence) {
    if (receivedAny && !isNewer(packetSequence, latestReceived)) {
        const auto age = static_cast<std::uint16_t>(latestReceived - packetSequence);
        const std::size_t slot = packetSequence % kSeenPackets;
        if (age >= kSeenPackets || (seen[slot] && seenSequences[slot] == packetSequence)) {
            return false;
        }
    }

    if (!receivedAny || isNewer(packetSequence, latestReceived)) {
        latestReceived = packetSequence;
        receivedAny = true;
    }

    const std::size_t slot = packetSequence % kSeenPackets;
    seen[slot] = true;
    seenSequences[slot] = packetSequence;
    return true;
}

// One packet acknowledges the newest packet and the few before it, so when more arrive before the next write, such as a large message in one frame, the ones that the bits would leave out are kept for a packet of their own, and none of them counts as lost.
void UdpConnection::keepAcknowledgement(std::uint16_t packetSequence) {
    const bool leavesOut = isNewer(packetSequence, static_cast<std::uint16_t>(answered + kAcknowledgedBits + 1));
    if (!receivedAny || !leavesOut || answered == latestReceived || !isNewer(packetSequence, latestReceived)) {
        return;
    }

    owed.push_back(getAcknowledgement());
    answered = latestReceived;
}

UdpConnection::Acknowledgement UdpConnection::getAcknowledgement() const noexcept {
    return Acknowledgement{.latest = latestReceived, .bits = getAcknowledgedBits()};
}

std::uint32_t UdpConnection::getAcknowledgedBits() const noexcept {
    std::uint32_t bits = 0;
    if (!receivedAny) {
        return bits;
    }

    for (int bit = 0; bit < kAcknowledgedBits; ++bit) {
        const auto earlier = static_cast<std::uint16_t>(latestReceived - 1 - bit);
        const std::size_t slot = earlier % kSeenPackets;
        if (seen[slot] && seenSequences[slot] == earlier) {
            bits |= 1U << bit;
        }
    }

    return bits;
}

void UdpConnection::readAcknowledgements(std::uint16_t acknowledged, std::uint32_t bits, double now) {
    if (sequence == 0 || !isNewer(sequence, acknowledged)) {
        return;
    }

    const SentPacket& newest = sentPackets[acknowledged % kSentPackets];
    const bool measures = newest.used && newest.sequence == acknowledged && !newest.acknowledged && newest.size > 0;
    acknowledge(acknowledged);
    for (int bit = 0; bit < kAcknowledgedBits; ++bit) {
        if ((bits & (1U << bit)) != 0) {
            acknowledge(static_cast<std::uint16_t>(acknowledged - 1 - bit));
        }
    }

    for (Outbox& outbox : outboxes) {
        releaseAcknowledged(outbox);
    }

    if (measures) {
        measure(newest, now);
    }

    judgeLosses(acknowledged, now);
    controlCongestion(acknowledged, now);
}

void UdpConnection::acknowledge(std::uint16_t packetSequence) {
    SentPacket& sent = sentPackets[packetSequence % kSentPackets];
    if (!sent.used || sent.sequence != packetSequence || sent.acknowledged) {
        return;
    }

    // A packet that arrives after it counted as lost was only late.
    if (sent.judged) {
        loss = std::max(0.0F, loss - kLossWeight);
    }

    sent.acknowledged = true;
    deliveredBytes += static_cast<double>(sent.size);
    growWindow(static_cast<double>(sent.size));
    land(sent);
    visitPieces(sent, [](Piece& piece) { piece.acknowledged = true; });
}

// A packet so old that the ring of references wrote over its references visits nothing, and its pieces go again when their time to resend runs out.
void UdpConnection::visitPieces(const SentPacket& sent, core::FunctionRef<void(Piece&)> visitor) {
    if (nextRef - sent.firstRef > kPieceRefs) {
        return;
    }

    for (std::size_t index = 0; index < sent.refCount; ++index) {
        const PieceRef& ref = pieceRefs[(sent.firstRef + index) % kPieceRefs];
        Piece& piece = outboxes[ref.outbox].pieces[ref.id % kWindow];
        if (piece.used && piece.id == ref.id) {
            visitor(piece);
        }
    }
}

void UdpConnection::releaseAcknowledged(Outbox& outbox) noexcept {
    while (outbox.oldest != outbox.next) {
        Piece& piece = outbox.pieces[outbox.oldest % kWindow];
        if (!piece.acknowledged) {
            outbox.tail = piece.offset;
            return;
        }

        piece.used = false;
        ++outbox.oldest;
    }

    outbox.head = 0;
    outbox.tail = 0;
}

// The offset of the room for the bytes of a new piece, after the newest piece or at the start of the ring once the end has no room, which grows the ring and lays the waiting pieces out from its start when neither has room.
std::size_t UdpConnection::reserve(Outbox& outbox, std::size_t size) {
    const std::size_t capacity = outbox.bytes.size();
    if (outbox.oldest == outbox.next) {
        outbox.head = 0;
        outbox.tail = 0;
    }

    const bool wrapped = outbox.head < outbox.tail;
    if (!wrapped && size <= capacity - outbox.head) {
        outbox.head += size;
        return outbox.head - size;
    }

    if (!wrapped && size < outbox.tail) {
        outbox.head = size;
        return 0;
    }

    if (wrapped && size < outbox.tail - outbox.head) {
        outbox.head += size;
        return outbox.head - size;
    }

    std::vector<std::byte> grown(std::max(capacity * 2, capacity + size));
    std::size_t end = 0;
    for (std::uint16_t pieceId = outbox.oldest; pieceId != outbox.next; ++pieceId) {
        Piece& piece = outbox.pieces[pieceId % kWindow];
        std::ranges::copy(getBytes(outbox, piece), grown.begin() + static_cast<std::ptrdiff_t>(end));
        piece.offset = end;
        end += piece.size;
    }

    outbox.bytes = std::move(grown);
    outbox.tail = 0;
    outbox.head = end + size;
    return end;
}

std::span<const std::byte> UdpConnection::getBytes(const Outbox& outbox, const Piece& piece) noexcept {
    return std::span(outbox.bytes).subspan(piece.offset, piece.size);
}

// An acknowledged packet counts as delivered at once, and a packet that the acknowledgements passed by more than the reordering that a network shows, or that waits longer than a round trip and a quarter after a later one arrived, counts as lost, as TCP judges.
void UdpConnection::judgeLosses(std::uint16_t acknowledged, double now) {
    const double reorderDelay = sampled ? roundTrip * 1.25 : kMaxResend;
    for (std::uint16_t candidate = unjudged; isNewer(acknowledged, candidate); ++candidate) {
        SentPacket& sent = sentPackets[candidate % kSentPackets];
        if (!sent.used || sent.sequence != candidate || sent.judged) {
            continue;
        }

        const auto behind = static_cast<std::uint16_t>(acknowledged - candidate);
        if (sent.acknowledged) {
            judge(sent, false);
        } else if (behind >= kReorderPackets || now - sent.sentAt > reorderDelay) {
            judge(sent, true);
        }
    }

    while (isNewer(acknowledged, unjudged)) {
        const SentPacket& sent = sentPackets[unjudged % kSentPackets];
        if (sent.used && sent.sequence == unjudged && !sent.judged) {
            return;
        }

        ++unjudged;
    }
}

// A lost packet sends its pieces again at the next write.
void UdpConnection::judge(SentPacket& sent, bool lost) {
    sent.judged = true;
    loss = (loss * (1.0F - kLossWeight)) + (lost ? kLossWeight : 0.0F);
    if (!lost) {
        return;
    }

    // clang-format off
    visitPieces(sent, [](Piece& piece) {
        if (!piece.acknowledged) {
            piece.sent = false;
        }
    });
    // clang-format on

    land(sent);
}

void UdpConnection::land(SentPacket& sent) noexcept {
    if (!sent.inFlight) {
        return;
    }

    sent.inFlight = false;
    --packetsInFlight;
    bytesInFlight -= sent.size;
}

bool UdpConnection::hasWindow() const noexcept {
    return static_cast<double>(bytesInFlight) < congestionWindow && packetsInFlight < kMaxPacketsInFlight;
}

// A window that the messages of the app never fill tells nothing about the line, so it stays, and the app finds a window twice as large as what it sends.
void UdpConnection::growWindow(double size) noexcept {
    if (2.0 * static_cast<double>(mostInFlight) < congestionWindow) {
        return;
    }

    const double growth = congestionWindow < slowStartThreshold ? size : kPacketSize * size / congestionWindow;
    congestionWindow = std::min(kMaxWindow, congestionWindow + growth);
}

// The newest acknowledged packet measures the round trip and what arrived in it, while the acknowledgements of older ones and of packets that carry acknowledgements alone arrive late by design.
void UdpConnection::measure(const SentPacket& sent, double now) {
    const double elapsed = now - sent.sentAt;
    sampleRoundTrip(elapsed);
    roundTripInRound = std::min(roundTripInRound, elapsed);
    shortestRoundTrips[0] = std::min(shortestRoundTrips[0], elapsed);
    if (now - spanStart >= kShortestSpan) {
        shortestRoundTrips = {elapsed, shortestRoundTrips[0]};
        spanStart = now;
    }

    if (elapsed > 0.0) {
        deliveryRates[0] = std::max(deliveryRates[0], (deliveredBytes - sent.deliveredBefore) / elapsed);
    }
}

// A line that fills shows it by a queue, which makes the round trip longer, or by dropping many packets, while a line in the air loses a few whatever it carries. So a lost packet alone changes nothing, and a full line lowers the window to what it delivers, never below that. A queue is still there a round trip later, while an app that stood still answers in time again, so only two long round trips in a row count as one. A queue also drains once in a while as long as the window holds something back, since the shortest round trip shows only on a line without a queue.
void UdpConnection::controlCongestion(std::uint16_t acknowledged, double now) {
    if (isNewer(nextRound, acknowledged) || std::isinf(roundTripInRound)) {
        return;
    }

    const double shortest = std::min(shortestRoundTrips[0], shortestRoundTrips[1]);
    const bool wasLong = std::exchange(longRound, roundTripInRound - shortest > std::max(shortest, kMinQueue));
    const bool queues = longRound && wasLong;
    const double rate = std::max(deliveryRates[0], deliveryRates[1]);
    if (queues || (heldBack && now - drainedAt >= kShortestSpan)) {
        slowStartThreshold = std::clamp(rate * shortest, kMinWindow, congestionWindow);
        congestionWindow = std::max(kMinWindow, slowStartThreshold * kDrainGain);
        drainedAt = now;
    } else if (loss > kFullLoss) {
        slowStartThreshold = std::clamp(rate * roundTrip * kLossGain, kMinWindow, congestionWindow);
        congestionWindow = slowStartThreshold;
    }

    heldBack = false;
    roundTripInRound = kNoRoundTrip;
    deliveryRates = {0.0, deliveryRates[0]};
    mostInFlight = bytesInFlight;
    nextRound = sequence;
}

void UdpConnection::sampleRoundTrip(double seconds) {
    if (!sampled) {
        roundTrip = seconds;
        roundTripVariation = seconds / 2.0;
        sampled = true;
        return;
    }

    roundTripVariation = (0.75 * roundTripVariation) + (0.25 * std::abs(roundTrip - seconds));
    roundTrip = (0.875 * roundTrip) + (0.125 * seconds);
}

// Before the first measure the connection waits for the longest delay, which a network of satellites still meets.
double UdpConnection::getResendDelay() const noexcept {
    if (!sampled) {
        return kMaxResend;
    }

    return std::clamp(roundTrip + (4.0 * roundTripVariation), kMinResend, kMaxResend);
}

// The pieces in order are delivered as their messages complete, and a whole message at the head of the order skips the copy into the ring.
void UdpConnection::arriveOrdered(const Incoming& piece, Deliver deliver) {
    Inbox& inbox = inboxes[0];
    const auto ahead = static_cast<std::uint16_t>(piece.id - inbox.base);
    if (ahead >= kWindow) {
        return;
    }

    Arrival& slot = inbox.slots[piece.id % kWindow];
    if (slot.filled) {
        return;
    }

    if (ahead == 0 && piece.count == 1) {
        receivedBytes += piece.data.size();
        deliver(Peer::Channel::ReliableOrdered, piece.data);
        ++inbox.base;
    } else {
        slot.data.assign(piece.data.begin(), piece.data.end());
        slot.id = piece.id;
        slot.index = piece.index;
        slot.count = piece.count;
        slot.filled = true;
    }

    while (inbox.slots[inbox.base % kWindow].filled) {
        Arrival& head = inbox.slots[inbox.base % kWindow];
        if (head.index != 0) {
            throw std::invalid_argument("The packet holds a piece that starts no message.");
        }

        const std::uint32_t count = head.count;
        if (!joinPieces(inbox, inbox.base, count)) {
            return;
        }

        receivedBytes += joined.size();
        deliver(Peer::Channel::ReliableOrdered, joined);
        inbox.base = static_cast<std::uint16_t>(inbox.base + count);
    }
}

// A message is delivered once all its pieces arrived, whatever came before it, and the base moves past the IDs that were handled.
void UdpConnection::arriveUnordered(const Incoming& piece, Deliver deliver) {
    Inbox& inbox = inboxes[1];
    const auto ahead = static_cast<std::uint16_t>(piece.id - inbox.base);
    if (ahead >= kWindow) {
        return;
    }

    Arrival& slot = inbox.slots[piece.id % kWindow];
    if (slot.handled || slot.filled) {
        return;
    }

    if (piece.count == 1) {
        slot.id = piece.id;
        slot.handled = true;
        receivedBytes += piece.data.size();
        deliver(Peer::Channel::ReliableUnordered, piece.data);
    } else {
        slot.data.assign(piece.data.begin(), piece.data.end());
        slot.id = piece.id;
        slot.index = piece.index;
        slot.count = piece.count;
        slot.filled = true;

        const auto first = static_cast<std::uint16_t>(piece.id - piece.index);
        if (static_cast<std::uint16_t>(first - inbox.base) < kWindow && joinPieces(inbox, first, piece.count)) {
            for (std::uint32_t index = 0; index < piece.count; ++index) {
                Arrival& part = inbox.slots[static_cast<std::uint16_t>(first + index) % kWindow];
                part.handled = true;
            }

            receivedBytes += joined.size();
            deliver(Peer::Channel::ReliableUnordered, joined);
        }
    }

    while (inbox.slots[inbox.base % kWindow].handled) {
        inbox.slots[inbox.base % kWindow].handled = false;
        ++inbox.base;
    }
}

// Joins the pieces of one message from the ring into `joined` and frees their slots, or answers false while one of them is missing.
bool UdpConnection::joinPieces(Inbox& inbox, std::uint16_t first, std::uint32_t count) {
    for (std::uint32_t index = 0; index < count; ++index) {
        const Arrival& part = inbox.slots[static_cast<std::uint16_t>(first + index) % kWindow];
        if (!part.filled || part.id != static_cast<std::uint16_t>(first + index) || part.index != index || part.count != count) {
            return false;
        }
    }

    joined.clear();
    for (std::uint32_t index = 0; index < count; ++index) {
        Arrival& part = inbox.slots[static_cast<std::uint16_t>(first + index) % kWindow];
        joined.insert(joined.end(), part.data.begin(), part.data.end());
        part.filled = false;
    }

    return true;
}

void UdpConnection::arriveUnreliable(const Incoming& piece, double now, Deliver deliver) {
    if (piece.count == 1) {
        receivedBytes += piece.data.size();
        deliver(Peer::Channel::Unreliable, piece.data);
        return;
    }

    Assembly& assembly = findAssembly(piece, now);
    if (assembly.received[piece.index]) {
        return;
    }

    std::ranges::copy(piece.data, assembly.data.begin() + static_cast<std::ptrdiff_t>(piece.index * kPieceSize));
    assembly.received[piece.index] = true;
    ++assembly.arrived;
    if (piece.index + 1 == piece.count) {
        assembly.size = (static_cast<std::size_t>(piece.count - 1) * kPieceSize) + piece.data.size();
    }

    if (assembly.arrived == assembly.count) {
        assembly.used = false;
        receivedBytes += assembly.size;
        deliver(Peer::Channel::Unreliable, std::span(assembly.data.data(), assembly.size));
    }
}

// The assembly of the group of the piece, or a new one in a free slot or in place of the oldest, since a newer message matters more than an old one that lost a piece.
UdpConnection::Assembly& UdpConnection::findAssembly(const Incoming& piece, double now) {
    Assembly* free = nullptr;
    Assembly* oldest = nullptr;
    for (Assembly& assembly : assemblies) {
        if (assembly.used && assembly.group == piece.id && assembly.count == piece.count) {
            return assembly;
        }

        if (!assembly.used) {
            free = free != nullptr ? free : &assembly;
        } else if (oldest == nullptr || assembly.startedAt < oldest->startedAt) {
            oldest = &assembly;
        }
    }

    Assembly* chosen = free != nullptr ? free : oldest;
    chosen->data.resize(static_cast<std::size_t>(piece.count) * kPieceSize);
    chosen->received.assign(piece.count, false);
    chosen->group = piece.id;
    chosen->count = piece.count;
    chosen->arrived = 0;
    chosen->size = 0;
    chosen->startedAt = now;
    chosen->used = true;
    return *chosen;
}

Peer::Stats UdpConnection::getStats() const noexcept {
    return Peer::Stats{.roundTrip = roundTrip, .loss = loss, .sentBytes = sentBytes, .receivedBytes = receivedBytes};
}

} // namespace haylen::net
