#include "LoopbackTransport.hpp"

#include <algorithm>

#include "Contract.hpp"

namespace native_demo_plugin {

const HaylenNetTransportTable LoopbackTransport::kTable{&LoopbackTransport::open};

LoopbackPeer& LoopbackTransport::getPeer(std::uint32_t player) const {
    const auto found = std::ranges::find_if(peers, [player](const std::unique_ptr<LoopbackPeer>& peer) { return peer->getPlayer() == player; });
    return **found;
}

// Both sides hear that the other left, and the peer that disconnected stays open without reaching it.
void LoopbackTransport::disconnect(LoopbackPeer& peer, std::uint32_t player) {
    getPeer(player).drop(peer.getPlayer());
    peer.drop(player);
}

// Every peer that the released one reached hears it leave, and nothing reaches the released peer after that.
void LoopbackTransport::release(LoopbackPeer& peer) {
    const std::vector<std::uint32_t> reached = peer.getReached();
    for (const std::uint32_t player : reached) {
        getPeer(player).drop(peer.getPlayer());
    }

    std::erase_if(peers, [&peer](const std::unique_ptr<LoopbackPeer>& held) { return held.get() == &peer; });
}

HaylenResult LoopbackTransport::open(void* self, std::uint32_t role, HaylenVariant options, HaylenObject* result, HaylenError* error) noexcept {
    auto* transport = static_cast<LoopbackTransport*>(self);
    return Contract::guard(error, [&] { return transport->openPeer(role, options, result, error); });
}

HaylenResult LoopbackTransport::openPeer(std::uint32_t role, HaylenVariant options, HaylenObject* result, HaylenError* error) {
    if (options.kind != HAYLEN_VARIANT_NULL && options.kind != HAYLEN_VARIANT_MAP) {
        return Contract::fail(error, HAYLEN_RESULT_INVALID, "The loopback transport takes a map of options or none.");
    }

    if (role == HAYLEN_NET_PEER_ROLE_MEMBER) {
        return Contract::fail(error, HAYLEN_RESULT_UNSUPPORTED, "The loopback transport carries a server and its clients, so it opens no members.");
    }

    LoopbackPeer* server = findServer();
    if (role == HAYLEN_NET_PEER_ROLE_SERVER && server != nullptr) {
        return Contract::fail(error, HAYLEN_RESULT_FAILED, "The loopback transport already has a server. Close it before opening another one.");
    }

    if (role == HAYLEN_NET_PEER_ROLE_CLIENT && server == nullptr) {
        return Contract::fail(error, HAYLEN_RESULT_FAILED, "The loopback transport has no server yet. Open the server first.");
    }

    peers.push_back(std::make_unique<LoopbackPeer>(*this, nextPlayer++, role));
    LoopbackPeer& peer = *peers.back();
    if (server != nullptr) {
        server->connect(peer.getPlayer());
        peer.connect(server->getPlayer());
    }

    *result = peer.getObject();
    return HAYLEN_RESULT_OK;
}

LoopbackPeer* LoopbackTransport::findServer() const noexcept {
    const auto found = std::ranges::find_if(peers, [](const std::unique_ptr<LoopbackPeer>& peer) { return peer->getRole() == HAYLEN_NET_PEER_ROLE_SERVER; });
    return found != peers.end() ? found->get() : nullptr;
}

} // namespace native_demo_plugin
