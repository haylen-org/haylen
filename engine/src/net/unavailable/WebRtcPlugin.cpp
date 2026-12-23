#include "haylen/net/WebRtcPlugin.hpp"

namespace haylen::net {

struct WebRtcPlugin::Parts {};

WebRtcPlugin::WebRtcPlugin() = default;

WebRtcPlugin::~WebRtcPlugin() = default;

// A build without the TLS of the engine leaves `haylen.platform.PeerConnections` to its platform, such as the browser of a page.
void WebRtcPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.net.webrtc");
    definition.setName("WebRTC");
}

void WebRtcPlugin::start(core::Engine&) {}

void WebRtcPlugin::stop(core::Engine&) {}

} // namespace haylen::net
