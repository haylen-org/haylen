#include "haylen/platform/EmbeddedHostPlugin.hpp"
#include "haylen/core/Owners.hpp"

#include <string>
#include <utility>

#include "haylen/audio/OutputClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/platform/HostAppClient.hpp"
#include "platform/EmbeddedChannel.hpp"
#include "platform/HostAppService.hpp"

namespace haylen::platform {

EmbeddedHostPlugin::EmbeddedHostPlugin(EmbeddedChannel& shared) : channel(shared), app(std::make_unique<HostAppService>(*this)) {}

EmbeddedHostPlugin::~EmbeddedHostPlugin() = default;

void EmbeddedHostPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.platform.embedded-host");
    definition.setName("Embedded host");
    definition.provide(*this);
    definition.provide(HostAppClient::kName, app->getObject());
    definition.provide(audio::OutputClient::kName, channel.audio.getOutput());
    definition.hook<&EmbeddedHostPlugin::deliver>(core::Stages::kPlatform);
}

void EmbeddedHostPlugin::start(core::Engine& engine) {
    app->start(core::Owners(engine.getKernel()));
}

// Messages that the app around it sent after the app stopped reach no app.
void EmbeddedHostPlugin::stop(core::Engine&) {
    app->stop();
    channel.toApp.clear();
    messageReceived.clear();
}

void EmbeddedHostPlugin::send(std::string_view name, const core::Json& data) {
    channel.toHost.push_back({.name = std::string(name), .data = data});
}

// A listener that sends another message makes it wait for the next frame.
void EmbeddedHostPlugin::deliver(core::Engine&, const core::Plugin::StageContext&) {
    channel.delivering.clear();
    std::swap(channel.delivering, channel.toApp);
    for (const EmbeddedChannel::Message& message : channel.delivering) {
        messageReceived.emit(message.name, message.data);
    }
}

} // namespace haylen::platform
