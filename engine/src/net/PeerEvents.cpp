#include "net/PeerEvents.hpp"

#include <utility>

namespace haylen::net {

void PeerEvents::add(Peer::EventKind kind, std::uint32_t player, Peer::Channel channel, std::span<const std::byte> data) {
    add(kind, player, channel, data, false);
}

void PeerEvents::add(Peer::EventKind kind, std::uint32_t player, Peer::Channel channel, std::span<const std::byte> data, bool held) {
    waiting.entries.push_back(Entry{.kind = kind, .player = player, .channel = channel, .offset = waiting.bytes.size(), .size = data.size(), .held = held});
    waiting.bytes.insert(waiting.bytes.end(), data.begin(), data.end());
}

// The bytes of a join are its address, since it carries no message.
void PeerEvents::addJoin(std::uint32_t player, std::string_view address, bool returned) {
    add(Peer::EventKind::Joined, player, Peer::Channel::ReliableOrdered, std::as_bytes(std::span(address)), returned);
}

void PeerEvents::addLeave(std::uint32_t player, bool mayReturn) {
    add(Peer::EventKind::Left, player, Peer::Channel::ReliableOrdered, {}, mayReturn);
}

// The lists swap, so each one keeps its memory for the call after the next.
void PeerEvents::read(HaylenSink sink) {
    // A sink that reads again hears what came meanwhile with the next call.
    if (reading.use_count() > 1) {
        return;
    }

    if (!reading) {
        reading = std::make_shared<Batch>();
    }

    const std::shared_ptr<Batch> batch = reading;
    batch->entries.clear();
    batch->bytes.clear();
    std::swap(waiting, *batch);

    for (const Entry& entry : batch->entries) {
        // The events hold the batch until the peer goes or clears them.
        if (batch.use_count() == 1) {
            return;
        }

        const std::span<const std::byte> bytes(batch->bytes.data() + entry.offset, entry.size);
        Peer::Event event{.kind = entry.kind, .player = entry.player, .channel = entry.channel};
        if (entry.kind == Peer::EventKind::Joined) {
            event.address = {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
            event.returned = entry.held;
        } else {
            event.data = bytes;
            event.mayReturn = entry.held;
        }

        const HaylenNetPeerEvent item = PeerClient::Event::toC(event);
        sink.write(sink.user, &item);
    }
}

void PeerEvents::clear() noexcept {
    waiting.entries.clear();
    waiting.bytes.clear();
    reading.reset();
}

} // namespace haylen::net
