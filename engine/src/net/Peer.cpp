#include "haylen/net/Peer.hpp"

#include <utility>

#include "platform/BoundaryGuard.hpp"

namespace haylen::net {

Peer::Peer(PeerClient value) noexcept : client(value) {}

Peer::~Peer() {
    if (client.isPresent()) {
        client.release();
    }
}

Peer::Peer(Peer&& other) noexcept : client(std::exchange(other.client, PeerClient())) {}

Peer& Peer::operator=(Peer&& other) noexcept {
    if (this == &other) {
        return *this;
    }

    if (client.isPresent()) {
        client.release();
    }

    client = std::exchange(other.client, PeerClient());
    return *this;
}

std::uint32_t Peer::getLocalPlayer() const noexcept {
    return client.getLocalPlayer();
}

Peer::Role Peer::getRole() const noexcept {
    return client.getRole();
}

std::uint64_t Peer::getMaxMessageSize(Channel channel) const noexcept {
    return client.getMaxMessageSize(channel);
}

void Peer::send(std::uint32_t player, Channel channel, std::span<const std::byte> data) const {
    client.send(player, channel, data);
}

Peer::Stats Peer::getStats(std::uint32_t player) const {
    return client.getStats(player);
}

void Peer::disconnect(std::uint32_t player) const {
    client.disconnect(player);
}

void Peer::receive(core::FunctionRef<void(const Event&)> visitor) const {
    Reading reading{.visitor = visitor};
    client.receive(HaylenSink{.write = &Peer::read, .user = &reading});
}

// Receives one event from the transport, which may be code of another language, so a visitor that fails stops the reading of this call instead of unwinding through the transport.
void Peer::read(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        Reading& reading = *static_cast<Reading*>(user);
        if (reading.failed) {
            return;
        }

        // The mark stays when the visitor throws, so the events after the failure are skipped.
        reading.failed = true;
        reading.visitor(PeerClient::Event::fromC(*static_cast<const HaylenNetPeerEvent*>(item)));
        reading.failed = false;
    });
    // clang-format on
}

} // namespace haylen::net
