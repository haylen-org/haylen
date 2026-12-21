#include "platform/web/BrowserPeerConnections.hpp"

#include <emscripten/emscripten.h>

#include <string>

// clang-format off
EM_JS(void, haylen_js_peer_open, (int id, const char* configuration), {
    Module.haylenRuntime.page.peerConnections.open(id, UTF8ToString(configuration));
});

EM_JS(void, haylen_js_peer_offer, (int id), {
    Module.haylenRuntime.page.peerConnections.offer(id);
});

EM_JS(void, haylen_js_peer_signal, (int id, const char* text), {
    Module.haylenRuntime.page.peerConnections.signal(id, UTF8ToString(text));
});

EM_JS(void, haylen_js_peer_send, (int id, int channel, const void* data, int size), {
    Module.haylenRuntime.page.peerConnections.send(id, channel, HEAPU8.slice(data, data + size));
});

EM_JS(void, haylen_js_peer_release, (int id), {
    Module.haylenRuntime.page.peerConnections.release(id);
});
// clang-format on

namespace haylen::platform {

// The page makes the connection after the call returns, so a browser without WebRTC or a configuration that it refuses reports the failure and the end of the connection through its events.
PeerConnectionClient BrowserPeerConnections::open(std::string_view configuration, HaylenCallback events) {
    const int id = nextId++;
    auto* connection = new PageConnection(*this, id, events);
    pageConnections.emplace(id, connection);
    haylen_js_peer_open(id, std::string(configuration).c_str());
    return connection->getClient();
}

void BrowserPeerConnections::report(int connection, const PeerConnectionsClient::Event& event) const {
    if (const auto found = pageConnections.find(connection); found != pageConnections.end()) {
        found->second->report(event);
    }
}

BrowserPeerConnections::PageConnection::PageConnection(BrowserPeerConnections& owner, int value, HaylenCallback events) : connections(owner), id(value), listener(events) {}

BrowserPeerConnections::PageConnection::~PageConnection() {
    connections.pageConnections.erase(id);
    haylen_js_peer_release(id);
}

void BrowserPeerConnections::PageConnection::offer() {
    haylen_js_peer_offer(id);
}

void BrowserPeerConnections::PageConnection::signal(std::string_view text) {
    haylen_js_peer_signal(id, std::string(text).c_str());
}

void BrowserPeerConnections::PageConnection::send(PeerConnectionClient::Channel channel, std::span<const std::byte> data) {
    haylen_js_peer_send(id, static_cast<int>(channel), data.data(), static_cast<int>(data.size()));
}

void BrowserPeerConnections::PageConnection::release() noexcept {
    delete this;
}

void BrowserPeerConnections::PageConnection::report(const PeerConnectionsClient::Event& event) const {
    const HaylenPlatformPeerConnectionsEvent arguments = PeerConnectionsClient::Event::toC(event);
    listener.invoke(arguments.header);
}

} // namespace haylen::platform
