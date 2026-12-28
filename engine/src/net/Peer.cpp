#include "haylen/net/Peer.hpp"

#include <utility>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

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

PeerClient Peer::take() noexcept {
    return std::exchange(client, PeerClient());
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
    client.receive(HaylenSink{.write = &Peer::read, .user = &visitor});
}

// Receives one event from the transport, which may be code of another language, so the failure of the visitor becomes an engine error instead of unwinding through the transport, and the next event reaches the visitor all the same.
void Peer::read(void* visitor, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [visitor, item] {
        const auto& visit = *static_cast<const core::FunctionRef<void(const Event&)>*>(visitor);
        visit(core::ContractStruct::read<PeerClient::Event>(item));
    });
    // clang-format on
}

} // namespace haylen::net
