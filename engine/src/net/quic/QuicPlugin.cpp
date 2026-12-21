#include "net/quic/QuicPlugin.hpp"

#include <string>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/platform/NetworkClient.hpp"
#include "haylen/platform/WebTransportsClient.hpp"

namespace haylen::net {

void QuicPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.net.quic");
    definition.setName("QUIC");
    definition.provide(platform::WebTransportsClient::kName, transports.getObject());
    definition.require(platform::NetworkClient::kName, networkObject, core::PluginDefinition::Need::Optional);
    definition.hook<&QuicPlugin::pump>(core::Stages::kPlatform);
    definition.hook<&QuicPlugin::flush>(core::Stages::kEndFrame);
}

void QuicPlugin::start(core::Engine& engine) {
    const platform::NetworkClient network(networkObject);
    transports.attach(engine.getJobs(), network.isPresent() ? std::string(network.getRequirement()) : std::string());
}

void QuicPlugin::stop(core::Engine&) {
    transports.detach();
}

// The stage runs at every refresh of the display, also in a frame that does not update, so the timers of QUIC run without drawing, and what a session reported updates the frame.
void QuicPlugin::pump(core::Engine& engine, const core::Plugin::StageContext&) {
    if (transports.pump()) {
        engine.requestRedraw();
    }
}

void QuicPlugin::flush(core::Engine&, const core::Plugin::StageContext&) {
    transports.flush();
}

} // namespace haylen::net
