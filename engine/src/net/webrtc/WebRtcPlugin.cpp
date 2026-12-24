#include "haylen/net/WebRtcPlugin.hpp"

#include <string>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/platform/NetworkClient.hpp"
#include "haylen/platform/PeerConnectionsClient.hpp"
#include "net/webrtc/WebRtcConnections.hpp"

namespace haylen::net {

struct WebRtcPlugin::Parts {
    WebRtcConnections connections;
    HaylenObject networkObject{};
};

WebRtcPlugin::WebRtcPlugin() : parts(std::make_unique<Parts>()) {}

WebRtcPlugin::~WebRtcPlugin() = default;

void WebRtcPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.net.webrtc");
    definition.setName("WebRTC");
    definition.provide(platform::PeerConnectionsClient::kName, parts->connections.getObject());
    definition.require(platform::NetworkClient::kName, parts->networkObject, core::PluginDefinition::Need::Optional);
    definition.hook<&WebRtcPlugin::pump>(core::Stages::kPlatform);
}

void WebRtcPlugin::start(core::Engine& engine) {
    const platform::NetworkClient network(parts->networkObject);
    parts->connections.attach(engine.getJobs(), engine.getKernel().getLifetime(), network.isPresent() ? std::string(network.getRequirement()) : std::string());
}

void WebRtcPlugin::stop(core::Engine&) {
    parts->connections.detach();
}

// The stage runs at every refresh of the display, also in a frame that does not update, so what a connection reported updates the frame.
void WebRtcPlugin::pump(core::Engine& engine, const core::Plugin::StageContext&) {
    if (parts->connections.pump()) {
        engine.requestRedraw();
    }
}

} // namespace haylen::net
