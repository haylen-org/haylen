#include "net/PeerEvents.hpp"

#include <utility>

namespace haylen::net {

void PeerEvents::add(Peer::EventKind kind, std::uint32_t player, Peer::Channel channel, std::span<const std::byte> data) {
    waiting.push_back(Entry{.kind = kind, .player = player, .channel = channel, .offset = waitingBytes.size(), .size = data.size()});
    waitingBytes.insert(waitingBytes.end(), data.begin(), data.end());
}

// The bytes of a join are its address, since it carries no message.
void PeerEvents::addJoin(std::uint32_t player, std::string_view address) {
    add(Peer::EventKind::Joined, player, Peer::Channel::ReliableOrdered, std::as_bytes(std::span(address)));
}

// The lists swap, so each one keeps its memory for the call after the next.
void PeerEvents::read(HaylenSink sink) {
    reading.clear();
    readingBytes.clear();
    std::swap(waiting, reading);
    std::swap(waitingBytes, readingBytes);

    for (const Entry& entry : reading) {
        const std::span<const std::byte> bytes(readingBytes.data() + entry.offset, entry.size);
        Peer::Event event{.kind = entry.kind, .player = entry.player, .channel = entry.channel};
        if (entry.kind == Peer::EventKind::Joined) {
            event.address = {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
        } else {
            event.data = bytes;
        }

        const HaylenNetPeerEvent item = PeerClient::Event::toC(event);
        sink.write(sink.user, &item);
    }
}

void PeerEvents::clear() noexcept {
    waiting.clear();
    waitingBytes.clear();
}

} // namespace haylen::net
