#include "net/PeerEvents.hpp"

#include <utility>

namespace haylen::net {

void PeerEvents::add(Peer::EventKind kind, std::uint32_t player, Peer::Channel channel, std::span<const std::byte> data) {
    waiting.push_back(Entry{.kind = kind, .player = player, .channel = channel, .offset = waitingBytes.size(), .size = data.size()});
    waitingBytes.insert(waitingBytes.end(), data.begin(), data.end());
}

// The lists swap, so each one keeps its memory for the call after the next.
void PeerEvents::read(HaylenSink sink) {
    reading.clear();
    readingBytes.clear();
    std::swap(waiting, reading);
    std::swap(waitingBytes, readingBytes);

    for (const Entry& entry : reading) {
        const Peer::Event event{.kind = entry.kind, .player = entry.player, .channel = entry.channel, .data = {readingBytes.data() + entry.offset, entry.size}};
        const HaylenNetPeerEvent item = PeerClient::Event::toC(event);
        sink.write(sink.user, &item);
    }
}

void PeerEvents::clear() noexcept {
    waiting.clear();
    waitingBytes.clear();
}

} // namespace haylen::net
